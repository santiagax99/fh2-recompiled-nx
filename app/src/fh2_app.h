// fh2 - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#include <filesystem>
#include <system_error>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/rex_app.h>

#include <rex/ui/presenter.h>

#include "fh2_captura.h"
#include "fh2_teste_entrada.h"
#include "nfsmw_ajustes_graficos.h"
#include "nfsmw_nativo_sistema.h"

#if REX_PLATFORM_SWITCH
#include "fh2_switch_relojes.h"
#include "fh2_system_language.h"
#endif

#if defined(FH2_DEKO3D)
#include "menu/fh2_menu.h"
#include "menu/fh2_menu_toml.h"
#endif

#if REX_PLATFORM_ANDROID
// android/app/src/main/cpp/android_rendimiento.cpp: keeps the game threads off the slow cores.
extern "C" void fh2_android_nucleos_grandes_aplicar();
extern "C" void fh2_android_afinidade_iniciar();
#endif

void Fh2PerfilStart();  // fh2_perfil.cpp
void Fh2MundoAplicar(rex::Runtime* runtime);  // fh2_mundo.cpp

class Fh2App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<Fh2App>(new Fh2App(ctx, "fh2",
        PPCImageConfig));
  }

  // Override virtual hooks for customization:
#if REX_PLATFORM_SWITCH
  void OnPostInitLogging() override { fh2::FollowSystemLanguage(); }
#endif
  void OnPreSetup(rex::RuntimeConfig& config) override {
    // The game needs the console's cache partition: after the first race it creates
    // cache:\replay_stream (rewind / replays), and without the partition it hangs on the loading
    // screen reading a null pointer. Mounted on user/cache_partition.
    rex::cvar::SetFlagByName("mount_cache", "true");
#if REX_PLATFORM_ANDROID
    fh2_android_nucleos_grandes_aplicar();
#endif
    // Native renderer (src/nativo, docs/renderizador_nativo.md): with nfsmw_renderizador = nativo the graphics
    // system is its own and the GPU emulation plugin is not loaded (ReXApp only loads it when config.graphics is
    // empty). The default is still the emulation.
    if (nfsmw::nativo::Activo()) {
      config.graphics = nfsmw::nativo::CrearSistemaGrafico();
      // FXAA (nfsmw_antialiasing) and the optional post-processing reach the output pass through these atomics.
      // NFSMW sets them up in its app; without this call the launcher's FXAA never switched on here.
      nfsmw::ajustes::VigilarAjustesEnVivo();
    }
#if REX_PLATFORM_SWITCH
    // The Android launcher and the PC scripts pass --gpu_plugin=xenos; the homebrew menu passes nothing, and
    // without a plugin the game's GPU commands go nowhere and it waits forever at 0 fps. The emulation is the
    // default here too (fh2.toml can choose the native renderer, or another plugin).
    if (!config.graphics && config.gpu_plugin.empty()) {
      config.gpu_plugin = "xenos";
    }
#endif
    fh2::teste::EnvolverEntrada(config);
  }
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostLoadXexImage() override {}
  void OnPostSetup() override {
#if REX_PLATFORM_SWITCH
    fh2::relojes::Iniciar();  // fh2_switch_relojes.cpp: the docked clocks in both modes if fh2_switch_boost is on
#endif
    Fh2PerfilStart();  // fh2_perfil.cpp, off unless fh2_perfil_s is set
    // Grass, objects, reflections, shadows and crowd at the launcher's factors (fh2_mundo_*), before the game runs.
    Fh2MundoAplicar(runtime());
#if REX_PLATFORM_ANDROID
    fh2_android_afinidade_iniciar();  // android_rendimiento.cpp, off unless fh2_android_afinidade is set
#endif
    // PNG captures of the game image for unattended tests (fh2_captura_cada_s; off by default).
    fh2::captura::Arrancar([this]() -> rex::ui::Presenter* {
      const auto* rt = runtime();
      const auto* graphics = rt ? rt->graphics_system() : nullptr;
      return graphics ? graphics->presenter() : nullptr;
    });
#if defined(FH2_DEKO3D)
    // The settings menu (L + R + Minus).
    if (window() && immediate_drawer()) {
      menu_ = std::make_unique<fh2::menu::Menu>(*runtime(), *window(), *immediate_drawer(), game_data_root(),
                                                menu_config_path_);
    }
#endif
  }
  // void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {}
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  // std::unique_ptr<rex::ui::AchievementNotificationDialog>
  // CreateAchievementNotificationDialog() override;
  void OnShutdown() override {
#if defined(FH2_DEKO3D)
    menu_.reset();
#endif
    fh2::captura::Parar();
#if REX_PLATFORM_SWITCH
    fh2::relojes::Parar();
#endif
  }
#if REX_PLATFORM_SWITCH
  // The homebrew menu starts the NRO without arguments: the game is the game_root folder next to it
  // (sdmc:/switch/fh2/game_root), unless --game_data_root says otherwise. This runs before fh2.toml is read, so
  // the toml cannot set it.
  void OnConfigurePaths(rex::PathConfig& paths) override {
    std::error_code ec;
#if defined(FH2_DEKO3D)
    menu_config_path_ = paths.config_path;  // the settings menu saves into the file loaded next
    fh2::menu::RecoverToml(paths.config_path);
#endif
    // Replacement game files (game_data_overrides): sdmc:/switch/fh2/overrides/<path in the game>, for example
    // media/tracks/Anthem/TrackSettings.xml with lighter detail settings; the game folder stays as extracted.
    const auto substituicoes = rex::filesystem::GetExecutableFolder() / "overrides";
    if (rex::cvar::GetFlagByName("game_data_overrides").empty() && std::filesystem::is_directory(substituicoes, ec)) {
      rex::cvar::SetFlagByName("game_data_overrides", substituicoes.string());
    }
    if (!paths.game_data_root.empty()) {
      return;
    }
    const auto game_root = rex::filesystem::GetExecutableFolder() / "game_root";
    if (std::filesystem::is_directory(game_root, ec)) {
      paths.game_data_root = game_root;
    }
  }
#endif
#if defined(FH2_DEKO3D)
 private:
  std::filesystem::path menu_config_path_;
  std::unique_ptr<fh2::menu::Menu> menu_;
#endif
};
