// FH2 native renderer: the command recording thread. See nfsmw_nativo_grabador.h.

#include "nfsmw_nativo_grabador.h"

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/thread.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstring>
#include <memory>
#include <mutex>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>

#if REX_PLATFORM_SWITCH
// Only for the thread priority and core. That header deliberately does not include switch.h.
#include "../../sdk/src/core/threading_switch.h"
#endif

// Off: no gain on the console (festival, 20 s means: about 15.5 fps on and off), and it costs a thread.
REXCVAR_DEFINE_BOOL(fh2_nativo_grabador, false, "FH2",
                    "Native renderer: a separate thread records the Vulkan commands; the ring thread only queues them")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

REXCVAR_DECLARE(int32_t, nfsmw_nativo_anillo_nucleo);  // nfsmw_nativo_sistema.cpp

namespace nfsmw::nativo::grabador {
namespace {

using rex::ui::vulkan::VulkanDevice;
using Reloj = std::chrono::steady_clock;

constexpr size_t kCapacidad = size_t(4) << 20;  // bytes, a power of two; one frame of 3,700 draws is about 1 MB
constexpr size_t kBytesPorAviso = 4096;         // a sleeping recorder is woken with this much work, or by a wait
constexpr uint32_t kGiros = 400;                // short spin before sleeping: most gaps are under 2 us

// The functions that wait for the queue, with their calls since the last report: what the ring waits for.
struct CausaEspera {
  const char* nombre;
  std::atomic<uint64_t>* veces;
};
std::vector<CausaEspera> g_causas;
std::atomic<uint64_t> g_begin_end{0};

constexpr size_t Redondear(size_t n, size_t a) { return (n + a - 1) & ~(a - 1); }

struct Trozo {
  const void* datos = nullptr;
  size_t bytes = 0;
};
template <typename T>
Trozo Lista(const T* datos, uint32_t cuantos) {
  static_assert(std::is_trivially_copyable_v<T> && alignof(T) <= 8);
  return {datos, size_t(cuantos) * sizeof(T)};
}

struct alignas(16) Cabecera {
  void (*ejecutar)(const std::byte* entrada);  // null = filler up to the end of the buffer
  size_t bytes;                                // whole entry, a multiple of 16
};

class Cola {
 public:
  Cola() : datos_(new Bloque[kCapacidad / sizeof(Bloque)]) {}

  bool Arrancar() {
#if REX_PLATFORM_SWITCH
    // The core the ring prefers, not the one it runs on now: at start it was still on another core, and the
    // recorder then took the ring's own preferred core (console, 2026-12-23).
    const int preferido = REXCVAR_GET(nfsmw_nativo_anillo_nucleo);
    const int anillo = preferido >= 0 ? preferido : RexSwitchCurrentCore();
#endif
    try {
      hilo_ = std::thread([=, this] {
        rex::thread::set_current_thread_name("FH2 recorder");
#if REX_PLATFORM_SWITCH
        // The ring's own priority. The vertex copy thread prefers core 2, or 1 when the ring is on 2: take the third.
        const bool prioridad_ok = RexSwitchSetCurrentThreadPriorityOk(0x2D);
        const int nucleo = 3 - anillo - (anillo == 2 ? 1 : 2);
        const bool nucleo_ok = nucleo >= 0 && RexSwitchSetCurrentThreadCore(nucleo);
        REXLOG_INFO("[fh2 nativo] recorder thread: priority 0x2D {}, preferred core {} {}", prioridad_ok ? "ok" : "refused",
                    nucleo, nucleo_ok ? "ok" : "refused");
#endif
        Bucle();
      });
    } catch (const std::system_error& error) {
      REXLOG_ERROR("[fh2 nativo] recorder thread not created ({}): the ring records", error.what());
      return false;
    }
    return true;
  }

  // Only the thread that begins the command buffers may queue. Another one records directly in its own buffers.
  void Productor() {
    const std::thread::id yo = std::this_thread::get_id();
    if (productor_.load(std::memory_order_relaxed) != yo) {
      Vaciar();
      productor_.store(yo, std::memory_order_relaxed);
      REXLOG_INFO("[fh2 nativo] recorder: the queue has a new producer thread");
    }
  }
  bool EsProductor() const { return productor_.load(std::memory_order_relaxed) == std::this_thread::get_id(); }

  // f(const std::byte* lists) runs on the recorder; the lists are copied one after another, each rounded up to 8.
  template <typename F>
  void Meter(const F& f, Trozo a = {}, Trozo b = {}, Trozo c = {}) {
    static_assert(std::is_trivially_copyable_v<F> && std::is_trivially_destructible_v<F> && alignof(F) <= 16);
    if (!EsProductor()) {
      // The lists in the caller's memory are not contiguous: go through the same layout on the heap.
      ajenas_.fetch_add(1, std::memory_order_relaxed);
      const size_t bytes = Bytes<F>(a, b, c);
      std::unique_ptr<Bloque[]> suelta(new Bloque[bytes / sizeof(Bloque)]);
      Escribir(suelta[0].b, bytes, f, a, b, c);
      Ejecutar<F>(suelta[0].b);
      return;
    }
    const size_t bytes = Bytes<F>(a, b, c);
    uint64_t e = escrito_.load(std::memory_order_relaxed);
    const size_t hasta_el_final = kCapacidad - size_t(e & (kCapacidad - 1));
    const size_t relleno = bytes > hasta_el_final ? hasta_el_final : 0;
    if (e + relleno + bytes - leido_.load(std::memory_order_acquire) > kCapacidad) {
      ++llenas_;
      Vaciar();
    }
    if (relleno) {
      new (Posicion(e)) Cabecera{nullptr, relleno};
      e += relleno;
    }
    Escribir(Posicion(e), bytes, f, a, b, c);
    escrito_.store(e + bytes, std::memory_order_seq_cst);
    ++entradas_;
    // The exchange wakes it once: until it runs, dormido_ would stay true and every command would signal again.
    if (dormido_.load(std::memory_order_seq_cst) &&
        e + bytes - leido_.load(std::memory_order_relaxed) >= kBytesPorAviso &&
        dormido_.exchange(false, std::memory_order_seq_cst)) {
      Despertar();
    }
  }

  // Waits until everything queued so far is recorded. Any thread.
  void Vaciar() {
    const uint64_t meta = escrito_.load(std::memory_order_seq_cst);
    if (leido_.load(std::memory_order_acquire) >= meta) {
      return;
    }
    const auto antes = Reloj::now();
    if (dormido_.exchange(false, std::memory_order_seq_cst)) {
      Despertar();
    }
    for (uint32_t i = 0; i < kGiros; ++i) {
      if (leido_.load(std::memory_order_acquire) >= meta) {
        break;
      }
      Pausa();
    }
    if (leido_.load(std::memory_order_acquire) < meta) {
      std::unique_lock<std::mutex> cierre(candado_);
      esperando_.fetch_add(1, std::memory_order_seq_cst);
      listo_.wait(cierre, [&] { return leido_.load(std::memory_order_seq_cst) >= meta; });
      esperando_.fetch_sub(1, std::memory_order_relaxed);
    }
    ns_espera_.fetch_add(uint64_t(std::chrono::nanoseconds(Reloj::now() - antes).count()), std::memory_order_relaxed);
    esperas_.fetch_add(1, std::memory_order_relaxed);
  }

  void Informe() {
    const auto ahora = Reloj::now();
    const double s = std::chrono::duration<double>(ahora - informe_).count();
    if (s < 20.0) {
      return;
    }
    informe_ = ahora;
    REXLOG_INFO("[fh2 nativo] recorder, per second: {:.0f} commands, recording {:.1f} ms, the ring waited {:.1f} ms in "
                "{:.0f} waits; queue full {}, commands from another thread {}",
                double(entradas_) / s, double(ns_ocupado_.exchange(0)) / 1e6 / s, double(ns_espera_.exchange(0)) / 1e6 / s,
                double(esperas_.exchange(0)) / s, llenas_, ajenas_.exchange(0));
    std::string causas = fmt::format("begin and end {:.0f}", double(g_begin_end.exchange(0)) / s);
    for (const CausaEspera& causa : g_causas) {
      if (const uint64_t veces = causa.veces->exchange(0)) {
        causas += fmt::format(", {} {:.0f}", causa.nombre, double(veces) / s);
      }
    }
    REXLOG_INFO("[fh2 nativo] recorder, waiting calls per second: {}", causas);
    entradas_ = 0;
    llenas_ = 0;
  }

 private:
  struct alignas(16) Bloque {
    std::byte b[16];
  };

  template <typename F>
  static constexpr size_t kListas = Redondear(sizeof(Cabecera) + sizeof(F), 8);

  template <typename F>
  static size_t Bytes(Trozo a, Trozo b, Trozo c) {
    return Redondear(kListas<F> + Redondear(a.bytes, 8) + Redondear(b.bytes, 8) + Redondear(c.bytes, 8), 16);
  }

  template <typename F>
  static void Ejecutar(const std::byte* entrada) {
    (*reinterpret_cast<const F*>(entrada + sizeof(Cabecera)))(entrada + kListas<F>);
  }

  template <typename F>
  static void Escribir(std::byte* p, size_t bytes, const F& f, Trozo a, Trozo b, Trozo c) {
    new (p) Cabecera{&Ejecutar<F>, bytes};
    new (p + sizeof(Cabecera)) F(f);
    std::byte* lista = p + kListas<F>;
    for (const Trozo& t : {a, b, c}) {
      if (t.bytes) {
        std::memcpy(lista, t.datos, t.bytes);
        lista += Redondear(t.bytes, 8);
      }
    }
  }

  std::byte* Posicion(uint64_t e) { return datos_[size_t(e & (kCapacidad - 1)) / sizeof(Bloque)].b; }

  static void Pausa() {
#if defined(__aarch64__)
    __asm__ volatile("yield");
#elif defined(__x86_64__)
    __builtin_ia32_pause();
#endif
  }

  void Despertar() {
    {
      std::lock_guard<std::mutex> cierre(candado_);
      despertar_ = true;
    }
    trabajo_.notify_one();
  }

  void Bucle() {
    uint64_t l = 0;
    for (;;) {
      uint64_t e = escrito_.load(std::memory_order_acquire);
      for (uint32_t i = 0; e == l && i < kGiros; ++i) {
        Pausa();
        e = escrito_.load(std::memory_order_acquire);
      }
      if (e == l) {
        std::unique_lock<std::mutex> cierre(candado_);
        dormido_.store(true, std::memory_order_seq_cst);
        if (escrito_.load(std::memory_order_seq_cst) == l) {
          trabajo_.wait(cierre, [this] { return despertar_; });
        }
        despertar_ = false;
        dormido_.store(false, std::memory_order_seq_cst);
        continue;
      }
      const auto antes = Reloj::now();
      while (l != e) {
        const std::byte* p = Posicion(l);
        const Cabecera& c = *reinterpret_cast<const Cabecera*>(p);
        const size_t bytes = c.bytes;
        if (c.ejecutar) {
          c.ejecutar(p);
        }
        l += bytes;
        leido_.store(l, std::memory_order_release);
      }
      ns_ocupado_.fetch_add(uint64_t(std::chrono::nanoseconds(Reloj::now() - antes).count()), std::memory_order_relaxed);
      leido_.store(l, std::memory_order_seq_cst);
      if (esperando_.load(std::memory_order_seq_cst)) {
        std::lock_guard<std::mutex> cierre(candado_);
        listo_.notify_all();
      }
    }
  }

  std::unique_ptr<Bloque[]> datos_;
  std::thread hilo_;
  std::atomic<std::thread::id> productor_{};
  alignas(64) std::atomic<uint64_t> escrito_{0};
  alignas(64) std::atomic<uint64_t> leido_{0};
  alignas(64) std::atomic<bool> dormido_{false};
  std::atomic<uint32_t> esperando_{0};
  std::mutex candado_;
  std::condition_variable trabajo_;  // for the recorder
  std::condition_variable listo_;    // for whoever waits in Vaciar
  bool despertar_ = false;           // under candado_
  // Report. The plain ones belong to the producer.
  uint64_t entradas_ = 0, llenas_ = 0;
  std::atomic<uint64_t> ns_ocupado_{0}, ns_espera_{0}, esperas_{0}, ajenas_{0};
  Reloj::time_point informe_ = Reloj::now();
};

// Never destroyed: the thread sleeps in it until the process ends.
Cola* g_cola = nullptr;
VulkanDevice::Functions g_real;
VulkanDevice::Functions g_tabla;

template <typename T>
const T* En(const std::byte* p) {
  return reinterpret_cast<const T*>(p);
}
template <typename T>
size_t Salto(uint32_t n) {
  return Redondear(size_t(n) * sizeof(T), 8);
}

// A command with only values: queued as it is.
template <auto Miembro, typename Pfn = std::remove_reference_t<decltype(g_real.*Miembro)>>
struct Simple;
template <auto Miembro, typename... Args>
struct Simple<Miembro, void(VKAPI_PTR*)(Args...)> {
  static VKAPI_ATTR void VKAPI_CALL Llamar(Args... args) {
    g_cola->Meter([=](const std::byte*) { (g_real.*Miembro)(args...); });
  }
};

// A function that must see everything already recorded.
template <auto Miembro, typename Pfn = std::remove_reference_t<decltype(g_real.*Miembro)>>
struct Vaciando;
template <auto Miembro, typename R, typename... Args>
struct Vaciando<Miembro, R(VKAPI_PTR*)(Args...)> {
  static inline std::atomic<uint64_t> veces{0};
  static VKAPI_ATTR R VKAPI_CALL Llamar(Args... args) {
    veces.fetch_add(1, std::memory_order_relaxed);
    g_cola->Vaciar();
    return (g_real.*Miembro)(args...);
  }
};

VKAPI_ATTR VkResult VKAPI_CALL Begin(VkCommandBuffer cmd, const VkCommandBufferBeginInfo* info) {
  g_cola->Productor();
  g_begin_end.fetch_add(1, std::memory_order_relaxed);
  g_cola->Vaciar();
  return g_real.vkBeginCommandBuffer(cmd, info);
}
VKAPI_ATTR VkResult VKAPI_CALL End(VkCommandBuffer cmd) {
  g_begin_end.fetch_add(1, std::memory_order_relaxed);
  g_cola->Vaciar();
  if (g_cola->EsProductor()) {
    g_cola->Informe();
  }
  return g_real.vkEndCommandBuffer(cmd);
}
VKAPI_ATTR void VKAPI_CALL BeginRenderPass(VkCommandBuffer cmd, const VkRenderPassBeginInfo* info, VkSubpassContents c) {
  // No pNext in this renderer (checked in nfsmw_nativo_destinos.cpp and nfsmw_nativo_dibujos.cpp).
  g_cola->Meter(
      [cmd, copia = *info, c](const std::byte* p) {
        VkRenderPassBeginInfo i = copia;
        i.pClearValues = En<VkClearValue>(p);
        g_real.vkCmdBeginRenderPass(cmd, &i, c);
      },
      Lista(info->pClearValues, info->clearValueCount));
}
VKAPI_ATTR void VKAPI_CALL PipelineBarrier(VkCommandBuffer cmd, VkPipelineStageFlags de, VkPipelineStageFlags a,
                                           VkDependencyFlags banderas, uint32_t nm, const VkMemoryBarrier* m, uint32_t nb,
                                           const VkBufferMemoryBarrier* b, uint32_t ni, const VkImageMemoryBarrier* i) {
  g_cola->Meter(
      [=](const std::byte* p) {
        const std::byte* pb = p + Salto<VkMemoryBarrier>(nm);
        g_real.vkCmdPipelineBarrier(cmd, de, a, banderas, nm, En<VkMemoryBarrier>(p), nb, En<VkBufferMemoryBarrier>(pb),
                                    ni, En<VkImageMemoryBarrier>(pb + Salto<VkBufferMemoryBarrier>(nb)));
      },
      Lista(m, nm), Lista(b, nb), Lista(i, ni));
}
VKAPI_ATTR void VKAPI_CALL BindDescriptorSets(VkCommandBuffer cmd, VkPipelineBindPoint punto, VkPipelineLayout layout,
                                              uint32_t primero, uint32_t n, const VkDescriptorSet* sets, uint32_t no,
                                              const uint32_t* offsets) {
  g_cola->Meter(
      [=](const std::byte* p) {
        g_real.vkCmdBindDescriptorSets(cmd, punto, layout, primero, n, En<VkDescriptorSet>(p), no,
                                       En<uint32_t>(p + Salto<VkDescriptorSet>(n)));
      },
      Lista(sets, n), Lista(offsets, no));
}
// vkUpdateDescriptorSets goes through the queue: it then runs after the binds queued before it and before the ones
// queued after it, as without the thread, and the ring does not wait for it (it was half of the ring's waits).
// The lists: the writes, then their image infos, then their buffer infos. An update this cannot copy waits as before.
std::atomic<uint64_t> g_updates_esperados{0};
VKAPI_ATTR void VKAPI_CALL UpdateDescriptorSets(VkDevice device, uint32_t n, const VkWriteDescriptorSet* escrituras,
                                                uint32_t copias, const VkCopyDescriptorSet* pc) {
  constexpr uint32_t kEscrituras = 8, kInfos = 32;
  VkDescriptorImageInfo imagenes[kInfos];
  VkDescriptorBufferInfo buferes[kInfos];
  uint32_t ni = 0, nb = 0;
  bool copiable = copias == 0 && n <= kEscrituras;
  for (uint32_t i = 0; copiable && i < n; ++i) {
    const VkWriteDescriptorSet& e = escrituras[i];
    const bool de_imagen = e.descriptorType <= VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;  // sampler and image types: 0 to 3
    const bool de_bufer = e.descriptorType >= VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER &&
                          e.descriptorType <= VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC;  // 6 to 9
    if (e.pNext || !(de_imagen || de_bufer) || (de_imagen ? ni : nb) + e.descriptorCount > kInfos) {
      copiable = false;
    } else if (de_imagen) {
      std::memcpy(imagenes + ni, e.pImageInfo, e.descriptorCount * sizeof(VkDescriptorImageInfo));
      ni += e.descriptorCount;
    } else {
      std::memcpy(buferes + nb, e.pBufferInfo, e.descriptorCount * sizeof(VkDescriptorBufferInfo));
      nb += e.descriptorCount;
    }
  }
  if (!copiable || !g_cola->EsProductor()) {
    g_updates_esperados.fetch_add(1, std::memory_order_relaxed);
    g_cola->Vaciar();
    g_real.vkUpdateDescriptorSets(device, n, escrituras, copias, pc);
    return;
  }
  g_cola->Meter(
      [device, n, ni](const std::byte* p) {
        VkWriteDescriptorSet w[kEscrituras];
        std::memcpy(w, p, n * sizeof(VkWriteDescriptorSet));
        const VkDescriptorImageInfo* pi = En<VkDescriptorImageInfo>(p + Salto<VkWriteDescriptorSet>(n));
        const VkDescriptorBufferInfo* pb =
            En<VkDescriptorBufferInfo>(p + Salto<VkWriteDescriptorSet>(n) + Salto<VkDescriptorImageInfo>(ni));
        for (uint32_t i = 0; i < n; ++i) {
          if (w[i].descriptorType <= VK_DESCRIPTOR_TYPE_STORAGE_IMAGE) {
            w[i].pImageInfo = pi;
            pi += w[i].descriptorCount;
          } else {
            w[i].pBufferInfo = pb;
            pb += w[i].descriptorCount;
          }
        }
        g_real.vkUpdateDescriptorSets(device, n, w, 0, nullptr);
      },
      Lista(escrituras, n), Lista(imagenes, ni), Lista(buferes, nb));
}
// Queued too: the view goes after the commands that use it, and before its image (vkDestroyImage waits for the queue).
std::atomic<uint64_t> g_vistas_esperadas{0};
VKAPI_ATTR void VKAPI_CALL DestroyImageView(VkDevice device, VkImageView vista, const VkAllocationCallbacks* reserva) {
  if (!g_cola->EsProductor()) {
    g_vistas_esperadas.fetch_add(1, std::memory_order_relaxed);
    g_cola->Vaciar();
    g_real.vkDestroyImageView(device, vista, reserva);
    return;
  }
  g_cola->Meter([=](const std::byte*) { g_real.vkDestroyImageView(device, vista, reserva); });
}
VKAPI_ATTR void VKAPI_CALL BindVertexBuffers(VkCommandBuffer cmd, uint32_t primero, uint32_t n, const VkBuffer* buferes,
                                             const VkDeviceSize* offsets) {
  g_cola->Meter(
      [=](const std::byte* p) {
        g_real.vkCmdBindVertexBuffers(cmd, primero, n, En<VkBuffer>(p), En<VkDeviceSize>(p + Salto<VkBuffer>(n)));
      },
      Lista(buferes, n), Lista(offsets, n));
}
VKAPI_ATTR void VKAPI_CALL PushConstants(VkCommandBuffer cmd, VkPipelineLayout layout, VkShaderStageFlags etapas,
                                         uint32_t offset, uint32_t bytes, const void* valores) {
  g_cola->Meter([=](const std::byte* p) { g_real.vkCmdPushConstants(cmd, layout, etapas, offset, bytes, p); },
                Trozo{valores, bytes});
}
VKAPI_ATTR void VKAPI_CALL SetViewport(VkCommandBuffer cmd, uint32_t primero, uint32_t n, const VkViewport* v) {
  g_cola->Meter([=](const std::byte* p) { g_real.vkCmdSetViewport(cmd, primero, n, En<VkViewport>(p)); }, Lista(v, n));
}
VKAPI_ATTR void VKAPI_CALL SetScissor(VkCommandBuffer cmd, uint32_t primero, uint32_t n, const VkRect2D* r) {
  g_cola->Meter([=](const std::byte* p) { g_real.vkCmdSetScissor(cmd, primero, n, En<VkRect2D>(p)); }, Lista(r, n));
}
VKAPI_ATTR void VKAPI_CALL SetBlendConstants(VkCommandBuffer cmd, const float mezcla[4]) {
  g_cola->Meter([=](const std::byte* p) { g_real.vkCmdSetBlendConstants(cmd, En<float>(p)); }, Lista(mezcla, 4));
}
VKAPI_ATTR void VKAPI_CALL ClearColorImage(VkCommandBuffer cmd, VkImage imagen, VkImageLayout layout,
                                           const VkClearColorValue* color, uint32_t n, const VkImageSubresourceRange* r) {
  g_cola->Meter(
      [=, valor = *color](const std::byte* p) {
        g_real.vkCmdClearColorImage(cmd, imagen, layout, &valor, n, En<VkImageSubresourceRange>(p));
      },
      Lista(r, n));
}
VKAPI_ATTR void VKAPI_CALL CopyBufferToImage(VkCommandBuffer cmd, VkBuffer de, VkImage a, VkImageLayout layout, uint32_t n,
                                             const VkBufferImageCopy* r) {
  g_cola->Meter([=](const std::byte* p) { g_real.vkCmdCopyBufferToImage(cmd, de, a, layout, n, En<VkBufferImageCopy>(p)); },
                Lista(r, n));
}
VKAPI_ATTR void VKAPI_CALL CopyImageToBuffer(VkCommandBuffer cmd, VkImage de, VkImageLayout layout, VkBuffer a, uint32_t n,
                                             const VkBufferImageCopy* r) {
  g_cola->Meter([=](const std::byte* p) { g_real.vkCmdCopyImageToBuffer(cmd, de, layout, a, n, En<VkBufferImageCopy>(p)); },
                Lista(r, n));
}
VKAPI_ATTR void VKAPI_CALL CopyImage(VkCommandBuffer cmd, VkImage de, VkImageLayout lde, VkImage a, VkImageLayout la,
                                     uint32_t n, const VkImageCopy* r) {
  g_cola->Meter([=](const std::byte* p) { g_real.vkCmdCopyImage(cmd, de, lde, a, la, n, En<VkImageCopy>(p)); },
                Lista(r, n));
}
VKAPI_ATTR void VKAPI_CALL BlitImage(VkCommandBuffer cmd, VkImage de, VkImageLayout lde, VkImage a, VkImageLayout la,
                                     uint32_t n, const VkImageBlit* r, VkFilter filtro) {
  g_cola->Meter([=](const std::byte* p) { g_real.vkCmdBlitImage(cmd, de, lde, a, la, n, En<VkImageBlit>(p), filtro); },
                Lista(r, n));
}

// The commands the SDK's table does not have.
struct Extra {
  PFN_vkCmdClearDepthStencilImage vkCmdClearDepthStencilImage;
  PFN_vkCmdSetCullMode vkCmdSetCullMode;
  PFN_vkCmdSetFrontFace vkCmdSetFrontFace;
  PFN_vkCmdSetPrimitiveTopology vkCmdSetPrimitiveTopology;
  PFN_vkCmdSetPrimitiveRestartEnable vkCmdSetPrimitiveRestartEnable;
  PFN_vkCmdSetDepthBiasEnable vkCmdSetDepthBiasEnable;
  PFN_vkCmdSetDepthTestEnable vkCmdSetDepthTestEnable;
  PFN_vkCmdSetDepthWriteEnable vkCmdSetDepthWriteEnable;
  PFN_vkCmdSetDepthCompareOp vkCmdSetDepthCompareOp;
  PFN_vkCmdSetStencilTestEnable vkCmdSetStencilTestEnable;
  PFN_vkCmdSetStencilOp vkCmdSetStencilOp;
  PFN_vkCmdSetColorBlendEnableEXT vkCmdSetColorBlendEnableEXT;
  PFN_vkCmdSetColorBlendEquationEXT vkCmdSetColorBlendEquationEXT;
  PFN_vkCmdSetColorWriteMaskEXT vkCmdSetColorWriteMaskEXT;
} g_extra{};

template <auto Miembro, typename Pfn = std::remove_reference_t<decltype(g_extra.*Miembro)>>
struct SimpleExtra;
template <auto Miembro, typename... Args>
struct SimpleExtra<Miembro, void(VKAPI_PTR*)(Args...)> {
  static VKAPI_ATTR void VKAPI_CALL Llamar(Args... args) {
    g_cola->Meter([=](const std::byte*) { (g_extra.*Miembro)(args...); });
  }
};

VKAPI_ATTR void VKAPI_CALL ClearDepthStencilImage(VkCommandBuffer cmd, VkImage imagen, VkImageLayout layout,
                                                  const VkClearDepthStencilValue* valor, uint32_t n,
                                                  const VkImageSubresourceRange* r) {
  g_cola->Meter(
      [=, v = *valor](const std::byte* p) {
        g_extra.vkCmdClearDepthStencilImage(cmd, imagen, layout, &v, n, En<VkImageSubresourceRange>(p));
      },
      Lista(r, n));
}
VKAPI_ATTR void VKAPI_CALL SetColorBlendEnable(VkCommandBuffer cmd, uint32_t primero, uint32_t n, const VkBool32* v) {
  g_cola->Meter([=](const std::byte* p) { g_extra.vkCmdSetColorBlendEnableEXT(cmd, primero, n, En<VkBool32>(p)); },
                Lista(v, n));
}
VKAPI_ATTR void VKAPI_CALL SetColorBlendEquation(VkCommandBuffer cmd, uint32_t primero, uint32_t n,
                                                 const VkColorBlendEquationEXT* v) {
  g_cola->Meter(
      [=](const std::byte* p) { g_extra.vkCmdSetColorBlendEquationEXT(cmd, primero, n, En<VkColorBlendEquationEXT>(p)); },
      Lista(v, n));
}
VKAPI_ATTR void VKAPI_CALL SetColorWriteMask(VkCommandBuffer cmd, uint32_t primero, uint32_t n,
                                             const VkColorComponentFlags* v) {
  g_cola->Meter(
      [=](const std::byte* p) { g_extra.vkCmdSetColorWriteMaskEXT(cmd, primero, n, En<VkColorComponentFlags>(p)); },
      Lista(v, n));
}

void Preparar(const VulkanDevice* dispositivo) {
  static const bool una_vez = [dispositivo] {
    g_real = dispositivo->functions();
    g_tabla = g_real;
    if (!REXCVAR_GET(fh2_nativo_grabador)) {
      REXLOG_INFO("[fh2 nativo] recorder thread off (fh2_nativo_grabador): the ring records");
      return true;
    }
    Cola* const cola = new Cola;
    if (!cola->Arrancar()) {
      return true;  // the leaked queue has no thread
    }
    g_cola = cola;
    using F = VulkanDevice::Functions;
#define FH2_SIMPLE(nombre) g_tabla.nombre = &Simple<&F::nombre>::Llamar
#define FH2_VACIAR(nombre)                             \
  g_tabla.nombre = &Vaciando<&F::nombre>::Llamar;      \
  g_causas.push_back({#nombre, &Vaciando<&F::nombre>::veces})
    FH2_SIMPLE(vkCmdBindPipeline);
    FH2_SIMPLE(vkCmdBindIndexBuffer);
    FH2_SIMPLE(vkCmdDraw);
    FH2_SIMPLE(vkCmdDrawIndexed);
    FH2_SIMPLE(vkCmdDispatch);
    FH2_SIMPLE(vkCmdEndRenderPass);
    FH2_SIMPLE(vkCmdSetDepthBias);
    FH2_SIMPLE(vkCmdSetStencilCompareMask);
    FH2_SIMPLE(vkCmdSetStencilReference);
    FH2_SIMPLE(vkCmdSetStencilWriteMask);
    FH2_SIMPLE(vkCmdBeginQuery);
    FH2_SIMPLE(vkCmdEndQuery);
    FH2_SIMPLE(vkCmdResetQueryPool);
    FH2_SIMPLE(vkCmdWriteTimestamp);
    g_tabla.vkCmdBeginRenderPass = &BeginRenderPass;
    g_tabla.vkCmdPipelineBarrier = &PipelineBarrier;
    g_tabla.vkCmdBindDescriptorSets = &BindDescriptorSets;
    g_tabla.vkCmdBindVertexBuffers = &BindVertexBuffers;
    g_tabla.vkCmdPushConstants = &PushConstants;
    g_tabla.vkCmdSetViewport = &SetViewport;
    g_tabla.vkCmdSetScissor = &SetScissor;
    g_tabla.vkCmdSetBlendConstants = &SetBlendConstants;
    g_tabla.vkCmdClearColorImage = &ClearColorImage;
    g_tabla.vkCmdCopyBufferToImage = &CopyBufferToImage;
    g_tabla.vkCmdCopyImageToBuffer = &CopyImageToBuffer;
    g_tabla.vkCmdCopyImage = &CopyImage;
    g_tabla.vkCmdBlitImage = &BlitImage;
    // Not used by the renderer. Null, so that a new use fails at once instead of recording out of order.
    g_tabla.vkCmdClearAttachments = nullptr;
    g_tabla.vkCmdCopyBuffer = nullptr;
    g_tabla.vkCmdCopyQueryPoolResults = nullptr;
    g_tabla.vkBeginCommandBuffer = &Begin;
    g_tabla.vkEndCommandBuffer = &End;
    // The driver reads sets and objects while it records.
    FH2_VACIAR(vkResetCommandPool);
    FH2_VACIAR(vkResetDescriptorPool);  // its sets may still be in queued binds
    g_tabla.vkUpdateDescriptorSets = &UpdateDescriptorSets;
    g_causas.push_back({"vkUpdateDescriptorSets (not queued)", &g_updates_esperados});
    FH2_VACIAR(vkDestroyBuffer);
    FH2_VACIAR(vkDestroyDescriptorPool);
    FH2_VACIAR(vkDestroyFramebuffer);
    FH2_VACIAR(vkDestroyImage);
    g_tabla.vkDestroyImageView = &DestroyImageView;
    g_causas.push_back({"vkDestroyImageView (not queued)", &g_vistas_esperadas});
    FH2_VACIAR(vkDestroyPipeline);
    FH2_VACIAR(vkDestroyRenderPass);
#undef FH2_VACIAR
#undef FH2_SIMPLE
    REXLOG_INFO("[fh2 nativo] recorder thread on: the ring queues the Vulkan commands ({} KB queue)", kCapacidad >> 10);
    return true;
  }();
  (void)una_vez;
}

}  // namespace

const VulkanDevice::Functions& Funciones(const VulkanDevice* dispositivo) {
  Preparar(dispositivo);
  return g_tabla;
}

PFN_vkVoidFunction Pedir(const VulkanDevice* dispositivo, const char* nombre) {
  Preparar(dispositivo);
  const PFN_vkVoidFunction real =
      dispositivo->vulkan_instance()->functions().vkGetDeviceProcAddr(dispositivo->device(), nombre);
  if (!real || !g_cola) {
    return real;
  }
  const std::string_view n = nombre;
#define FH2_TABLA(cmd) \
  if (n == #cmd) return reinterpret_cast<PFN_vkVoidFunction>(g_tabla.cmd)
#define FH2_EXTRA(cmd, envoltura)                       \
  if (n == #cmd) {                                      \
    g_extra.cmd = reinterpret_cast<PFN_##cmd>(real);    \
    return reinterpret_cast<PFN_vkVoidFunction>(envoltura); \
  }
#define FH2_EXTRA_SIMPLE(cmd) FH2_EXTRA(cmd, &SimpleExtra<&Extra::cmd>::Llamar)
  FH2_TABLA(vkCmdCopyImage);
  FH2_TABLA(vkCmdBlitImage);
  FH2_TABLA(vkCmdWriteTimestamp);
  FH2_EXTRA(vkCmdClearDepthStencilImage, &ClearDepthStencilImage)
  FH2_EXTRA(vkCmdSetColorBlendEnableEXT, &SetColorBlendEnable)
  FH2_EXTRA(vkCmdSetColorBlendEquationEXT, &SetColorBlendEquation)
  FH2_EXTRA(vkCmdSetColorWriteMaskEXT, &SetColorWriteMask)
  FH2_EXTRA_SIMPLE(vkCmdSetCullMode)
  FH2_EXTRA_SIMPLE(vkCmdSetFrontFace)
  FH2_EXTRA_SIMPLE(vkCmdSetPrimitiveTopology)
  FH2_EXTRA_SIMPLE(vkCmdSetPrimitiveRestartEnable)
  FH2_EXTRA_SIMPLE(vkCmdSetDepthBiasEnable)
  FH2_EXTRA_SIMPLE(vkCmdSetDepthTestEnable)
  FH2_EXTRA_SIMPLE(vkCmdSetDepthWriteEnable)
  FH2_EXTRA_SIMPLE(vkCmdSetDepthCompareOp)
  FH2_EXTRA_SIMPLE(vkCmdSetStencilTestEnable)
  FH2_EXTRA_SIMPLE(vkCmdSetStencilOp)
#undef FH2_EXTRA_SIMPLE
#undef FH2_EXTRA
#undef FH2_TABLA
  REXLOG_ERROR("[fh2 nativo] recorder: {} has no queued version, it is not given to the renderer", nombre);
  return nullptr;
}

}  // namespace nfsmw::nativo::grabador
