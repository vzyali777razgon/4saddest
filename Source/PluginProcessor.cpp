#include "PluginProcessor.h"
#include "PluginEditor.h"

SadAudioProcessor::SadAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "4SAD", createLayout())
{
    rack.attach (apvts);
    masterOn = apvts.getRawParameterValue ("master_on");
    inGain = apvts.getRawParameterValue ("in_gain");
    outGain = apvts.getRawParameterValue ("out_gain");
    apvts.state.setProperty ("order", rack.getOrderString(), nullptr);
    apvts.state.setProperty ("preset", "Init", nullptr);
    startTimerHz (15);
}

SadAudioProcessor::~SadAudioProcessor() { stopTimer(); }

juce::AudioProcessorValueTreeState::ParameterLayout SadAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    rack.addParameters (layout);
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "master_on", 1 }, "Master On", true));
    const auto gainParam = [&layout] (const char* id, const char* name)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); })));
    };
    gainParam ("in_gain", "Input Gain");
    gainParam ("out_gain", "Output Gain");
    return layout;
}

void SadAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    maxBlock = juce::jmax (32, samplesPerBlock);
    rack.prepare (sampleRate, maxBlock);
    for (auto& d : bypassDelay) d.prepare ((int) (sampleRate * 0.25) + maxBlock);
    bypassBuffer.setSize (2, maxBlock);
    mixStep = (float) (1.0 / (0.015 * sampleRate));
    prepared = true;
    reset();
    setLatencySamples (rack.latency());
}

void SadAudioProcessor::reset()
{
    if (! prepared) return;
    rack.sync();
    rack.reset();
    for (auto& d : bypassDelay) d.clear();
    masterMix = masterOn->load() > 0.5f ? 1.0f : 0.0f;
    inSmooth = juce::Decibels::decibelsToGain (inGain->load());
    outSmooth = juce::Decibels::decibelsToGain (outGain->load());
}

bool SadAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void SadAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chs = juce::jmin (2, buffer.getNumChannels());
    if (n == 0 || chs == 0 || ! prepared) return;

    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    if (getTotalNumInputChannels() == 1 && chs == 2)      // моно-вокал в стерео-выход
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    if (auto* head = getPlayHead())
        if (const auto position = head->getPosition())
            if (const auto bpm = position->getBpm())
                rack.setBpm (*bpm);

    inPeak.store (buffer.getMagnitude (0, n));
    rack.sync();
    const bool on = masterOn->load() > 0.5f;
    const float inTarget = juce::Decibels::decibelsToGain (inGain->load());
    const float outTarget = juce::Decibels::decibelsToGain (outGain->load());

    for (int pos = 0; pos < n; pos += maxBlock)
    {
        const int len = juce::jmin (maxBlock, n - pos);
        float* io[2] = { buffer.getWritePointer (0) + pos, buffer.getWritePointer (chs - 1) + pos };

        // сухой сигнал с той же задержкой, что и цепочка: байпас не сдвигает дорожку
        const int latency = rack.liveLatency();
        for (int c = 0; c < chs; ++c)
        {
            auto* dry = bypassBuffer.getWritePointer (c);
            for (int i = 0; i < len; ++i)
            {
                bypassDelay[c].push (io[c][i]);
                dry[i] = bypassDelay[c].tap (latency);
            }
        }

        if (! on && masterMix <= 0.0f)
        {
            for (int c = 0; c < chs; ++c)
                juce::FloatVectorOperations::copy (io[c], bypassBuffer.getReadPointer (c), len);
            continue;
        }
        if (on && masterMix <= 0.0f) rack.reset();

        for (int i = 0; i < len; ++i)
        {
            inSmooth += (inTarget - inSmooth) * 0.002f;
            for (int c = 0; c < chs; ++c) io[c][i] *= inSmooth;
        }

        rack.process (io, chs, len);

        const float target = on ? 1.0f : 0.0f;
        for (int i = 0; i < len; ++i)
        {
            outSmooth += (outTarget - outSmooth) * 0.002f;
            if (masterMix < target) masterMix = juce::jmin (target, masterMix + mixStep);
            else if (masterMix > target) masterMix = juce::jmax (target, masterMix - mixStep);
            for (int c = 0; c < chs; ++c)
            {
                const float dry = bypassBuffer.getReadPointer (c)[i];
                const float wet = io[c][i] * outSmooth;
                io[c][i] = masterMix >= 1.0f ? wet : dry + (wet - dry) * masterMix;
            }
        }
    }
    outPeak.store (buffer.getMagnitude (0, n));
}

void SadAudioProcessor::timerCallback()
{
    // отмена/повтор меняет свойство "order": применяем его к рэку
    const auto wanted = apvts.state.getProperty ("order").toString();
    if (wanted.isNotEmpty() && wanted != rack.getOrderString())
        rack.setOrderFromString (wanted);

    if (prepared)
    {
        const int latency = rack.latency();
        if (latency != getLatencySamples()) setLatencySamples (latency);
    }
}

void SadAudioProcessor::setChain (const std::vector<int>& modules)
{
    undoManager.beginNewTransaction();
    const auto order = rack.orderStringFor (modules);
    apvts.state.setProperty ("order", order, &undoManager);
    rack.setOrderFromString (order);
}

void SadAudioProcessor::loadFactoryPreset (int index)
{
    const auto& list = sad::factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    const auto& preset = list[(size_t) index];
    undoManager.beginNewTransaction();

    const auto set = [] (juce::RangedAudioParameter& p, float normalised)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (normalised);
        p.endChangeGesture();
    };
    for (auto* base : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
        {
            const auto id = p->getParameterID();
            if (id == "master_on" || id == "tune_key" || id == "tune_scale" || (id.startsWith ("tune_n") && id.length() <= 8))
                continue;
            set (*p, p->getDefaultValue());
        }
    for (const auto& pair : juce::StringArray::fromTokens (juce::String (preset.values), ";", ""))
        if (auto* p = apvts.getParameter (pair.upToFirstOccurrenceOf ("=", false, false)))
            set (*p, p->convertTo0to1 (pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));

    apvts.state.setProperty ("order", juce::String (preset.order), &undoManager);
    apvts.state.setProperty ("preset", juce::String::fromUTF8 (preset.name), &undoManager);
    rack.setOrderFromString (preset.order);
}

juce::File SadAudioProcessor::presetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("4SAD").getChildFile ("Presets");
}

bool SadAudioProcessor::saveUserPreset (const juce::File& file)
{
    apvts.state.setProperty ("preset", file.getFileNameWithoutExtension(), nullptr);
    auto state = apvts.copyState();
    state.setProperty ("order", rack.getOrderString(), nullptr);
    if (const auto xml = state.createXml())
        return file.getParentDirectory().createDirectory().wasOk() && xml->writeTo (file);
    return false;
}

bool SadAudioProcessor::loadUserPreset (const juce::File& file)
{
    const auto xml = juce::parseXML (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType().toString())) return false;
    applyState (juce::ValueTree::fromXml (*xml));
    apvts.state.setProperty ("preset", file.getFileNameWithoutExtension(), nullptr);
    return true;
}

void SadAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("order", rack.getOrderString(), nullptr);
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SadAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType().toString()))
            applyState (juce::ValueTree::fromXml (*xml));
}

void SadAudioProcessor::applyState (const juce::ValueTree& tree)
{
    auto order = tree.getProperty ("order").toString();
    if (order.isEmpty()) order = sad::Rack::defaultOrder();
    apvts.replaceState (tree);
    rack.setOrderFromString (order);
    apvts.state.setProperty ("order", rack.getOrderString(), nullptr);
    undoManager.clearUndoHistory();
    if (prepared) setLatencySamples (rack.latency());
}

juce::AudioProcessorEditor* SadAudioProcessor::createEditor() { return new SadAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SadAudioProcessor(); }
