// Cut down from Pinyon Shift's src/ui/hostui/host_ui.cpp (BSD 3-Clause, LICENSE in this folder); see host_ui.h.
#include "ui/hostui/host_ui.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/ui/presenter.h>
#include <rex/ui/switch_imgui_input.h>
#include <rex/ui/window.h>
#include <rex/ui/windowed_app_context.h>

#include "ui/hostui/fh1_archive.h"
#include "ui/hostui/xds_texture.h"

namespace pinyon_shift::hostui {
namespace {

using rex::ui::ImmediateTexture;
using rex::ui::ImmediateTextureFilter;

// The title lays its UI out in 1280x720 with a 90 % safe area.
constexpr float kTitleWidth = 1280.0f;
constexpr float kTitleHeight = 720.0f;
constexpr float kSafeLeft = 64.0f;
constexpr float kSafeRight = kTitleWidth - kSafeLeft;
constexpr float kSafeBottom = kTitleHeight - 36.0f;

// Layout in title pixels, after the pause menu.
constexpr float kTitleSize = 64.0f;
constexpr float kTitleBaseline = 150.0f;
constexpr float kRowSize = 40.0f;
constexpr float kRowPitch = 54.0f;
constexpr float kRowsTop = 196.0f;
constexpr float kRowsLeft = 128.0f;
constexpr float kValueRight = 1050.0f;
constexpr float kValueSize = 30.0f;
constexpr float kBadgeSize = 20.0f;
constexpr float kHelpSize = 26.0f;
constexpr float kHelpBaseline = kSafeBottom - 20.0f;
constexpr size_t kVisibleRows = 8;
// The panel inside DirtMasks/SelectionContainer.xds, with a little of its ragged border.
constexpr UvRect kSelectionMaskPanel = {0.21f, 0.12f, 0.79f, 0.87f};

constexpr uint32_t kWhite = Rgba(255, 255, 255);
constexpr uint32_t kDimWhite = Rgba(255, 255, 255, 215);
constexpr uint32_t kDisabled = Rgba(255, 255, 255, 90);
constexpr uint32_t kMagenta = Rgba(230, 0, 126);
constexpr uint32_t kOrange = Rgba(255, 106, 19);
// Dark over the left, lighter towards the right.
constexpr uint32_t kBackdropLeft = Rgba(8, 6, 12, 238);
constexpr uint32_t kBackdropRight = Rgba(8, 6, 12, 150);

// Fonts.zip members.
constexpr const char* kFontMembers[] = {
    "e_vector_aa.dt",  // heavy italic display (pause menu items)
    "b_vector_aa.dt",  // condensed slab (help bar, values)
};

std::unique_ptr<ImmediateTexture> LoadTexture(rex::ui::ImmediateDrawer& drawer, const Fh1Archive& archive,
                                              std::string_view name, TextureMode mode) {
  auto data = archive.Read(name);
  auto image = data ? DecodeXds(*data) : std::nullopt;
  if (!image) {
    REXLOG_WARN("[menu] could not load texture {}", name);
    return nullptr;
  }
  if (mode == TextureMode::kMask) {
    // Masks carry their shape in alpha; the vertex colour tints them.
    for (size_t i = 0; i < image->rgba.size(); i += 4) {
      image->rgba[i] = image->rgba[i + 1] = image->rgba[i + 2] = 255;
    }
  }
  return drawer.CreateTexture(image->width, image->height, ImmediateTextureFilter::kLinear, false,
                              image->rgba.data());
}

// The pad as XINPUT buttons and the left stick. A and B follow input_xbox_layout, as in the game.
bool ReadPad(uint16_t& buttons, int16_t& stick_x, int16_t& stick_y) {
  rex::ui::nx::EntradaUi pad;
  rex::ui::nx::LeerEntradaUi(pad, 1.0f, 1.0f);
  if (!pad.mando_conectado) {
    return false;
  }
  using namespace rex::ui::nx;
  const std::pair<uint64_t, uint16_t> map[] = {
      {pad.por_posicion ? kBotonB : kBotonA, PadNavigator::kButtonA},
      {pad.por_posicion ? kBotonA : kBotonB, PadNavigator::kButtonB},
      {kBotonArriba, PadNavigator::kDpadUp},
      {kBotonAbajo, PadNavigator::kDpadDown},
      {kBotonIzquierda, PadNavigator::kDpadLeft},
      {kBotonDerecha, PadNavigator::kDpadRight},
      {kBotonPlus, PadNavigator::kStart},
  };
  buttons = 0;
  for (const auto& [from, to] : map) {
    if (pad.botones & from) {
      buttons |= to;
    }
  }
  stick_x = int16_t(std::clamp(pad.stick_izq_x, -32767, 32767));
  stick_y = int16_t(std::clamp(pad.stick_izq_y, -32767, 32767));
  return true;
}

bool AnyButtonHeld() {
  rex::ui::nx::EntradaUi pad;
  rex::ui::nx::LeerEntradaUi(pad, 1.0f, 1.0f);
  using namespace rex::ui::nx;
  constexpr uint64_t kButtons = kBotonA | kBotonB | kBotonX | kBotonY | kBotonL | kBotonR | kBotonZL | kBotonZR |
                                kBotonPlus | kBotonMinus | kBotonStickL | kBotonStickR | kBotonArriba |
                                kBotonAbajo | kBotonIzquierda | kBotonDerecha;
  return pad.mando_conectado && (pad.botones & kButtons);
}

}  // namespace

HostUi::HostUi(rex::ui::Presenter& presenter, rex::ui::ImmediateDrawer& drawer, rex::ui::Window& window,
               std::filesystem::path game_data_root, std::function<void(bool)> on_open_changed)
    : presenter_(presenter),
      drawer_(drawer),
      window_(window),
      game_data_root_(std::move(game_data_root)),
      on_open_changed_(std::move(on_open_changed)) {}

HostUi::~HostUi() {
  alive_.reset();
  screens_.clear();
  ReleaseDrawer();
}

void HostUi::ReleaseDrawer() {
  if (registered_) {
    registered_ = false;
    presenter_.RemoveUIDrawerFromUIThread(this);
  }
}

bool HostUi::LoadAssets() {
  if (assets_loaded_ || assets_failed_) {
    return assets_loaded_;
  }
  const auto ui_root = game_data_root_ / "media" / "ui";
  auto fonts = Fh1Archive::Open(ui_root / "Fonts.zip");
  if (!fonts) {
    REXLOG_ERROR("[menu] cannot open {}", rex::path_to_utf8(ui_root / "Fonts.zip"));
    assets_failed_ = true;
    return false;
  }
  for (size_t face = 0; face < size_t(Face::kCount); ++face) {
    if (auto data = fonts->Read(kFontMembers[face])) {
      fonts_[face] = VectorFont::Parse(*data);
    }
    if (!fonts_[face]) {
      REXLOG_ERROR("[menu] cannot load vector font {}; Fonts.zip has:", kFontMembers[face]);
      for (const auto& name : fonts->names()) {
        REXLOG_ERROR("[menu]   {}", name);
      }
      assets_failed_ = true;
      return false;
    }
  }
  const uint8_t white[4] = {255, 255, 255, 255};
  white_ = drawer_.CreateTexture(1, 1, ImmediateTextureFilter::kNearest, false, white);
  if (auto textures = Fh1Archive::Open(ui_root / "textures" / "Horizon.zip")) {
    selection_mask_ = LoadTexture(drawer_, *textures, "DirtMasks/SelectionContainer.xds", TextureMode::kMask);
    button_a_ = LoadTexture(drawer_, *textures, "Controller/A_Button.xds", TextureMode::kColor);
    button_b_ = LoadTexture(drawer_, *textures, "Controller/B_Button.xds", TextureMode::kColor);
  } else {
    REXLOG_WARN("[menu] cannot open Horizon.zip; drawing without textures");
  }
  assets_loaded_ = true;
  return true;
}

bool HostUi::Open(std::unique_ptr<MenuScreen> screen) {
  if (!screen || !LoadAssets()) {
    return false;
  }
  screens_.clear();
  screens_.push_back(std::move(screen));
  pad_.Reset();
  draining_ = false;
  if (!registered_) {
    registered_ = true;
    on_open_changed_(true);
    presenter_.AddUIDrawerFromUIThread(this, kZOrder);
  }
  presenter_.RequestUIPaintFromUIThread();
  return true;
}

void HostUi::Push(std::unique_ptr<MenuScreen> screen) {
  if (is_open() && screen) {
    screens_.push_back(std::move(screen));
    presenter_.RequestUIPaintFromUIThread();
  }
}

void HostUi::Close() {
  screens_.clear();
  if (registered_) {
    // Stay registered, drawing nothing, until the buttons are released.
    draining_ = true;
    drain_started_ = std::chrono::steady_clock::now();
    presenter_.RequestUIPaintFromUIThread();
  }
}

void HostUi::FinishClose() {
  draining_ = false;
  if (registered_) {
    ReleaseDrawer();
    on_open_changed_(false);
    window_.RequestPaint();
  }
}

void HostUi::Apply(NavCommand command) {
  if (!is_open()) {
    return;
  }
  if (command == NavCommand::kClose) {
    Close();
    return;
  }
  // shortcut: a row action may only Push; closing the menu from inside an action would destroy the running function.
  if (screens_.back()->Handle(command) == MenuScreen::Result::kBack) {
    screens_.pop_back();
    if (screens_.empty()) {
      Close();
      return;
    }
  }
  presenter_.RequestUIPaintFromUIThread();
}

void HostUi::PollPad() {
  uint16_t buttons = 0;
  int16_t stick_x = 0, stick_y = 0;
  if (!ReadPad(buttons, stick_x, stick_y)) {
    return;
  }
  const auto now = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::steady_clock::now().time_since_epoch())
                                .count());
  std::vector<NavCommand> commands = pad_.Poll(buttons, stick_x, stick_y, now);
  if (commands.empty()) {
    return;
  }
  // Polling runs inside Draw; run the commands after it.
  window_.app_context().CallInUIThreadDeferred(
      [alive = std::weak_ptr<bool>(alive_), this, commands = std::move(commands)] {
        if (alive.expired()) {
          return;
        }
        for (NavCommand command : commands) {
          Apply(command);
        }
      });
}

HostUi::Text& HostUi::TextFor(Face face, float title_pixels) {
  const int pixels = std::max(1, int(std::lround(title_pixels * canvas_.scale)));
  const std::pair<int, int> key(int(face), pixels);
  for (auto& [existing, text] : texts_) {
    if (existing == key) {
      return text;
    }
  }
  atlases_.push_back(std::make_unique<GlyphAtlas>(*fonts_[size_t(face)], float(pixels)));
  Text text;
  text.atlas = atlases_.back().get();
  texts_.emplace_back(key, std::move(text));
  return texts_.back().second;
}

void HostUi::PrepareText(Text& text, std::u32string_view string) {
  text.dirty |= text.atlas->Prepare(string);
  if (text.dirty) {
    // Batches drawn earlier this frame use the old texture; point them at the replacement, which holds a superset of
    // its glyphs.
    auto replacement = drawer_.CreateTexture(text.atlas->width(), text.atlas->height(),
                                             ImmediateTextureFilter::kLinear, false, text.atlas->rgba().data());
    if (text.texture) {
      for (Batch& batch : batches_) {
        if (batch.texture == text.texture.get()) {
          batch.texture = replacement.get();
        }
      }
    }
    text.texture = std::move(replacement);
    text.dirty = false;
  }
}

float HostUi::DrawText(Face face, float title_pixels, std::string_view string, float x, float baseline,
                       uint32_t color, float align) {
  Text& text = TextFor(face, title_pixels);
  const std::u32string decoded = DecodeUtf8(string);
  PrepareText(text, decoded);
  const GlyphAtlas& atlas = *text.atlas;
  const float width = atlas.Measure(decoded);
  // Snap the pen to whole pixels; the atlas samples at pixel centres.
  float pen_x = std::round(canvas_.x + x * canvas_.scale - width * align);
  const float pen_y = std::round(canvas_.y + baseline * canvas_.scale);
  const float inverse_width = 1.0f / float(atlas.width());
  const float inverse_height = 1.0f / float(atlas.height());
  for (char32_t code_point : decoded) {
    const GlyphAtlas::Entry* entry = atlas.Find(code_point);
    if (!entry) {
      continue;
    }
    if (entry->width && entry->height) {
      const float x0 = std::round(pen_x) + float(entry->left);
      const float y0 = pen_y + float(entry->top);
      Batch& batch = BatchFor(text.texture.get());
      const auto base = uint16_t(batch.vertices.size());
      const float u0 = float(entry->x) * inverse_width;
      const float v0 = float(entry->y) * inverse_height;
      const float u1 = float(entry->x + entry->width) * inverse_width;
      const float v1 = float(entry->y + entry->height) * inverse_height;
      const float x1 = x0 + float(entry->width);
      const float y1 = y0 + float(entry->height);
      batch.vertices.push_back({x0, y0, u0, v0, color});
      batch.vertices.push_back({x1, y0, u1, v0, color});
      batch.vertices.push_back({x1, y1, u1, v1, color});
      batch.vertices.push_back({x0, y1, u0, v1, color});
      for (uint16_t index : {0, 1, 2, 0, 2, 3}) {
        batch.indices.push_back(uint16_t(base + index));
      }
    }
    pen_x += entry->advance;
  }
  return width / canvas_.scale;
}

void HostUi::DrawRect(float x, float y, float width, float height, uint32_t color, ImmediateTexture* texture,
                      float skew, UvRect uv) {
  DrawGradient(x, y, width, height, color, color, texture, skew, uv);
}

void HostUi::DrawGradient(float x, float y, float width, float height, uint32_t left_color, uint32_t right_color,
                          ImmediateTexture* texture, float skew, UvRect uv) {
  // Solid fills sample a white texel: the drawer's untextured path draws nothing here.
  Batch& batch = BatchFor(texture ? texture : white_.get());
  const float x0 = canvas_.x + x * canvas_.scale;
  const float y0 = canvas_.y + y * canvas_.scale;
  const float x1 = x0 + width * canvas_.scale;
  const float y1 = y0 + height * canvas_.scale;
  const float shift = skew * canvas_.scale;
  const auto base = uint16_t(batch.vertices.size());
  batch.vertices.push_back({x0 + shift, y0, uv.u0, uv.v0, left_color});
  batch.vertices.push_back({x1 + shift, y0, uv.u1, uv.v0, right_color});
  batch.vertices.push_back({x1, y1, uv.u1, uv.v1, right_color});
  batch.vertices.push_back({x0, y1, uv.u0, uv.v1, left_color});
  for (uint16_t index : {0, 1, 2, 0, 2, 3}) {
    batch.indices.push_back(uint16_t(base + index));
  }
}

HostUi::Batch& HostUi::BatchFor(ImmediateTexture* texture) {
  if (batches_.empty() || batches_.back().texture != texture || batches_.back().vertices.size() > 60000) {
    batches_.push_back(Batch{.texture = texture});
  }
  return batches_.back();
}

void HostUi::Flush() {
  for (const Batch& batch : batches_) {
    if (batch.indices.empty()) {
      continue;
    }
    rex::ui::ImmediateDrawBatch draw_batch;
    draw_batch.vertices = batch.vertices.data();
    draw_batch.vertex_count = int(batch.vertices.size());
    draw_batch.indices = batch.indices.data();
    draw_batch.index_count = int(batch.indices.size());
    drawer_.BeginDrawBatch(draw_batch);
    rex::ui::ImmediateDraw draw;
    draw.count = int(batch.indices.size());
    draw.texture = batch.texture;
    drawer_.Draw(draw);
    drawer_.EndDrawBatch();
  }
  batches_.clear();
}

void HostUi::Draw(rex::ui::UIDrawContext& context) {
  if (draining_) {
    // A second is plenty for a press to end; never hold the game longer.
    if (!AnyButtonHeld() || std::chrono::steady_clock::now() - drain_started_ > std::chrono::seconds(1)) {
      FinishClose();
    } else {
      presenter_.RequestUIPaintFromUIThread();
    }
    return;
  }
  if (is_open()) {
    PollPad();
    DrawMenu(context);
    // Keep painting while open so the pad is polled even when the game presents nothing new.
    presenter_.RequestUIPaintFromUIThread();
  }
}

void HostUi::DrawMenu(rex::ui::UIDrawContext& context) {
  const float target_width = float(context.render_target_width());
  const float target_height = float(context.render_target_height());
  // Fit the 16:9 title space into the render target (the game image fills the Switch's screen).
  canvas_.scale = std::min(target_width / kTitleWidth, target_height / kTitleHeight);
  if (canvas_.scale <= 0.0f) {
    return;
  }
  canvas_.x = (target_width - kTitleWidth * canvas_.scale) * 0.5f;
  canvas_.y = (target_height - kTitleHeight * canvas_.scale) * 0.5f;
  if (canvas_.scale != atlas_scale_) {
    // New output size (docking): rasterize the fonts again at the new pixel sizes.
    texts_.clear();
    atlases_.clear();
    atlas_scale_ = canvas_.scale;
  }
  const MenuScreen& screen = *screens_.back();

  drawer_.Begin(context, target_width, target_height);
  DrawGradient(0.0f, 0.0f, kTitleWidth, kTitleHeight, kBackdropLeft, kBackdropRight);
  DrawText(Face::kDisplay, kTitleSize, screen.title(), kRowsLeft - 16.0f, kTitleBaseline, kWhite);

  const auto& rows = screen.rows();
  // A note takes the last row's place, above the button help.
  const std::string note = screen.note();
  const size_t visible_rows = note.empty() ? kVisibleRows : kVisibleRows - 1;
  size_t first = 0;
  if (rows.size() > visible_rows && screen.focus() >= visible_rows / 2) {
    first = std::min(screen.focus() - visible_rows / 2, rows.size() - visible_rows);
  }
  for (size_t i = first; i < rows.size() && i < first + visible_rows; ++i) {
    const MenuRow& row = rows[i];
    const bool focused = i == screen.focus();
    const float top = kRowsTop + float(i - first) * kRowPitch;
    const float baseline = top + kRowPitch * 0.72f;
    const float row_right = row.value ? kValueRight + 40.0f : kRowsLeft + 560.0f;
    if (focused) {
      DrawRect(kRowsLeft - 36.0f, top + 2.0f, row_right - kRowsLeft + 72.0f, kRowPitch - 4.0f, kMagenta,
               selection_mask_.get(), 10.0f, kSelectionMaskPanel);
    }
    const uint32_t label_color = !row.is_enabled() ? kDisabled : (focused ? kWhite : kDimWhite);
    const float label_width = DrawText(Face::kDisplay, kRowSize, row.label, kRowsLeft, baseline, label_color);
    const bool pending = row.restart_pending && row.restart_pending();
    if (row.restart_required || pending) {
      DrawText(Face::kLabel, kBadgeSize, "RESTART", kRowsLeft + label_width + 16.0f, baseline - 12.0f,
               pending ? kOrange : kDisabled);
    }
    if (row.value) {
      const std::string value = row.value();
      const float value_baseline = baseline - 3.0f;
      const float value_width =
          DrawText(Face::kLabel, kValueSize, value, kValueRight, value_baseline, label_color, 1.0f);
      if (focused && row.adjust) {
        DrawText(Face::kLabel, kValueSize, "<", kValueRight - value_width - 16.0f, value_baseline, kWhite, 1.0f);
        DrawText(Face::kLabel, kValueSize, ">", kValueRight + 16.0f, value_baseline, kWhite);
      }
    }
  }
  if (!note.empty()) {
    const float note_top = kRowsTop + float(std::min(rows.size(), visible_rows)) * kRowPitch;
    DrawText(Face::kLabel, kValueSize, note, kRowsLeft, note_top + 44.0f, kOrange);
  }

  float help_x = kRowsLeft - 16.0f;
  const std::pair<ImmediateTexture*, const char*> help[] = {
      {button_a_.get(), "SELECT"}, {button_b_.get(), screens_.size() > 1 ? "BACK" : "RESUME"}};
  for (const auto& [icon, label] : help) {
    if (icon) {
      DrawRect(help_x, kHelpBaseline - 24.0f, 30.0f, 30.0f, kWhite, icon);
      help_x += 36.0f;
    }
    help_x += DrawText(Face::kLabel, kHelpSize, label, help_x, kHelpBaseline, kWhite) + 32.0f;
  }
  Flush();
  drawer_.End();
}

}  // namespace pinyon_shift::hostui
