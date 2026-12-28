// Host test of the menu's fh2.toml save:
//   g++ -std=c++20 -Wall -Wextra -I app/src tools/tests/fh2_menu_toml_test.cpp -o /tmp/toml_test && /tmp/toml_test
#undef NDEBUG
#include <cassert>
#include <cstdio>

#include "menu/fh2_menu_toml.h"

namespace fs = std::filesystem;

static std::string Read(const fs::path& path) {
  std::ifstream input(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

int main() {
  using fh2::menu::SetTomlValue;

  const std::string before =
      "# my settings\n"
      "unknown_key = \"a # not a comment\"\n"
      "fh2_weather = \"off\"  # sky\n"
      "fh2_weather_other = 1\n"
      "\n"
      "[table]\n"
      "inside = true\n";
  const std::string changed = SetTomlValue(before, "fh2_weather", "\"rain\"");
  assert(changed ==
         "# my settings\n"
         "unknown_key = \"a # not a comment\"\n"
         "fh2_weather = \"rain\"  # sky\n"
         "fh2_weather_other = 1\n"
         "\n"
         "[table]\n"
         "inside = true\n");
  // A missing key goes to the root table, before the first [table].
  assert(SetTomlValue(before, "fh1_dk_dr", "false") ==
         "# my settings\n"
         "unknown_key = \"a # not a comment\"\n"
         "fh2_weather = \"off\"  # sky\n"
         "fh2_weather_other = 1\n"
         "\n"
         "fh1_dk_dr = false\n"
         "[table]\n"
         "inside = true\n");
  assert(SetTomlValue("a = 1\r\nb = 2", "c", "3") == "a = 1\r\nb = 2\r\nc = 3\r\n");
  assert(SetTomlValue("a = 1\r\nb = 2\r\n", "a", "5") == "a = 5\r\nb = 2\r\n");
  assert(SetTomlValue("", "a", "1") == "a = 1\n");

  const fs::path folder = fs::temp_directory_path() / "fh2_menu_toml_test";
  fs::remove_all(folder);
  fs::create_directories(folder);
  const fs::path file = folder / "fh2.toml";

  assert(fh2::menu::SaveToml(file, {{"a", "1"}}));  // no file yet
  assert(Read(file) == "a = 1\n");
  assert(fh2::menu::SaveToml(file, {{"a", "2"}, {"b", "\"x\""}}));
  assert(Read(file) == "a = 2\nb = \"x\"\n");
  assert(!fs::exists(folder / "fh2.toml.tmp") && !fs::exists(folder / "fh2.toml.bak"));

  // A save that cannot write its temporary file leaves the file alone.
  fs::create_directory(folder / "fh2.toml.tmp");
  assert(!fh2::menu::SaveToml(file, {{"a", "3"}}));
  assert(Read(file) == "a = 2\nb = \"x\"\n");

  // A save cut between its renames leaves only the backup: it comes back.
  fs::rename(file, folder / "fh2.toml.bak");
  fh2::menu::RecoverToml(file);
  assert(Read(file) == "a = 2\nb = \"x\"\n");

  fs::remove_all(folder);
  std::puts("fh2_menu_toml_test: ok");
  return 0;
}
