#pragma once
// Девять авторских вокальных стартовых цепочек 4SAD.
// Это реконструкции по доступным сведениям о звучании, а не копии неизвестных
// исходных значений сторонних плагинов. Key/Scale намеренно не задаются:
// тональность выбирается под конкретный проект пользователя.
#include <vector>

namespace sad
{
struct FactoryPreset { const char* name; const char* order; const char* values; };

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list =
    {
        { "Init", "noise,tune,eq,comp,sat,air,deess,doubler,stereo,delay,reverb,limiter", "" },

        // 1. ALASKA PUFFER — ПАРАНОЙЯ:
        // Модульная реконструкция подтверждённой insert-цепи: gate/tune, saturation,
        // bus-style compression, два этапа EQ, limiting, doubler и de-essing.
        // Delay и reverb работают как внутренние wet-return-модули с малым wet level;
        // это не отдельные DAW-шины. Верхняя гармоническая составляющая формируется
        // отдельным внутренним модулем SadAir; его значения — стартовая реконструкция.
        { "ПАРАНОЙЯ", "noise,tune,sat,comp,air,cheq,limiter,doubler,deess,eq,delay,reverb,stereo",
          "noise_thresh=-54;noise_reduce=12;noise_release=115;"
          "tune_speed=12;tune_amount=100;tune_humanize=8;tune_vibrato=0;tune_flex=8;"
          "sat_type=1;sat_drive=5.5;sat_tone=62;sat_mix=24;"
          "comp_mode=1;comp_thresh=-23;comp_ratio=4.5;comp_attack=4;comp_release=75;comp_makeup=3.5;comp_mix=82;"
          "cheq_hpf=85;cheq_lf=-1.5;cheq_lmff=280;cheq_lmf=-2.2;cheq_hmff=4200;cheq_hmf=1.5;cheq_hf=2.2;"
          "lim_gain=2.5;lim_ceiling=-1;lim_release=65;"
          "doubler_voices=0;doubler_detune=8;doubler_delay=18;doubler_width=72;doubler_mix=13;"
          "deess_mode=0;deess_amount=38;deess_freq=6800;"
          "eq_low=-0.8;eq_lowfreq=120;eq_mid=0.4;eq_midfreq=2400;eq_q=1.1;eq_high=2.0;eq_highfreq=10500;"
          "delay_sync=3;delay_fb=12;delay_mix=4;delay_duck=75;"
          "reverb_type=1;reverb_size=35;reverb_decay=28;reverb_pre=24;reverb_mix=5;reverb_duck=65;"
          "stereo_width=108;air_amount=24;noise_attack=1.2;noise_hold=55;noise_hysteresis=4;air_freq=7200;air_drive=3.2;air_mix=100;" },

        // 2. TEWIQ — PROJECT_1: тёмный, собранный lead с контролируемой нижней серединой.
        { "ТЁМНЫЙ ПРИНЦ", "noise,tune,cheq,comp,sat,air,deess,delay,reverb,limiter",
          "noise_thresh=-56;noise_reduce=10;noise_release=150;"
          "tune_speed=24;tune_amount=96;tune_humanize=18;tune_vibrato=8;"
          "cheq_hpf=95;cheq_lf=-2;cheq_lmff=420;cheq_lmf=-2.5;cheq_hmff=2600;cheq_hmf=1;cheq_hf=1.5;"
          "comp_mode=2;comp_thresh=-25;comp_ratio=3.5;comp_attack=14;comp_release=155;comp_makeup=4;"
          "sat_type=0;sat_drive=4;sat_tone=48;sat_mix=22;"
          "deess_amount=32;deess_freq=6200;delay_sync=3;delay_fb=18;delay_mix=8;delay_duck=65;"
          "reverb_type=2;reverb_size=42;reverb_decay=34;reverb_pre=18;reverb_mix=9;reverb_duck=55;lim_gain=2;lim_ceiling=-1;air_amount=12;noise_attack=2;noise_hold=70;noise_hysteresis=5;air_freq=6100;air_drive=2.2;air_mix=100;" },

        // 3. MADK1D — ТАК ПОХУЙ: яркий, ритмичный и близкий к слушателю вокал.
        { "MADK1D", "noise,tune,eq,comp,sat,air,deess,doubler,delay,limiter",
          "noise_thresh=-52;noise_reduce=14;noise_release=75;tune_speed=5;tune_amount=100;tune_humanize=0;tune_vibrato=0;"
          "eq_low=-2;eq_lowfreq=130;eq_mid=1.2;eq_midfreq=1800;eq_q=1.1;eq_high=3.5;eq_highfreq=8500;"
          "comp_mode=1;comp_thresh=-26;comp_ratio=6;comp_attack=2;comp_release=65;comp_makeup=5;"
          "sat_type=2;sat_drive=7;sat_tone=70;sat_mix=32;deess_amount=42;deess_freq=7200;"
          "doubler_voices=0;doubler_detune=6;doubler_delay=16;doubler_width=60;doubler_mix=10;"
          "delay_mode=1;delay_sync=3;delay_fb=16;delay_mix=9;delay_duck=70;lim_gain=3;lim_ceiling=-1;air_amount=26;noise_attack=0.8;noise_hold=35;noise_hysteresis=3;air_freq=7800;air_drive=3.4;air_mix=100;" },

        // 4. 3UMPH, DOPE17 — ЧЁРНЫЙ ШЁЛК: мягче верх, гладкая компрессия, широкая глубина.
        { "TRENDY", "noise,tune,cheq,comp,sat,air,deess,doubler,chorus,reverb,limiter",
          "noise_thresh=-58;noise_reduce=8;noise_release=170;noise_release=190;tune_speed=38;tune_amount=92;tune_humanize=38;tune_vibrato=18;"
          "cheq_hpf=75;cheq_lf=1;cheq_lmff=300;cheq_lmf=-1.5;cheq_hmff=3200;cheq_hmf=1;cheq_hf=1.8;"
          "comp_mode=2;comp_thresh=-22;comp_ratio=2.6;comp_attack=22;comp_release=190;comp_makeup=2.5;"
          "sat_type=0;sat_drive=3.5;sat_tone=58;sat_mix=18;deess_amount=30;deess_freq=6500;"
          "doubler_voices=1;doubler_detune=10;doubler_delay=24;doubler_width=88;doubler_mix=17;"
          "chorus_rate=0.22;chorus_mix=8;reverb_type=1;reverb_size=48;reverb_decay=42;reverb_pre=26;reverb_mix=13;lim_gain=1.8;air_amount=8;noise_attack=2.8;noise_hold=75;noise_hysteresis=5;air_freq=6500;air_drive=2;air_mix=100;" },

        // 5. LUCY BEDROQUE — JUSTIN BIEBER 2010: воздушный, мелодичный, многослойный вокал.
        { "Lucy Bedroque", "noise,tune,eq,comp,air,deess,doubler,stereo,delay,reverb,limiter",
          "noise_thresh=-60;noise_reduce=7;noise_release=210;tune_speed=42;tune_amount=90;tune_humanize=42;tune_vibrato=22;tune_flex=32;"
          "eq_low=-1;eq_lowfreq=150;eq_mid=-1.2;eq_midfreq=520;eq_q=1.3;eq_high=4;eq_highfreq=10500;"
          "comp_mode=2;comp_thresh=-24;comp_ratio=2.4;comp_attack=20;comp_release=210;comp_makeup=3;"
          "deess_amount=36;deess_freq=7000;doubler_voices=1;doubler_detune=14;doubler_delay=28;doubler_width=96;doubler_mix=23;"
          "stereo_width=125;delay_sync=5;delay_fb=26;delay_mix=13;delay_duck=58;reverb_type=3;reverb_size=72;reverb_decay=68;reverb_pre=42;reverb_mix=22;reverb_duck=48;lim_gain=1.5;air_amount=32;noise_attack=3.2;noise_hold=85;noise_hysteresis=5;air_freq=9500;air_drive=2.8;air_mix=100;" },

        // 6. SLAYR — BRAND NEW: агрессивная атака, заметная коррекция и насыщение.
        { "slayr", "noise,tune,cheq,comp,sat,air,deess,delay,limiter",
          "noise_thresh=-50;noise_reduce=16;noise_release=90;noise_attack=0.6;noise_hold=28;noise_hysteresis=3;tune_speed=0;tune_amount=100;tune_humanize=0;tune_vibrato=0;tune_flex=0;"
          "cheq_hpf=115;cheq_lf=-2.5;cheq_lmff=500;cheq_lmf=-2;cheq_hmff=3800;cheq_hmf=2.5;cheq_hf=3;"
          "comp_mode=1;comp_thresh=-29;comp_ratio=8;comp_attack=1;comp_release=55;comp_makeup=7;"
          "sat_type=3;sat_drive=11;sat_tone=72;sat_mix=38;deess_amount=46;deess_freq=7600;"
          "delay_mode=1;delay_sync=3;delay_fb=12;delay_mix=6;delay_duck=75;lim_gain=4;lim_ceiling=-1.2;lim_release=45;air_amount=18;air_freq=7200;air_drive=4.5;air_mix=100;" },

        // 7. 3UMPH — ПРИЗРАК ОПЕРЫ: атмосферный, тёмный и пространственный lead.
        { "3umph", "noise,tune,pitch,cheq,comp,sat,air,doubler,phaser,reverb,limiter",
          "noise_thresh=-57;noise_reduce=9;noise_release=175;tune_speed=18;tune_amount=98;tune_humanize=12;"
          "pitch_semi=0;pitch_formant=-0.5;pitch_mix=18;"
          "cheq_hpf=90;cheq_lf=-2;cheq_lmff=350;cheq_lmf=-2;cheq_hmff=3000;cheq_hmf=1.5;cheq_hf=1;"
          "comp_mode=2;comp_thresh=-24;comp_ratio=3.2;comp_attack=18;comp_release=180;comp_makeup=3;"
          "sat_type=1;sat_drive=6;sat_tone=42;sat_mix=28;doubler_voices=1;doubler_detune=16;doubler_delay=30;doubler_width=100;doubler_mix=24;"
          "phaser_rate=0.12;phaser_mix=7;reverb_type=3;reverb_size=82;reverb_decay=78;reverb_pre=55;reverb_mix=25;reverb_duck=42;lim_gain=2;air_amount=10;noise_attack=2;noise_hold=75;noise_hysteresis=5;air_freq=5800;air_drive=2.5;air_mix=100;" },

        // 8. CARDINPARIS — КРАСИВОЕ: чистый, яркий и эмоционально широкий мелодичный вокал.
        { "cardinparis", "noise,tune,cheq,comp,sat,air,deess,doubler,chorus,delay,reverb,limiter",
          "noise_thresh=-58;noise_reduce=8;noise_release=170;tune_speed=30;tune_amount=94;tune_humanize=30;tune_vibrato=12;"
          "cheq_hpf=80;cheq_lf=-1;cheq_lmff=280;cheq_lmf=-1.8;cheq_hmff=4200;cheq_hmf=1.8;cheq_hf=3;"
          "comp_mode=2;comp_thresh=-23;comp_ratio=2.8;comp_attack=16;comp_release=175;comp_makeup=3;"
          "sat_type=0;sat_drive=3;sat_tone=66;sat_mix=16;deess_amount=34;deess_freq=6900;"
          "doubler_voices=1;doubler_detune=12;doubler_delay=25;doubler_width=92;doubler_mix=20;"
          "chorus_rate=0.18;chorus_mix=7;delay_sync=5;delay_fb=22;delay_mix=10;delay_duck=65;"
          "reverb_type=1;reverb_size=58;reverb_decay=52;reverb_pre=32;reverb_mix=16;reverb_duck=50;lim_gain=1.8;air_amount=25;noise_attack=2.5;noise_hold=70;noise_hysteresis=4.5;air_freq=9000;air_drive=2.6;air_mix=100;" },

        // 9. КОРОЛЕВСКИЙ XVII — DE JURE: тёмный плотный trap lead с жёстким центром.
        { "XVII", "noise,tune,cheq,sat,air,comp,deess,stereo,delay,reverb,limiter",
          "noise_thresh=-53;noise_reduce=13;noise_release=95;tune_speed=8;tune_amount=100;tune_humanize=4;tune_vibrato=0;"
          "cheq_hpf=100;cheq_lf=-3;cheq_lmff=450;cheq_lmf=-2.8;cheq_hmff=2800;cheq_hmf=2.2;cheq_hf=2;"
          "sat_type=3;sat_drive=9;sat_tone=55;sat_mix=34;comp_mode=1;comp_thresh=-27;comp_ratio=7;comp_attack=2.5;comp_release=85;comp_makeup=6;"
          "deess_amount=40;deess_freq=6800;stereo_width=105;delay_mode=1;delay_sync=3;delay_fb=14;delay_mix=7;delay_duck=72;"
          "reverb_type=2;reverb_size=38;reverb_decay=32;reverb_pre=16;reverb_mix=8;reverb_duck=60;lim_gain=3;lim_ceiling=-1;air_amount=12;noise_attack=1;noise_hold=48;noise_hysteresis=4;air_freq=6200;air_drive=3.5;air_mix=100;"
        },
    };
    return list;
}
} // namespace sad
