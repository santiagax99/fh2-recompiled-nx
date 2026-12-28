// Forza Horizon 2's hooks for the native renderer (src/nativo, built with FH2_RECOMP). Addresses:
// docs/renderizador_nativo.md.
//
// - The shader constructors tell the renderer which library container each D3D shader object comes from.
#include <cstdint>
#include <string>

#include <fmt/format.h>

#include <rex/hook.h>
#include <rex/logging.h>

#include "nfsmw_nativo_ganchos.h"

#include "nfsmw_microcodigo_versiones.h"

namespace nativo = nfsmw::nativo;
namespace microcodigo = nfsmw::nativo::microcodigo;

namespace {

// Where the microcode of a shader object is, as sub_82421A50 (the only writer of IM_LOAD packets) works it out. A VS
// has a second variant if bit 5 of [+872] is set.
uint32_t MicrocodigoVs(const uint8_t* base, uint32_t objeto, uint32_t variante) {
  const uint32_t tabla = objeto + microcodigo::LeerInvitado32(base, objeto + 896 + variante * 8);
  return microcodigo::LeerInvitado32(base, objeto + 32) + microcodigo::LeerInvitado32(base, tabla + 872);
}
uint32_t MicrocodigoPs(const uint8_t* base, uint32_t objeto) {
  const uint32_t tabla = objeto + microcodigo::LeerInvitado32(base, objeto + 64);
  return microcodigo::LeerInvitado32(base, objeto + 24) + microcodigo::LeerInvitado32(base, tabla + 40);
}
uint32_t RanuraDe(uint32_t direccion) { return microcodigo::RanuraDe(microcodigo::Fisica(direccion) & ~uint32_t(3)); }

// The microcode of a new shader may be where that of a freed one was: the ring has to read it again.
void AvisarCreacion(uint32_t direccion) {
  const uint32_t ranura = RanuraDe(direccion);
  microcodigo::EmpezarEscritura(ranura);
  microcodigo::Contar(microcodigo::g_creaciones);
  microcodigo::TerminarEscritura(ranura);
}

}  // namespace

// CreatePixelShader / CreateVertexShader (r3 = 2008 container, return the object in r3).
REX_EXTERN(__imp__sub_82B70280);
REX_HOOK_RAW(sub_82B70280) {
  const auto* entrada = nativo::ganchos_detalle::IdentificarCreacion(base, ctx.r3.u32, false);
  __imp__sub_82B70280(ctx, base);
  nativo::ganchos_detalle::RecordarCreacion(ctx.r3.u32, entrada, false);
  if (const uint32_t objeto = ctx.r3.u32) {
    AvisarCreacion(MicrocodigoPs(base, objeto));
  }
}

REX_EXTERN(__imp__sub_82B70468);
REX_HOOK_RAW(sub_82B70468) {
  const auto* entrada = nativo::ganchos_detalle::IdentificarCreacion(base, ctx.r3.u32, true);
  const uint32_t contenedor = ctx.r3.u32;
  __imp__sub_82B70468(ctx, base);
  nativo::ganchos_detalle::RecordarCreacion(ctx.r3.u32, entrada, true);
  if (const uint32_t objeto = ctx.r3.u32) {
    AvisarCreacion(MicrocodigoVs(base, objeto, 0));
    if (microcodigo::LeerInvitado32(base, objeto + 872) & 0x20) {
      AvisarCreacion(MicrocodigoVs(base, objeto, 1));
    }
  }
  // Diagnostics: the object's first words (where its microcode lives).
  static int avisos = 0;
  if (avisos < 12 && ctx.r3.u32) {
    ++avisos;
    const auto* w = reinterpret_cast<const uint32_t*>(base + ctx.r3.u32);
    REXLOG_INFO("[fh2 nativo] VS {:08X} (contenedor {:08X}): {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} {:08X} "
                "{:08X} {:08X}", ctx.r3.u32, contenedor, __builtin_bswap32(w[0]), __builtin_bswap32(w[1]),
                __builtin_bswap32(w[2]), __builtin_bswap32(w[3]), __builtin_bswap32(w[4]), __builtin_bswap32(w[5]),
                __builtin_bswap32(w[6]), __builtin_bswap32(w[7]), __builtin_bswap32(w[8]), __builtin_bswap32(w[9]));
  }
}

// The vertex fetch patcher (sub_8241ACA0: r3 = VS object, r4 = destination, r7 = variant; the object keeps its
// patched variants 416 bytes apart, as in NFS Carbon). Each copy it writes is reported, so the ring can tell which
// VS an IM_LOAD of that copy is (Fh2VsPorDireccion).
// It has two callers: sub_8241EB38 patches the microcode in place, sub_8241D058 a copy in the command buffer, which no
// IM_LOAD reads.
REX_EXTERN(__imp__sub_8241ACA0);
REX_HOOK_RAW(sub_8241ACA0) {
  const uint32_t objeto = ctx.r3.u32, destino = ctx.r4.u32;
  if (destino == MicrocodigoVs(base, objeto, ctx.r7.u32)) {
    const uint32_t ranura = RanuraDe(destino);
    microcodigo::EmpezarEscritura(ranura);
    __imp__sub_8241ACA0(ctx, base);
    microcodigo::Contar(microcodigo::g_parches_en_su_sitio);
    microcodigo::TerminarEscritura(ranura);
  } else {
    __imp__sub_8241ACA0(ctx, base);
    microcodigo::Contar(microcodigo::g_parches_en_copia);
  }
  nativo::Fh2AnotarParcheVs(objeto, destino);
}

// Diagnostics: the words of a bound VS object that look like physical pointers (where its patched variants live).
REX_EXTERN(__imp__sub_8245B370);
REX_HOOK_RAW(sub_8245B370) {
  static int avisos = 0;
  const uint32_t objeto = ctx.r4.u32;
  if (objeto && avisos < 6) {
    ++avisos;
    std::string texto;
    const auto* w = reinterpret_cast<const uint32_t*>(base + objeto);
    for (uint32_t i = 0; i < 300; ++i) {
      const uint32_t v = __builtin_bswap32(w[i]);
      if ((v >= 0xA0000000u && v < 0xC0000000u) || (v >= 0x10000000u && v < 0x20000000u)) {
        texto += fmt::format(" +{}={:08X}", i * 4, v);
      }
    }
    REXLOG_INFO("[fh2 nativo] SetVertexShader {:08X}:{}", objeto, texto);
  }
  __imp__sub_8245B370(ctx, base);
}
