// PC test of app/src/fh2_system_language.h (the console's language as the game's). After FH1-nx's
// tools/tests/system_language_test.cpp (GPL-3.0).
//   g++ -std=c++20 -Wall -Wextra -I app/src tools/tests/fh2_system_language_test.cpp -o /tmp/lang_test && /tmp/lang_test
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>

#include "fh2_system_language.h"
#include "menu/fh2_menu_rows.h"

using fh2::GameLanguage;
using fh2::StartLanguage;

static int failures = 0;
#define EXPECT(c) \
  if (!(c)) std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c), ++failures

int main() {
  // Every language the console can answer and the game has, by the label of the menu's LANGUAGE row.
  static constexpr struct {
    std::string_view code, label;
  } kExpected[] = {
      {"ja", "JAPANESE"},
      {"en-US", "ENGLISH (US)"},
      {"en-GB", "ENGLISH (UK)"},
      {"fr", "FRENCH"},
      {"fr-CA", "FRENCH"},
      {"de", "GERMAN"},
      {"it", "ITALIAN"},
      {"es", "SPANISH (SPAIN)"},
      {"es-419", "SPANISH (MEXICO)"},
      {"ru", "RUSSIAN"},
      {"pt", "PORTUGUESE (BRAZIL)"},
      {"pt-BR", "PORTUGUESE (BRAZIL)"},
      {"zh-CN", "CHINESE (TRADITIONAL)"},
      {"zh-TW", "CHINESE (TRADITIONAL)"},
      {"zh-Hans", "CHINESE (TRADITIONAL)"},
      {"zh-Hant", "CHINESE (TRADITIONAL)"},
  };
  EXPECT(std::size(kExpected) == std::size(fh2::kSystemLanguages));
  for (const auto& [code, label] : kExpected) {
    const GameLanguage game = StartLanguage(fh2::kEnglishUs, false, code);
    bool same = false;
    for (const auto& option : fh2::menu::kProfile[0].options) {
      same |= option.label && option.label == label && option.settings[0].literal == std::to_string(game.language) &&
              option.settings[1].literal == std::to_string(game.country);
    }
    if (!same) std::fprintf(stderr, "%s: %u, %u is not in the menu\n", code.data(), game.language, game.country);
    EXPECT(same);
  }
  // A console that did not answer, and languages the game does not have: US English.
  for (const char* code : {"", "ko", "nl", "xx-YY", "PT-br", "pt-BRx", "e"}) {
    EXPECT(StartLanguage(fh2::kEnglishUs, false, code) == fh2::kEnglishUs);
  }
  // The player's choice stays, English too, and a country the player left alone.
  EXPECT(StartLanguage({12, 88}, true, "pt-BR") == (GameLanguage{12, 88}));
  EXPECT(StartLanguage({12, 103}, true, "en-US") == (GameLanguage{12, 103}));
  EXPECT(StartLanguage({1, 103}, true, "de") == fh2::kEnglishUs);
  if (!failures) std::puts("fh2_system_language_test: ok");
  return failures != 0;
}
