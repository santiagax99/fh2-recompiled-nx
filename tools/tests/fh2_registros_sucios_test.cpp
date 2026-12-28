// RegistrosSucios::Marcar against a mark per register. g++ -std=c++20 -Iapp/src/nativo -Iapp/deko3d/renderer
#include "fh2_registros_sucios.h"
#include <cstdio>
#include <random>
using namespace nfsmw::nativo;
int main() {
  std::mt19937 g(1);
  for (int k = 0; k < 1000000; ++k) {
    uint32_t i = 0x1F00 + g() % (0x5000 - 0x1F00), n = 1 + g() % ((k & 7) ? 40 : 3000);
    if (k % 3 == 0) i = 0x47C0 + g() % 0x180;
    RegistrosSucios a; a.constantes.fill(0); a.fetch = a.estado = 0; const uint64_t bu = a.bucles, bo = a.booleanos;
    RegistrosSucios b = a; bool lb = false, lo = false;
    a.Marcar(i, n);
    for (uint32_t r = i; r < i + n; ++r) {
      if (r < 0x4000) b.estado |= fh1::nativo::MascaraEstadoRegistro(r);
      else if (r < 0x4800) b.constantes[(r - 0x4000) / 256] |= 1ull << ((r - 0x4000) / 4 % 64);
      else if (r < 0x48C0) b.fetch |= 1u << (r - 0x4800) / 6;
      else if (r >= 0x4900 && r <= 0x4907) lo = true;
      else if (r >= 0x4908 && r <= 0x4927) lb = true;
    }
    if (!(a.constantes == b.constantes && a.fetch == b.fetch && a.estado == b.estado && (a.bucles != bu) == lb &&
          (a.booleanos != bo) == lo)) { std::printf("DIFF %x+%u\n", i, n); return 1; }
  }
  std::puts("1000000 ranges the same");
}
