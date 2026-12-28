#pragma once
// Заводские пресеты: порядок модулей и отличия от значений по умолчанию.
// Тональность и лад пресеты не трогают: они зависят от песни.
#include <vector>

namespace sad
{
struct FactoryPreset { const char* name; const char* order; const char* values; };

inline const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> list =
    {
        { "Init", "noise,tune,eq,comp,sat,deess,doubler,stereo,delay,reverb,limiter", "" },
        { "Чистый вокал", "noise,tune,eq,comp,deess,reverb,limiter",
          "tune_mode=1;tune_speed=45;tune_humanize=40;tune_vibrato=60;noise_thresh=-52;eq_low=-2;eq_mid=-1.5;eq_midfreq=400;"
          "eq_high=3;comp_mode=2;comp_thresh=-20;reverb_mix=12;reverb_decay=40;lim_gain=3" },
        { "Trap Robot", "noise,tune,eq,comp,sat,deess,delay,reverb,limiter",
          "tune_speed=0;tune_humanize=0;tune_vibrato=0;eq_low=-3;eq_high=4;comp_mode=1;comp_thresh=-24;comp_ratio=6;comp_attack=3;"
          "comp_makeup=6;sat_type=1;sat_drive=8;sat_mix=35;delay_mode=1;delay_mix=16;delay_duck=60;reverb_mix=14;reverb_duck=40;lim_gain=4" },
        { "Rage", "noise,tune,cheq,comp,sat,deess,delay,reverb,limiter",
          "tune_speed=0;tune_humanize=0;tune_vibrato=0;cheq_hpf=120;cheq_hmff=3500;cheq_hmf=3;cheq_hf=4;comp_mode=1;comp_ratio=10;"
          "comp_thresh=-28;comp_makeup=9;sat_type=3;sat_drive=16;sat_mix=55;sat_tone=65;delay_sync=3;delay_fb=30;delay_mix=14;"
          "reverb_type=0;reverb_mix=10;lim_gain=6" },
        { "Cloud", "noise,tune,eq,comp,doubler,chorus,delay,reverb,limiter",
          "tune_mode=1;tune_speed=8;tune_humanize=20;eq_high=3;comp_mode=2;doubler_mix=25;chorus_mix=22;chorus_rate=0.35;"
          "delay_sync=5;delay_fb=45;delay_mix=26;delay_duck=50;delay_hi=5000;reverb_type=3;reverb_decay=72;reverb_size=80;"
          "reverb_mix=30;reverb_pre=40;reverb_duck=35" },
        { "R&B шёлк", "noise,tune,eq,comp,sat,deess,reverb,limiter",
          "tune_mode=1;tune_speed=60;tune_humanize=60;tune_vibrato=70;tune_flex=25;eq_low=1.5;eq_lowfreq=180;eq_high=2.5;"
          "eq_highfreq=11000;comp_mode=2;comp_thresh=-22;comp_ratio=2.5;sat_drive=5;sat_mix=30;deess_amount=45;reverb_decay=48;reverb_mix=18" },
        { "Эдлибы", "tune,cheq,comp,sat,doubler,stereo,delay,reverb,limiter",
          "tune_speed=0;cheq_hpf=300;cheq_lmf=-3;cheq_hmf=2;sat_type=2;sat_drive=10;doubler_voices=1;doubler_mix=45;"
          "stereo_width=140;delay_sync=3;delay_mode=1;delay_mix=25;reverb_mix=20" },
        { "Телефон", "tune,cheq,comp,sat,limiter",
          "cheq_hpf=450;cheq_lf=-12;cheq_lmff=1100;cheq_lmf=3;cheq_hmff=1800;cheq_hmf=9;cheq_hf=-14;comp_ratio=8;comp_thresh=-28;"
          "sat_type=2;sat_drive=14;sat_mix=70;sat_tone=40" },
        { "Выше голос", "noise,pitch,eq,comp,reverb,limiter", "pitch_semi=5;pitch_formant=2;eq_high=2" },
        { "Демон", "noise,pitch,sat,comp,reverb,limiter",
          "pitch_semi=-5;pitch_formant=-3;sat_type=1;sat_drive=10;reverb_type=3;reverb_mix=22" },
    };
    return list;
}
} // namespace sad
