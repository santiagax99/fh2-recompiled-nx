// fh2_weather: FH1-nx's weather (KazekiKitten/fh1-nx, GPL-3.0, NOTICE.md) in FH2. Modified: FH2's functions and offsets,
// one setting, no title clock and no race override. From FH1-nx's app/src/fh1_world_lighting.cpp and fh1_rain_tunnels.cpp.
//
// Two hooks on the game thread hand the renderer what it draws (rain::g_shared):
//   sub_82EDAD38, CTrackPresentation::SetAnimatedSettings: the light and the fog of the time of day, once a frame. The
//   weather changes them after the game has set them.
//   sub_82D21780, COpenWorldReverb::Update: the camera and the zones with an echo, which tell where there is a roof.
// The sky is changed at its draws (fh2_dk_destinos.cpp, DibujarCielo). Off (the default), no guest memory is touched.

#include "weather/fh1_rain_sound.h"
#include "weather/fh1_weather_sound.h"
#include "weather/fh1_world_lighting.h"

#include "fh1_rain_core.h"
#include "fh1_storm_core.h"

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ppc/func.h>
#include <rex/system/xmemory.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string_view>

REXCVAR_DEFINE_STRING(fh2_weather, "off", "FH2",
                      "Weather: off (default), overcast, rain, storm, snow, blizzard, changing (showers that come and go) or "
                      "winter (the same with snow). The look and the sound only: grip does not change. Live")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REX_EXTERN(__imp__sub_82EDAD38);
REX_EXTERN(__imp__sub_82D21780);

// The SDK's Switch audio output mixes these over the game's sound.
extern "C" void RexSwitchSetAmbientLoop(uint32_t slot, const float* stereo_48k, uint32_t frames, float volume);
extern "C" void RexSwitchPlayAmbientOnce(const float* stereo_48k, uint32_t frames, float volume);

namespace {
namespace wl = fh1nx::world_lighting;
namespace rain = fh1::rain;

uint32_t Load32(uint8_t* base, uint32_t address) {
  uint32_t v;
  std::memcpy(&v, rex::memory::GuestPtr<const uint8_t*>(base, address), 4);
  return __builtin_bswap32(v);
}

float LoadF(uint8_t* base, uint32_t address) {
  const uint32_t v = Load32(base, address);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}

void StoreF(uint8_t* base, uint32_t address, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  v = __builtin_bswap32(v);
  std::memcpy(rex::memory::GuestPtr<uint8_t*>(base, address), &v, 4);
}

wl::Rgb LoadRgb(uint8_t* base, uint32_t address) {
  return {LoadF(base, address), LoadF(base, address + 4), LoadF(base, address + 8)};
}

void StoreRgb(uint8_t* base, uint32_t address, wl::Rgb c) {
  StoreF(base, address, c.r);
  StoreF(base, address + 4, c.g);
  StoreF(base, address + 8, c.b);
}

// ---- The weather now

std::atomic<int> g_mode{int(rain::Mode::kOff)};

void SetMode(std::string_view value) {
  const rain::Mode mode = rain::ParseMode(value);
  g_mode.store(int(mode), std::memory_order_relaxed);
  // Off keeps the last weather's layers: it fades out with them (StepWeather clears `wanted` at the end).
  if (mode != rain::Mode::kOff) rain::g_shared.layers.store(rain::LayersOf(mode), std::memory_order_relaxed);
  REXLOG_INFO("[weather] mode: {}", value);
}

void Init() {
  static std::once_flag once;
  std::call_once(once, [] {
    SetMode(REXCVAR_GET(fh2_weather));
    rex::cvar::RegisterChangeCallback("fh2_weather", [](std::string_view, std::string_view value) { SetMode(value); });
  });
}

// Called every frame while there is weather; without the calls the loops fade out by themselves. Each sound is made when it
// is first needed, a piece a frame and never two in the same frame, and kept for good: the audio thread reads it.
void PlayWeather(const rain::Look& now, const rain::Storm& storm) {
  bool busy = false;
  const auto ready = [&busy](auto& sound, bool& whole) {
    if (!whole && !busy) busy = true, whole = sound.Step();
    return whole;
  };
  static bool rain_made = false, wind_made = false, close_made = false, far_made = false;  // under StepWeather's lock
  // Under a roof only a little of what is outside is heard.
  const float outside = 1.0f - 0.85f * rain::g_shared.shelter.load(std::memory_order_relaxed);
  if (now.rain > 0.0f) {
    static auto& loop = *new rain::SoundLoop;
    if (ready(loop, rain_made)) RexSwitchSetAmbientLoop(0, loop.samples(), rain::SoundLoop::kFrames, now.rain * outside);
  }
  const float gale = rain::Smooth(1.5f, 13.0f, rain::g_shared.wind.load(std::memory_order_relaxed));
  if (now.snow > 0.0f || now.storm > 0.0f) {
    static auto& loop = *new rain::WindLoop;
    if (ready(loop, wind_made)) {
      RexSwitchSetAmbientLoop(1, loop.samples(), rain::WindLoop::kFrames, (0.12f + 0.88f * gale) * outside);
    }
  }
  if (now.storm > 0.0f || storm.thunder > 0.0f) {  // the last thunder can come after the storm
    static auto& close = *new rain::Thunder(rain::Thunder::kNear);
    static auto& far_off = *new rain::Thunder(rain::Thunder::kFar);
    const bool both = ready(close, close_made) && ready(far_off, far_made);
    if (both && storm.thunder > 0.0f) {
      RexSwitchPlayAmbientOnce((storm.near_ > 0.5f ? close : far_off).samples(), rain::Thunder::kFrames,
                               storm.thunder * outside);
    }
  }
}

// The game sets its light once a frame, which is this clock's step.
rain::Look StepWeather() {
  static std::mutex lock;
  static rain::Weather weather;
  static rain::Storm storm;
  static const auto start = std::chrono::steady_clock::now();
  static auto last = start;
  const std::lock_guard guard(lock);
  const auto now = std::chrono::steady_clock::now();
  const float dt = std::chrono::duration<float>(now - last).count();
  last = now;
  // shortcut: "changing" and "winter" take four real minutes for an hour of the game's day, use the game's own clock
  // when its address is known.
  const double clock = std::fmod(std::chrono::duration<double>(now - start).count() * 15.0, 86400.0);
  weather.Step(rain::Mode(g_mode.load(std::memory_order_relaxed)), clock, dt);
  const rain::Look& look = weather.now;
  storm.Step(look.storm, std::clamp(dt, 0.0f, 0.25f));
  rain::Shared& shared = rain::g_shared;
  const auto set = [](auto& to, auto v) { to.store(v, std::memory_order_relaxed); };
  set(shared.cloud, look.cloud);
  set(shared.amount, look.rain);
  set(shared.snow, look.snow);
  set(shared.storm, look.storm);
  set(shared.white, look.white);
  set(shared.wind, weather.Gust());
  set(shared.wet, weather.wet);
  set(shared.wanted, g_mode.load(std::memory_order_relaxed) != int(rain::Mode::kOff) || look.cloud > 0.0f ||
                         look.white > 0.0f || weather.wet > 0.0f);
  set(shared.flash, storm.flash);
  set(shared.strike_age, storm.age);
  set(shared.strike, storm.strike);
  if (look.cloud > 0.0f || look.white > 0.0f) PlayWeather(look, storm);
  return look;
}

void ApplyWeather(uint8_t* base, uint32_t p, const rain::Look& look) {
  rain::Shared& shared = rain::g_shared;
  const float flash =
      shared.flash.load(std::memory_order_relaxed) * (1.0f - shared.shelter.load(std::memory_order_relaxed));
  const wl::Weather weather{look.cloud, look.storm, look.snow, look.white, flash};
  const wl::Colours game{LoadRgb(base, p + wl::kSunColour), LoadRgb(base, p + wl::kHemiTop),
                         LoadRgb(base, p + wl::kHemiBottom), LoadRgb(base, p + wl::kFogColour),
                         LoadRgb(base, p + wl::kFogScatter)};
  const wl::Rgb air = wl::OvercastAir(game, weather);
  shared.air[0].store(air.r, std::memory_order_relaxed);
  shared.air[1].store(air.g, std::memory_order_relaxed);
  shared.air[2].store(air.b, std::memory_order_relaxed);
  const wl::Colours c = wl::Weathered(game, weather);
  StoreRgb(base, p + wl::kSunColour, c.sun);
  StoreRgb(base, p + wl::kSunColourHalf, wl::Scale(c.sun, 0.5f));
  StoreRgb(base, p + wl::kHemiTop, c.sky);
  StoreRgb(base, p + wl::kHemiBottom, c.ground);
  StoreRgb(base, p + wl::kAmbient, wl::Ambient(c.sky, c.ground));
  StoreRgb(base, p + wl::kFogColour, c.fog);
  StoreRgb(base, p + wl::kFogScatter, c.scatter);
  const float density = LoadF(base, p + wl::kFogDensity), start = LoadF(base, p + wl::kFogStart);
  // The range FH1's time-of-day file has; anything else is not that block.
  const bool known = density >= 0.0f && density < 0.1f && start >= 0.0f && start < 50000.0f;
  if (known) {
    const wl::FogRange fog = wl::WeatherFog({density, start}, look.cloud, look.thick);
    StoreF(base, p + wl::kFogDensity, fog.density);
    StoreF(base, p + wl::kFogStart, fog.start);
    shared.fog_density.store(fog.density, std::memory_order_relaxed);
    shared.fog_start.store(fog.start, std::memory_order_relaxed);
  }
  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_INFO("[weather] first light: sun({:.3f}, {:.3f}, {:.3f}) sky ({:.3f}, {:.3f}, {:.3f}) ground ({:.3f}, {:.3f}, "
                "{:.3f}) fog ({:.3f}, {:.3f}, {:.3f}) density {:.5f} start {:.0f} m{}; under the clouds ({:.3f}, {:.3f}, "
                "{:.3f})",
                game.sun.r, game.sun.g, game.sun.b, game.sky.r, game.sky.g, game.sky.b, game.ground.r, game.ground.g,
                game.ground.b, game.fog.r, game.fog.g, game.fog.b, density, start,
                known ? "" : " (not as expected: the fog's range stays)", air.r, air.g, air.b);
  }
}

// ---- Where there is a roof. The game's reverb gets the camera each frame and holds the zones of the loaded part of the map:
// height bands with triangles seen from above, each corner between two kinds of echo.

// PGTunnel, PGUnderPass, PGMultiCarPark and PGWarehouse in FH2's Anthem_reverb.xml, the same numbers as in FH1.
float Roofed(uint32_t kind) { return kind == 12 || kind == 17 || kind == 18 || kind == 19 ? 1.0f : 0.0f; }

void AddZone(uint8_t* base, uint32_t zone, const float camera[3], rain::Cover& cover) {
  const float first = Roofed(Load32(base, zone + 8)), second = Roofed(Load32(base, zone + 12));
  if (first == 0.0f && second == 0.0f) return;
  // A zone's own box: height, x, z. A road over a tunnel is out of the tunnel's band.
  const float reach = float(rain::Cover::kCells) * rain::Cover::kCell * 0.5f;
  if (camera[1] < LoadF(base, zone + 16) || camera[1] > LoadF(base, zone + 20) ||
      camera[0] + reach < LoadF(base, zone + 28) || camera[0] - reach > LoadF(base, zone + 36) ||
      camera[2] + reach < LoadF(base, zone + 32) || camera[2] - reach > LoadF(base, zone + 40)) {
    return;
  }
  const uint32_t begin = Load32(base, zone + 48), end = Load32(base, zone + 52);
  if (!begin || end < begin || end - begin > 4 * 4096) return;
  for (uint32_t at = begin; at < end; at += 4) {
    const uint32_t triangle = Load32(base, at);
    if (!triangle) continue;
    float p[3][3];
    for (uint32_t k = 0; k < 3; ++k) {
      for (uint32_t c = 0; c < 3; ++c) p[k][c] = LoadF(base, triangle + 20 + k * 12 + c * 4);
      p[k][2] = first + (second - first) * p[k][2];
    }
    cover.Add(p);
  }
}

void ReadRoofs(uint8_t* base, uint32_t reverb, uint32_t listener) {
  static float last[3] = {1e9f, 0.0f, 0.0f};
  static uint32_t calls = 0;
  const float camera[3] = {LoadF(base, listener + 64), LoadF(base, listener + 68), LoadF(base, listener + 72)};
  if (!std::isfinite(camera[0] + camera[1] + camera[2])) return;
  rain::Shared& shared = rain::g_shared;
  shared.view.store(int(Load32(base, listener + 80)), std::memory_order_relaxed);
  if (static std::atomic<bool> logged{false}; !logged.exchange(true, std::memory_order_relaxed)) {
    REXLOG_INFO("[weather] first camera at {:.0f} {:.0f} {:.0f}, view {}", camera[0], camera[1], camera[2],
                shared.view.load(std::memory_order_relaxed));
  }
  const std::lock_guard guard(shared.cover_lock);
  // Again after a few metres, and once a second for the parts of the map that load meanwhile.
  if (std::fabs(camera[0] - last[0]) > 4.0f || std::fabs(camera[1] - last[1]) > 2.0f ||
      std::fabs(camera[2] - last[2]) > 4.0f || ++calls >= 30) {
    calls = 0;
    std::memcpy(last, camera, sizeof(last));
    shared.cover.Begin(camera[0], camera[2]);
    const uint32_t head = Load32(base, reverb + 160);
    uint32_t node = head ? Load32(base, head) : 0;
    for (int left = 1024; left > 0 && node && node != head; --left, node = Load32(base, node)) {
      if (const uint32_t zone = Load32(base, node + 8)) AddZone(base, zone, camera, shared.cover);
    }
  }
  const float roof = rain::Smooth(0.35f, 0.65f, shared.cover.At(camera[0], camera[2]));
  const float shelter = shared.shelter.load(std::memory_order_relaxed);
  shared.shelter.store(shelter + (roof - shelter) * 0.2f, std::memory_order_relaxed);
  if (static bool logged = false; roof > 0.5f && !logged) {
    logged = true;
    REXLOG_INFO("[weather] first roof over the camera at {:.0f} {:.0f} {:.0f}", camera[0], camera[1], camera[2]);
  }
}

}  // namespace

REX_HOOK_RAW(sub_82EDAD38) {
  const uint32_t presentation = ctx.r3.u32;
  __imp__sub_82EDAD38(ctx, base);
  Init();
  if (!presentation) return;
  const rain::Look look = StepWeather();  // off as well: from a world without weather it comes slowly, not at once
  if (look.cloud > 0.0f || look.white > 0.0f) ApplyWeather(base, presentation, look);
}

REX_HOOK_RAW(sub_82D21780) {
  const uint32_t reverb = ctx.r3.u32, holder = ctx.r4.u32;
  __imp__sub_82D21780(ctx, base);
  if (!rain::g_shared.wanted.load(std::memory_order_relaxed) || !reverb || !holder) return;
  if (const uint32_t listener = Load32(base, holder)) ReadRoofs(base, reverb, listener);
}
