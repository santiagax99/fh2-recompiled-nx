// FH2's names and addresses for the hand-written natives of FH1-nx (GPL-3.0) in this folder.
//
// Those files are written for Forza Horizon 1. Its FMOD and Direct3D libraries are the same in Forza Horizon 2: every
// function replaced here has the same instructions in both games, one by one, except for the addresses. FH1-nx serves
// its own Title Update with a header of this name, so FH2 does the same and the files stay as they are.
//
// Macros only, and included before the first sub_ name.
#pragma once

// A missing value does not compile.
#define FH1_ADDR(a) FH1_TU4_##a
#define FH1_IS_TITLE_UPDATE_V4 0

// The image: size, start of the code, size of the code (REX_IMAGE_SIZE, REX_CODE_BASE, REX_CODE_SIZE).
#define FH1_TU4_0x1620000ull 0x1700000ull
#define FH1_TU4_0x823E0000ull 0x823F0000ull
#define FH1_TU4_0xE0F59Cull 0xF0258Cull

// Data and function addresses.
#define FH1_TU4_0x82239998u 0x822486A8u
#define FH1_TU4_0x8223A6E0u 0x82249420u
#define FH1_TU4_0x8227EBB0 0x82268E30
#define FH1_TU4_0x8227EBB0u 0x82268E30u
#define FH1_TU4_0x8227EBC0 0x82268E40
#define FH1_TU4_0x8227EBC0u 0x82268E40u
#define FH1_TU4_0x8227EBD0 0x82268E50
#define FH1_TU4_0x8227EBD0u 0x82268E50u
#define FH1_TU4_0x82C09C08u 0x82D911B8u
#define FH1_TU4_0x82FB76C0u 0x8309FC40u
#define FH1_TU4_0x832AF770u 0x833F47C0u
#define FH1_TU4_0x832B9CC4u 0x833FEEE8u
#define FH1_TU4_0x832B9CC5u 0x833FEEE9u
#define FH1_TU4_0x832C1008 0x83403F68
#define FH1_TU4_0x834DFAC8u 0x8362AEF8u

// Return addresses (the caller's place, for ctx.lr).
#define FH1_TU4_0x82413268u 0x82423048u
#define FH1_TU4_0x82415DCC 0x82425BCC
#define FH1_TU4_0x82415E04 0x82425C04
#define FH1_TU4_0x82415F14 0x82425D14
#define FH1_TU4_0x82416934 0x82426734
#define FH1_TU4_0x8245032C 0x8245F9BC
#define FH1_TU4_0x825265E8u 0x82585980u
#define FH1_TU4_0x82D65648 0x82EF1310
#define FH1_TU4_0x82D65698 0x82EF1360
#define FH1_TU4_0x82D65874 0x82EF153C
#define FH1_TU4_0x82D65894 0x82EF155C
#define FH1_TU4_0x82D658F8 0x82EF15C0
#define FH1_TU4_0x82D65924 0x82EF15EC
#define FH1_TU4_0x82FAE140 0x83096698
#define FH1_TU4_0x82FB7804 0x8309FD84
#define FH1_TU4_0x82FB78A8 0x8309FE28
#define FH1_TU4_0x82FB7918 0x8309FE98
#define FH1_TU4_0x82FB7930 0x8309FEB0
#define FH1_TU4_0x82FB7958 0x8309FED8
#define FH1_TU4_0x82FB7974 0x8309FEF4
#define FH1_TU4_0x82FB7AE4 0x830A0064
#define FH1_TU4_0x82FB7B80 0x830A0100
#define FH1_TU4_0x8300D7F0 0x830F5D78

// Functions.
#define sub_823E91C0 sub_823F94A0
#define __imp__sub_823E91C0 __imp__sub_823F94A0
#define sub_823F3138 sub_824032E0
#define __imp__sub_823F3138 __imp__sub_824032E0
#define sub_8240CF68 sub_8241CD50
#define __imp__sub_8240CF68 __imp__sub_8241CD50
#define sub_82413240 sub_82423020
#define __imp__sub_82413240 __imp__sub_82423020
#define sub_82415D50 sub_82425B50
#define __imp__sub_82415D50 __imp__sub_82425B50
#define sub_82415EA8 sub_82425CA8
#define __imp__sub_82415EA8 __imp__sub_82425CA8
#define sub_824168B0 sub_824266B0
#define __imp__sub_824168B0 __imp__sub_824266B0
#define sub_82435E78 sub_82445C78
#define __imp__sub_82435E78 __imp__sub_82445C78
#define sub_8243EB10 sub_8244EC00
#define __imp__sub_8243EB10 __imp__sub_8244EC00
#define sub_8243FA20 sub_8244FB10
#define __imp__sub_8243FA20 __imp__sub_8244FB10
#define sub_8243FF70 sub_82450060
#define __imp__sub_8243FF70 __imp__sub_82450060
#define sub_82440CF8 sub_82450DE8
#define __imp__sub_82440CF8 __imp__sub_82450DE8
#define sub_82441048 sub_82451138
#define __imp__sub_82441048 __imp__sub_82451138
#define sub_824415F0 sub_824516E0
#define __imp__sub_824415F0 __imp__sub_824516E0
#define sub_824416C8 sub_824517B8
#define __imp__sub_824416C8 __imp__sub_824517B8
#define sub_82450160 sub_8245F7F0
#define __imp__sub_82450160 __imp__sub_8245F7F0
#define sub_8245BFE0 sub_8246B6A8
#define __imp__sub_8245BFE0 __imp__sub_8246B6A8
#define sub_8245E938 sub_8246E178
#define __imp__sub_8245E938 __imp__sub_8246E178
#define sub_824679E8 sub_82477138
#define __imp__sub_824679E8 __imp__sub_82477138
#define sub_82526248 sub_825854B8
#define __imp__sub_82526248 __imp__sub_825854B8
#define sub_825265B0 sub_82585948
#define __imp__sub_825265B0 __imp__sub_82585948
#define sub_82A7DBB8 sub_82C00E68
#define __imp__sub_82A7DBB8 __imp__sub_82C00E68
#define sub_82C00E50 sub_82D88228
#define __imp__sub_82C00E50 __imp__sub_82D88228
#define sub_82D5C9D0 sub_82EE8868
#define __imp__sub_82D5C9D0 __imp__sub_82EE8868
#define sub_82D65608 sub_82EF12D0
#define __imp__sub_82D65608 __imp__sub_82EF12D0
#define sub_82F496F8 sub_83031C18
#define __imp__sub_82F496F8 __imp__sub_83031C18
#define sub_82FAB640 sub_83093B98
#define __imp__sub_82FAB640 __imp__sub_83093B98
#define sub_82FAB740 sub_83093C98
#define __imp__sub_82FAB740 __imp__sub_83093C98
#define sub_82FAC780 sub_83094CD8
#define __imp__sub_82FAC780 __imp__sub_83094CD8
#define sub_82FAC8A8 sub_83094E00
#define __imp__sub_82FAC8A8 __imp__sub_83094E00
#define sub_82FAE0B8 sub_83096610
#define __imp__sub_82FAE0B8 __imp__sub_83096610
#define sub_82FB76C0 sub_8309FC40
#define __imp__sub_82FB76C0 __imp__sub_8309FC40
#define sub_82FCD580 sub_830B5B68
#define __imp__sub_82FCD580 __imp__sub_830B5B68
#define sub_83000278 sub_830E8858
#define __imp__sub_83000278 __imp__sub_830E8858
#define sub_83000350 sub_830E8930
#define __imp__sub_83000350 __imp__sub_830E8930
#define sub_8300C100 sub_830F4688
#define __imp__sub_8300C100 __imp__sub_830F4688
#define sub_8300D580 sub_830F5B08
#define __imp__sub_8300D580 __imp__sub_830F5B08
#define sub_8301CC08 sub_831051A8
#define __imp__sub_8301CC08 __imp__sub_831051A8
#define sub_8302A1B8 sub_831127C0
#define __imp__sub_8302A1B8 __imp__sub_831127C0

#include "fh1_tu4_natives_2.h"
