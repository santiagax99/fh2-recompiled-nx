// The console's system language as the game's language. After FH1-nx's app/src/fh1_system_language.h (GPL-3.0, NOTICE.md
// in app/deko3d). Modified: FH2's languages.
//
// The game picks its texts from the Xbox 360's language and country. The pairs here are the ones that the LANGUAGE row
// of the settings menu writes (menu/fh2_menu_rows.h); tools/tests/fh2_system_language_test.cpp checks it. The game
// files have texts in 12 languages. Korean and Dutch are not among them.
#pragma once

#include <cstdint>
#include <string_view>

namespace fh2 {

struct GameLanguage {
  uint32_t language, country;  // user_language, user_country
  bool operator==(const GameLanguage&) const = default;
};
inline constexpr GameLanguage kEnglishUs{1, 103};

struct SystemLanguage {
  std::string_view code;  // the Switch's LanguageCode, https://switchbrew.org/wiki/Settings_services#LanguageCode
  GameLanguage game;
};
inline constexpr SystemLanguage kSystemLanguages[] = {
    {"en-US", kEnglishUs}, {"en-GB", {1, 35}},    {"ja", {2, 53}},     {"de", {3, 24}},       {"fr", {4, 34}},
    {"fr-CA", {4, 34}},    {"es", {5, 31}},       {"es-419", {5, 71}}, {"it", {6, 50}},       {"ru", {12, 88}},
    {"pt", {9, 13}},       {"pt-BR", {9, 13}},  // the game has only Brazilian Portuguese
    {"zh-CN", {8, 101}},   {"zh-Hans", {8, 101}}, {"zh-TW", {8, 101}}, {"zh-Hant", {8, 101}},  // and traditional Chinese
};

// The language the game starts in: the player's own choice, else the console's, else (one the game does not have, or a
// console that did not answer: "") US English.
constexpr GameLanguage StartLanguage(GameLanguage current, bool chosen, std::string_view system_code) {
  if (chosen) return current;
  for (const SystemLanguage& s : kSystemLanguages) {
    if (s.code == system_code) return s.game;
  }
  return kEnglishUs;
}

// Until the player chooses a language (settings menu, fh2.toml), the game takes the console's. Not saved, so a later
// change of the console's language counts too. After fh2.toml is read and the log is open. Switch only.
void FollowSystemLanguage();

}  // namespace fh2
