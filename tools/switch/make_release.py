#!/usr/bin/env python3
"""Packs a built NRO into app/out/release/fh2-recompiled-nx-<version>.zip, to extract into sdmc:/switch/.

    python3 tools/switch/make_release.py [--nro app/out/switch/fh2.nro] [--out app/out/release] [--shaders FOLDER]

The zip holds the files of CONTENTS below. --shaders also adds the two translated shader files of a folder that
tools/deko3d/shader_package.sh made, and never the original shaders. Those two are made from the game: decide if you want
to publish them. Run it in the tree that built the NRO, after the steps in docs/switch.md ("Make a release"). It publishes
nothing.
"""
import argparse
import hashlib
import os
import struct
import sys
import zipfile

from prepare_game import EDITIONS, REPO, fail

CONTENTS = {
    "fh2/fh2.toml": "config/switch/fh2.toml",
    "fh2/LICENSE.txt": "LICENSE",
    "fh2/THIRD_PARTY_NOTICES.md": "THIRD_PARTY_NOTICES.md",
    # FH1-nx's additional terms ask for these two in every copy.
    "fh2/licenses/FH1-nx/NOTICE.md": "app/deko3d/NOTICE.md",
    "fh2/licenses/FH1-nx/README.md": "app/deko3d/README.md",
    "fh2/licenses/pinyon-shift.txt": "app/src/menu/ui/hostui/LICENSE",
    "fh2/licenses/uam.txt": "app/deko3d/thirdparty/uam/LICENSE",
    "fh2/licenses/lsfg-deko3d.txt": "app/deko3d/thirdparty/lsfg-deko3d/LICENSE",
    "fh2/licenses/smaa.txt": "app/deko3d/thirdparty/smaa/LICENSE.txt",
    "fh2/licenses/rexglue-sdk.txt": "sdk/LICENSE",
    # The libraries of the SDK (tools/fetch_thirdparty.py).
    **{f"fh2/licenses/{path.split('/')[0]}.txt": f"sdk/thirdparty/{path}" for path in (
        "FFmpeg/COPYING.LGPLv2.1", "aes_128/LICENSE", "cli11/LICENSE", "fmt/LICENSE", "glslang/LICENSE.txt",
        "imgui/LICENSE.txt", "libmspack/libmspack/COPYING.LIB", "o1heap/LICENSE", "simde/COPYING", "spdlog/LICENSE",
        "spirv-headers/LICENSE", "spirv-tools/LICENSE", "tomlplusplus/LICENSE", "utfcpp/LICENSE",
        "vulkan-headers/LICENSE.md", "vulkan-memory-allocator/LICENSE.txt", "xxHash/LICENSE")},
}


def nro_version(nro):
    """The display version in the NACP, which the NRO keeps in the asset section after its code."""
    if nro[0x10:0x14] != b"NRO0":
        fail("this is not an NRO")
    assets, = struct.unpack_from("<I", nro, 0x18)
    if nro[assets:assets + 4] != b"ASET":
        fail("the NRO has no asset section, so it has no version")
    nacp, = struct.unpack_from("<Q", nro, assets + 0x18)
    return nro[assets + nacp + 0x3060:assets + nacp + 0x3070].split(b"\0")[0].decode()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--nro", default=os.path.join(REPO, "app", "out", "switch", "fh2.nro"))
    parser.add_argument("--out", default=os.path.join(REPO, "app", "out", "release"))
    parser.add_argument("--shaders", help="the folder with deko3d_glsl.bin and shadercache_dksh.bin")
    args = parser.parse_args()
    contents = dict(CONTENTS)
    if args.shaders:
        for name in ("deko3d_glsl.bin", "shadercache_dksh.bin"):
            contents["fh2/" + name] = os.path.join(os.path.abspath(args.shaders), name)

    with open(args.nro, "rb") as f:
        nro = f.read()
    version = nro_version(nro)
    for private in {REPO, os.path.expanduser("~")}:
        at = nro.find(private.encode() + b"/")
        if at >= 0:
            text = nro[at:at + 200].split(b"\0")[0].decode(errors="replace")
            fail(f"the NRO holds a path of this computer: {text}")

    os.makedirs(args.out, exist_ok=True)
    target = os.path.join(args.out, f"fh2-recompiled-nx-{version}.zip")
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        z.writestr(zipfile.ZipInfo("fh2/fh2.nro"), nro, zipfile.ZIP_DEFLATED)
        for name, source in contents.items():
            with open(os.path.join(REPO, source), "rb") as f:
                z.writestr(zipfile.ZipInfo(name), f.read(), zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(target) as z:
        if z.testzip() or sorted(z.namelist()) != sorted([*contents, "fh2/fh2.nro"]) or z.read("fh2/fh2.nro") != nro:
            fail(f"{target} is not correct")

    with open(target, "rb") as f:
        print(f"{target}\n{os.path.getsize(target)} bytes, SHA-256 {hashlib.sha256(f.read()).hexdigest()}")
    xex = os.path.join(REPO, "assets", "game_root", "default.xex")
    edition = "unknown: there is no assets/game_root/default.xex"
    if os.path.exists(xex):
        with open(xex, "rb") as f:
            sha = hashlib.sha256(f.read()).hexdigest()
        edition = EDITIONS.get(sha, f"unknown, SHA-256 {sha}")
    print(f"For the release notes: version {version}, game edition: {edition}")


if __name__ == "__main__":
    sys.exit(main())
