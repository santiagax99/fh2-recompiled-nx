#!/usr/bin/env python3
"""Makes the game files for the Switch port from your own copy of Forza Horizon 2 (Xbox 360).

    python3 tools/switch/prepare_game.py SOURCE OUT [--no-sound] [--shaders] [--any-edition]

SOURCE is your disc image (.iso) or a folder with its extracted files. OUT must be a new or empty folder. The tool only
reads SOURCE, and it sends nothing over the network. It writes:

    OUT/fh2/game_root/         the files of the disc
    OUT/fh2/overrides/         the XMA sound banks as PCM: the console decodes no XMA while you drive
    OUT/fh2/fh2_shaders.nfsp   only with --shaders: the shader library of the Linux and Android versions

Copy OUT/fh2 into sdmc:/switch/. The result is made from the game's data: never share it.

The files and the sound need Python 3.8+, and ffmpeg with the xma2 decoder. The Switch program does not read the shader
library. Developers need the step, because it also leaves the shader containers for tools/deko3d/shader_package.sh. It
needs Linux x86-64 and a checkout of this repository with the third-party sources, gcc, and the "rexglue" program built
from sdk/ (docs/game-files.md). tools/xenos/biblioteca.sh downloads the shader compiler.
"""
import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

# SHA-256 of default.xex. The program holds code made from one edition, so it must run with the files of that edition.
EDITIONS = {
    "516b04d7c69313cc581062e44030af3636f689e7f09eed1a709e4319f031feb7": "USA, version 0.0.0.12, media ID 7C7779D1",
    "dbbe28a8023b1a39dd9adbbc3cf38ec0d5dc26d85aeef056a6005ad17bbbd684": "version 0.0.0.6, media ID 15E4FA3D",
}

# Shaders of the Xbox 360 Direct3D library: loose microcode in the program image, without a container that
# extrair_contenedores.py could find. (type, name hash of the native renderer, words, SHA-256 of the bytes)
# A fifth one, v_7DF2D08F4E839FB6_54, is put together while the game runs. Only a dump has it (SUELTOS).
D3D_SHADERS = [
    ("p", "D40DC7FFE00E211A", 9, "9d4a64e81064abb794c5cba3642feda86a5a1e6b75a13cd4c4d7917bea83e01e"),
    ("v", "1436E54461367985", 15, "941eb396cbd1be7c135acf5b1459237d2fe341bdbe07d974f45a84815365609c"),
    ("v", "6D38CFA50AA12E5F", 27, "abfec28e9858fd1b9b27afd527f08421c38f288e9333cc7fc10d6391ac190fa9"),
    ("v", "E35EA97ADB2AB935", 24, "a5ffccb2a2cdccd0093b55f9051330166881a987052e76249b4841ee7170c608"),
]


def fail(message):
    sys.exit("ERROR: " + message)


# ---- Sound: FMOD FSB4 banks, XMA to 16 bit PCM ----

XMA_MODES = 0x1000000 | 0x100000
PCM16, SIGNED, MONO, STEREO = 0x10, 0x100, 0x20, 0x40
BIG_ENDIAN, SHORT_HEADERS, PADDED_FLAGS = 0x08, 0x02, 0x20 | 0x40  # bank flags
SAMPLE = struct.Struct("<H30sIIIIIi")  # header size, name, samples, bytes, loop start, loop end, mode, rate


def decode_xma(data, rate, channels, samples):
    """XMA2 packets -> big endian 16 bit PCM, through a RIFF header that ffmpeg understands."""
    blocks = (len(data) + 65535) // 65536
    ext = struct.pack("<HIIIIIIIBBH", 1, 3 if channels == 2 else 4, samples, 65536, 0, samples, 0, 0, 0, 4, blocks)
    fmt = struct.pack("<HHIIHHH", 0x166, channels, rate, 0, 2048, 16, len(ext)) + ext
    riff = b"WAVEfmt " + struct.pack("<I", len(fmt)) + fmt + b"data" + struct.pack("<I", len(data)) + data
    return subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", "pipe:0", "-f", "s16be", "pipe:1"],
                          input=b"RIFF" + struct.pack("<I", len(riff)) + riff, capture_output=True)


def bank_to_pcm(bank, source):
    """One FSB4 bank -> the same bank in PCM, or None if it holds no XMA (the music and most voices are MPEG)."""
    if bank[:4] != b"FSB4":
        raise ValueError(f"{source}: not an FSB4 bank")
    count, headers_size, _, version, flags = struct.unpack_from("<5I", bank, 4)
    if flags & SHORT_HEADERS:
        raise ValueError(f"{source}: short sample headers are not supported")
    at, data_at, headers, data, converted = 48, 48 + headers_size, b"", [], 0
    for _ in range(count):
        size, name, samples, length, loop_start, loop_end, mode, rate = SAMPLE.unpack_from(bank, at)
        channels, = struct.unpack_from("<H", bank, at + 62)
        if mode & XMA_MODES:
            result = decode_xma(bank[data_at:data_at + length], rate, channels, samples)
            # ffmpeg can note a timestamp of its raw output. The sample count is the real check.
            if len(result.stdout) != samples * 2 * channels:
                raise ValueError(f"{source}: {name.rstrip(bytes(1)).decode()}: {len(result.stdout) // (2 * channels)} of "
                                 f"{samples} samples decoded. {result.stderr.decode(errors='replace').strip()[:200]}")
            pcm = result.stdout + bytes(-len(result.stdout) % 32)
            mode = mode & ~XMA_MODES | PCM16 | SIGNED | (STEREO if channels == 2 else MONO)
            # The PCM header is the first 80 bytes. An XMA header has a seek table after them.
            headers += SAMPLE.pack(80, name, samples, len(pcm), loop_start, loop_end, mode, rate) + bank[at + 56:at + 80]
            data.append(pcm)
            converted += 1
        at += size
        data_at += length
    if not converted:
        return None
    if converted != count:
        raise ValueError(f"{source}: XMA and other formats in one bank are not supported")
    headers += bytes(-(48 + len(headers)) % 32)
    data = b"".join(data)
    return struct.pack("<4s5I", b"FSB4", count, len(headers), len(data), version, flags & ~PADDED_FLAGS | BIG_ENDIAN) \
        + bank[24:48] + headers + data


def convert_sound(game, overrides):
    banks = [os.path.join(d, f) for d, _, files in os.walk(os.path.join(game, "media", "audio"))
             for f in files if f.lower().endswith(".fsb")]

    def job(source):
        with open(source, "rb") as f:
            bank = f.read()
        pcm = bank_to_pcm(bank, source)
        if pcm is None:
            return 0, 0
        target = os.path.join(overrides, os.path.relpath(source, game))
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with open(target, "wb") as f:
            f.write(pcm)
        return len(bank), len(pcm)

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        sizes = [s for s in pool.map(job, sorted(banks)) if s[1]]
    print(f"{len(sizes)} banks converted, {len(banks) - len(sizes)} without XMA left as they are, "
          f"{sum(s[0] for s in sizes) / 1e6:.0f} MB -> {sum(s[1] for s in sizes) / 1e6:.0f} MB")


# ---- Shaders ----

def find_d3d_shaders(image, folder):
    """Writes the D3D library's shaders of the program image as d3d_internos.py expects them."""
    os.makedirs(folder)
    found = 0
    for kind, name, words, sha in D3D_SHADERS:
        size = words * 4
        for at in range(0, 1 << 22, 4):  # they are at 0xD3xxx in version 0.0.0.6
            if hashlib.sha256(image[at:at + size]).hexdigest() == sha:
                with open(os.path.join(folder, f"{kind}_{name}_{words}.bin"), "wb") as f:
                    f.write(image[at:at + size])
                found += 1
                break
    print(f"{found} of {len(D3D_SHADERS)} Direct3D library shaders found in the program")


def make_shaders(game, target, rexglue):
    work = tempfile.mkdtemp(prefix="shaders-", dir=os.path.dirname(target))
    try:
        image = os.path.join(work, "image")
        for name in ("default.xex", "XMediaFacade_default.xex"):
            xex = os.path.join(game, name)
            # This command reads a XEX for its achievements. Only the image that the option writes matters here, so
            # the message about a module without achievements is not an error.
            subprocess.run([rexglue, "init", "--project-name", "fh2", "--project-root", work, "--xex-path", xex,
                            "achievements", xex, os.path.join(work, "unused"), "--xex_despejar_imagem=" + image],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=work)
        main_image = image + ".82000000"
        if not os.path.exists(main_image) or not os.path.exists(image + ".88000000"):
            fail(f"{rexglue} did not write the program images")
        loose = os.environ.get("SUELTOS")  # a dump of --fh2_nativo_volcar_sueltos, if you have one
        if not loose:
            loose = os.path.join(work, "loose")
            with open(main_image, "rb") as f:
                find_d3d_shaders(f.read(), loose)
        subprocess.run(["bash", os.path.join(REPO, "tools", "xenos", "biblioteca.sh")], check=True,
                       env={**os.environ, "JOGO": game, "IMAGEM": image, "SUELTOS": loose})
        shutil.copyfile(os.path.join(REPO, "app", "out", "shaders_fh2", "fh2_shaders.nfsp"), target)
    finally:
        shutil.rmtree(work)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("source")
    parser.add_argument("out")
    parser.add_argument("--no-sound", action="store_true", help="do not convert the sound banks")
    parser.add_argument("--shaders", action="store_true", help="also build the shader library (for developers)")
    parser.add_argument("--any-edition", action="store_true", help="go on with a default.xex that is not in the list")
    parser.add_argument("--rexglue", default=os.path.join(REPO, "sdk", "out", "linux-amd64", "rexglue"))
    args = parser.parse_args()
    source, out = os.path.abspath(args.source), os.path.join(os.path.abspath(args.out), "fh2")
    game = os.path.join(out, "game_root")

    # Everything that can be missing is checked before the long steps.
    if os.path.isdir(args.out) and os.listdir(args.out):
        fail(f"{args.out} is not empty")
    if not os.path.exists(source):
        fail(f"{source} does not exist")
    if os.path.commonpath([source, out]) == source:
        fail("OUT must be outside SOURCE")
    if not args.no_sound and not shutil.which("ffmpeg"):
        fail("ffmpeg is not installed (or use --no-sound)")
    if args.shaders and not os.access(args.rexglue, os.X_OK):
        fail(f"{args.rexglue} does not exist: build it (docs/game-files.md), or leave out --shaders")
    os.makedirs(out, exist_ok=True)

    start = time.time()

    def step(text):
        print(f"[{time.time() - start:.0f} s] {text}", flush=True)

    step("Game files")
    if os.path.isdir(source):
        shutil.copytree(source, game)
    else:
        subprocess.run([sys.executable, os.path.join(REPO, "tools", "fase1_extraer.py"), source, "-o", game], check=True)
    xex = os.path.join(game, "default.xex")
    if not os.path.isfile(xex):
        fail("there is no default.xex in SOURCE")
    with open(xex, "rb") as f:
        sha = hashlib.sha256(f.read()).hexdigest()
    if sha not in EDITIONS and not args.any_edition:
        fail(f"default.xex is not of a known edition (SHA-256 {sha}). See docs/game-files.md.")
    step(f"Edition: {EDITIONS.get(sha, 'unknown, ' + sha)}")

    if not args.no_sound:
        step("Sound banks")
        convert_sound(game, os.path.join(out, "overrides"))
    if args.shaders:
        step("Shaders")
        make_shaders(game, os.path.join(out, "fh2_shaders.nfsp"), os.path.abspath(args.rexglue))
    step(f"Done. Copy {out} into sdmc:/switch/")


if __name__ == "__main__":
    main()
