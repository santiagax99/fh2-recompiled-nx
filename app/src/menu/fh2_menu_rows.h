// The rows of the in-game settings menu. Data only; after FH1-nx's app/src/fh1_menu_filas.h (GPL-3.0, NOTICE.md in
// app/deko3d). Modified: FH2's settings.
#pragma once

#include <array>

namespace fh2::menu {

// A setting an option writes: the cvar and its value as a TOML literal (strings quoted).
struct Setting {
  const char* cvar = nullptr;
  const char* literal = nullptr;
};
// One choice of a row. Unused settings are empty.
struct Option {
  const char* label = nullptr;
  std::array<Setting, 2> settings{};
};
// A row of choices. Unused options have no label. A row shows RESTART when its cvar's lifecycle asks for it.
struct Row {
  const char* label = nullptr;
  std::array<Option, 12> options{};
};

inline constexpr std::array<Row, 1> kWeather = {{
    {"WEATHER",
     {{{"OFF", {{{"fh2_weather", "\"off\""}}}},
       {"DYNAMIC", {{{"fh2_weather", "\"changing\""}}}},
       {"OVERCAST", {{{"fh2_weather", "\"overcast\""}}}},
       {"RAIN", {{{"fh2_weather", "\"rain\""}}}},
       {"THUNDERSTORM", {{{"fh2_weather", "\"storm\""}}}},
       {"SNOW", {{{"fh2_weather", "\"snow\""}}}},
       {"BLIZZARD", {{{"fh2_weather", "\"blizzard\""}}}},
       {"WINTER", {{{"fh2_weather", "\"winter\""}}}}}}},
}};

inline constexpr std::array<Row, 9> kPerformance = {{
    {"DYNAMIC RESOLUTION",
     {{{"OFF", {{{"fh1_dk_dr", "false"}}}},
       {"50%", {{{"fh1_dk_dr", "true"}, {"fh1_dk_dr_min", "0.5"}}}},
       {"60%", {{{"fh1_dk_dr", "true"}, {"fh1_dk_dr_min", "0.6"}}}},
       {"65%", {{{"fh1_dk_dr", "true"}, {"fh1_dk_dr_min", "0.65"}}}},
       {"70%", {{{"fh1_dk_dr", "true"}, {"fh1_dk_dr_min", "0.7"}}}},
       {"75%", {{{"fh1_dk_dr", "true"}, {"fh1_dk_dr_min", "0.75"}}}},
       {"85%", {{{"fh1_dk_dr", "true"}, {"fh1_dk_dr_min", "0.85"}}}},
       {"90%", {{{"fh1_dk_dr", "true"}, {"fh1_dk_dr_min", "0.9"}}}}}}},
    {"UPSCALING",
     {{{"SHARPEN", {{{"fh1_upscale", "\"sharpen\""}}}},
       {"BILINEAR", {{{"fh1_upscale", "\"bilinear\""}}}},
       {"FSR 1 LITE", {{{"fh1_upscale", "\"fsr_lite\""}}}},
       {"FSR 1 FULL", {{{"fh1_upscale", "\"fsr_full\""}}}},
       {"NEAREST", {{{"fh1_upscale", "\"nearest\""}}}}}}},
    {"ANTI-ALIASING",
     {{{"OFF", {{{"fh1_antialiasing", "\"off\""}}}},
       {"FXAA", {{{"fh1_antialiasing", "\"fxaa\""}}}},
       {"SMAA", {{{"fh1_antialiasing", "\"smaa\""}}}}}}},
    {"REFLECTIONS",
     {{{"LOW", {{{"fh2_mundo_reflexos", "0.5"}}}},
       {"FULL", {{{"fh2_mundo_reflexos", "1.0"}}}}}}},
    {"REFLECTION RATE",
     {{{"2 FACES", {{{"fh2_reflexo_faces", "2"}}}},
       {"3 FACES", {{{"fh2_reflexo_faces", "3"}}}},
       {"FULL", {{{"fh2_reflexo_faces", "6"}}}}}}},
    {"GRASS",
     {{{"OFF", {{{"fh2_mundo_grama", "0.0"}}}},
       {"50%", {{{"fh2_mundo_grama", "0.5"}}}},
       {"100%", {{{"fh2_mundo_grama", "1.0"}}}},
       {"200%", {{{"fh2_mundo_grama", "2.0"}}}},
       {"400%", {{{"fh2_mundo_grama", "4.0"}}}}}}},
    {"OBJECT DETAIL",
     {{{"50%", {{{"fh2_mundo_objetos", "0.5"}}}},
       {"75%", {{{"fh2_mundo_objetos", "0.75"}}}},
       {"100%", {{{"fh2_mundo_objetos", "1.0"}}}},
       {"150%", {{{"fh2_mundo_objetos", "1.5"}}}},
       {"200%", {{{"fh2_mundo_objetos", "2.0"}}}}}}},
    {"SHADOW DETAIL",
     {{{"50%", {{{"fh2_mundo_sombras", "0.5"}}}},
       {"100%", {{{"fh2_mundo_sombras", "1.0"}}}},
       {"150%", {{{"fh2_mundo_sombras", "1.5"}}}},
       {"200%", {{{"fh2_mundo_sombras", "2.0"}}}}}}},
    {"CROWD",
     {{{"OFF", {{{"fh2_mundo_multidao", "0.0"}}}},
       {"50%", {{{"fh2_mundo_multidao", "0.5"}}}},
       {"100%", {{{"fh2_mundo_multidao", "1.0"}}}},
       {"200%", {{{"fh2_mundo_multidao", "2.0"}}}}}}},
}};

// The colour grade of the finished picture, HUD included (renderer/fh1_ajustes_graficos.h, Posproceso). Each value is
// one of its cvar's allowed ones.
inline constexpr const char* kCustom = "\"personalizado\"";
inline constexpr std::array<Row, 7> kPicture = {{
    {"MOTION BLUR",
     {{{"OFF", {{{"fh2_motion_blur", "false"}}}},
       {"ON", {{{"fh2_motion_blur", "true"}}}}}}},
    {"OPPONENT REFLECTIONS",
     {{{"OFF", {{{"fh2_opponent_reflections", "false"}}}},
       {"ON", {{{"fh2_opponent_reflections", "true"}}}}}}},
    {"SATURATION",
     {{{"0%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"0.00\""}}}},
       {"25%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"0.25\""}}}},
       {"50%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"0.50\""}}}},
       {"75%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"0.75\""}}}},
       {"100%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"1.00\""}}}},
       {"110%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"1.10\""}}}},
       {"120%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"1.20\""}}}},
       {"135%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"1.35\""}}}},
       {"150%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"1.50\""}}}},
       {"200%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_saturacion", "\"2.00\""}}}}}}},
    {"CONTRAST",
     {{{"70%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_contraste", "\"0.70\""}}}},
       {"80%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_contraste", "\"0.80\""}}}},
       {"90%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_contraste", "\"0.90\""}}}},
       {"100%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_contraste", "\"1.00\""}}}},
       {"110%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_contraste", "\"1.10\""}}}},
       {"120%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_contraste", "\"1.20\""}}}},
       {"130%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_contraste", "\"1.30\""}}}},
       {"140%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_contraste", "\"1.40\""}}}}}}},
    // Added to the picture: 100% adds nothing.
    {"BRIGHTNESS",
     {{{"80%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"-0.20\""}}}},
       {"85%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"-0.15\""}}}},
       {"90%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"-0.10\""}}}},
       {"95%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"-0.05\""}}}},
       {"100%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"0.00\""}}}},
       {"105%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"+0.05\""}}}},
       {"110%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"+0.10\""}}}},
       {"115%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"+0.15\""}}}},
       {"120%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_brillo", "\"+0.20\""}}}}}}},
    // Over 1.0 the mid tones are lighter.
    {"GAMMA",
     {{{"0.7", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_gamma", "\"0.70\""}}}},
       {"0.8", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_gamma", "\"0.80\""}}}},
       {"0.9", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_gamma", "\"0.90\""}}}},
       {"1.0", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_gamma", "\"1.00\""}}}},
       {"1.1", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_gamma", "\"1.10\""}}}},
       {"1.2", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_gamma", "\"1.20\""}}}},
       {"1.3", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_gamma", "\"1.30\""}}}}}}},
    {"COLOUR TEMPERATURE",
     {{{"COOL 100%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"-1.00\""}}}},
       {"COOL 75%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"-0.75\""}}}},
       {"COOL 50%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"-0.50\""}}}},
       {"COOL 25%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"-0.25\""}}}},
       {"NEUTRAL", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"0.00\""}}}},
       {"WARM 25%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"+0.25\""}}}},
       {"WARM 50%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"+0.50\""}}}},
       {"WARM 75%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"+0.75\""}}}},
       {"WARM 100%", {{{"fh1_posproceso", kCustom}, {"fh1_posproceso_temperatura", "\"+1.00\""}}}}}}},
}};

// The SDK's switch_input_driver.cpp. By letter, the Switch's A is the Xbox's A; by position, the Switch's B is.
inline constexpr std::array<Row, 1> kControls = {{
    {"FACE BUTTONS",
     {{{"BY LETTER", {{{"input_xbox_layout", "false"}}}},
       {"BY POSITION", {{{"input_xbox_layout", "true"}}}}}}},
}};

// The game picks its texts from the Xbox 360's language and country. These are the languages of its string tables
// (media/stringtables). Without a choice the console's system language counts (fh2_system_language.h).
inline constexpr std::array<Row, 1> kProfile = {{
    {"LANGUAGE",
     {{{"ENGLISH (US)", {{{"user_language", "1"}, {"user_country", "103"}}}},
       {"ENGLISH (UK)", {{{"user_language", "1"}, {"user_country", "35"}}}},
       {"FRENCH", {{{"user_language", "4"}, {"user_country", "34"}}}},
       {"GERMAN", {{{"user_language", "3"}, {"user_country", "24"}}}},
       {"ITALIAN", {{{"user_language", "6"}, {"user_country", "50"}}}},
       {"SPANISH (SPAIN)", {{{"user_language", "5"}, {"user_country", "31"}}}},
       {"SPANISH (MEXICO)", {{{"user_language", "5"}, {"user_country", "71"}}}},
       {"PORTUGUESE (BRAZIL)", {{{"user_language", "9"}, {"user_country", "13"}}}},
       {"POLISH", {{{"user_language", "11"}, {"user_country", "82"}}}},
       {"RUSSIAN", {{{"user_language", "12"}, {"user_country", "88"}}}},
       {"JAPANESE", {{{"user_language", "2"}, {"user_country", "53"}}}},
       {"CHINESE (TRADITIONAL)", {{{"user_language", "8"}, {"user_country", "101"}}}}}}},
}};

}  // namespace fh2::menu
