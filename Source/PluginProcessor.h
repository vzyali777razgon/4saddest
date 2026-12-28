#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Modules/Rack.h"
#include "Presets.h"

class SadAudioProcessor : public juce::AudioProcessor,
                          private juce::Timer
{
public:
    SadAudioProcessor();
    ~SadAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "4SAD"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    sad::Rack rack;
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f };

    // поток интерфейса
    void setChain (const std::vector<int>& modules);
    void loadFactoryPreset (int index);
    bool saveUserPreset (const juce::File&);
    bool loadUserPreset (const juce::File&);
    juce::String presetName() const { return apvts.state.getProperty ("preset").toString(); }
    static juce::File presetFolder();

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyState (const juce::ValueTree&);
    void timerCallback() override;

    std::atomic<float>* masterOn = nullptr;
    std::atomic<float>* inGain = nullptr;
    std::atomic<float>* outGain = nullptr;

    sad::dsp::Ring bypassDelay[2];
    juce::AudioBuffer<float> bypassBuffer;
    float masterMix = 1.0f, mixStep = 0.001f, inSmooth = 1.0f, outSmooth = 1.0f;
    int maxBlock = 512;
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SadAudioProcessor)
};
