// FH2 on the deko3d renderer of FH1-nx: see fh2_dk_destinos.h.

#include "fh2_dk_destinos.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/ui/graphics_provider.h>

#include "fh1_ajustes_graficos.h"
#include "fh1_dk_presentador.h"
#include "fh1_dk_shaders.h"
#include "fh1_nativo_destinos.h"
#include "fh1_nativo_shaders.h"
#include "fh1_shader_library.h"
#include "fh1_weather_sky.h"
#include "fh2_dk_library.h"
#include "nfsmw_nativo_shaders.h"
#include "nfsmw_shader_library.h"

REXCVAR_DEFINE_BOOL(fh2_dk_only_changes, true, "FH2",
                    "deko3d: a draw works out only the state, textures and constants whose registers changed since the "
                    "last draw. Off: all of them, on every draw (to compare)")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

namespace fh1::nativo {
// renderer/fh1_dk_destinos.cpp
std::unique_ptr<DestinosNativos> CrearDestinosDeko3d(deko::BaseDeko3d* proveedor, rex::memory::Memory* memoria,
                                                     const fh1::deko::PaqueteGlsl& paquete);
}  // namespace fh1::nativo

namespace fh2::dk {
namespace {

namespace n = nfsmw::nativo;
namespace f = fh1::nativo;

static_assert(n::kCubetasSwap == f::kCubetasSwap && n::kEtapasDibujo == f::kEtapasDibujo);
// The first ten GPU categories have the same numbers. FH1-nx adds two: SMAA and the weather, both unused here.
static_assert(n::kGpuCategorias <= f::kGpuCategorias && n::kGpuHuecoEntreTrabajos == f::kGpuHuecoEntreTrabajos);

using PorCategoriaFh2 = std::array<uint64_t, n::kGpuCategorias>;
using PorCategoriaFh1 = std::array<uint64_t, f::kGpuCategorias>;

void Recortar(const PorCategoriaFh1& de, PorCategoriaFh2& a) { std::copy_n(de.begin(), a.size(), a.begin()); }

class DestinosDk final : public n::DestinosNativos {
 public:
  bool Iniciar(fh1::deko::ProveedorDeko3d* proveedor, rex::memory::Memory* memoria) {
    const std::filesystem::path carpeta = rex::filesystem::GetExecutableFolder();
    std::string motivo;
    if (!paquete_.Cargar(carpeta / "deko3d_glsl.bin", motivo)) {
      REXLOG_ERROR("[fh2-dk] GLSL package deko3d_glsl.bin: {}; nothing will be drawn", motivo);
      return false;
    }
    if (!biblioteca_.Cargar(LibraryPath())) {
      REXLOG_ERROR("[fh2-dk] shader library {} not loaded; nothing will be drawn", LibraryPath().string());
      return false;
    }
    fh1::ajustes::VigilarAjustesEnVivo();
    dk_ = f::CrearDestinosDeko3d(proveedor, memoria, paquete_);
    REXLOG_INFO("[fh2-dk] renderer ready: {} shaders in the package", paquete_.entradas().size());
    return dk_ != nullptr;
  }

  bool Copiar(const n::RegistrosCopia& r) override {
    PasarSincronizaciones();
    f::RegistrosCopia c;
    c.rb_surface_info = r.rb_surface_info;
    std::copy(std::begin(r.rb_color_info), std::end(r.rb_color_info), c.rb_color_info);
    c.rb_depth_info = r.rb_depth_info;
    c.rb_copy_control = r.rb_copy_control;
    c.rb_copy_dest_base = r.rb_copy_dest_base;
    c.rb_copy_dest_pitch = r.rb_copy_dest_pitch;
    c.rb_copy_dest_info = r.rb_copy_dest_info;
    c.rb_color_clear = r.rb_color_clear;
    c.rb_color_clear_lo = r.rb_color_clear_lo;
    c.rb_depth_clear = r.rb_depth_clear;
    c.pa_sc_window_offset = r.pa_sc_window_offset;
    c.pa_sc_window_scissor_tl = r.pa_sc_window_scissor_tl;
    c.pa_sc_window_scissor_br = r.pa_sc_window_scissor_br;
    c.pa_su_sc_mode_cntl = r.pa_su_sc_mode_cntl;
    c.pa_su_vtx_cntl = r.pa_su_vtx_cntl;
    c.x_cara = r.x_cara;
    std::copy(std::begin(r.fetch_vertices), std::end(r.fetch_vertices), c.fetch_vertices);
    return dk_->Copiar(c);
  }

  bool Presentar(rex::ui::Presenter* presentador, const n::TexturaSwap& swap, uint32_t ancho, uint32_t alto) override {
    f::TexturaSwap t;
    std::copy(std::begin(swap.dword), std::end(swap.dword), t.dword);
    return dk_->Presentar(presentador, t, ancho, alto);
  }

  void RampaGamma(const std::array<std::array<uint16_t, 3>, 256>& rampa) override { dk_->RampaGamma(rampa); }
  void EmpezarOclusion(uint32_t base) override { dk_->EmpezarOclusion(base); }
  bool TerminarOclusion(uint32_t base, uint64_t& muestras) override { return dk_->TerminarOclusion(base, muestras); }
  void EstadisticasOclusion(uint64_t valores[5]) const override { dk_->EstadisticasOclusion(valores); }

  bool Dibujar(const n::PeticionDibujo& p) override {
    PasarSincronizaciones();
    const f::EntradaShader* vs = Traducir(p.vs, vs_);
    const f::EntradaShader* ps = Traducir(p.ps, ps_);
    if ((p.vs && !vs) || (p.ps && !ps)) {
      return false;  // Traducir logged it
    }
    f::PeticionDibujo q;
    q.registros = p.registros;
    q.vs = vs;
    q.ps = ps;
    q.vs_microcodigo = p.vs_microcodigo;
    q.generacion_vs = p.generacion_vs;
    q.generacion_constantes_vs = p.generacion_constantes_vs;
    q.generacion_constantes_ps = p.generacion_constantes_ps;
    q.generacion_fetch = p.generacion_fetch;
    q.generacion_encuadre = p.generacion_encuadre;
    q.vegetacion_juego = p.vegetacion_juego;
    if (p.sucios && solo_cambios_) {
      q.constantes_sucias = p.sucios->constantes.data();
      q.fetch_sucias_mask = &p.sucios->fetch;
      q.estado_sucio_mask = &p.sucios->estado;
      q.generacion_bucles = p.sucios->bucles;
      q.generacion_booleanos = p.sucios->booleanos;
    }
    if (fh1::rain::g_shared.wanted.load(std::memory_order_relaxed) && vs && ps &&
        fh1::rain::IsSky(ps->shader->huella, vs->shader->huella)) [[unlikely]] {
      return DibujarCielo(q);
    }
    return dk_->Dibujar(q);
  }

  n::EstadisticasDibujos EstadisticasDeDibujos() const override {
    f::EstadisticasDibujos e = dk_->EstadisticasDeDibujos();
    n::EstadisticasDibujos d;
    d.dibujados = e.dibujados;
    d.rechazados = e.rechazados;
    d.pipelines = e.pipelines;
    d.texturas = e.texturas;
    d.subidas_textura = e.subidas_textura;
    d.megas_subidos = e.megas_subidos;
    d.megas_texturas = e.megas_texturas;
    d.ms_pipelines = e.ms_pipelines;
    d.pases = e.pases;
    d.envios_llenos = e.envios_llenos;
    d.ns_envios_llenos = e.ns_envios_llenos;
    d.bytes_vertices = e.bytes_vertices;
    d.dedupe_aciertos = e.dedupe_aciertos;
    d.dedupe_bytes = e.dedupe_bytes;
    d.dedupe_colisiones = e.dedupe_colisiones;
    d.bytes_indices = e.bytes_indices;
    d.samplers = e.samplers;
    d.samplers_cache = e.samplers_cache;
    d.ns_pases = e.ns_pases;
    d.ns_vertices = e.ns_vertices;
    d.entradas_calculadas = e.entradas_calculadas;
    d.ns_entradas = e.ns_entradas;
    d.entradas_reutilizadas = e.entradas_reutilizadas;
    d.pases_por_generacion = e.pases_por_generacion;
    d.pases_por_destino = e.pases_por_destino;
    d.pases_reanudados = e.pases_reanudados;
    d.ns_render_pass = e.ns_render_pass;
    d.texels_pases = e.texels_pases;
    Recortar(e.texels_por_categoria, d.texels_por_categoria);
    Recortar(e.pases_por_categoria, d.pases_por_categoria);
    Recortar(e.dibujos_por_categoria, d.dibujos_por_categoria);
    Recortar(e.triangulos_por_categoria, d.triangulos_por_categoria);
    d.envios = e.envios;
    d.causas = std::move(e.causas);
    d.etapas_ns = e.etapas_ns;
    d.dibujados_cronometrados = e.dibujados_cronometrados;
    return d;
  }

  void EsperarSubidas() override { dk_->EsperarSubidas(); }
  uint64_t Fh2EnviarLecturas() override { return dk_->EnviarLecturas(); }
  bool Fh2EnvioTerminado(uint64_t envio, bool esperar) override { return dk_->EnvioTerminado(envio, esperar); }
  void Fh2EntregarLecturas() override {
    if (const uint64_t envio = dk_->EnviarLecturas()) {
      dk_->EnvioTerminado(envio, true);
    }
  }
  size_t CopiasPendientes() const override { return dk_->CopiasPendientes(); }
  uint64_t CopiasProfundidad() const override { return dk_->CopiasProfundidad(); }
  uint64_t BorradosProfundidad() const override { return dk_->BorradosProfundidad(); }
  void Estadisticas(uint64_t& copias, uint64_t& borrados, uint64_t& presentados, uint64_t& rechazos) const override {
    dk_->Estadisticas(copias, borrados, presentados, rechazos);
  }
  void TiempoGpu(uint64_t& ns, uint64_t& trabajos) const override { dk_->TiempoGpu(ns, trabajos); }
  uint64_t MarcaGpuFinalNs() const override { return dk_->MarcaGpuFinalNs(); }
  uint64_t TrabajosMarcasPrecisas() const override { return dk_->TrabajosMarcasPrecisas(); }
  void EsperasGpu(uint64_t& veces, uint64_t& ns) const override { dk_->EsperasGpu(veces, ns); }
  void DuracionTrabajosGpu(uint64_t& veces, uint64_t& ns) const override { dk_->DuracionTrabajosGpu(veces, ns); }
  void CosteGrabar(uint64_t coste[6]) const override { dk_->CosteGrabar(coste); }
  void TiempoGpuPorCategoria(PorCategoriaFh2& ns) const override {
    PorCategoriaFh1 todas{};
    dk_->TiempoGpuPorCategoria(todas);
    Recortar(todas, ns);
  }
  void EstadisticasPipeline(PorCategoriaFh2& fragmentos, PorCategoriaFh2& vertices,
                            PorCategoriaFh2& primitivas) const override {
    PorCategoriaFh1 fr{}, ve{}, pr{};
    dk_->EstadisticasPipeline(fr, ve, pr);
    Recortar(fr, fragmentos);
    Recortar(ve, vertices);
    Recortar(pr, primitivas);
  }
  void CopiasPorTamano(std::array<uint64_t, 4>& copias, std::array<uint64_t, 4>& pixeles) const override {
    dk_->CopiasPorTamano(copias, pixeles);
  }
  void EstadisticasPorShader(std::vector<uint64_t>& fragmentos, std::vector<uint64_t>& dibujos,
                             uint64_t& fotogramas) const override {
    dk_->EstadisticasPorShader(fragmentos, dibujos, fotogramas);
  }
  void IntervalosEntreSwaps(std::array<uint64_t, n::kCubetasSwap>& cubetas, uint64_t& solapes,
                            double& peor_ms) const override {
    dk_->IntervalosEntreSwaps(cubetas, solapes, peor_ms);
  }
  void CostePresentar(uint64_t coste[12]) const override { dk_->CostePresentar(coste); }

 private:
  struct Ultimo {
    const n::EntradaShader* de = nullptr;
    const f::EntradaShader* a = nullptr;
  };

  // The deko3d library's entry for an entry of FH2's library: the same container, found by its bytes.
  const f::EntradaShader* Traducir(const n::EntradaShader* e, Ultimo& ultimo) {
    if (!e) {
      return nullptr;
    }
    if (e == ultimo.de) {
      return ultimo.a;
    }
    if (e->numero >= entradas_.size()) {
      entradas_.resize(size_t(e->numero) + 1);
    }
    std::pair<bool, const f::EntradaShader*>& casilla = entradas_[e->numero];
    if (!casilla.first) {
      casilla = {true, biblioteca_.IdentificarContenedor(e->shader->original)};
      if (!casilla.second) {
        REXLOG_WARN("[fh2-dk] {} n{} is not in the deko3d library: its draws are skipped", e->vertices ? "VS" : "PS",
                    e->numero);
      }
    }
    ultimo = {e, casilla.second};
    return casilla.second;
  }

  // fh2_weather: a draw of the sky with an overcast sky's constants (renderer/fh1_weather_sky.h). The registers are the
  // front end's mirror: they are put back after the draw. Its own generations make the renderer read them again, and
  // the next draw's (the game's) as well.
  bool DibujarCielo(f::PeticionDibujo& q) {
    namespace rain = fh1::rain;
    const rain::Shared& tiempo = rain::g_shared;
    rain::Sky cielo;
    cielo.cloud = tiempo.cloud.load(std::memory_order_relaxed);
    if (cielo.cloud <= 0.0f) {
      return dk_->Dibujar(q);
    }
    for (uint32_t c = 0; c < 3; ++c) {
      cielo.air[c] = tiempo.air[c].load(std::memory_order_relaxed);
    }
    cielo.storm = tiempo.storm.load(std::memory_order_relaxed);
    cielo.snow = tiempo.snow.load(std::memory_order_relaxed);
    cielo.flash = tiempo.flash.load(std::memory_order_relaxed);
    constexpr uint32_t kVs = 0x4000, kPs = 0x4400;
    uint32_t* const r = const_cast<uint32_t*>(q.registros);
    deshacer_.clear();
    const auto leer = [r](uint32_t base) {
      return [r, base](uint32_t registro, uint32_t c) { return std::bit_cast<float>(r[base + registro * 4 + c]); };
    };
    const auto escribir = [this, r](uint32_t base) {
      return [this, r, base](uint32_t registro, uint32_t c, float valor) {
        const uint32_t indice = base + registro * 4 + c;
        deshacer_.emplace_back(indice, r[indice]);
        r[indice] = std::bit_cast<uint32_t>(valor);
      };
    };
    rain::OvercastSky(q.ps->shader->huella, cielo, leer(kPs), escribir(kPs));
    rain::OvercastSkyVs(q.vs->shader->huella, cielo, leer(kVs), escribir(kVs));
    if (static bool anotado = false; !anotado) {
      anotado = true;
      REXLOG_INFO("[weather] first overcast sky draw: PS {:016X} VS {:016X}, {} constants", q.ps->shader->huella,
                  q.vs->shader->huella, deshacer_.size());
    }
    q.generacion_constantes_vs = q.generacion_constantes_ps = (uint64_t(1) << 63) | ++generacion_cielo_;
    const auto marcar = [&] {
      for (const auto& [indice, valor] : deshacer_) {
        if (q.constantes_sucias) {
          const uint32_t registro = (indice - kVs) / 4;
          q.constantes_sucias[registro >> 6] |= uint64_t(1) << (registro & 63);
        }
      }
    };
    marcar();
    const bool dibujado = dk_->Dibujar(q);
    for (auto it = deshacer_.rbegin(); it != deshacer_.rend(); ++it) {
      r[it->first] = it->second;
    }
    marcar();
    return dibujado;
  }

  // Both renderers drop their record of uploaded vertices when the game waits for the GPU. The front end counts
  // those waits in its own counter.
  void PasarSincronizaciones() {
    const uint32_t ahora = n::g_sincronizaciones_anillo.load(std::memory_order_relaxed);
    if (ahora != sincronizaciones_) {
      sincronizaciones_ = ahora;
      f::g_sincronizaciones_anillo.store(ahora, std::memory_order_relaxed);
    }
  }

  // Order: dk_ uses the package and the library, so it goes first.
  fh1::deko::PaqueteGlsl paquete_;
  f::ShadersNativos biblioteca_;
  std::unique_ptr<f::DestinosNativos> dk_;
  std::vector<std::pair<bool, const f::EntradaShader*>> entradas_;  // by EntradaShader::numero: looked up, result
  Ultimo vs_, ps_;
  uint32_t sincronizaciones_ = 0;
  std::vector<std::pair<uint32_t, uint32_t>> deshacer_;  // DibujarCielo: register, the game's value
  uint64_t generacion_cielo_ = 0;
  const bool solo_cambios_ = REXCVAR_GET(fh2_dk_only_changes);
};

}  // namespace

std::unique_ptr<rex::ui::GraphicsProvider> CrearProveedor() { return fh1::deko::ProveedorDeko3d::Crear(); }

std::unique_ptr<n::DestinosNativos> CrearDestinos(rex::ui::GraphicsProvider* proveedor, rex::memory::Memory* memoria) {
  auto destinos = std::make_unique<DestinosDk>();
  if (!destinos->Iniciar(static_cast<fh1::deko::ProveedorDeko3d*>(proveedor), memoria)) {
    return nullptr;
  }
  return destinos;
}

}  // namespace fh2::dk
