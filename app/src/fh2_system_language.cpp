// The console's system language as the game's language (fh2_system_language.h). After FollowSystemLanguage in FH1-nx's
// app/src/main.cpp (GPL-3.0, NOTICE.md in app/deko3d).

#include "fh2_system_language.h"

#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>

#include <switch.h>

REXCVAR_DECLARE(uint32_t, user_language);
REXCVAR_DECLARE(uint32_t, user_country);

namespace fh2 {

void FollowSystemLanguage() {
  const bool chosen = rex::cvar::GetFlagSource("user_language") != rex::cvar::Source::kDefault ||
                      rex::cvar::GetFlagSource("user_country") != rex::cvar::Source::kDefault;
  u64 letters = 0;  // LanguageCode: up to 8 letters in a u64, the rest zeros
  Result rc = setInitialize();
  if (R_SUCCEEDED(rc)) {
    rc = setGetSystemLanguage(&letters);
    setExit();
  }
  if (R_FAILED(rc)) {
    REXLOG_WARN("language: the console did not say its own (0x{:X})", rc);
  }
  char code[sizeof(letters) + 1] = {};
  std::memcpy(code, &letters, sizeof(letters));
  const auto [language, country] =
      StartLanguage({REXCVAR_GET(user_language), REXCVAR_GET(user_country)}, chosen, code);
  REXCVAR_GET(user_language) = language;
  REXCVAR_GET(user_country) = country;
  REXLOG_INFO("language: console \"{}\", {} -> user_language {}, user_country {}", code,
              chosen ? "the player's choice" : "no choice", language, country);
}

}  // namespace fh2
