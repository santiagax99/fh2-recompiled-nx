// The in-game settings menu (fh2_menu.h).

#include "menu/fh2_menu.h"

#include <cmath>
#include <cstdlib>
#include <string_view>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/input/switch/switch_input_driver.h>
#include <rex/logging.h>
#include <rex/runtime.h>
#include <rex/system/interfaces/graphics.h>
#include <rex/system/kernel_state.h>
#include <rex/ui/keybinds.h>
#include <rex/ui/window.h>
#include <rex/ui/windowed_app_context.h>

#include "menu/fh2_menu_rows.h"
#include "menu/fh2_menu_toml.h"
#include "ui/hostui/host_ui.h"

namespace fh2::menu {
namespace {

using pinyon_shift::hostui::MenuRow;
using pinyon_shift::hostui::MenuScreen;

// A TOML literal without a string's quotes: the value as the cvar takes it.
std::string_view Unquoted(std::string_view literal) {
  if (literal.size() >= 2 && literal.front() == '"' && literal.back() == '"') {
    literal = literal.substr(1, literal.size() - 2);
  }
  return literal;
}

// The same value: as text, or as numbers ("0.5" and "0.500000").
bool Same(const std::string& value, std::string_view literal) {
  const std::string wanted(Unquoted(literal));
  if (value == wanted) {
    return true;
  }
  char* value_end = nullptr;
  char* wanted_end = nullptr;
  const double a = std::strtod(value.c_str(), &value_end);
  const double b = std::strtod(wanted.c_str(), &wanted_end);
  return !value.empty() && !*value_end && !wanted.empty() && !*wanted_end && std::fabs(a - b) < 1e-6;
}

// The option in force, or -1 when the settings match none (set by hand).
int Current(const Row& row) {
  for (size_t i = 0; i < row.options.size() && row.options[i].label; ++i) {
    bool all = true;
    for (const Setting& s : row.options[i].settings) {
      all = all && (!s.cvar || Same(rex::cvar::GetFlagByName(s.cvar), s.literal));
    }
    if (all) {
      return int(i);
    }
  }
  return -1;
}

}  // namespace

Menu::Menu(rex::Runtime& runtime, rex::ui::Window& window, rex::ui::ImmediateDrawer& drawer,
           std::filesystem::path game_data_root, std::filesystem::path config_path)
    : runtime_(runtime),
      window_(window),
      drawer_(drawer),
      game_data_root_(std::move(game_data_root)),
      config_path_(std::move(config_path)) {
  for (std::span<const Row> rows : {std::span<const Row>(kWeather), std::span<const Row>(kPerformance),
                                    std::span<const Row>(kPicture), std::span<const Row>(kControls),
                                    std::span<const Row>(kProfile)}) {
    for (const Row& row : rows) {
      for (const Option& option : row.options) {
        for (const Setting& s : option.settings) {
          if (s.cvar) {
            started_.try_emplace(s.cvar, rex::cvar::GetFlagByName(s.cvar));
          }
        }
      }
    }
  }
  // The SDK's Switch input driver presses F6 for L + R + Minus.
  rex::ui::RegisterBind("bind_game_menu", "F6", "Open the settings menu", [this] {
    window_.app_context().CallInUIThreadDeferred([this] { Toggle(); });
  });
}

Menu::~Menu() {
  rex::ui::UnregisterBind("bind_game_menu");
  host_ui_.reset();  // before the drawer and the presenter go
  rex::input::nx::SetHostMenuOpen(false);
}

void Menu::Toggle() {
  if (host_ui_ && host_ui_->is_open()) {
    host_ui_->Close();
    return;
  }
  if (!host_ui_) {
    auto* graphics = runtime_.graphics_system();
    rex::ui::Presenter* presenter = graphics ? graphics->presenter() : nullptr;
    if (!presenter) {
      REXLOG_WARN("[menu] presentation is not ready yet");
      return;
    }
    host_ui_ = std::make_unique<pinyon_shift::hostui::HostUi>(
        *presenter, drawer_, window_, game_data_root_, [this](bool open) {
          // The game reads an untouched pad, and hears that the system UI is up, so that it pauses.
          rex::input::nx::SetHostMenuOpen(open);
          if (auto* kernel = runtime_.kernel_state()) {
            constexpr uint32_t kXNotificationSystemUI = 0x9;
            kernel->BroadcastNotification(kXNotificationSystemUI, open);
          }
        });
  }
  save_failed_ = false;
  if (!host_ui_->Open(Root())) {
    REXLOG_WARN("[menu] the game's UI fonts did not load (media/ui/Fonts.zip)");
  }
}

std::unique_ptr<MenuScreen> Menu::Root() {
  std::vector<MenuRow> rows;
  const std::pair<const char*, std::span<const Row>> pages[] = {
      {"WEATHER", kWeather}, {"PERFORMANCE", kPerformance}, {"PICTURE", kPicture}, {"CONTROLS", kControls},
      {"PROFILE", kProfile}};
  for (const auto& [title, contents] : pages) {
    MenuRow row;
    row.label = title;
    row.activate = [this, title, contents] { host_ui_->Push(Page(title, contents)); };
    rows.push_back(std::move(row));
  }
  return std::make_unique<MenuScreen>("SETTINGS", std::move(rows));
}

std::unique_ptr<MenuScreen> Menu::Page(const char* title, std::span<const Row> contents) {
  std::vector<MenuRow> rows;
  for (const Row& data : contents) {
    const char* cvar = data.options[0].settings[0].cvar;
    // A row's last setting is the one it is named after (PICTURE rows also switch fh1_posproceso).
    if (const char* last = data.options[0].settings[1].cvar) {
      cvar = last;
    }
    const rex::cvar::FlagEntry* info = rex::cvar::GetFlagInfo(cvar);
    if (!info) {
      REXLOG_WARN("[menu] no cvar {}: the row {} is left out", cvar, data.label);
      continue;
    }
    MenuRow row;
    row.label = data.label;
    row.value = [&data]() -> std::string {
      const int i = Current(data);
      return i < 0 ? "CUSTOM" : data.options[size_t(i)].label;
    };
    row.adjust = [this, &data](int direction) { Step(data, direction); };
    if (info->lifecycle == rex::cvar::Lifecycle::kRequiresRestart) {
      row.restart_required = true;
      row.restart_pending = [this, cvar = std::string(cvar)] {
        return rex::cvar::GetFlagByName(cvar) != started_[cvar];
      };
    }
    rows.push_back(std::move(row));
  }
  return std::make_unique<MenuScreen>(title, std::move(rows), [this]() -> std::string {
    return save_failed_ ? "COULD NOT SAVE THE CHANGE" : "";
  });
}

void Menu::Step(const Row& row, int direction) {
  int count = 0;
  while (count < int(row.options.size()) && row.options[size_t(count)].label) {
    ++count;
  }
  const int current = Current(row);
  const int next = current < 0 ? (direction > 0 ? 0 : count - 1) : (current + direction + count) % count;
  std::vector<std::pair<std::string, std::string>> changed;
  for (const Setting& s : row.options[size_t(next)].settings) {
    if (!s.cvar) {
      continue;
    }
    if (!rex::cvar::SetFlagByName(s.cvar, Unquoted(s.literal))) {
      REXLOG_WARN("[menu] could not set {} = {}", s.cvar, s.literal);
      save_failed_ = true;
      return;
    }
    changed.emplace_back(s.cvar, s.literal);
  }
  save_failed_ = !SaveToml(config_path_, changed);
  for (const auto& [name, literal] : changed) {
    REXLOG_INFO("[menu] {} = {}{}", name, literal, save_failed_ ? " (NOT saved)" : "");
  }
}

}  // namespace fh2::menu
