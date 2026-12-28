// FH2: which guest GPU registers changed since the deko3d renderer last looked (PeticionDibujo::sucios). With it the
// renderer keeps the targets, the blend and depth state, the texture slots and the constants of the last draw and
// works out only what changed. Without it every draw works out all of them. FH1-nx keeps the same marks in
// Deko3dCommandProcessor::Tocar.
//
// A mark too many costs time. A missing one draws with old state: every write to the register mirror needs a Marcar.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "fh1_dk_estado_sucio.h"

namespace nfsmw::nativo {

struct RegistrosSucios {
  std::array<uint64_t, 8> constantes{};  // one bit per vec4 of 0x4000-0x47FF
  uint32_t fetch = 0;                    // one bit per fetch constant, 0x4800 + slot * 6
  uint32_t estado = 0;                   // kEstadoSucio* groups of 0x2000-0x23FF
  uint64_t bucles = 1;                   // changes with the loop constants, 0x4908-0x4927; 0 would mean "always read"
  uint64_t booleanos = 1;                // changes with the bool constants, 0x4900-0x4907

  RegistrosSucios() { Todo(); }

  void Todo() {
    constantes.fill(~uint64_t(0));
    fetch = ~uint32_t(0);
    estado = fh1::nativo::kEstadoSucioTodo;
    ++bucles;
    ++booleanos;
  }

  // Registers [indice, indice + n), n > 0, were written.
  void Marcar(uint32_t indice, uint32_t n) {
    const uint32_t ultimo = indice + n - 1;
    if (indice < 0x4000) {
      // No write for the other registers: the game's thread writes some of them (GuardarRegistro).
      if (const uint32_t grupos = fh1::nativo::MascaraEstadoRango(indice, ultimo)) {
        estado |= grupos;
      }
      if (ultimo < 0x4000) {
        return;
      }
    }
    if (indice < 0x4800) {
      const uint32_t desde = (std::max<uint32_t>(indice, 0x4000) - 0x4000) >> 2;
      const uint32_t hasta = (std::min<uint32_t>(ultimo, 0x47FF) - 0x4000) >> 2;
      for (uint32_t palabra = desde >> 6; palabra <= hasta >> 6; ++palabra) {
        const uint32_t bajo = palabra == desde >> 6 ? desde & 63 : 0;
        const uint32_t alto = palabra == hasta >> 6 ? hasta & 63 : 63;
        constantes[palabra] |= (~uint64_t(0) >> (63 - alto)) & (~uint64_t(0) << bajo);
      }
    }
    if (indice < 0x48C0 && ultimo >= 0x4800) {
      const uint32_t desde = (std::max<uint32_t>(indice, 0x4800) - 0x4800) / 6;
      const uint32_t hasta = (std::min<uint32_t>(ultimo, 0x48BF) - 0x4800) / 6;
      fetch |= (~uint32_t(0) >> (31 - hasta)) & (~uint32_t(0) << desde);
    }
    if (indice <= 0x4907 && ultimo >= 0x4900) {
      ++booleanos;
    }
    if (indice <= 0x4927 && ultimo >= 0x4908) {
      ++bucles;
    }
  }
};

}  // namespace nfsmw::nativo
