// Host-drawn menus over the title with the title's own vector fonts and UI textures.
//
// Cut down from Pinyon Shift's src/ui/hostui/host_ui.{h,cpp} (BSD 3-Clause, LICENSE in this folder; NOTICE.md in
// app/deko3d). Modified for FH2 on the Switch: rows and pages only (no toasts, HUD, painted screens, keyboard, mouse
// or touch), and the pad is read from libnx.
//
// While a menu is open the game reads an untouched pad and the presenter paints from the UI thread. While it is closed
// nothing is registered, so the game's frame pacing is untouched. Everything runs on the UI thread.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <rex/ui/immediate_drawer.h>
#include <rex/ui/ui_drawer.h>

#include "ui/hostui/glyph_atlas.h"
#include "ui/hostui/menu.h"
#include "ui/hostui/painter.h"
#include "ui/hostui/vector_font.h"

namespace rex::ui {
class Presenter;
class Window;
}  // namespace rex::ui

namespace pinyon_shift::hostui {

class Fh1Archive;

class HostUi final : public rex::ui::UIDrawer {
 public:
  static constexpr size_t kZOrder = 32;

  // `on_open_changed(true)` when the first screen opens, `(false)` once the menu is closed and every button released.
  HostUi(rex::ui::Presenter& presenter, rex::ui::ImmediateDrawer& drawer, rex::ui::Window& window,
         std::filesystem::path game_data_root, std::function<void(bool)> on_open_changed);
  ~HostUi();

  bool is_open() const { return !screens_.empty(); }
  // Opens with `screen` as the root. Fails (and logs) when the title's UI assets cannot be loaded.
  bool Open(std::unique_ptr<MenuScreen> screen);
  void Push(std::unique_ptr<MenuScreen> screen);
  // Closes every screen. The game gets its input back only once no button is held.
  void Close();

  void Draw(rex::ui::UIDrawContext& context) override;

 private:
  enum class Face { kDisplay, kLabel, kCount };

  struct Canvas {
    float x = 0.0f;  // render-target pixels of the 1280x720 origin
    float y = 0.0f;
    float scale = 1.0f;  // render-target pixels per title pixel
  };

  struct Batch {
    std::vector<rex::ui::ImmediateVertex> vertices;
    std::vector<uint16_t> indices;
    rex::ui::ImmediateTexture* texture = nullptr;
  };

  struct Text {
    GlyphAtlas* atlas = nullptr;
    std::unique_ptr<rex::ui::ImmediateTexture> texture;
    bool dirty = true;
  };

  bool LoadAssets();
  void DrawMenu(rex::ui::UIDrawContext& context);
  void Apply(NavCommand command);
  void PollPad();
  void FinishClose();
  void ReleaseDrawer();

  Text& TextFor(Face face, float title_pixels);
  void PrepareText(Text& text, std::u32string_view string);
  float DrawText(Face face, float title_pixels, std::string_view string, float x, float baseline,
                 uint32_t color, float align = 0.0f);
  void DrawRect(float x, float y, float width, float height, uint32_t color,
                rex::ui::ImmediateTexture* texture = nullptr, float skew = 0.0f, UvRect uv = {});
  void DrawGradient(float x, float y, float width, float height, uint32_t left_color,
                    uint32_t right_color, rex::ui::ImmediateTexture* texture = nullptr,
                    float skew = 0.0f, UvRect uv = {});
  Batch& BatchFor(rex::ui::ImmediateTexture* texture);
  void Flush();

  rex::ui::Presenter& presenter_;
  rex::ui::ImmediateDrawer& drawer_;
  rex::ui::Window& window_;
  std::filesystem::path game_data_root_;
  std::function<void(bool)> on_open_changed_;

  std::vector<std::unique_ptr<MenuScreen>> screens_;
  PadNavigator pad_;
  // Set while this is a presenter drawer and the game's input is captured: menu open, or closed and draining.
  bool registered_ = false;
  bool draining_ = false;
  std::chrono::steady_clock::time_point drain_started_;
  // Expires with this object, for work deferred from Draw.
  std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);

  // Assets, loaded on first open.
  bool assets_loaded_ = false;
  bool assets_failed_ = false;
  std::optional<VectorFont> fonts_[size_t(Face::kCount)];
  std::unique_ptr<rex::ui::ImmediateTexture> white_;
  std::unique_ptr<rex::ui::ImmediateTexture> selection_mask_;
  std::unique_ptr<rex::ui::ImmediateTexture> button_a_;
  std::unique_ptr<rex::ui::ImmediateTexture> button_b_;

  Canvas canvas_;
  float atlas_scale_ = 0.0f;
  std::vector<std::unique_ptr<GlyphAtlas>> atlases_;
  std::vector<std::pair<std::pair<int, int>, Text>> texts_;  // (face, pixels) -> text
  std::vector<Batch> batches_;
};

}  // namespace pinyon_shift::hostui
