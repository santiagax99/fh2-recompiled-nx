// The in-game settings menu (Switch, deko3d): L + R + Minus opens it anywhere, B closes it. After FH1-nx's
// app/src/fh1_menu.{h,cpp} (GPL-3.0, NOTICE.md in app/deko3d). Modified: FH2's own small settings screen.
#pragma once

#include <filesystem>
#include <map>
#include <memory>
#include <span>
#include <string>

namespace rex {
class Runtime;
namespace ui {
class ImmediateDrawer;
class Window;
}  // namespace ui
}  // namespace rex
namespace pinyon_shift::hostui {
class HostUi;
class MenuScreen;
}  // namespace pinyon_shift::hostui

namespace fh2::menu {

struct Row;

class Menu {
 public:
  // Registers the controller chord's bind (bind_game_menu). On the UI thread, after the app's setup; everything
  // passed in outlives this object.
  Menu(rex::Runtime& runtime, rex::ui::Window& window, rex::ui::ImmediateDrawer& drawer,
       std::filesystem::path game_data_root, std::filesystem::path config_path);
  ~Menu();

 private:
  void Toggle();
  std::unique_ptr<pinyon_shift::hostui::MenuScreen> Root();
  std::unique_ptr<pinyon_shift::hostui::MenuScreen> Page(const char* title, std::span<const Row> rows);
  void Step(const Row& row, int direction);

  rex::Runtime& runtime_;
  rex::ui::Window& window_;
  rex::ui::ImmediateDrawer& drawer_;
  std::filesystem::path game_data_root_;
  std::filesystem::path config_path_;
  std::unique_ptr<pinyon_shift::hostui::HostUi> host_ui_;
  // The values the game started with, for the settings that need a restart.
  std::map<std::string, std::string, std::less<>> started_;
  bool save_failed_ = false;
};

}  // namespace fh2::menu
