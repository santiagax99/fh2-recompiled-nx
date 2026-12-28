// FH1-nx, from nfsmw-nx (StevensND): WMV movies decoded natively with FFmpeg (see fh1_video_wmv3.h)
//
// ASF container (the minimum for these files)
//  - Header: child objects with GUID and size. File properties (packet size and packet count), the
//    properties of each stream (the video one carries a BITMAPINFOHEADER with the width, the height
//    and the 4 WMV3 sequence bytes after it) and the data object, whose packets start 50 bytes later.
// Without B frames, each compressed frame yields one output frame in the same order.
// FH2: only the header is read here. FH1-nx's diagnostic reader of the whole file is left out.

#include "fh1_video_wmv3.h"

#include <algorithm>
#include <cstring>
#include <span>

#include <rex/filesystem.h>
#include <rex/filesystem/entry.h>
#include <rex/filesystem/file.h>
#include <rex/filesystem/vfs.h>
#include <rex/logging.h>
#include <rex/system/kernel_state.h>

extern "C" {
#include "libavcodec/avcodec.h"
}

namespace fh1::video_wmv3 {
namespace {

constexpr uint8_t kGuidCabecera[16] = {0x30, 0x26, 0xB2, 0x75, 0x8E, 0x66, 0xCF, 0x11,
                                       0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C};
constexpr uint8_t kGuidFichero[16] = {0xA1, 0xDC, 0xAB, 0x8C, 0x47, 0xA9, 0xCF, 0x11,
                                      0x8E, 0xE4, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65};
constexpr uint8_t kGuidFlujo[16] = {0x91, 0x07, 0xDC, 0xB7, 0xB7, 0xA9, 0xCF, 0x11,
                                    0x8E, 0xE6, 0x00, 0xC0, 0x0C, 0x20, 0x53, 0x65};
constexpr uint8_t kGuidVideo[16] = {0xC0, 0xEF, 0x19, 0xBC, 0x4D, 0x5B, 0xCF, 0x11,
                                    0xA8, 0xFD, 0x00, 0x80, 0x5F, 0x5C, 0x44, 0x2B};
constexpr uint8_t kGuidDatos[16] = {0x36, 0x26, 0xB2, 0x75, 0x8E, 0x66, 0xCF, 0x11,
                                    0xA6, 0xD9, 0x00, 0xAA, 0x00, 0x62, 0xCE, 0x6C};
constexpr size_t kMaxCabecera = 512 * 1024;

uint16_t Le16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t Le32(const uint8_t* p) { return uint32_t(p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24)); }
uint64_t Le64(const uint8_t* p) { return uint64_t(Le32(p)) | (uint64_t(Le32(p + 4)) << 32); }

// File opened through the SDK's VFS (folder or ISO).
struct FicheroVfs {
  rex::filesystem::File* f = nullptr;
  uint64_t tamano = 0;

  ~FicheroVfs() {
    if (f) {
      f->Destroy();
    }
  }

  bool Abrir(const std::string& ruta) {
    rex::filesystem::FileAction accion;
    const auto estado = REX_KERNEL_FS()->OpenFile(nullptr, ruta, rex::filesystem::FileDisposition::kOpen,
                                                  rex::filesystem::FileAccess::kGenericRead, false, true, &f,
                                                  &accion);
    if (estado != 0 || !f) {
      REXLOG_WARN("[video] WMV3 nativo: no se puede abrir '{}' ({:08X})", ruta, uint32_t(estado));
      f = nullptr;
      return false;
    }
    tamano = f->entry()->size();
    return true;
  }

  bool Leer(uint64_t desplazamiento, uint8_t* destino, size_t bytes) {
    size_t leidos = 0;
    const auto estado = f->ReadSync(std::span<uint8_t>(destino, bytes), size_t(desplazamiento), &leidos);
    return estado == 0 && leidos == bytes;
  }
};

struct Contenedor {
  InfoWmv info;
  uint64_t inicio_datos = 0;
  uint64_t paquetes = 0;
  uint32_t tamano_paquete = 0;
  uint32_t flujo_video = 0;
};

bool LeerCabecera(FicheroVfs& fichero, const std::string& ruta, Contenedor& c) {
  std::vector<uint8_t> cabecera(size_t(std::min<uint64_t>(fichero.tamano, kMaxCabecera)));
  if (cabecera.size() < 128 || !fichero.Leer(0, cabecera.data(), cabecera.size()) ||
      std::memcmp(cabecera.data(), kGuidCabecera, 16) != 0) {
    REXLOG_WARN("[video] WMV3 nativo: '{}' no empieza por una cabecera ASF", ruta);
    return false;
  }
  const uint64_t tam_cabecera = Le64(&cabecera[16]);
  size_t p = 30;
  bool video = false;
  while (p + 24 <= cabecera.size() && p < tam_cabecera) {
    const uint8_t* o = &cabecera[p];
    const uint64_t tam = Le64(o + 16);
    if (tam < 24 || p + tam > cabecera.size()) {
      break;
    }
    if (std::memcmp(o, kGuidFichero, 16) == 0 && tam >= 104) {
      c.paquetes = Le64(o + 56);
      c.tamano_paquete = Le32(o + 92);
    } else if (std::memcmp(o, kGuidFlujo, 16) == 0 && tam >= 78 + 11 + 40 && !video &&
               std::memcmp(o + 24, kGuidVideo, 16) == 0) {
      c.flujo_video = Le16(o + 72) & 0x7F;
      const uint8_t* bmi = o + 78 + 11;
      const uint32_t tam_bmi = Le32(bmi);
      c.info.ancho = int(Le32(bmi + 4));
      c.info.alto = std::abs(int(Le32(bmi + 8)));
      if (tam_bmi > 40 && 78 + 11 + uint64_t(tam_bmi) <= tam) {
        c.info.secuencia.assign(bmi + 40, bmi + tam_bmi);
      }
      video = std::memcmp(bmi + 16, "WMV3", 4) == 0;
    }
    p += size_t(tam);
  }
  if (!video || !c.tamano_paquete || !c.info.ancho || !c.info.alto) {
    REXLOG_WARN("[video] WMV3 nativo: '{}' sin flujo WMV3 utilizable (paquete {}, {}x{})", ruta, c.tamano_paquete,
                c.info.ancho, c.info.alto);
    return false;
  }
  // The data object comes right after the header; its packets start 50 bytes later.
  std::vector<uint8_t> datos(50);
  if (!fichero.Leer(tam_cabecera, datos.data(), datos.size()) || std::memcmp(datos.data(), kGuidDatos, 16) != 0) {
    REXLOG_WARN("[video] WMV3 nativo: '{}' sin objeto de datos detras de la cabecera", ruta);
    return false;
  }
  c.inicio_datos = tam_cabecera + 50;
  return true;
}

}  // namespace

bool LeerInfoWmv(const std::string& ruta, InfoWmv& info) {
  FicheroVfs fichero;
  Contenedor c;
  if (!fichero.Abrir(ruta) || !LeerCabecera(fichero, ruta, c)) {
    return false;
  }
  info = std::move(c.info);
  return true;
}

// --- DescodificadorWmv3 ------------------------------------------------------------------------------------

struct DescodificadorWmv3::Estado {
  AVCodecContext* codec = nullptr;
  AVPacket* pkt = nullptr;
  AVFrame* frame = nullptr;

  ~Estado() {
    if (frame) {
      av_frame_free(&frame);
    }
    if (pkt) {
      av_packet_free(&pkt);
    }
    if (codec) {
      avcodec_free_context(&codec);
    }
  }
};

DescodificadorWmv3::DescodificadorWmv3() : e_(std::make_unique<Estado>()) {}
DescodificadorWmv3::~DescodificadorWmv3() = default;

bool DescodificadorWmv3::Abrir(const InfoWmv& info) {
  const AVCodec* wmv3 = avcodec_find_decoder(AV_CODEC_ID_WMV3);
  if (!wmv3) {
    REXLOG_ERROR("[video] WMV3 nativo: FFmpeg sin descodificador WMV3");
    return false;
  }
  e_ = std::make_unique<Estado>();
  e_->codec = avcodec_alloc_context3(wmv3);
  e_->codec->width = e_->codec->coded_width = info.ancho;
  e_->codec->height = e_->codec->coded_height = info.alto;
  e_->codec->thread_count = 1;
  // Each frame comes out of the call that decodes it, without reordering. With B frames FFmpeg would otherwise
  // return the previous anchor (one frame late), and the game expects the picture of what it just asked for.
  // Without B frames nothing changes: FFmpeg's VC-1 decoder already has no delay (vc1dec.c, low_delay).
  e_->codec->flags |= AV_CODEC_FLAG_LOW_DELAY;
  if (!info.secuencia.empty()) {
    e_->codec->extradata =
        static_cast<uint8_t*>(av_mallocz(info.secuencia.size() + AV_INPUT_BUFFER_PADDING_SIZE));
    std::memcpy(e_->codec->extradata, info.secuencia.data(), info.secuencia.size());
    e_->codec->extradata_size = int(info.secuencia.size());
  }
  if (avcodec_open2(e_->codec, wmv3, nullptr) < 0) {
    REXLOG_ERROR("[video] WMV3 nativo: avcodec_open2 fallo ({}x{})", info.ancho, info.alto);
    e_ = std::make_unique<Estado>();
    return false;
  }
  // With B frames, vc1dec.c computes low_delay again at the first frame from has_b_frames (1 when the sequence
  // allows B frames), and the first I frame did not come out (EAGAIN): the video had no picture until the next I
  // frame, 4 s later. With has_b_frames at 0, low_delay stays at 1 from the first frame.
  e_->codec->has_b_frames = 0;
  e_->pkt = av_packet_alloc();
  e_->frame = av_frame_alloc();
  ancho_ = info.ancho;
  alto_ = info.alto;
  fotogramas_ = 0;
  return true;
}

bool DescodificadorWmv3::Descodificar(const uint8_t* datos, size_t bytes, bool clave, Fotograma& salida) {
  if (!e_->codec || !bytes) {
    return false;
  }
  av_packet_unref(e_->pkt);
  if (av_new_packet(e_->pkt, int(bytes)) < 0) {
    return false;
  }
  std::memcpy(e_->pkt->data, datos, bytes);
  e_->pkt->flags = clave ? AV_PKT_FLAG_KEY : 0;
  int r = avcodec_send_packet(e_->codec, e_->pkt);
  if (r < 0) {
    REXLOG_WARN("[video] WMV3 nativo: avcodec_send_packet {} en el fotograma {} ({} bytes)", r, fotogramas_, bytes);
    return false;
  }
  r = avcodec_receive_frame(e_->codec, e_->frame);
  if (r < 0) {
    REXLOG_WARN("[video] WMV3 nativo: avcodec_receive_frame {} en el fotograma {} ({} bytes)", r, fotogramas_,
                bytes);
    return false;
  }
  for (int i = 0; i < 3; ++i) {
    salida.planos[i] = e_->frame->data[i];
    salida.pasos[i] = e_->frame->linesize[i];
  }
  salida.ancho = e_->frame->width;
  salida.alto = e_->frame->height;
  salida.clave = clave;
  salida.bytes = uint32_t(bytes);
  ++fotogramas_;
  return true;
}

}  // namespace fh1::video_wmv3
