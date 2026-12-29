#pragma once
// Педаль одного модуля: корпус, название, ручки и экран. Всё расставлено по своей разметке.
#include "Visuals.h"
#include "../PluginProcessor.h"

namespace sad::ui
{
constexpr int kPanelHeight = 592;

struct EnclosureCache { std::map<juce::String, juce::Image> images; };

inline juce::Image enclosureFor (EnclosureCache& cache, const Skin& s)
{
    auto& img = cache.images[s.id];
    if (img.isNull())
        img = toImage (r3d::renderEnclosure (s.width, kPanelHeight, 1.5f, s.material, s.body, s.accent));
    return img;
}
inline juce::Image screwFor (EnclosureCache& cache, int variant)
{
    auto& img = cache.images["screw" + juce::String (variant)];
    if (img.isNull()) img = toImage (r3d::renderScrew (48, 0.35f + 0.6f * (float) variant));
    return img;
}

class ModulePanel : public juce::Component
{
public:
    ModulePanel (SadAudioProcessor& p, int index)
        : moduleIndex (index), proc (p), mod (p.rack.getModule (index)), skin (skinFor (mod.getId())),
          power (p.apvts, mod.getId() + "_on", {}, col (skin.knob.pointer == 0xffffff || skin.knob.pointer == 0xfff6e0 ? 0x4dff88 : skin.knob.pointer), tr8 ("Включить или выключить модуль")),
          close (IconButton::Icon::Close)
    {
        setHelpText (tr8 (skin.hint));
        addAndMakeVisible (power);
        power.setBounds (13, 15, 44, 44);
        power.onChange = [this] (bool) { repaint(); };
        addAndMakeVisible (close);
        close.setBounds (skin.width - 50, 22, 30, 30);
        close.setHelpText (tr8 ("Убрать модуль из цепочки"));
        close.onClick = [this] { if (onRemove) onRemove (moduleIndex); };
        build();
    }

    const int moduleIndex;
    std::function<void (int)> onSelect, onRemove;
    std::function<void (ModulePanel&, const juce::MouseEvent&)> onDrag;
    std::function<void (ModulePanel&)> onDrop;

    int panelWidth() const { return skin.width; }
    const Skin& getSkin() const { return skin; }
    void setSelected (bool b) { if (b != selected) { selected = b; repaint(); } }

    void tick()
    {
        for (auto* v : visuals) v->tick();
        if (keyboard != nullptr) keyboard->tick();
        refreshLive();
    }

    void paint (juce::Graphics& g) override
    {
        g.drawImage (enclosureFor (*cache, skin), getLocalBounds().toFloat());
        const float w = (float) getWidth();

        if (skin.plate > 0.0f)
        {
            const auto plate = juce::Rectangle<float> (11.0f, 86.0f, w - 22.0f, (float) kPanelHeight - 98.0f);
            g.setColour (col (skin.body).darker (0.08f).withAlpha (skin.plate));
            g.fillRoundedRectangle (plate, 16.0f);
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.drawRoundedRectangle (plate, 16.0f, 1.2f);
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.drawRoundedRectangle (plate.translated (0.0f, 1.2f), 16.0f, 1.0f);
        }

        const juce::Point<float> screws[4] = { { 11.0f, 11.0f }, { w - 11.0f, 11.0f }, { 11.0f, kPanelHeight - 11.0f }, { w - 11.0f, kPanelHeight - 11.0f } };
        for (int i = 0; i < 4; ++i)
            g.drawImage (screwFor (*cache, (i + moduleIndex) % 4), juce::Rectangle<float> (17.0f, 17.0f).withCentre (screws[i]));

        const bool busy = skin.material == r3d::Material::Spots || skin.material == r3d::Material::Clouds
                          || skin.material == r3d::Material::Studs
                          || skin.material == r3d::Material::Mesh;
        const auto titleArea = juce::Rectangle<float> (54.0f, 12.0f, w - 108.0f, 48.0f);
        if (busy)
        {
            const float tw = juce::jmin (w - 110.0f, (float) juce::String (skin.title).length() * 27.0f + 36.0f);
            g.setColour (col (skin.screen).withAlpha (0.55f));
            g.fillRoundedRectangle (juce::Rectangle<float> (tw, 66.0f).withCentre ({ w * 0.5f, 48.0f }), 16.0f);
        }
        drawExtruded (g, skin.title, 42.0f, titleArea, col (skin.face), col (skin.side), 4);
        g.setColour ((busy ? juce::Colours::white : col (skin.ink)).withAlpha (0.82f));
        g.setFont (textFont (15.0f));
        g.drawText (tr8 (skin.sub), juce::Rectangle<float> (0.0f, 61.0f, w, 17.0f), juce::Justification::centred);

        for (const auto& t : texts)
        {
            g.setColour (col (skin.ink).withAlpha (t.alpha));
            g.setFont (displayFont (t.size));
            g.drawText (t.text, t.area, juce::Justification::centred);
        }
    }

    void paintOverChildren (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        if (! power.isOn())
        {
            // выключенная педаль темнее, но ручки остаются доступными
            g.setColour (juce::Colour (0x80060509));
            g.fillRoundedRectangle (r.withTrimmedTop (82.0f), 22.0f);
        }
        if (selected)
        {
            g.setColour (juce::Colour (0x558b5cf6));
            g.drawRoundedRectangle (r.reduced (1.0f), 23.0f, 6.0f);
            g.setColour (juce::Colour (0xffb79bff));
            g.drawRoundedRectangle (r.reduced (1.0f), 23.0f, 2.0f);
        }
    }

    void mouseDown (const juce::MouseEvent&) override { if (onSelect) onSelect (moduleIndex); toFront (false); }
    void mouseDrag (const juce::MouseEvent& e) override { if (onDrag && e.getDistanceFromDragStart() > 6) { dragged = true; onDrag (*this, e); } }
    void mouseUp (const juce::MouseEvent&) override { if (dragged && onDrop) onDrop (*this); dragged = false; }

private:
    struct Text { juce::String text; juce::Rectangle<float> area; float size, alpha; };

    //==========================================================================
    Knob& knob (const juce::String& id, const char* label, int cx, int cy, int d, const char* hint, uint32_t cap = 0)
    {
        auto style = skin.knob;
        if (cap != 0) style.cap = cap;
        auto* k = new Knob (proc.apvts, id, label, style, d, col (skin.ink), col (skin.accent), tr8 (hint));
        owned.add (k);
        addAndMakeVisible (k);
        k->place (cx, cy);
        return *k;
    }
    void segmented (const juce::String& id, int x, int y, int w, int h, const char* hint)
    {
        auto* c = new Segmented (proc.apvts, id, col (skin.accent), tr8 (hint));
        owned.add (c);
        addAndMakeVisible (c);
        c->setBounds (x, y, w, h);
    }
    void dropdown (const juce::String& id, const char* caption, int x, int y, int w, int h, const char* hint)
    {
        auto* c = new Dropdown (proc.apvts, id, caption, col (skin.accent), tr8 (hint));
        owned.add (c);
        addAndMakeVisible (c);
        c->setBounds (x, y, w, h);
    }
    void visual (Visual* v, int x, int y, int w, int h)
    {
        owned.add (v);
        visuals.add (v);
        addAndMakeVisible (v);
        v->setBounds (x - 4, y - 4, w + 8, h + 8);
    }
    void text (const juce::String& s, int cx, int cy, float size = 15.0f, float alpha = 0.75f)
    {
        texts.push_back ({ s, juce::Rectangle<float> (96.0f, 20.0f).withCentre ({ (float) cx, (float) cy }), size, alpha });
    }

    //==========================================================================
    void build()
    {
        const auto id = mod.getId();
        auto& a = proc.apvts;

        if (id == "noise")
        {
            visual (new History (skin, mod, a, History::Kind::Gate), 18, 96, 244, 156);
            knob ("noise_thresh", "Thresh", 140, 334, 92, "Всё тише порога приглушается. Ставь чуть выше уровня шума");
            knob ("noise_reduce", "Range", 82, 452, 60, "На сколько дБ приглушать паузы");
            knob ("noise_release", "Release", 198, 452, 60, "Как плавно гейт закрывается после фразы");
            knob ("noise_attack", "Attack", 48, 548, 42, "Как быстро гейт открывается");
            knob ("noise_hold", "Hold", 140, 548, 42, "Сколько удерживать гейт открытым после фразы");
            knob ("noise_hysteresis", "Hyst", 232, 548, 42, "Разница порогов открытия и закрытия");
        }
        else if (id == "tune")
        {
            auto& t = dynamic_cast<SadTune&> (mod);
            visual (new PitchGraph (skin, t), 18, 96, 584, 172);
            dropdown ("tune_key", "Key", 18, 282, 98, 32, "Тональность песни");
            dropdown ("tune_scale", "", 124, 282, 170, 32, "Лад. Custom: ноты выбираются на клавиатуре внизу");
            segmented ("tune_mode", 304, 282, 152, 32, "Live: задержка 9 мс и характерный автотюн-звук. Studio: 28 мс, тембр голоса сохраняется");
            segmented ("tune_voice", 464, 282, 138, 32, "Диапазон голоса. Чем он точнее, тем меньше ошибок детектора");
            knob ("tune_speed", "Speed", 104, 398, 122, "Скорость подтяжки: 0 это робот, чем больше, тем естественнее");
            knob ("tune_amount", "Amount", 232, 356, 50, "Насколько сильно тянуть к ноте");
            knob ("tune_humanize", "Human", 330, 356, 50, "На долгих нотах подтяжка мягче, живость остаётся");
            knob ("tune_vibrato", "Vibrato", 428, 356, 50, "Сколько своего вибрато оставить");
            knob ("tune_flex", "Flex", 526, 356, 50, "Не трогать подъезды и ноты, которые далеко от цели");
            knob ("tune_transpose", "Transp", 232, 452, 50, "Сдвиг всего голоса в полутонах");
            formantKnob = &knob ("tune_formant", "Formant", 330, 452, 50, "Тембр: ниже это взрослее, выше это моложе. Работает в Studio");
            knob ("tune_mix", "Mix", 428, 452, 50, "Смешать с исходным голосом");
            knob ("tune_ref", "A4 Ref", 526, 452, 50, "Строй: частота ноты ля");
            keyboard = std::make_unique<TuneKeyboard> (t, a, col (skin.accent));
            addAndMakeVisible (*keyboard);
            keyboard->setBounds (18, 516, 584, 64);
        }
        else if (id == "pitch")
        {
            visual (new PitchDial (skin, dynamic_cast<SadPitch&> (mod), a), 18, 96, 264, 138);
            segmented ("pitch_mode", 60, 246, 180, 30, "Live: меньше задержка. Studio: форманты сохраняются и сдвигаются отдельно");
            knob ("pitch_semi", "Pitch", 150, 352, 110, "Сдвиг высоты в полутонах");
            knob ("pitch_fine", "Fine", 58, 488, 56, "Точная подстройка в центах");
            formantKnob = &knob ("pitch_formant", "Formant", 150, 488, 56, "Сдвиг тембра отдельно от высоты. Работает в Studio");
            knob ("pitch_mix", "Mix", 242, 488, 56, "Смешать с исходным голосом");
        }
        else if (id == "eq")
        {
            visual (new EqGraph (skin, mod, a, { { "eq_lowfreq", "eq_low", nullptr, 0, 0xff6b5a },
                                                 { "eq_midfreq", "eq_mid", "eq_q", 0, 0xffb23a },
                                                 { "eq_highfreq", "eq_high", nullptr, 0, 0x5ac8ff } }), 18, 96, 424, 218);
            knob ("eq_low", "Low", 96, 382, 70, "Низ: тело и гул", 0xff6b5a);
            knob ("eq_mid", "Mid", 230, 386, 82, "Середина на выбранной частоте", 0xffb23a);
            knob ("eq_high", "High", 364, 382, 70, "Верх: воздух и яркость", 0x5ac8ff);
            knob ("eq_lowfreq", "Low Hz", 62, 500, 46, "Частота нижней полки");
            knob ("eq_midfreq", "Mid Hz", 174, 500, 46, "Частота средней полосы");
            knob ("eq_q", "Q", 286, 500, 46, "Ширина средней полосы");
            knob ("eq_highfreq", "High Hz", 398, 500, 46, "Частота верхней полки");
        }
        else if (id == "cheq")
        {
            visual (new EqGraph (skin, mod, a, { { "cheq_hpf", nullptr, nullptr, 0, 0xcfd3d8 },
                                                 { nullptr, "cheq_lf", nullptr, 110.0f, 0xff6b5a },
                                                 { "cheq_lmff", "cheq_lmf", nullptr, 0, 0xffb23a },
                                                 { "cheq_hmff", "cheq_hmf", nullptr, 0, 0x6ee07a },
                                                 { nullptr, "cheq_hf", nullptr, 8000.0f, 0x5ac8ff } }), 18, 96, 464, 192);
            const int x[5] = { 58, 154, 250, 346, 442 };
            const char* heads[5] = { "СРЕЗ", "НИЗ", "Н. СЕР", "В. СЕР", "ВЕРХ" };
            for (int i = 0; i < 5; ++i) text (tr8 (heads[i]), x[i], 312, 16.0f, 0.95f);
            knob ("cheq_hpf", "HPF", x[0], 374, 62, "Срез низа: убирает гул и удары в микрофон", 0xcfd3d8);
            knob ("cheq_lf", "LF", x[1], 374, 62, "Низ, полка на 110 Гц", 0xd8453a);
            knob ("cheq_lmf", "LMF", x[2], 374, 62, "Нижняя середина", 0xe8942a);
            knob ("cheq_hmf", "HMF", x[3], 374, 62, "Верхняя середина: разборчивость", 0x3fae5a);
            knob ("cheq_hf", "HF", x[4], 374, 62, "Верх, полка на 8 кГц", 0x2f8fe0);
            knob ("cheq_lmff", "Freq", x[2], 494, 52, "Частота нижней середины", 0xe8942a);
            knob ("cheq_hmff", "Freq", x[3], 494, 52, "Частота верхней середины", 0x3fae5a);
            text ("110 Hz", x[1], 494, 17.0f, 0.7f);
            text ("8 kHz", x[4], 494, 17.0f, 0.7f);
        }
        else if (id == "comp")
        {
            visual (new VuMeter (skin, mod), 18, 96, 244, 166);
            visual (new CompCurve (skin, mod, a), 272, 96, 130, 166);
            segmented ("comp_mode", 60, 278, 300, 32, "Clean: прозрачно. FET: быстро и с гармониками. Opto: мягко");
            knob ("comp_thresh", "Thresh", 112, 376, 94, "Выше этого уровня начинается сжатие");
            knob ("comp_ratio", "Ratio", 308, 376, 94, "Сила сжатия");
            knob ("comp_attack", "Attack", 62, 506, 52, "Как быстро компрессор реагирует");
            knob ("comp_release", "Release", 160, 506, 52, "Как быстро отпускает");
            knob ("comp_makeup", "Gain", 260, 506, 52, "Компенсация громкости");
            knob ("comp_mix", "Mix", 358, 506, 52, "Параллельная компрессия");
        }
        else if (id == "sat")
        {
            visual (new TubeGlow (skin, mod), 18, 96, 304, 176);
            segmented ("sat_type", 20, 286, 300, 32, "Характер искажения");
            knob ("sat_drive", "Drive", 170, 388, 114, "Сколько гармоник добавить");
            knob ("sat_tone", "Tone", 64, 518, 52, "Яркость насыщенного сигнала");
            knob ("sat_out", "Output", 170, 518, 52, "Громкость насыщенного сигнала");
            knob ("sat_mix", "Mix", 276, 518, 52, "Параллельное подмешивание");
        }
        else if (id == "air")
        {
            text ("UPPER HARMONICS", 170, 142, 20.0f, 0.9f);
            text ("Generate controlled brightness above the selected frequency", 170, 178, 12.0f, 0.72f);
            knob ("air_amount", "Amount", 170, 310, 104, "Сколько верхних гармоник добавить");
            knob ("air_freq", "Freq", 80, 486, 58, "Частота, выше которой генерируются гармоники");
            knob ("air_drive", "Drive", 170, 486, 58, "Насыщение исходной верхней полосы перед генерацией гармоник");
            knob ("air_mix", "Mix", 260, 486, 58, "Подмешивание гармонического слоя");
        }
        else if (id == "deess")
        {
            visual (new History (skin, mod, a, History::Kind::DeEss), 18, 96, 264, 146);
            segmented ("deess_mode", 40, 256, 220, 30, "Split: режет только верх. Wide: приглушает весь голос на «с»");
            knob ("deess_amount", "Amount", 150, 354, 102, "Насколько сильно давить свистящие");
            knob ("deess_freq", "Freq", 80, 476, 58, "Где начинаются свистящие");
            knob ("deess_mix", "Mix", 220, 476, 58, "Смешать с исходным");
            auto* l = new LampToggle (a, "deess_listen", "Listen", juce::Colour (0xffffc83a), tr8 ("Слушать только то, что режется: так проще найти частоту"));
            owned.add (l);
            addAndMakeVisible (l);
            l->setBounds (92, 546, 116, 30);
        }
        else if (id == "doubler")
        {
            visual (new VoiceField (skin, mod, a), 18, 96, 304, 186);
            segmented ("doubler_voices", 100, 296, 140, 30, "Количество дублей");
            knob ("doubler_detune", "Detune", 94, 384, 70, "Расстройка дублей");
            knob ("doubler_delay", "Delay", 246, 384, 70, "Отставание дублей");
            knob ("doubler_width", "Width", 94, 502, 66, "Как широко разнести дубли");
            knob ("doubler_mix", "Mix", 246, 502, 66, "Громкость дублей");
        }
        else if (id == "stereo")
        {
            visual (new Goniometer (skin, mod), 44, 96, 252, 218);
            knob ("stereo_width", "Width", 170, 390, 102, "Ширина стерео");
            knob ("stereo_spread", "Spread", 52, 520, 46, "Делает стерео из моно-вокала без потерь в моно");
            knob ("stereo_rotate", "Rotate", 131, 520, 46, "Поворот стерео-картины");
            knob ("stereo_sidecut", "Side Cut", 209, 520, 46, "Низ ниже этой частоты остаётся по центру");
            knob ("stereo_mix", "Mix", 288, 520, 46, "Сила эффекта");
        }
        else if (id == "delay")
        {
            visual (new TapeReels (skin, mod, a), 18, 96, 384, 180);
            dropdown ("delay_sync", "Sync", 20, 290, 132, 32, "Ноты в темп трека или свободное время (Free)");
            segmented ("delay_mode", 162, 290, 238, 32, "Обычное стерео-эхо или прыгающее Ping-Pong");
            timeKnob = &knob ("delay_time", "Time", 78, 384, 66, "Время эха (работает при Sync = Free)");
            knob ("delay_fb", "Repeats", 210, 390, 94, "Количество повторов");
            knob ("delay_mix", "Mix", 342, 384, 66, "Громкость эха");
            knob ("delay_lo", "Lo Cut", 78, 512, 52, "Срезать низ у эха");
            knob ("delay_hi", "Hi Cut", 210, 512, 52, "Срезать верх у эха");
            knob ("delay_duck", "Duck", 342, 512, 52, "Приглушать эхо, пока звучит голос");
        }
        else if (id == "reverb")
        {
            visual (new Room3D (skin, mod, a), 18, 96, 424, 182);
            segmented ("reverb_type", 40, 292, 380, 32, "Тип пространства");
            knob ("reverb_size", "Size", 84, 388, 72, "Размер помещения");
            knob ("reverb_decay", "Decay", 230, 390, 104, "Длина хвоста");
            knob ("reverb_mix", "Mix", 376, 388, 72, "Громкость реверберации");
            knob ("reverb_pre", "Pre", 58, 515, 48, "Пауза перед хвостом: голос остаётся впереди");
            knob ("reverb_hicut", "Hi Cut", 144, 515, 48, "Срез верха хвоста");
            knob ("reverb_lowcut", "Lo Cut", 230, 515, 48, "Срез низа хвоста, чтобы не было каши");
            knob ("reverb_mod", "Mod", 316, 515, 48, "Движение внутри хвоста");
            knob ("reverb_duck", "Duck", 402, 515, 48, "Приглушать хвост, пока звучит голос");
        }
        else if (id == "flanger")
        {
            visual (new ModScope (skin, mod, a), 18, 96, 264, 176);
            knob ("flanger_rate", "Rate", 150, 352, 96, "Скорость свипа");
            knob ("flanger_depth", "Depth", 62, 490, 56, "Глубина");
            knob ("flanger_fb", "Feedback", 150, 490, 56, "Резонанс свипа");
            knob ("flanger_mix", "Mix", 238, 490, 56, "Сила эффекта");
        }
        else if (id == "chorus" || id == "flangus")
        {
            visual (new ModScope (skin, mod, a), 18, 96, 264, 176);
            knob (id + "_rate", "Rate", 150, 354, 104, "Скорость движения");
            knob (id + "_depth", "Depth", 90, 492, 64, "Глубина расстройки");
            knob (id + "_mix", "Mix", 210, 492, 64, "Сила эффекта");
        }
        else if (id == "phaser")
        {
            visual (new ModScope (skin, mod, a), 18, 96, 284, 176);
            knob ("phaser_rate", "Rate", 92, 354, 84, "Скорость");
            knob ("phaser_depth", "Depth", 228, 354, 84, "Глубина");
            knob ("phaser_freq", "Center", 64, 488, 58, "Центральная частота вырезов");
            knob ("phaser_fb", "Feedback", 160, 488, 58, "Резонанс");
            knob ("phaser_mix", "Mix", 256, 488, 58, "Сила эффекта");
        }
        else if (id == "limiter")
        {
            visual (new History (skin, mod, a, History::Kind::Limiter), 18, 96, 264, 186);
            knob ("lim_gain", "Gain", 150, 384, 114, "Громкость на входе лимитера");
            knob ("lim_ceiling", "Ceiling", 80, 516, 60, "Потолок: громче этого не будет");
            knob ("lim_release", "Release", 220, 516, 60, "Как быстро лимитер отпускает");
        }
        refreshLive();
    }

    void refreshLive()
    {
        const auto value = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        if (formantKnob != nullptr) formantKnob->setLive (value (mod.getId() == "tune" ? "tune_mode" : "pitch_mode") > 0.5f);
        if (timeKnob != nullptr) timeKnob->setLive (value ("delay_sync") < 0.5f);
    }

    SadAudioProcessor& proc;
    Module& mod;
    const Skin& skin;
    LampToggle power;
    IconButton close;
    juce::OwnedArray<juce::Component> owned;
    juce::Array<Visual*> visuals;
    std::unique_ptr<TuneKeyboard> keyboard;
    Knob* formantKnob = nullptr;
    Knob* timeKnob = nullptr;
    std::vector<Text> texts;
    juce::SharedResourcePointer<EnclosureCache> cache;
    bool selected = false, dragged = false;
};
} // namespace sad::ui
