// FH2 on the deko3d renderer of FH1-nx (renderer/, GPL-3.0, NOTICE.md). Switch only.
//
// FH2's front end (src/nativo/nfsmw_nativo_sistema.cpp) reads the command ring and calls a DestinosNativos. FH1-nx's
// RenderDk has the same interface in its own namespace, since both come from nfsmw-nx. The class here sits between
// them: it changes the types and finds each shader of FH2's library in the deko3d one.

#pragma once

#include <memory>

#include "nfsmw_nativo_destinos.h"

namespace rex::ui {
class GraphicsProvider;
}

namespace fh2::dk {

// The deko3d device with its presenter. nullptr never: a deko3d failure ends the process with a log line.
std::unique_ptr<rex::ui::GraphicsProvider> CrearProveedor();

// `proveedor`: what CrearProveedor returned. nullptr, with a log line, if the shader files are missing or damaged
// (deko3d_glsl.bin next to the NRO, and the library of fh2_dk_library.h).
std::unique_ptr<nfsmw::nativo::DestinosNativos> CrearDestinos(rex::ui::GraphicsProvider* proveedor,
                                                              rex::memory::Memory* memoria);

}  // namespace fh2::dk
