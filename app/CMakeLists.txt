# fh2 - ReXGlue Recompiled Project
#
# SDK boilerplate lives in generated/rexglue.cmake.

cmake_minimum_required(VERSION 3.25)
project(fh2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(generated/rexglue.cmake)

# Sources
set(FH2_SOURCES
    src/main.cpp
    # Tests on the PC: virtual pad driven by a button script (cvar fh2_teste_botoes).
    src/fh2_teste_entrada.cpp
    # PNG captures of the game image every N seconds (cvar fh2_captura_cada_s).
    src/fh2_captura.cpp
    # Guards on game functions (null checks the console never needed).
    src/fh2_correcoes.cpp
    # Constants folded into the generated code, compared with the game's memory (not on the Switch).
    src/fh2_ro_check.cpp
    # The mix format of the game's audio library (cvar fh2_audio_estereo).
    src/fh2_audio.cpp
    src/fh2_desempenho.cpp
    # One simulation step per frame shown: the vblank's step event held for the render thread (cvar fh2_ritmo_passos).
    src/fh2_passos.cpp
    # The simulation step time the main loop measures: log and optional cap (cvar fh2_dt_max_ms).
    src/fh2_tempo.cpp
    src/fh2_perfil.cpp
    # FH1-nx's hand-written natives of the FMOD and Direct3D library functions both games share (src/fh1/README.md).
    src/fh1/fh1_mezcla_nativo.cpp
    src/fh1/fh1_reverb_nativo.cpp
    src/fh1/fh1_fmod_nativo.cpp
    src/fh1/fh1_dsp_grafo_nativo.cpp
    src/fh1/fh1_d3d_constantes_nativo.cpp
    src/fh1/fh1_d3d_registros_nativo.cpp
    src/fh1/fh1_streamer_nativo.cpp
    # The game's Sleep and SwitchToThread per call site (cvar fh2_medir_esperas).
    src/fh2_esperas.cpp
    # The game's two memcpy on the host's memcpy (cvar fh2_memcpy_nativo).
    src/fh2_copias.cpp
    # Grass, objects, reflections, shadows and crowd from 0.25x to 4x (cvars fh2_mundo_*): TrackSettings.xml rewritten.
    src/fh2_mundo.cpp
    # The main view's aspect ratio (sub_823F2290): call-site log and a test factor (cvars fh2_tela_*).
    src/fh2_tela.cpp
    # Native renderer (cvar fh2_renderizador = nativo): NFSMW Android Evolved's, built for FH2 with FH2_RECOMP
    # (src/nativo/README.md, docs/renderizador_nativo.md), FH2's hooks and the answers it asks of NFSMW's modules.
    src/nativo/nfsmw_nativo_sistema.cpp
    src/nativo/nfsmw_nativo_destinos.cpp
    src/nativo/nfsmw_nativo_dibujos.cpp
    src/nativo/nfsmw_nativo_shaders.cpp
    src/nativo/nfsmw_nativo_ganchos.cpp
    src/nativo/nfsmw_nativo_texturas_pool.cpp
    src/nativo/nfsmw_nativo_grabador.cpp
    src/nativo/nfsmw_nativo_captura.cpp
    src/nativo/nfsmw_shader_library.cpp
    src/nativo/nfsmw_espera_anillo.cpp
    src/nativo/nfsmw_ajustes_graficos.cpp
    src/fh2_nativo_ganchos.cpp
    src/fh2_nativo_enlaces.cpp
)
# These four use ARM instructions. Other processors run the translated functions.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
    list(APPEND FH2_SOURCES src/fh1/fh1_cull_nativo.cpp src/fh1/fh1_marco_nativo.cpp
                            src/fh1/fh1_fisica_nativo.cpp src/fh1/fh1_fisica_nativo2.cpp)
endif()
# The natives round like the translated code: no fused a*b+c beyond the ones they write (as FH1-nx builds them).
set_source_files_properties(src/fh1/fh1_mezcla_nativo.cpp src/fh1/fh1_reverb_nativo.cpp src/fh1/fh1_fmod_nativo.cpp
                            src/fh1/fh1_dsp_grafo_nativo.cpp src/fh1/fh1_d3d_registros_nativo.cpp
                            src/fh1/fh1_cull_nativo.cpp src/fh1/fh1_marco_nativo.cpp
                            src/fh1/fh1_fisica_nativo.cpp src/fh1/fh1_fisica_nativo2.cpp
                            PROPERTIES COMPILE_OPTIONS "-ffp-contract=off")
# Counting wrappers on 612 Direct3D library functions (cvar fh2_censo). They cost every call a test and stop the
# compiler from inlining it, so a build has them only on request; then run tools/llamadas_directas.py --con-censo.
option(FH2_CENSO "Debug: count the calls into the game's Direct3D library" OFF)
if(FH2_CENSO)
    list(APPEND FH2_SOURCES src/fh2_censo.cpp)
endif()

if(ANDROID)
    # SDLActivity loads SDL_main from libmain.so (android/app/src/main/cpp/CMakeLists.txt builds this).
    add_library(fh2 SHARED ${FH2_SOURCES})
    set_target_properties(fh2 PROPERTIES OUTPUT_NAME main)
elseif(WIN32)
    add_executable(fh2 WIN32 ${FH2_SOURCES})
else()
    add_executable(fh2 ${FH2_SOURCES})
endif()

rexglue_setup_target(fh2 GPU_PLUGINS xenos)

# PC build with the SDK as a subdirectory: rex_app.cpp includes imgui.h and rexruntime links imgui
# privately, so its include path does not reach the executable (same fix as nfsmw-android). The same
# goes for renderdoc_app.h, which rex/ui/vulkan/instance.h includes outside the Switch. On Switch
# rexglue_switch.cmake already adds imgui's path.
if(TARGET imgui AND NOT REXGLUE_PLATFORM_SWITCH)
    target_include_directories(fh2 PRIVATE $<TARGET_PROPERTY:imgui,INTERFACE_INCLUDE_DIRECTORIES>)
endif()
if(TARGET renderdoc AND NOT REXGLUE_PLATFORM_SWITCH)
    target_include_directories(fh2 PRIVATE $<TARGET_PROPERTY:renderdoc,INTERFACE_INCLUDE_DIRECTORIES>)
endif()

# Native renderer: FH2's branches, its folder, the SDK's xxHash (shader library fingerprints) and the SDK
# presenter's precompiled SPIR-V (it draws the game image into the presenter output).
target_compile_definitions(fh2 PRIVATE FH2_RECOMP=1)
target_include_directories(fh2 PRIVATE src/nativo deko3d/renderer)  # deko3d/renderer: fh1_mem_invitado.h
if(REXSDK_DIR)
    target_include_directories(fh2 PRIVATE "${REXSDK_DIR}/thirdparty/xxHash" "${REXSDK_DIR}/src/ui/shaders")
endif()

# Nintendo Switch (./build_switch.sh): fh2.nro next to the ELF. On the SD card it goes in sdmc:/switch/fh2/, with
# the extracted game_root/ folder and the shader files (docs/deko3d.md) beside it. Launched with title
# takeover: in applet mode the process gets about 400 MB (sdk/src/ui/runtime_switch.cpp).
if(REXGLUE_PLATFORM_SWITCH)
    # CPU, GPU and memory clocks (fh2_switch_boost, off by default: the docked rates in both modes).
    target_sources(fh2 PRIVATE src/fh2_switch_relojes.cpp)
    # The console's system language as the game's, until the player chooses one.
    target_sources(fh2 PRIVATE src/fh2_system_language.cpp)
    # The movies through FFmpeg. Only here: the hooks need the XMediaFacade in the same executable, and on the other
    # systems it is a shared library.
    target_sources(fh2 PRIVATE src/fh1/fh1_video_nativo.cpp src/fh1/fh1_video_wmv3.cpp)
    target_link_libraries(fh2 PRIVATE libavcodec)
    # -O3 bloats the translated code, and the Cortex-A57 has 48 KB of instruction cache (nfsmw-nx measured smaller,
    # faster code with -O2). It comes after CMAKE_CXX_FLAGS_RELEASE's -O3, so it wins.
    option(FH2_SWITCH_RECOMP_O2 "Compile the translated game code with -O2 instead of -O3 (Switch)" ON)
    if(FH2_SWITCH_RECOMP_O2)
        foreach(alvo fh2_recomp ${REXGLUE_DLL_MODULE_TARGETS})
            if(TARGET ${alvo})
                target_compile_options(${alvo} PRIVATE -O2)
            endif()
        endforeach()
    endif()
    # Guest accesses stay one instruction each, of the guest's own size: the fault handler (sdk/src/core/rex_decode.h)
    # emulates single accesses, and a merged one could straddle two watched pages or become a memcpy over them.
    foreach(alvo fh2_recomp ${REXGLUE_DLL_MODULE_TARGETS})
        if(TARGET ${alvo})
            target_compile_options(${alvo} PRIVATE -fno-tree-vectorize -fno-store-merging
                                                   -fno-tree-loop-distribute-patterns)
        endif()
    endforeach()
    # The translated code without FPCR writes at its VMX/FPU switches (rex/ppc/context.h): VMX keeps denormals.
    option(FH2_SWITCH_SEM_TROCA_FLUSH "Switch: no FP flush-mode switches in the translated code" ON)
    if(FH2_SWITCH_SEM_TROCA_FLUSH)
        foreach(alvo fh2_recomp ${REXGLUE_DLL_MODULE_TARGETS})
            if(TARGET ${alvo})
                target_compile_definitions(${alvo} PRIVATE REX_PPC_NO_FLUSH_MODE_SWITCH=1)
            endif()
        endforeach()
    endif()
    # vrsqrtefp, vrefp and vlogefp as NEON estimates with two Newton steps (tools/vmx_float_macros.py), as fh1-nx ships
    # them. The Xbox 360's own are estimates of 12 bits or fewer.
    option(FH2_SWITCH_VMX_RAPIDO "Switch: fast VMX estimates in the translated code" ON)
    if(FH2_SWITCH_VMX_RAPIDO)
        foreach(alvo fh2_recomp ${REXGLUE_DLL_MODULE_TARGETS})
            if(TARGET ${alvo})
                target_compile_definitions(${alvo} PRIVATE REX_VMX_FAST_ESTIMATES=1)
            endif()
        endforeach()
        # The natives that take the place of such code.
        set_property(SOURCE src/fh1/fh1_d3d_registros_nativo.cpp src/fh1/fh1_fisica_nativo.cpp
                     src/fh1/fh1_fisica_nativo2.cpp APPEND PROPERTY COMPILE_DEFINITIONS REX_VMX_FAST_ESTIMATES=1)
    endif()
    # LTO across the game code and ours (with tools/llamadas_directas.py the compiler can inline small game
    # functions across files). Off by default: the link needs a lot of RAM (16 GB with -flto=2 for NFSMW).
    option(FH2_SWITCH_LTO "LTO on the game code and the app (Switch)" OFF)
    if(FH2_SWITCH_LTO)
        foreach(alvo fh2_recomp fh2)
            target_compile_options(${alvo} PRIVATE -flto -fno-fat-lto-objects)
        endforeach()
        target_link_options(fh2 PRIVATE -flto=2 -flto-partition=balanced)
    endif()
    # Profile-guided optimization (PGO) in two steps, as nfsmw-nx does it (docs/switch.md):
    #   generar: instrumented build; the game dumps the profile to sdmc:/switch/fh2/pgo every 2 minutes
    #            (src/fh2_switch_pgo.cpp);
    #   usar:    rebuilds with those .gcda files copied to FH2_SWITCH_PGO_DIR.
    # Both in the same build folder: each .gcda is named after its object's path relative to it
    # (-fprofile-prefix-path). -fno-profile-values: libgcov's value profiling reads the TLS through tpidr_el0, which is 0
    # on Horizon (libnx uses -mtp=soft), and the instrumented build crashed at startup in nfsmw-nx.
    set(FH2_SWITCH_PGO "" CACHE STRING "Profile-guided optimization on Switch: empty, generar or usar")
    get_filename_component(FH2_SWITCH_PGO_DIR_PADRAO "${CMAKE_CURRENT_SOURCE_DIR}/../pgo/switch" ABSOLUTE)
    set(FH2_SWITCH_PGO_DIR "${FH2_SWITCH_PGO_DIR_PADRAO}" CACHE PATH "Folder of the Switch PGO profile (.gcda)")
    target_sources(fh2 PRIVATE src/fh2_switch_pgo.cpp)
    if(FH2_SWITCH_PGO STREQUAL "generar")
        set(FH2_PGO_OPCOES -fprofile-generate=${FH2_SWITCH_PGO_DIR} "-fprofile-prefix-path=${CMAKE_BINARY_DIR}"
                           -fprofile-update=single -fno-profile-values)
        target_link_options(fh2 PRIVATE -fprofile-generate)
        target_compile_definitions(fh2 PRIVATE FH2_PGO_GERAR=1 "FH2_PGO_DIR=\"${FH2_SWITCH_PGO_DIR}\"")
    elseif(FH2_SWITCH_PGO STREQUAL "usar")
        # -fprofile-correction: the counters are not atomic (-fprofile-update=single), and functions run by several
        # threads at once end up with inconsistent counts that GCC would otherwise reject as a corrupt profile.
        set(FH2_PGO_OPCOES -fprofile-use=${FH2_SWITCH_PGO_DIR} "-fprofile-prefix-path=${CMAKE_BINARY_DIR}"
                           -fprofile-partial-training -fno-profile-values -fprofile-correction -Wno-missing-profile
                           -Wno-error=coverage-mismatch)
        target_link_options(fh2 PRIVATE -fprofile-use -fprofile-partial-training -fprofile-correction)
    elseif(FH2_SWITCH_PGO)
        message(FATAL_ERROR "FH2_SWITCH_PGO must be empty, generar or usar (it is '${FH2_SWITCH_PGO}')")
    endif()
    if(FH2_SWITCH_PGO)
        foreach(alvo fh2_recomp fh2 ${REXGLUE_DLL_MODULE_TARGETS})
            if(TARGET ${alvo})
                target_compile_options(${alvo} PRIVATE ${FH2_PGO_OPCOES})
            endif()
        endforeach()
    endif()
    # Line tables for the console profile (rex_perfil.log). Only the ELF gets them: the code and the NRO stay the same.
    set_source_files_properties(src/nativo/nfsmw_nativo_dibujos.cpp src/nativo/nfsmw_nativo_sistema.cpp
                                PROPERTIES COMPILE_OPTIONS -g1)
    # The deko3d renderer of FH1-nx (GPL-3.0, deko3d/NOTICE.md) in place of Vulkan. The front end stays; its calls go
    # through deko3d/fh2_dk_destinos.cpp. It replaces NVK, so it needs REXGLUE_SWITCH_NO_NVK.
    option(FH2_DEKO3D "Switch: draw with the deko3d renderer instead of Vulkan" OFF)
    if(FH2_DEKO3D)
        if(NOT REXGLUE_SWITCH_NO_NVK)
            message(FATAL_ERROR "FH2_DEKO3D needs REXGLUE_SWITCH_NO_NVK=ON")
        endif()
        set(_dk "${CMAKE_CURRENT_SOURCE_DIR}/deko3d")
        enable_language(C)  # uam has C sources
        add_subdirectory("${_dk}/thirdparty/uam" uam EXCLUDE_FROM_ALL)
        file(GLOB _lsfg CONFIGURE_DEPENDS "${_dk}/thirdparty/lsfg-deko3d/src/*.cpp")
        add_library(lsfg_deko3d STATIC ${_lsfg})
        target_include_directories(lsfg_deko3d PUBLIC "${_dk}/thirdparty/lsfg-deko3d/include")
        target_compile_features(lsfg_deko3d PUBLIC cxx_std_20)
        file(GLOB _dk_sources CONFIGURE_DEPENDS "${_dk}/*.cpp" "${_dk}/renderer/*.cpp")
        # fh1_dk_glsl.cpp: the SPIR-V path, which the shader package replaces. fh1_dk_uam2.cpp: Switch 2.
        list(FILTER _dk_sources EXCLUDE REGEX "/(fh1_dk_glsl|fh1_dk_uam2)\\.cpp$")
        target_sources(fh2 PRIVATE ${_dk_sources})
        # The in-game settings menu (L + R + Minus) and its host-drawn UI (src/menu/ui/hostui, Pinyon Shift's).
        file(GLOB _menu CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/menu/*.cpp"
                                          "${CMAKE_CURRENT_SOURCE_DIR}/src/menu/ui/hostui/*.cpp")
        target_sources(fh2 PRIVATE ${_menu})
        target_include_directories(fh2 PRIVATE src src/menu)
        # Only the ring thread runs these: no guard on their static setting caches (as FH1-nx builds them). -g1: line
        # tables for the console profile, as above.
        foreach(_f dibujos destinos geometria texturas smaa)
            set_source_files_properties("${_dk}/renderer/fh1_dk_${_f}.cpp" PROPERTIES
                                        COMPILE_OPTIONS "-fno-threadsafe-statics;-g1")
        endforeach()
        # thirdparty/smaa: the renderer includes ../../thirdparty/smaa.
        target_include_directories(fh2 PRIVATE "${_dk}" "${_dk}/renderer" "${_dk}/thirdparty/smaa"
                                   "${_dk}/thirdparty/uam")
        # REX_HAS_FIDELITYFX_SDK: rexui is built with it and it changes the layout of rex::ui::Presenter, which the
        # deko3d presenter derives from.
        target_compile_definitions(fh2 PRIVATE FH2_DEKO3D=1 REX_HAS_FIDELITYFX_SDK=1)
        target_link_libraries(fh2 PRIVATE uamlib lsfg_deko3d deko3d)
    endif()
    # Homebrew menu icon: a 256x256 JPEG. Not distributed (it would be the game's art); without
    # tools/switch/icon.jpg the NRO gets libnx's default icon.
    set(FH2_SWITCH_ICON "${CMAKE_CURRENT_SOURCE_DIR}/../tools/switch/icon.jpg")
    set(FH2_SWITCH_ICON_ARG)
    if(EXISTS "${FH2_SWITCH_ICON}")
        set(FH2_SWITCH_ICON_ARG ICON "${FH2_SWITCH_ICON}")
    endif()
    rexglue_switch_add_nro(fh2
        NAME "FH2 Recompiled"
        AUTHOR "FH2 Recompiled contributors"
        VERSION "0.1.2"
        ${FH2_SWITCH_ICON_ARG})
endif()
