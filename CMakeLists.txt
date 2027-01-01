cmake_minimum_required(VERSION 3.25)
project(metroid_prime2_port LANGUAGES C CXX)
# Apple Vision Pro (docs/VISIONOS.md). CMake sets no IOS for it, so it has a switch of its own.
# The game is built here as a framework (MetroidPrime2Game.framework) that the SwiftUI app in
# visionos/ embeds; visionos/Build-VisionOS.sh drives both builds.
if(CMAKE_SYSTEM_NAME STREQUAL "visionOS")
    set(MP_VISIONOS ON)
else()
    set(MP_VISIONOS OFF)
endif()
if(IOS OR MP_VISIONOS)
    enable_language(OBJCXX)  # platform/port_ios.mm (disc picker, Documents folder), platform/visionos
endif()
if(MP_VISIONOS)
    add_compile_definitions(MP_PLATFORM_VISIONOS=1)
endif()

# Native-PC port scaffold for Metroid Prime 2: Echoes (`G2ME01`), a fork of the
# PrimeDecomp/echoes matching decompilation, built the same way as the Metroid
# Prime port: the decompiled game and engine run directly on the GPU through
# Aurora (MIT) instead of an emulator or a static recompilation.
#
# The decompilation is still early (see PORT_NOTES.md), so today this builds the
# game sources against Aurora's SDK headers, plus the port's REL module runtime
# and its tests. `MP_SDK_HEADERS_ONLY` is the only verified configuration.
#
# Reference implementation for every piece of the port layer:
# ../MetroidPrimePort (same engine lineage, complete and working).

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "RelWithDebInfo" CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_COLOR_DIAGNOSTICS ON)
include(CTest)

option(MP_SDK_HEADERS_ONLY
    "Compile the decompiled game sources against Aurora's SDK headers without \
linking Aurora. This is the only configuration that works while the Echoes \
decompilation is incomplete, and it is what the shim queue is tracked against."
    ON)

# Android only (see docs/ANDROID.md). Aurora reads the disc through nod, which is a
# Rust crate built by Corrosion - unreachable in the offline cross-build. This option
# substitutes platform/android_probe/nod_stub.c, which implements the stream API
# Aurora's dvd.cpp needs and fails every call. Aurora skips its own nod provider when a
# `nod::nod` target already exists, so the alias below is the whole mechanism.
option(MP_ANDROID_NOD_STUB "Use a non-functional nod stub for Android build probes" OFF)
# As MP1 (ce0bf885e): desktop builds carry the textures/ tree inside the executable; Android's APK
# packs it as assets instead.
if(ANDROID)
    set(_mp_embed_default OFF)
else()
    set(_mp_embed_default ON)
endif()
option(MP_EMBED_RESOURCES "Build the controller glyph and binding icon textures into the executable (desktop)" ${_mp_embed_default})
# As MP1: a system Abseil, fmt, libpng or freetype ties the binary to the build host's copies
# (the macOS runner's Homebrew dylibs, absent on a player's Mac). Bundled, they are built from
# source and linked statically.
if(APPLE)
    set(_mp_bundled_default ON)
else()
    set(_mp_bundled_default OFF)
endif()
option(MP_BUNDLED_DEPS "Build Abseil, fmt, SQLite, libpng and freetype from source and link them statically, ignoring system copies" ${_mp_bundled_default})
set(AURORA_BUNDLED_DEPS ${MP_BUNDLED_DEPS})
if(MP_ANDROID_NOD_STUB)
    if(NOT ANDROID AND NOT WIN32)
        message(FATAL_ERROR "MP_ANDROID_NOD_STUB is only valid for Android and Windows cross-compile probes")
    endif()
    add_library(mp_android_nod_stub STATIC platform/android_probe/nod_stub.c)
    target_include_directories(mp_android_nod_stub PUBLIC platform/android_probe/include)
    add_library(nod::nod ALIAS mp_android_nod_stub)
endif()

# Apple's libc++ still marks std::jthread/std::stop_token (used by aurora's
# threads) experimental; the flag unlocks them and links libc++experimental.
if(APPLE)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX,OBJCXX>:-fexperimental-library>)
    # The iOS Simulator SDK ships no libc++experimental; jthread and stop_token
    # are header-only, so its build compiles with the flag and links without it.
    if(NOT CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
        add_link_options(-fexperimental-library)
    endif()
endif()

# MSVC picks a member-function pointer's size per translation unit, from whether
# the class is complete where the pointer type is first needed. ScriptLoaderRel.hpp
# only forward-declares CEntity, so SPlayerActor_FuncPtrs had one layout in
# ScriptLoaderRel.cpp and another in CScriptPlayerActor.cpp, and the first
# cutscene's PlayerActor_TouchModels jumped through garbage. /vmg uses the
# general representation everywhere, as Itanium's fixed one does (MP1 issue #4).
if(MSVC)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/vmg>)
    # cl.exe reports __cplusplus as 199711L unless asked, which sends AUTO to __typeof__.
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/Zc:__cplusplus>)
endif()

# The REL module tests need modules extracted from a disc the user owns (see
# tools/extract_disc_file.py) plus the symbol list of the executable they were
# linked against. Both are optional: without them the tests report themselves
# skipped. Point MP_REL_FIXTURE at a directory of .rel files to validate the
# whole module set in dependency order.
set(MP_REL_FIXTURE "" CACHE PATH
    "REL module file, or directory of .rel files, extracted from an owned disc")
set(MP_DOL_SYMBOLS "${CMAKE_CURRENT_SOURCE_DIR}/config/G2ME01/symbols.txt" CACHE FILEPATH
    "DOL symbol list matching MP_REL_FIXTURE")

# PrimedGun Echoes: OpenXR VR (docs/PRIMEDGUN.md): Windows D3D12 or Vulkan, Linux Vulkan, and
# the Quest (Android Vulkan). The VR host layer is platform/vr, its Aurora side
# extern/aurora/lib/stereo*. Off, the game builds without it (the PortVr calls compile to stubs).
# Apple Vision Pro (Metal) goes through the OpenXR provider in platform/vr/visionos.
set(MP_ENABLE_OPENXR_DEFAULT OFF)
if(WIN32 OR MP_VISIONOS OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID))
    set(MP_ENABLE_OPENXR_DEFAULT ON)
endif()
option(MP_ENABLE_SMOKE_DRIVER "Enable opt-in offhand render regressions" OFF)
option(MP_ENABLE_OPENXR "Build OpenXR VR support (PrimedGun Echoes)" ${MP_ENABLE_OPENXR_DEFAULT})
unset(MP_ENABLE_OPENXR_DEFAULT)
# PrimedGun Echoes' release version: the launcher's title and About tab, and the game's --version.
set(MP_PRIMEDGUN_VERSION "1.0.0-beta.4")
# PrimedGun Echoes' launcher (launcher/): a Qt 6 window beside the game. Needs Qt on
# CMAKE_PREFIX_PATH (docs/PRIMEDGUN.md, "Launcher").
option(MP_BUILD_LAUNCHER "Build the PrimedGun Echoes Qt launcher (PrimedGunEchoes.exe)" OFF)
# Its Quest counterpart's native half (launcher/jni, libprimedgun_launcher.so), which
# quest/app/build.gradle.kts builds beside the game.
option(MP_BUILD_QUEST_LAUNCHER "Build the Quest launcher's JNI library" OFF)
set(MP_OPENXR_SDK_DIR "" CACHE PATH
    "Optional OpenXR-SDK source tree; when empty, use a package or fetch the pinned SDK")

# The decompiled sources are written for a *signed* plain `char`, as PowerPC/MWCC
# and every host the Metroid Prime port has been verified on agree on that. ARM
# defaults `char` to unsigned, which silently changes sentinels such as
# CDSPStreamManager's -1 companion index into 255. Force the verified semantics
# everywhere that compiles game-facing code. MSVC/clang-cl already default to
# signed char.
function(mp_signed_char target)
    if(NOT MSVC)
        target_compile_options(${target} PRIVATE -fsigned-char)
    endif()
endfunction()

# Decompiled game + engine sources. The file list is explicit: every translation
# unit that links must be listed, including registration-only ones.
include(files.cmake)

# Aurora provides the GameCube SDK compatibility layer (GX, OS, PAD, DVD, CARD,
# VI, SI, THP, mtx) plus the SDL3/WebGPU application layer. Only its headers are
# used until the decompilation can link.
add_library(mp_game OBJECT ${MP_GAME_SOURCES})
# The same version macros configure.py hands mwcceppc (upstream moved from -DVERSION_G2ME01 to
# -DVERSION=<n> against include/GameVersions.h). Without them `#if VERSION != VERSION_G2ME01`
# only reads right because an undefined macro is 0 in #if.
target_compile_definitions(mp_game PUBLIC BUILD_VERSION=0 VERSION=0)
# The host musyx-port target defines MUSY_TARGET_PC; headers that reach <musyx/musyx.h>
# (CAudioSys.hpp, CAuxEffect.hpp) must agree, or its Dolphin typedefs clash with Aurora's.
target_compile_definitions(mp_game PUBLIC MUSY_TARGET=MUSY_TARGET_PC)

# PrimedGun Echoes: the OpenXR loader, a system package, an explicit SDK tree, or the pinned SDK
# fetched at configure time (static loader), as the Metroid Prime VR fork does.
set(MP_OPENXR_TARGET "")
if(MP_ENABLE_OPENXR)
    if(NOT WIN32 AND NOT ANDROID AND NOT MP_VISIONOS AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
        message(WARNING "OpenXR is only wired for Windows, Linux, Android (Quest) and visionOS in PrimedGun Echoes; disabling MP_ENABLE_OPENXR")
        set(MP_ENABLE_OPENXR OFF)
    elseif(MP_VISIONOS)
        # visionOS has no OpenXR runtime. platform/vr/visionos implements the xr* entry points
        # the host layer calls on top of CompositorServices and ARKit (Wiicompiled VR's provider),
        # and is linked in place of the Khronos loader; only the SDK's headers are used.
        include(FetchContent)
        FetchContent_Declare(openxr
            URL https://github.com/KhronosGroup/OpenXR-SDK/archive/refs/tags/release-1.1.61.tar.gz
            URL_HASH SHA256=d5e2773d282642e6e250bd10266f316fc3ff3b8602c83db009a1f434205998e6
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
            SOURCE_SUBDIR include-only-no-cmake)
        FetchContent_MakeAvailable(openxr)
        add_library(mp_openxr_headers INTERFACE)
        target_include_directories(mp_openxr_headers SYSTEM INTERFACE "${openxr_SOURCE_DIR}/include")
        add_library(mp_openxr_visionos STATIC
            platform/vr/visionos/xr_visionos_runtime.mm
            platform/vr/visionos/xr_visionos_compositor.mm
            platform/vr/visionos/xr_visionos_input.mm
            platform/vr/visionos/xr_visionos_hand_tracking.mm
            platform/vr/visionos/xr_visionos_accessories.mm
            platform/vr/visionos/xr_visionos_hand_controllers.mm)
        target_include_directories(mp_openxr_visionos PUBLIC platform/include)
        target_link_libraries(mp_openxr_visionos PUBLIC mp_openxr_headers)
        target_compile_options(mp_openxr_visionos PRIVATE -fobjc-arc)
        set_target_properties(mp_openxr_visionos PROPERTIES UNITY_BUILD OFF)
        foreach(framework CompositorServices ARKit Metal IOSurface QuartzCore Foundation GameController
                CoreHaptics)
            target_link_libraries(mp_openxr_visionos PUBLIC "-framework ${framework}")
        endforeach()
        set(MP_OPENXR_TARGET mp_openxr_visionos)
        message(STATUS "OpenXR VR enabled (visionOS provider ${MP_OPENXR_TARGET})")
    else()
        if(NOT MP_OPENXR_SDK_DIR AND NOT FETCHCONTENT_SOURCE_DIR_OPENXR)
            find_package(OpenXR CONFIG QUIET)
        endif()
        if(NOT TARGET OpenXR::openxr_loader AND NOT TARGET openxr_loader)
            include(FetchContent)
            set(BUILD_API_LAYERS OFF CACHE BOOL "" FORCE)
            set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
            set(BUILD_CONFORMANCE_TESTS OFF CACHE BOOL "" FORCE)
            set(BUILD_SDK_TESTS OFF CACHE BOOL "" FORCE)
            set(DYNAMIC_LOADER OFF CACHE BOOL "" FORCE)
            if(MP_OPENXR_SDK_DIR)
                if(NOT EXISTS "${MP_OPENXR_SDK_DIR}/CMakeLists.txt")
                    message(FATAL_ERROR "MP_OPENXR_SDK_DIR does not contain OpenXR-SDK: ${MP_OPENXR_SDK_DIR}")
                endif()
                add_subdirectory("${MP_OPENXR_SDK_DIR}" "${CMAKE_BINARY_DIR}/openxr-sdk" EXCLUDE_FROM_ALL)
            else()
                FetchContent_Declare(openxr
                    URL https://github.com/KhronosGroup/OpenXR-SDK/archive/refs/tags/release-1.1.61.tar.gz
                    URL_HASH SHA256=d5e2773d282642e6e250bd10266f316fc3ff3b8602c83db009a1f434205998e6
                    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
                    EXCLUDE_FROM_ALL)
                FetchContent_MakeAvailable(openxr)
            endif()
        endif()
        if(TARGET OpenXR::openxr_loader)
            set(MP_OPENXR_TARGET OpenXR::openxr_loader)
        elseif(TARGET openxr_loader)
            set(MP_OPENXR_TARGET openxr_loader)
        else()
            message(FATAL_ERROR "OpenXR was enabled but no loader target was provided")
        endif()
        message(STATUS "OpenXR VR enabled (loader target ${MP_OPENXR_TARGET})")
    endif()
endif()
if(MP_ENABLE_OPENXR)
    # The game hooks and the host layer both test this.
    target_compile_definitions(mp_game PUBLIC MP_ENABLE_OPENXR=1)
endif()

# ---------------------------------------------------------------------------
# MP_PORT_COVERAGE: compiler branch coverage for the port's REL module bodies.
#
# The decomp lanes prove "every arm of a ported body ran" with gdb breakpoints, one spec per
# function (tools/cov). This option replaces that with compiler coverage: the module bodies are
# compiled with gcov, and one ordinary run then reports the branch coverage of every port module
# body at once - no probe, no rebuild per function.
#
# Off by default, and the normal build stays byte-identical: with the option off no flag is added
# and no source is compiled differently (the gate is `ninja -C build-port-link` with the same
# compile lines as before).
#
# Only the module bodies are instrumented: the sources tools/modules_port.txt lists and the
# sibling Port<Class>*.cpp files of the same class. The rest of the game is upstream code, and
# its coverage is not what the lanes ask about. The build goes in its own directory
# (build-port-cov), because a coverage build is not the port.
#
# See docs/LANE_BRIEF.md, "Coverage without probes", and tools/cov/gcov_report.py.
# ---------------------------------------------------------------------------
option(MP_PORT_COVERAGE
    "Instrument the port's REL module bodies with gcov branch coverage. A separate build \
directory; the normal build is unaffected. See docs/LANE_BRIEF.md, 'Coverage without probes'."
    OFF)

if(MP_PORT_COVERAGE)
    # "ModuleName;source path" per line: the port's own module bodies.
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/tools/modules_port.txt" _mp_port_module_lines)
    # The upstream-source modules too (tools/modules_upstream.txt, same format), for the
    # behaviour survey of the modules upstream decompiled (tools/upstream_survey.py).
    file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/tools/modules_upstream.txt" _mp_upstream_module_lines)
    list(APPEND _mp_port_module_lines ${_mp_upstream_module_lines})
    set(MP_PORT_COVERAGE_SOURCES)
    foreach(_line IN LISTS _mp_port_module_lines)
        string(STRIP "${_line}" _line)
        if(_line STREQUAL "" OR _line MATCHES "^#")
            continue()
        endif()
        string(REGEX REPLACE "^[^;]*;(.*)$" "\\1" _src "${_line}")
        string(STRIP "${_src}" _src)
        if(_src STREQUAL "" OR NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${_src}")
            continue()
        endif()
        list(APPEND MP_PORT_COVERAGE_SOURCES "${_src}")
        # The siblings of the same class: PortCSandworm.cpp brings PortCSandwormStates.cpp and
        # the rest of that class' bodies with it, whether or not tools/modules_port.txt lists
        # them (it lists them today; this keeps the class together if that changes).
        get_filename_component(_dir "${_src}" DIRECTORY)
        get_filename_component(_stem "${_src}" NAME_WE)
        file(GLOB _siblings "${CMAKE_CURRENT_SOURCE_DIR}/${_dir}/${_stem}*.cpp")
        foreach(_sib IN LISTS _siblings)
            file(RELATIVE_PATH _rel "${CMAKE_CURRENT_SOURCE_DIR}" "${_sib}")
            list(APPEND MP_PORT_COVERAGE_SOURCES "${_rel}")
        endforeach()
    endforeach()
    list(REMOVE_DUPLICATES MP_PORT_COVERAGE_SOURCES)
    list(LENGTH MP_PORT_COVERAGE_SOURCES _mp_port_cov_count)
    message(STATUS "MP_PORT_COVERAGE=ON: gcov branch coverage on ${_mp_port_cov_count} "
        "module body sources.")
    foreach(_src IN LISTS MP_PORT_COVERAGE_SOURCES)
        # --coverage is the counters; -fprofile-update=atomic makes the counter updates atomic,
        # so a thread that is running when the run ends does not lose (or tear) its counts.
        set_source_files_properties("${_src}" PROPERTIES
            COMPILE_OPTIONS "--coverage;-fprofile-update=atomic")
    endforeach()
endif()

mp_signed_char(mp_game)
# Include order is deliberate: `include/` (the decompilation's own headers) is
# searched *after* Aurora, because Echoes' `include/dolphin/` tree is the partial
# SDK decompilation and must not shadow Aurora's complete, PC-aware SDK view.
# `platform/include/dolphin` fills the SDK headers Aurora omits.
target_include_directories(mp_game PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/include
    ${CMAKE_CURRENT_SOURCE_DIR}/extern/aurora/include
    ${CMAKE_CURRENT_SOURCE_DIR}/extern/musyx-port/include
    ${CMAKE_CURRENT_SOURCE_DIR}/include)
# compat.h restores the SDK macros Aurora omits; it is force-included ahead of
# every C++ game translation unit. It is C++-only (it pulls in the game's
# CMemory/IAllocator headers), so it must not reach the few C translation units
# in the list, which are compiled as C, exactly as the
# matching build does.
# clang-cl takes the GNU-style warning flags too; MWCC accepted the narrowing initializers.
set(MP_MSVC_GAME_OPTIONS /W3
    $<$<CXX_COMPILER_ID:Clang>:-Wno-c++11-narrowing -Wno-multichar -Wno-trigraphs>
    # plain cl.exe only: the decomp binds string literals to char* (clang-cl allows it).
    $<$<AND:$<CXX_COMPILER_ID:MSVC>,$<COMPILE_LANGUAGE:CXX>>:/Zc:strictStrings->
    "$<$<COMPILE_LANGUAGE:CXX>:/FI${CMAKE_CURRENT_SOURCE_DIR}/platform/compat.h>")
if(MSVC)
    target_compile_options(mp_game PRIVATE ${MP_MSVC_GAME_OPTIONS})
else()
    # -Werror=return-type is what the Metroid Prime port uses, but the Echoes
    # decompilation is only ~7% done: several not-yet-finished functions fall off
    # the end of a non-void function, exactly as MWCC accepted (undefined
    # behaviour). Inventing return values would be decompilation work, not port
    # work, so the diagnostic stays a warning until upstream completes them; see
    # PORT_NOTES.md. Tighten this back to -Werror=return-type when the
    # decompilation is complete.
    target_compile_options(mp_game PRIVATE
        -Wformat -Wno-error=return-type -Wno-narrowing -Wno-multichar -Wno-write-strings
        # rstl's smart pointers delete in headers: on an incomplete type that silently skips
        # the destructor, and which unit's copy survives the link is arbitrary.
        $<$<COMPILE_LANGUAGE:CXX>:-Werror=delete-incomplete>
        # The decomp reads floats, colours and boxes through uint* as MWCC allowed (the stream
        # writer, CGX colour compares, the collision cache); type-based alias analysis may
        # reorder those loads. -fwrapv: its hashes and counters overflow signed ints, which wrapped on PowerPC.
        -fno-strict-aliasing -fwrapv
        # The game's allocator API carries the literal "??(??)" call-stack tags
        # from the PowerPC build; they are trigraphs to the host compiler and
        # are intentional, so keep them out of the log.
        -Wno-trigraphs
        "$<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/platform/compat.h>")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
# REL modules. On the console each REL is its own symbol namespace, so their RELMain/RELExit and
# module-local Load* functions collide in a flat host link. Each module is compiled with the game's
# flags as its own object library, then tools/scope_module.py partially links it and makes every
# symbol local except the ones the rest of the program needs (see PORT_NOTES.md).
set(MP_MODULE_OBJECT_TARGETS)
foreach(m ${MP_MODULES})
    add_library(mp_mod_${m} OBJECT ${MP_MODULE_${m}_SOURCES})
    target_compile_definitions(mp_mod_${m} PUBLIC BUILD_VERSION=0 VERSION=0 MUSY_TARGET=MUSY_TARGET_PC)
    mp_signed_char(mp_mod_${m})
    target_include_directories(mp_mod_${m} PUBLIC
        $<TARGET_PROPERTY:mp_game,INTERFACE_INCLUDE_DIRECTORIES>)
    if(NOT MSVC)
        target_compile_options(mp_mod_${m} PRIVATE
            -Wformat -Wno-error=return-type -Wno-narrowing -Wno-multichar -Wno-write-strings
            $<$<COMPILE_LANGUAGE:CXX>:-Werror=delete-incomplete>
            -fno-strict-aliasing -fwrapv -Wno-trigraphs
            "$<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/platform/compat.h>")
    else()
        target_compile_options(mp_mod_${m} PRIVATE ${MP_MSVC_GAME_OPTIONS})
    endif()
    list(APPEND MP_MODULE_OBJECT_TARGETS mp_mod_${m})
endforeach()
# Compile the modules whenever mp_game is built, so a broken module source is caught by the
# header-only build too.
add_dependencies(mp_game ${MP_MODULE_OBJECT_TARGETS})

if(ANDROID)
    # The module-scoping step partially links every REL module (`ld -r`) and localizes
    # symbols with objcopy/nm, on objects the NDK's clang produced - the host's
    # ld.bfd/objcopy/nm cannot even read an AArch64 object ("file format not
    # recognized"). Use the LLVM tools that ship next to the clang the NDK toolchain
    # selected: `ld.lld -r --force-group-allocation` and `llvm-nm -P --no-demangle` both
    # behave as tools/scope_module.py expects, and llvm-objcopy takes the same
    # --redefine-sym/--localize-symbols arguments.
    get_filename_component(MP_ANDROID_LLVM_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    # PrimedGun Echoes: a Windows host's NDK names them ld.lld.exe and so on (the Quest build).
    if(NOT EXISTS "${MP_ANDROID_LLVM_BIN}/ld.lld" AND NOT EXISTS "${MP_ANDROID_LLVM_BIN}/ld.lld.exe")
        message(FATAL_ERROR
            "No NDK LLVM toolchain bin directory at ${MP_ANDROID_LLVM_BIN} (from "
            "CMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}); the module-scoping tools come "
            "from there.")
    endif()
    find_program(MP_LD_BFD NAMES ld.lld
        HINTS "${MP_ANDROID_LLVM_BIN}" NO_DEFAULT_PATH REQUIRED)
    find_program(MP_OBJCOPY NAMES llvm-objcopy
        HINTS "${MP_ANDROID_LLVM_BIN}" NO_DEFAULT_PATH REQUIRED)
    find_program(MP_NM NAMES llvm-nm
        HINTS "${MP_ANDROID_LLVM_BIN}" NO_DEFAULT_PATH REQUIRED)
elseif(WIN32)
    # COFF has no partial link (lld-link -r); tools/scope_module.py --format coff renames each
    # module's private symbols per object with llvm-objcopy, so only objcopy and nm are needed.
    get_filename_component(MP_WIN_LLVM_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_program(MP_OBJCOPY NAMES llvm-objcopy ${CMAKE_OBJCOPY} objcopy
        HINTS "${MP_WIN_LLVM_BIN}" REQUIRED)
    find_program(MP_NM NAMES llvm-nm ${CMAKE_NM} nm HINTS "${MP_WIN_LLVM_BIN}" REQUIRED)
    set(MP_LD_BFD "")
elseif(APPLE)
    # Mach-O (macOS, iOS) has no ld.bfd either; tools/scope_module.py --format macho renames
    # per object like the COFF mode. Apple's own objcopy does not exist, so llvm-objcopy and
    # llvm-nm come from Homebrew's llvm (or LLVM_BIN, or the compiler's directory).
    get_filename_component(MP_APPLE_LLVM_BIN "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set(_mp_llvm_hints "${MP_APPLE_LLVM_BIN}" "$ENV{LLVM_BIN}"
        /opt/homebrew/opt/llvm/bin /usr/local/opt/llvm/bin)
    find_program(_mp_brew brew)
    if(_mp_brew)
        execute_process(COMMAND "${_mp_brew}" --prefix llvm OUTPUT_VARIABLE _mp_brew_llvm
            OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET RESULT_VARIABLE _mp_brew_rc)
        if(_mp_brew_rc EQUAL 0 AND _mp_brew_llvm)
            list(APPEND _mp_llvm_hints "${_mp_brew_llvm}/bin")
        endif()
    endif()
    find_program(MP_OBJCOPY NAMES llvm-objcopy HINTS ${_mp_llvm_hints} REQUIRED)
    find_program(MP_NM NAMES llvm-nm HINTS ${_mp_llvm_hints} REQUIRED)
    set(MP_LD_BFD "")
else()
    find_program(MP_LD_BFD NAMES ld.bfd ld REQUIRED)
    find_program(MP_OBJCOPY NAMES ${CMAKE_OBJCOPY} objcopy REQUIRED)
    find_program(MP_NM NAMES ${CMAKE_NM} nm REQUIRED)
endif()
set(MP_MODULE_DIR "${CMAKE_BINARY_DIR}/modules")
set(MP_MODULE_REGISTRY "${CMAKE_BINARY_DIR}/generated/compiled_modules.inc")

# modules.txt: one "Name;obj;obj" line per module.
set(_mp_modlist "")
foreach(m ${MP_MODULES})
    string(APPEND _mp_modlist "${m};$<JOIN:$<TARGET_OBJECTS:mp_mod_${m}>,;>\n")
endforeach()
file(GENERATE OUTPUT "${MP_MODULE_DIR}/modules.txt" CONTENT "${_mp_modlist}")

# The registry only needs the raw module objects (it names who defines RELMain/RELExit), so it
# can be an input of platform/compiled_modules.cpp without a cycle through the scoping step.
set(_mp_mod_objs)
foreach(m ${MP_MODULES})
    list(APPEND _mp_mod_objs $<TARGET_OBJECTS:mp_mod_${m}>)
endforeach()
add_custom_command(OUTPUT "${MP_MODULE_REGISTRY}"
    COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/scope_module.py" registry
            --modules "${MP_MODULE_DIR}/modules.txt" --out "${MP_MODULE_REGISTRY}" --nm "${MP_NM}"
    DEPENDS ${_mp_mod_objs} "${CMAKE_CURRENT_SOURCE_DIR}/tools/scope_module.py"
    COMMENT "Generating compiled-module registry" VERBATIM)
add_custom_target(mp_module_registry DEPENDS "${MP_MODULE_REGISTRY}")

# Called once the other object libraries exist. Produces build/modules/<Name>.o for every module
# and returns the list in MP_SCOPED_MODULE_OBJECTS.
function(mp_scope_modules)
    set(others)
    foreach(t ${ARGN})
        list(APPEND others $<TARGET_OBJECTS:${t}>)
    endforeach()
    set(content "")
    foreach(t ${ARGN})
        string(APPEND content "$<JOIN:$<TARGET_OBJECTS:${t}>,\n>\n")
    endforeach()
    file(GENERATE OUTPUT "${MP_MODULE_DIR}/others.txt" CONTENT "${content}")
    set(outs)
    set(scope_args --ld "${MP_LD_BFD}")
    set(scope_deps)
    if(WIN32 OR APPLE)
        # One scoped object per input object, at paths known now: <Name>/<index>_<source>.obj, in
        # the order $<TARGET_OBJECTS> lists the compiled sources. The tool checks the counts.
        if(WIN32)
            set(scope_format coff)
            set(obj_ext obj)
        else()
            set(scope_format macho)
            set(obj_ext o)
        endif()
        set(outlist "")
        foreach(m ${MP_MODULES})
            set(i 0)
            string(APPEND outlist "${m}")
            foreach(src ${MP_MODULE_${m}_SOURCES})
                if(src MATCHES "\\.(c|cc|cpp|cxx|C)$")
                    get_filename_component(base "${src}" NAME)
                    set(o "${MP_MODULE_DIR}/${m}/${i}_${base}.${obj_ext}")
                    list(APPEND outs "${o}")
                    string(APPEND outlist ";${o}")
                    math(EXPR i "${i} + 1")
                endif()
            endforeach()
            string(APPEND outlist "\n")
        endforeach()
        file(WRITE "${MP_MODULE_DIR}/outputs.txt.tmp" "${outlist}")
        file(COPY_FILE "${MP_MODULE_DIR}/outputs.txt.tmp" "${MP_MODULE_DIR}/outputs.txt" ONLY_IF_DIFFERENT)
        file(REMOVE "${MP_MODULE_DIR}/outputs.txt.tmp")
        set(scope_args --format ${scope_format} --outputs "${MP_MODULE_DIR}/outputs.txt")
        set(scope_deps "${MP_MODULE_DIR}/outputs.txt")
    else()
        foreach(m ${MP_MODULES})
            list(APPEND outs "${MP_MODULE_DIR}/${m}.o")
        endforeach()
    endif()
    add_custom_command(OUTPUT ${outs}
        COMMAND ${Python3_EXECUTABLE} "${CMAKE_CURRENT_SOURCE_DIR}/tools/scope_module.py" scope
                --modules "${MP_MODULE_DIR}/modules.txt" --others "${MP_MODULE_DIR}/others.txt"
                --outdir "${MP_MODULE_DIR}" ${scope_args} --objcopy "${MP_OBJCOPY}" --nm "${MP_NM}"
        DEPENDS ${_mp_mod_objs} ${others} "${CMAKE_CURRENT_SOURCE_DIR}/tools/scope_module.py"
                ${scope_deps}
        COMMENT "Scoping REL modules" VERBATIM)
    add_custom_target(mp_modules DEPENDS ${outs})
    set(MP_SCOPED_MODULE_OBJECTS ${outs} PARENT_SCOPE)
endfunction()

# The port's own engine-independent sources: SDK shims and stubs, and the
# glibc floor. They compile against Aurora's headers alone, which is what
# keeps them verified while the game cannot link. The engine-facing platform
# files (entry point, debug UI, textures, prompts, randomizer, smoke, disc
# resources) need Echoes' game types and are still Metroid-Prime-shaped; see
# platform/README.md.
add_library(mp_platform OBJECT
    platform/entry.cpp
    platform/port_disc_version.cpp
    platform/compiled_modules.cpp
    platform/rel.cpp
    platform/shims.cpp
    platform/sdk_stubs.cpp
    platform/port_settings.cpp
    platform/port_collision_view.cpp
    platform/port_echo_effects.cpp
    platform/port_mods.cpp
    platform/port_mods_pak.cpp
    platform/port_suit_colours.cpp
    platform/port_suit_colours_disc.cpp
    platform/input/port_input_engine.cpp
    platform/input/port_input_bindings.cpp
    platform/input/port_custom_actions.cpp
    platform/glibc_compat.c)
set_source_files_properties(platform/compiled_modules.cpp PROPERTIES
    OBJECT_DEPENDS "${MP_MODULE_REGISTRY}")
target_include_directories(mp_platform PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    platform/include
    extern/aurora/include
    extern/musyx-port/include
    include)
target_compile_definitions(mp_platform PRIVATE TARGET_PC AURORA MUSY_TARGET=MUSY_TARGET_PC
    MUSY_VERSION_MAJOR=2 MUSY_VERSION_MINOR=0 MUSY_VERSION_PATCH=3)

# Touch controls: Android draws them in Java (TouchControlsView); iOS draws them in C++
# (platform/debug_ui/touch_overlay.cpp). The desktop switch builds that overlay on a host build so
# it can be tried without a device; the console's `finger` command sends the touches.
option(MP_TOUCH_OVERLAY_DESKTOP "Draw the touch controls on a desktop build (testing)" OFF)
if(ANDROID OR IOS)
    target_compile_definitions(mp_platform PRIVATE PORT_TOUCH_CONTROLS)
endif()
if(IOS)
    target_compile_definitions(mp_platform PRIVATE PORT_TOUCH_OVERLAY)
endif()
if(MP_TOUCH_OVERLAY_DESKTOP AND NOT ANDROID)
    target_compile_definitions(mp_platform PRIVATE PORT_TOUCH_CONTROLS PORT_TOUCH_OVERLAY)
endif()

# The gcov flush hook of a coverage build: a run must leave its .gcda behind however it ends (a
# clean quit, the harness's SIGTERM, a Ctrl-C). It is compiled only into a coverage build, so
# the normal build does not even see the file. See platform/port_coverage.cpp.
if(MP_PORT_COVERAGE)
    target_sources(mp_platform PRIVATE platform/port_coverage.cpp)
    target_compile_definitions(mp_platform PRIVATE MP_PORT_COVERAGE=1)
endif()

# The process entry point. It is compiled but not linked: it builds the OS
# context and memory system the game's entry takes, and those constructors
# are still upstream work (see PORT_NOTES.md).
add_library(mp_port_entry OBJECT platform/main.cpp)
# generated/port_build_info.h: MP_BUILD_REVISION (short git hash, "-dirty" if modified), which
# main.cpp prints at startup. The script rewrites the header only when the text changes.
add_custom_target(port_build_info
    COMMAND ${CMAKE_COMMAND}
        "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DOUTPUT_HEADER=${CMAKE_BINARY_DIR}/generated/port_build_info.h"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/BuildRevision.cmake"
    BYPRODUCTS "${CMAKE_BINARY_DIR}/generated/port_build_info.h"
    VERBATIM)
add_dependencies(mp_port_entry port_build_info)
# PrimedGun Echoes' version for --version.
target_compile_definitions(mp_port_entry PRIVATE MP_PRIMEDGUN_VERSION="${MP_PRIMEDGUN_VERSION}")
target_include_directories(mp_port_entry PRIVATE
    "${CMAKE_BINARY_DIR}/generated"
    platform/include
    extern/aurora/include
    extern/musyx-port/include
    include)
target_compile_definitions(mp_port_entry PRIVATE TARGET_PC AURORA MUSY_TARGET=MUSY_TARGET_PC
    MUSY_VERSION_MAJOR=2 MUSY_VERSION_MINOR=0 MUSY_VERSION_PATCH=3)

# The entry point installs the coverage hook and asks for the shutdown dump (platform/main.cpp).
if(MP_PORT_COVERAGE)
    target_compile_definitions(mp_port_entry PRIVATE MP_PORT_COVERAGE=1)
endif()

if(MP_SDK_HEADERS_ONLY)
    # Aurora sets these on its own targets; the header-only build has to state them.
    target_compile_definitions(mp_game PUBLIC TARGET_PC AURORA)
    foreach(t ${MP_MODULE_OBJECT_TARGETS})
        target_compile_definitions(${t} PUBLIC TARGET_PC AURORA)
    endforeach()
    target_compile_definitions(mp_platform PRIVATE TARGET_PC AURORA MUSY_TARGET=MUSY_TARGET_PC
    MUSY_VERSION_MAJOR=2 MUSY_VERSION_MINOR=0 MUSY_VERSION_PATCH=3)
    target_compile_definitions(mp_port_entry PRIVATE TARGET_PC AURORA MUSY_TARGET=MUSY_TARGET_PC
    MUSY_VERSION_MAJOR=2 MUSY_VERSION_MINOR=0 MUSY_VERSION_PATCH=3)

    mp_scope_modules(mp_game mp_platform mp_port_entry)

    # REL module runtime tests. The runtime is port code (see PORT_NOTES.md), so
    # these need neither Aurora's libraries nor a GPU device.
    set(MP_REL_TEST_SOURCES platform/rel.cpp)

    add_executable(port_rel_tests tests/port_rel_synthetic.cpp ${MP_REL_TEST_SOURCES})
    target_include_directories(port_rel_tests PRIVATE platform/include)
    add_test(NAME port_rel_tests COMMAND port_rel_tests)
    set_tests_properties(port_rel_tests PROPERTIES TIMEOUT 30 LABELS port)

    add_executable(port_rel_real_tests tests/port_rel_real.cpp ${MP_REL_TEST_SOURCES})
    target_include_directories(port_rel_real_tests PRIVATE platform/include)
    if(MP_REL_FIXTURE AND IS_DIRECTORY "${MP_REL_FIXTURE}")
        add_test(NAME port_rel_real_tests
            COMMAND port_rel_real_tests --dir "${MP_REL_FIXTURE}" "${MP_DOL_SYMBOLS}")
    else()
        add_test(NAME port_rel_real_tests
            COMMAND port_rel_real_tests "${MP_REL_FIXTURE}" "${MP_DOL_SYMBOLS}")
    endif()
    set_tests_properties(port_rel_real_tests PROPERTIES
        TIMEOUT 30 LABELS port SKIP_RETURN_CODE 77)

    # Where the REL arena lands on the path Android takes. bionic defines
    # MAP_FIXED_NOREPLACE but not MAP_32BIT, so the fallback is the /proc/self/maps gap
    # scan; MP_ARENA_FORCE_PORTABLE selects that same fallback on a host that does have
    # MAP_32BIT (see the comment on the hook in platform/rel.cpp), which is the only way
    # to run Android's placement logic without a phone. The other test targets must not
    # carry the define: they cover the MAP_32BIT path.
    add_executable(port_arena_placement_tests tests/port_arena_placement.cpp platform/rel.cpp)
    target_include_directories(port_arena_placement_tests PRIVATE platform/include)
    target_compile_definitions(port_arena_placement_tests PRIVATE MP_ARENA_FORCE_PORTABLE)
    add_test(NAME port_arena_placement_tests COMMAND port_arena_placement_tests)
    set_tests_properties(port_arena_placement_tests PROPERTIES TIMEOUT 30 LABELS port)

    add_executable(port_save_trilogy_tests tests/port_save_trilogy.cpp platform/port_save_trilogy.cpp
        platform/port_save_trilogy_payload.cpp)
    target_include_directories(port_save_trilogy_tests PRIVATE platform/include)
    # The fixtures are real saves (untracked: they carry the game's banner and icon); the test
    # only runs where a copy sits in tests/fixtures/trilogy.
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/trilogy/01-firstboot.bin)
        add_test(NAME port_save_trilogy_tests
            COMMAND port_save_trilogy_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/trilogy)
        set_tests_properties(port_save_trilogy_tests PROPERTIES TIMEOUT 30 LABELS port)
    endif()

    add_executable(port_rando_models_tests tests/port_rando_models.cpp platform/port_rando_models.cpp)
    target_include_directories(port_rando_models_tests PRIVATE platform/include)
    add_test(NAME port_rando_models_tests COMMAND port_rando_models_tests)
    set_tests_properties(port_rando_models_tests PROPERTIES TIMEOUT 30 LABELS port)

    add_executable(port_rando_world_tests tests/port_rando_world.cpp platform/port_rando_world.cpp)
    target_include_directories(port_rando_world_tests PRIVATE platform/include)
    add_test(NAME port_rando_world_tests COMMAND port_rando_world_tests)
    set_tests_properties(port_rando_world_tests PROPERTIES TIMEOUT 30 LABELS port)

    add_executable(port_rando_logic_tests tests/port_rando_logic.cpp platform/port_rando_logic.cpp
        platform/port_rando_world.cpp)
    target_include_directories(port_rando_logic_tests PRIVATE platform/include)
    add_test(NAME port_rando_logic_tests COMMAND port_rando_logic_tests)
    set_tests_properties(port_rando_logic_tests PROPERTIES TIMEOUT 30 LABELS port)

    add_executable(port_rando_gen_tests tests/port_rando_gen.cpp platform/port_rando_gen.cpp
        platform/port_rando_logic.cpp platform/port_rando_world.cpp)
    target_include_directories(port_rando_gen_tests PRIVATE platform/include)
    add_test(NAME port_rando_gen_tests COMMAND port_rando_gen_tests)
    set_tests_properties(port_rando_gen_tests PROPERTIES TIMEOUT 120 LABELS port)

    add_executable(port_entry_tests tests/port_entry_tests.cpp platform/entry.cpp)
    target_include_directories(port_entry_tests PRIVATE platform/include extern/aurora/include)
    target_compile_definitions(port_entry_tests PRIVATE TARGET_PC)
    add_test(NAME port_entry_tests COMMAND port_entry_tests)
    set_tests_properties(port_entry_tests PROPERTIES TIMEOUT 30 LABELS port)

    message(STATUS
        "MP_SDK_HEADERS_ONLY=ON: building the game sources against Aurora's headers "
        "only (no Aurora, no executable). Set -DMP_SDK_HEADERS_ONLY=OFF once the "
        "decompilation is complete enough to link. See PORT_NOTES.md.")
    return()
endif()

# PC VR on Vulkan (platform/vr/openxr_vulkan_direct.cpp and Aurora's direct bridge,
# lib/webgpu/vulkan_direct_interop.cpp) compiles against the pinned Vulkan-Headers; the
# Quest build has the NDK's. It needs PrimedGun's patched Dawn (tools/Build-WindowsDawn.ps1,
# tools/build-linux-dawn.sh); with the stock one only Vulkan VR reports it unavailable.
if(MP_ENABLE_OPENXR AND (WIN32 OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT ANDROID)))
    include(FetchContent)
    # Vulkan-Headers' optional C++20 module needs `import std`; nothing here uses it.
    set(VULKAN_HEADERS_ENABLE_MODULE OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(vulkan_headers
        URL https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v1.4.335.tar.gz
        URL_HASH SHA256=8ee39bee575bdccc1ecacd0bdb26f181841de35d7409a3eca468c6b622daa2f1
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(vulkan_headers)
    set(AURORA_VULKAN_DIRECT_HEADERS Vulkan::Headers)
endif()

add_subdirectory(extern/aurora EXCLUDE_FROM_ALL)
if(TARGET aurora_mtx)
    target_compile_definitions(aurora_mtx PRIVATE MTX_USE_PS=1)
endif()

# platform/ai_dma.cpp is the GameCube AI DMA path on the host, and it is the port's
# implementation of all five AI DMA entry points (Aurora's dolphin/ai.h declares
# them and implements none). It is a separate target rather than part of mp_platform
# because it is the one port source that is not engine-independent: it includes
# SDL3, which only exists once Aurora has been added below and fetched it. That
# also keeps tools/probe_sources.sh honest - it covers mp_platform and
# mp_port_entry, which compile against Aurora's headers alone, and this file is
# syntax-checked by the full build instead.
# OpenSSL gives the HTTPS client (platform/port_ws.cpp) its TLS, for the update check. On the desktop
# it is optional: without it the port still builds and the check fails with a clear error. On Android
# it is built from source (cmake/AndroidOpenSSL.cmake), because the NDK has no TLS library and a
# find_package that quietly finds nothing is how an APK ends up unable to reach GitHub. Leaving it
# out there has to be asked for. Mirrors the Prime 1 port's CMakeLists.txt.
option(MP_ALLOW_NO_TLS "Android: build without OpenSSL, so the update check's https:// is refused" OFF)
if(ANDROID)
    if(NOT MP_ALLOW_NO_TLS)
        include(cmake/AndroidOpenSSL.cmake)
    endif()
else()
    find_package(OpenSSL)
endif()
function(mp_websocket_tls target)
    if(OpenSSL_FOUND)
        target_compile_definitions(${target} PRIVATE MP_HAVE_OPENSSL)
        target_link_libraries(${target} PRIVATE OpenSSL::SSL OpenSSL::Crypto)
        if(WIN32)
            target_link_libraries(${target} PRIVATE crypt32)
        endif()
        if(MP_OPENSSL_BUILD_TARGET)
            add_dependencies(${target} ${MP_OPENSSL_BUILD_TARGET})
        endif()
    endif()
endfunction()
if(OpenSSL_FOUND)
    message(STATUS "OpenSSL ${OPENSSL_VERSION} found: https:// enabled")
else()
    message(STATUS "OpenSSL not found: https:// disabled")
endif()

if(AURORA_SDL3_TARGET)
    add_library(mp_port_audio OBJECT platform/ai_dma.cpp platform/port_controls.cpp
        platform/port_save.cpp platform/port_save_convert.cpp platform/port_save_trilogy.cpp platform/port_save_trilogy_payload.cpp platform/port_savestate.cpp platform/port_beam_ammo.cpp platform/port_savestate_room.cpp platform/port_savestate_fields.cpp platform/port_entity_schema.cpp platform/port_statedump.cpp platform/port_savestate_format.cpp platform/port_randomizer.cpp platform/port_rando_gen.cpp platform/port_rando_models.cpp platform/port_rando_world.cpp platform/port_rando_logic.cpp platform/port_logfile.cpp platform/port_breadcrumb.cpp platform/port_pickup_presentation.cpp
        platform/port_crash.cpp platform/port_watchdog.cpp platform/port_motion_watch.cpp platform/port_memory_log.cpp platform/port_storage_report.cpp
        platform/port_pointer.cpp platform/port_pointer_menu.cpp
        platform/port_events.cpp platform/port_vpads.cpp platform/port_livesplit.cpp platform/port_harness.cpp platform/port_mouse.cpp
        platform/port_radial.cpp
        platform/port_warp.cpp platform/port_boss_fight.cpp platform/port_freecam.cpp platform/port_third_person.cpp platform/port_photo.cpp platform/port_console.cpp platform/port_overlay.cpp platform/port_map_pickups.cpp platform/port_map_batch.cpp platform/port_disc_replace.cpp
        platform/port_gyro_motion.cpp platform/port_steam_triton.cpp
        platform/port_dynamic_res.cpp platform/port_video.cpp platform/port_gpu_driver.cpp platform/port_imgui_fonts.cpp
        platform/port_data_folder.cpp
        platform/port_json.cpp platform/port_ws.cpp platform/port_update_check.cpp
        platform/debug_ui/audio.cpp platform/debug_ui/card_data.cpp platform/debug_ui/cheats.cpp platform/debug_ui/controls.cpp platform/debug_ui/multiplayer.cpp platform/debug_ui/debug.cpp
        platform/debug_ui/enhancements.cpp platform/debug_ui/tracker.cpp
        platform/debug_ui/game_sections.cpp platform/debug_ui/mods.cpp platform/debug_ui/performance.cpp platform/debug_ui/randomizer.cpp
        platform/debug_ui/savestates.cpp platform/debug_ui/search.cpp platform/debug_ui/settings.cpp
        platform/debug_ui/photo.cpp platform/debug_ui/tabs.cpp platform/debug_ui/ui_common.cpp platform/debug_ui/video.cpp
        platform/debug_ui/window.cpp platform/debug_ui/touch_overlay.cpp
        platform/port_touch.cpp platform/port_touch_jni.cpp platform/touch_pad.cpp
        platform/input/port_input_remap_ui.cpp
        platform/input/port_input_devices.cpp platform/input/port_steam_triton_hid.cpp
        platform/input/port_input_user_presets.cpp platform/input/port_input_user_presets_store.cpp
        platform/port_embedded.cpp platform/port_textures.cpp platform/port_zip.cpp platform/port_prime1_tweaks.cpp platform/port_prompts.cpp platform/port_prompt_ring.cpp platform/port_game_ui.cpp platform/port_game_ui_page.cpp platform/port_cheats.cpp platform/port_play_options.cpp platform/port_special_menu.cpp platform/port_skip_prompt.cpp platform/port_menu_hint.cpp platform/port_resume_prompt.cpp platform/port_shader_toast.cpp platform/port_note_toast.cpp platform/port_update_toast.cpp
        platform/port_discord.cpp
        platform/port_disc_verify.cpp
        platform/port_disc_verify_core.cpp)
    # port_crash.cpp prints MP_BUILD_REVISION in its report.
    add_dependencies(mp_port_audio port_build_info)
    target_include_directories(mp_port_audio PRIVATE
        "${CMAKE_BINARY_DIR}/generated"
        platform/include
        extern/aurora/include
        extern/musyx-port/include
        include
        $<TARGET_PROPERTY:${AURORA_SDL3_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(mp_port_audio PRIVATE TARGET_PC AURORA
        MUSY_TARGET=MUSY_TARGET_PC)
    if(MP_PORT_COVERAGE)
        # port_console.cpp's `covdump` (platform/port_coverage.cpp).
        target_compile_definitions(mp_port_audio PRIVATE MP_PORT_COVERAGE=1)
    endif()
    # The F1 overlay and the touch overlay (platform/debug_ui) are built here, not in mp_platform.
    if(ANDROID OR IOS OR MP_TOUCH_OVERLAY_DESKTOP)
        target_compile_definitions(mp_port_audio PRIVATE PORT_TOUCH_CONTROLS)
    endif()
    if(IOS OR (MP_TOUCH_OVERLAY_DESKTOP AND NOT ANDROID))
        target_compile_definitions(mp_port_audio PRIVATE PORT_TOUCH_OVERLAY)
    endif()
    # The entity schema table holds thousands of accessor lambdas, each its own COMDAT
    # section on COFF: past the 65k sections an object holds without /bigobj.
    if(MSVC)
        set_source_files_properties(platform/port_entity_schema.cpp PROPERTIES COMPILE_OPTIONS /bigobj)
    endif()
    mp_signed_char(mp_port_audio)
    mp_websocket_tls(mp_port_audio)
    # aurora::core carries ImGui's include directory, which the F1 overlay builds against.
    target_link_libraries(mp_port_audio PRIVATE ${AURORA_SDL3_TARGET} aurora::core)
    # port_zip.cpp includes <zlib.h>: Aurora provides ZLIB::ZLIB (system or fetched zlib-ng),
    # and Windows has no system header to fall back on.
    if(TARGET ZLIB::ZLIB)
        target_link_libraries(mp_port_audio PRIVATE ZLIB::ZLIB)
    endif()
    # platform/main.cpp turns fd 1 and fd 2 into logcat lines and resolves its directories
    # through SDL_GetPrefPath on Android, so the entry object needs SDL3's headers there.
    # AURORA_SDL3_TARGET only exists once Aurora has been added, which is why this is here
    # rather than with the target itself; the desktop path needs it for the disc message and
    # picker.
    target_include_directories(mp_port_entry PRIVATE
        $<TARGET_PROPERTY:${AURORA_SDL3_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)

    # PrimedGun Echoes: the VR host layer (platform/vr, from the Metroid Prime VR fork). The first
    # set is always built, with stubs when OpenXR is off, so the game's PortVr calls link either
    # way; the rest needs the OpenXR loader.
    add_library(mp_port_vr OBJECT
        platform/port_cannon_repair.cpp
    platform/port_offhand_repair.cpp
        platform/vr/vr_cannon_repair.cpp
        platform/vr/vr_host_echoes.cpp
        platform/vr/vr_settings.cpp
        platform/vr/prime_vr_policy.cpp
        platform/vr/openxr_controller_snapshot.cpp
        platform/vr/openxr_integration.cpp
        platform/vr/vr_pad.cpp
        platform/vr/vr_view.cpp
        platform/vr/vr_offhand.cpp
        platform/port_samus_hand.cpp
        platform/vr/vr_wrist_visor.cpp
        platform/vr/vr_helmet.cpp
        platform/vr/vr_look_scan.cpp
        platform/vr/vr_menu.cpp
        platform/vr/vr_debug_tab.cpp)
    target_include_directories(mp_port_vr PRIVATE
        "${CMAKE_BINARY_DIR}/generated"
        platform/include
        platform
        extern/aurora/include
        extern/musyx-port/include
        include
        launcher/core
        $<TARGET_PROPERTY:${AURORA_SDL3_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(mp_port_vr PRIVATE TARGET_PC AURORA MUSY_TARGET=MUSY_TARGET_PC
        BUILD_VERSION=0 VERSION=0)
    mp_signed_char(mp_port_vr)
    target_link_libraries(mp_port_vr PRIVATE ${AURORA_SDL3_TARGET} aurora::core)
    if(MP_ENABLE_SMOKE_DRIVER)
        target_compile_definitions(mp_port_vr PRIVATE MP_ENABLE_SMOKE_DRIVER)
    endif()
    if(MP_ENABLE_OPENXR)
        target_sources(mp_port_vr PRIVATE
            platform/vr/openxr_runtime.cpp
            platform/vr/openxr_diagnostics.cpp
            platform/vr/openxr_passthrough.cpp
            platform/vr/openxr_settings_panel.cpp
            platform/vr/openxr_input.cpp
            # The VR menu's TEXTURES tab applies the launcher's cannon texture slots.
            launcher/core/cannon_textures.cpp)
        target_compile_definitions(mp_port_vr PRIVATE MP_ENABLE_OPENXR=1)
        target_link_libraries(mp_port_vr PRIVATE ${MP_OPENXR_TARGET})
        if(WIN32)
            # D3D12, or Vulkan through direct presentation on Dawn's own device (PrimedGun's
            # patched Dawn), as the graphics_backend setting picks.
            target_sources(mp_port_vr PRIVATE
                platform/vr/openxr_d3d12.cpp
                platform/vr/openxr_vulkan_direct.cpp)
            target_link_libraries(mp_port_vr PRIVATE Vulkan::Headers)
        elseif(ANDROID)
            # The Quest: the loader's Android glue, and two Vulkan backends: direct
            # presentation on Dawn's own device (PrimedGun's patched Dawn), or Wiicompiled's
            # VkDevice of the runtime's own that meets Dawn's on AHardwareBuffers.
            target_sources(mp_port_vr PRIVATE
                platform/vr/openxr_android.cpp
                platform/vr/openxr_vulkan.cpp
                platform/vr/openxr_vulkan_direct.cpp)
        elseif(MP_VISIONOS)
            # Apple Vision Pro: Dawn Metal on one side, the visionOS provider's IOSurface
            # swapchains on the other (Aurora's lib/webgpu/metal_interop.cpp in between).
            target_sources(mp_port_vr PRIVATE platform/vr/openxr_metal.mm)
            set_source_files_properties(platform/vr/openxr_metal.mm PROPERTIES COMPILE_OPTIONS -fobjc-arc)
        else()
            # Linux: Vulkan through direct presentation on Dawn's own device, the one binding
            # Linux runtimes (SteamVR, Monado, WiVRn) and PrimedGun's patched Dawn share
            # (tools/build-linux-dawn.sh). As on Windows, Vulkan is reached through the
            # runtime's and Dawn's loaders, so only the headers are needed.
            target_sources(mp_port_vr PRIVATE
                platform/vr/openxr_vulkan_direct.cpp)
            target_link_libraries(mp_port_vr PRIVATE Vulkan::Headers)
        endif()
        # The platform files that call into the VR layer (main.cpp, port_events.cpp, the F1 page).
        target_compile_definitions(mp_port_entry PRIVATE MP_ENABLE_OPENXR=1)
        target_compile_definitions(mp_port_audio PRIVATE MP_ENABLE_OPENXR=1)
        target_compile_definitions(mp_platform PRIVATE MP_ENABLE_OPENXR=1)
    endif()
else()
    message(FATAL_ERROR
        "platform/ai_dma.cpp needs SDL3, but Aurora provided no AURORA_SDL3_TARGET. "
        "The game links AIInitDMA/AIStartDMA/AIGetDMAStartAddr/AIRegisterDMACallback "
        "from it, so without SDL the port cannot link.")
endif()

# MusyX is the game's audio engine; the vendored fork is portable. Echoes uses 2.0.3 (as in
# configure.py): its group-stack API (sndStack*) and per-stack ARAM only exist from 2.0.2.
set(MUSYX_VERSION_PATCH 3 CACHE STRING "" FORCE)
add_subdirectory(extern/musyx-port EXCLUDE_FROM_ALL)
mp_signed_char(musyx)

target_link_libraries(mp_game PUBLIC
    aurora::core aurora::gx aurora::gd aurora::si aurora::vi aurora::pad
    aurora::mtx aurora::os aurora::dvd aurora::thp aurora::card
    musyx)
foreach(t ${MP_MODULE_OBJECT_TARGETS})
    target_link_libraries(${t} PRIVATE
        aurora::core aurora::gx aurora::gd aurora::si aurora::vi aurora::pad
        aurora::mtx aurora::os aurora::dvd aurora::thp aurora::card musyx)
endforeach()

# Which GX pipeline-cache key fields never change the pipeline (tools/pipeline_key_audit.cpp).
# Desktop only, not built by default: ninja -C build-port-link pipeline_key_audit.
if(NOT ANDROID AND NOT IOS)
    add_executable(pipeline_key_audit EXCLUDE_FROM_ALL tools/pipeline_key_audit.cpp)
    target_include_directories(pipeline_key_audit PRIVATE extern/aurora/lib)
    target_compile_definitions(pipeline_key_audit PRIVATE WEBGPU_DAWN)
    target_link_libraries(pipeline_key_audit PRIVATE aurora::core aurora::gx aurora::gd aurora::si aurora::vi
        aurora::pad aurora::mtx aurora::os aurora::dvd aurora::card absl::btree absl::flat_hash_map sqlite3
        Tracy::TracyClient PNG::PNG)
endif()

# The touch overlay's virtual gamepad, on the host. `platform/touch_pad.cpp` is platform
# independent by construction (that is the whole point of the file), so its axis conversion
# and button mapping can be checked without a phone - and a wrong mapping is otherwise only
# visible on one, which is where nobody runs tests. MP1 has the same target, and like MP1's
# it is not behind BUILD_TESTING: some dependency of Aurora forces that variable to OFF
# internally (build-port-link/CMakeCache.txt), so a condition on it would silently drop the
# test.
# PrimedGun Echoes: the launcher's Qt-free core (settings.cfg editing, the key table, the disc
# check, the PrimedGun settings import), which port_launcher_tests checks, and the Qt window.
add_subdirectory(launcher/core)
if(MP_BUILD_QUEST_LAUNCHER)
    add_subdirectory(launcher/jni)
endif()
if(MP_BUILD_LAUNCHER)
    # Its Qt UI tests (launcher/CMakeLists.txt) register with CTest from that folder.
    enable_testing()
    set(MP_BUILD_TESTS ON)
    add_subdirectory(launcher)
endif()

if(AURORA_SDL3_TARGET)
    enable_testing()
    # Every F1 row is in platform/port_settings_index.inc (the settings search) and every settings key
    # in docs/SETTINGS.md (tools/check_settings_index.py, MP1's checker).
    add_test(NAME port_settings_index COMMAND ${Python3_EXECUTABLE} -I
        ${CMAKE_CURRENT_SOURCE_DIR}/tools/check_settings_index.py ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(port_settings_index PROPERTIES TIMEOUT 30 LABELS port)
    # tools/scope_module.py --format macho on arm64-apple-macos objects; skipped (77) when the
    # llvm-mingw clang the test borrows is absent.
    add_test(NAME port_scope_macho
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/port_scope_macho_test.py)
    set_tests_properties(port_scope_macho PROPERTIES TIMEOUT 60 LABELS port SKIP_RETURN_CODE 77)
    # The pipeline cache seed holds only current, retail rows (tools/pipeline_seed.py check).
    add_test(NAME port_pipeline_seed
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/pipeline_seed.py check)
    set_tests_properties(port_pipeline_seed PROPERTIES TIMEOUT 60 LABELS port)
    # PrimedGun's seed is at this build's GX layout epoch (aurora ignores it otherwise), retail,
    # normalised and twinned (tools/primedgun_seed.py explains rebuilding it).
    add_test(NAME port_primedgun_pipeline_seed
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/primedgun_seed.py check)
    set_tests_properties(port_primedgun_pipeline_seed PROPERTIES TIMEOUT 60 LABELS port)
    # Every command in the console's table is documented in docs/CONSOLE.md.
    add_test(NAME port_console_docs
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/port_console_docs.py
                ${CMAKE_CURRENT_SOURCE_DIR})
    set_tests_properties(port_console_docs PROPERTIES TIMEOUT 15 LABELS port)
    # The generated entity field schema (tools/gen_entity_schema.py): it compiles the
    # accessors against every entity header, as mp_port_audio does.
    add_executable(port_entity_schema_tests tests/port_entity_schema.cpp platform/port_entity_schema.cpp)
    target_include_directories(port_entity_schema_tests PRIVATE platform/include include
        extern/aurora/include extern/musyx-port/include)
    target_compile_definitions(port_entity_schema_tests PRIVATE TARGET_PC AURORA MUSY_TARGET=MUSY_TARGET_PC)
    mp_signed_char(port_entity_schema_tests)
    if(MSVC)
        target_compile_options(port_entity_schema_tests PRIVATE /bigobj)
    endif()
    add_test(NAME port_entity_schema_tests COMMAND port_entity_schema_tests)
    set_tests_properties(port_entity_schema_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The committed entity schema against the headers; skips (77) without clang-19.
    add_test(NAME port_entity_schema_current
        COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/gen_entity_schema.py --check)
    set_tests_properties(port_entity_schema_current PROPERTIES TIMEOUT 300 LABELS port
        SKIP_RETURN_CODE 77)
    # Every settings.cfg key reads back as written (platform/debug_ui/settings.cpp, kSettingKeys); the game
    # binary checks itself and exits before starting.
    add_test(NAME port_settings_roundtrip COMMAND metroid_prime2_port --settings-selftest)
    set_tests_properties(port_settings_roundtrip PROPERTIES TIMEOUT 30 LABELS port
        ENVIRONMENT "MP2_USER_PATH=${CMAKE_CURRENT_BINARY_DIR}/settings-selftest/")
    # F1 > System > Settings > Reset configuration (platform/include/port_config_reset.h). Header-only.
    add_executable(port_radial_tests tests/port_radial.cpp platform/port_radial.cpp)
    target_include_directories(port_radial_tests PRIVATE platform/include)
    add_test(NAME port_radial_tests COMMAND port_radial_tests)
    add_executable(port_radial_retry_tests tests/port_radial_retry.cpp platform/port_radial.cpp)
    target_include_directories(port_radial_retry_tests PRIVATE platform/include)
    add_test(NAME port_radial_retry_tests COMMAND port_radial_retry_tests)
    add_executable(port_radial_latch_tests tests/port_radial_latch.cpp platform/port_radial.cpp)
    target_include_directories(port_radial_latch_tests PRIVATE platform/include)
    add_test(NAME port_radial_latch_tests COMMAND port_radial_latch_tests)
    add_executable(port_radial_touch_tests tests/port_radial_touch.cpp platform/port_radial.cpp)
    find_package(Threads REQUIRED)
    target_include_directories(port_radial_touch_tests PRIVATE platform/include)
    target_link_libraries(port_radial_touch_tests PRIVATE Threads::Threads)
    add_test(NAME port_radial_touch_tests COMMAND port_radial_touch_tests)
    add_executable(port_radial_mouse_tests tests/port_mouse.cpp platform/port_mouse.cpp platform/port_radial.cpp)
    target_include_directories(port_radial_mouse_tests PRIVATE platform/include extern/aurora/include)
    target_link_libraries(port_radial_mouse_tests PRIVATE ${AURORA_SDL3_TARGET})
    add_test(NAME port_radial_mouse_tests COMMAND port_radial_mouse_tests)
    set_tests_properties(port_radial_tests port_radial_retry_tests port_radial_touch_tests port_radial_mouse_tests
        PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_save_framing_tests tests/port_save_framing.cpp src/Kyoto/CCrc32.cpp)
    target_include_directories(port_save_framing_tests PRIVATE platform/include include tests)
    target_compile_options(port_save_framing_tests PRIVATE $<IF:$<BOOL:${MSVC}>,/FIcstdint,-include$<SEMICOLON>cstdint>)
    add_test(NAME port_save_framing_tests COMMAND port_save_framing_tests)
    set_tests_properties(port_save_framing_tests PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_save_layout_tests tests/port_save_layout.cpp)
    target_include_directories(port_save_layout_tests PRIVATE platform/include)
    add_test(NAME port_save_layout_tests COMMAND port_save_layout_tests)
    set_tests_properties(port_save_layout_tests PROPERTIES TIMEOUT 30 LABELS port)

    add_executable(port_save_mirror_tests tests/port_save_mirror.cpp)
    target_include_directories(port_save_mirror_tests PRIVATE platform/include tests)
    add_test(NAME port_save_mirror_tests COMMAND port_save_mirror_tests)
    set_tests_properties(port_save_mirror_tests PROPERTIES TIMEOUT 30 LABELS port)

    # G2ME <-> G2MP save conversion round trip on tests/data/01-G2ME-MetroidPrime2.gci (a real
    # save, untracked like the Trilogy fixtures: registered only where a copy is present).
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/01-G2ME-MetroidPrime2.gci)
        add_executable(port_save_convert_tests tests/port_save_convert.cpp platform/port_save_convert.cpp
            src/Kyoto/CCrc32.cpp)
        target_include_directories(port_save_convert_tests PRIVATE platform/include include tests)
        target_compile_definitions(port_save_convert_tests PRIVATE
            SAVE_FIXTURE="${CMAKE_CURRENT_SOURCE_DIR}/tests/data/01-G2ME-MetroidPrime2.gci")
        target_compile_options(port_save_convert_tests PRIVATE $<IF:$<BOOL:${MSVC}>,/FIcstdint,-include$<SEMICOLON>cstdint>)
        add_test(NAME port_save_convert_tests COMMAND port_save_convert_tests)
        set_tests_properties(port_save_convert_tests PROPERTIES TIMEOUT 30 LABELS port)
    endif()
    # Android's data folder move: the copy engine and the port_paths.txt rewrite (platform/port_data_folder.cpp).
    add_executable(port_data_folder_tests tests/port_data_folder.cpp platform/port_data_folder.cpp)
    target_include_directories(port_data_folder_tests PRIVATE platform/include tests)
    add_test(NAME port_data_folder_tests COMMAND port_data_folder_tests
        ${CMAKE_CURRENT_BINARY_DIR}/data-folder-test)
    set_tests_properties(port_data_folder_tests PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_mods_tests tests/port_mods.cpp platform/port_mods_pak.cpp)
    target_include_directories(port_mods_tests PRIVATE platform/include)
    add_test(NAME port_mods_tests COMMAND port_mods_tests)
    set_tests_properties(port_mods_tests PROPERTIES TIMEOUT 15 LABELS port)
    add_executable(port_mods_disc_tests tests/port_mods_disc.cpp)
    target_include_directories(port_mods_disc_tests PRIVATE platform/include extern/aurora/include)
    target_compile_definitions(port_mods_disc_tests PRIVATE TARGET_PC)
    add_test(NAME port_mods_disc_tests COMMAND port_mods_disc_tests)
    set_tests_properties(port_mods_disc_tests PROPERTIES TIMEOUT 15 LABELS port)
    add_executable(port_suit_colours_tests tests/port_suit_colours.cpp platform/port_suit_colours.cpp)
    target_include_directories(port_suit_colours_tests PRIVATE platform/include)
    add_test(NAME port_suit_colours_tests COMMAND port_suit_colours_tests)
    set_tests_properties(port_suit_colours_tests PROPERTIES TIMEOUT 15 LABELS port)
    # The texture-pack zip reader (platform/port_zip.cpp) against archives the test builds.
    find_package(ZLIB QUIET)
    if(ZLIB_FOUND)
        add_executable(port_zip_tests tests/port_zip.cpp platform/port_zip.cpp)
        target_include_directories(port_zip_tests PRIVATE platform/include tests)
        target_link_libraries(port_zip_tests PRIVATE ZLIB::ZLIB)
        add_test(NAME port_zip_tests COMMAND port_zip_tests)
        set_tests_properties(port_zip_tests PROPERTIES TIMEOUT 30 LABELS port)
    endif()

    # Prime 1's Boost Ball values: the PAK and CTWK parsing (port_prime1_tweaks.h) on files built here.
    add_executable(port_prime1_tweaks_tests tests/port_prime1_tweaks.cpp)
    target_include_directories(port_prime1_tweaks_tests PRIVATE platform/include tests)
    add_test(NAME port_prime1_tweaks_tests COMMAND port_prime1_tweaks_tests)
    set_tests_properties(port_prime1_tweaks_tests PROPERTIES TIMEOUT 15 LABELS port)

    add_executable(port_config_reset_tests tests/port_config_reset.cpp)
    target_include_directories(port_config_reset_tests PRIVATE platform/include)
    add_test(NAME port_config_reset_tests COMMAND port_config_reset_tests
        "${CMAKE_CURRENT_BINARY_DIR}/config-reset-test")
    set_tests_properties(port_config_reset_tests PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_touch_pad_tests tests/touch_pad.cpp platform/touch_pad.cpp)
    target_include_directories(port_touch_pad_tests PRIVATE platform/include extern/aurora/include
        $<TARGET_PROPERTY:${AURORA_SDL3_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)
    target_compile_definitions(port_touch_pad_tests PRIVATE TARGET_PC)
    target_link_libraries(port_touch_pad_tests PRIVATE ${AURORA_SDL3_TARGET})
    add_test(NAME port_touch_pad_tests COMMAND port_touch_pad_tests)
    set_tests_properties(port_touch_pad_tests PROPERTIES TIMEOUT 30 LABELS port)
    # Header-only (port_hold_toggle.h): no Aurora link, no TARGET_PC.
    add_executable(port_hold_toggle_tests tests/port_hold_toggle.cpp)
    target_include_directories(port_hold_toggle_tests PRIVATE platform/include)
    add_test(NAME port_hold_toggle_tests COMMAND port_hold_toggle_tests)
    set_tests_properties(port_hold_toggle_tests PROPERTIES TIMEOUT 30 LABELS port)

    # Header-only (port_input_pad.h): the MP2_INPUT `pN.` prefix parser.
    add_executable(port_input_pad_tests tests/port_input_pad.cpp)
    target_include_directories(port_input_pad_tests PRIVATE platform/include)
    add_test(NAME port_input_pad_tests COMMAND port_input_pad_tests)
    set_tests_properties(port_input_pad_tests PROPERTIES TIMEOUT 30 LABELS port)
    # Header-only (port_input_gate.h): pad 0's neutral-while-F1-is-open gate.
    add_executable(port_input_gate_tests tests/port_input_gate.cpp)
    target_include_directories(port_input_gate_tests PRIVATE platform/include)
    add_test(NAME port_input_gate_tests COMMAND port_input_gate_tests)
    set_tests_properties(port_input_gate_tests PROPERTIES TIMEOUT 30 LABELS port)
    # Quick resume's pure rules (platform/include/port_resume_logic.h). Header-only.
    add_executable(port_resume_logic_tests tests/port_resume_logic.cpp)
    target_include_directories(port_resume_logic_tests PRIVATE platform/include)
    add_test(NAME port_resume_logic_tests COMMAND port_resume_logic_tests)
    set_tests_properties(port_resume_logic_tests PROPERTIES TIMEOUT 30 LABELS port)
    # Pointer menus' pure parts (port_pointer_math.h, port_pointer_gesture.h): letterbox mapping,
    # projection rects, the gesture recogniser. Header-only.
    add_executable(port_pointer_tests tests/port_pointer.cpp)
    target_include_directories(port_pointer_tests PRIVATE platform/include)
    add_test(NAME port_pointer_tests COMMAND port_pointer_tests)
    set_tests_properties(port_pointer_tests PROPERTIES TIMEOUT 30 LABELS port)
    # How menus read the left stick (port_menu_stick.h): reach, slant, hysteresis, repeats.
    add_executable(port_menu_stick_tests tests/port_menu_stick.cpp)
    target_include_directories(port_menu_stick_tests PRIVATE platform/include)
    add_test(NAME port_menu_stick_tests COMMAND port_menu_stick_tests)
    set_tests_properties(port_menu_stick_tests PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_game_text_tests tests/port_game_text.cpp)
    target_include_directories(port_game_text_tests PRIVATE platform/include)
    add_test(NAME port_game_text_tests COMMAND port_game_text_tests)
    set_tests_properties(port_game_text_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The presentation rules (platform/include/port_presentation_rules.h): snapshot freshness, the
    # actor blend's snap rules and the morph ball's pivoted blend. Header-only.
    add_executable(port_presentation_rules_tests tests/port_presentation_rules.cpp)
    target_include_directories(port_presentation_rules_tests PRIVATE platform/include)
    add_test(NAME port_presentation_rules_tests COMMAND port_presentation_rules_tests)
    set_tests_properties(port_presentation_rules_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The tick pair (platform/include/port_tick_pair.h) that swooshes, electric effects and beams
    # blend between ticks with. Header-only.
    add_executable(port_tick_pair_tests tests/port_tick_pair.cpp)
    target_include_directories(port_tick_pair_tests PRIVATE platform/include)
    add_test(NAME port_tick_pair_tests COMMAND port_tick_pair_tests)
    set_tests_properties(port_tick_pair_tests PROPERTIES TIMEOUT 30 LABELS port)
    # Dynamic resolution's controller (platform/port_dynamic_res.cpp, MP1's) on modelled scenes.
    add_executable(port_dynamic_res_tests tests/port_dynamic_res.cpp platform/port_dynamic_res.cpp)
    target_include_directories(port_dynamic_res_tests PRIVATE platform/include)
    add_test(NAME port_dynamic_res_tests COMMAND port_dynamic_res_tests)
    set_tests_properties(port_dynamic_res_tests PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_flick_stick_tests tests/port_flick_stick.cpp)
    target_include_directories(port_flick_stick_tests PRIVATE platform/include)
    add_test(NAME port_flick_stick_tests COMMAND port_flick_stick_tests)
    set_tests_properties(port_flick_stick_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The third-person camera's pure maths (platform/include/port_third_person.h, MP1's).
    add_executable(port_third_person_tests tests/port_third_person.cpp)
    target_include_directories(port_third_person_tests PRIVATE platform/include)
    add_test(NAME port_third_person_tests COMMAND port_third_person_tests)
    set_tests_properties(port_third_person_tests PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_tri_orbit_tests tests/port_tri_orbit.cpp)
    target_include_directories(port_tri_orbit_tests PRIVATE platform/include)
    add_test(NAME port_tri_orbit_tests COMMAND port_tri_orbit_tests)
    set_tests_properties(port_tri_orbit_tests PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_tri_reticle_tests tests/port_tri_reticle.cpp)
    target_include_directories(port_tri_reticle_tests PRIVATE platform/include)
    add_test(NAME port_tri_reticle_tests COMMAND port_tri_reticle_tests)
    set_tests_properties(port_tri_reticle_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The renderer picker's pure logic (platform/include/port_graphics_backend.h).
    add_executable(port_graphics_backend_tests tests/port_graphics_backend.cpp)
    target_include_directories(port_graphics_backend_tests PRIVATE platform/include extern/aurora/include)
    add_test(NAME port_graphics_backend_tests COMMAND port_graphics_backend_tests)
    set_tests_properties(port_graphics_backend_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The input engine (platform/input/port_input_engine.cpp): bindings, chords, contexts and
    # device profiles resolve to the right pad state. Engine-independent: no SDL, Aurora or game.
    add_executable(port_input_engine_tests tests/port_input_engine.cpp
        platform/input/port_input_engine.cpp)
    target_include_directories(port_input_engine_tests PRIVATE platform/include)
    add_test(NAME port_input_engine_tests COMMAND port_input_engine_tests)
    set_tests_properties(port_input_engine_tests PROPERTIES TIMEOUT 30 LABELS port)
    add_executable(port_controller_regressions tests/port_controller_regressions.cpp
        platform/input/port_input_engine.cpp platform/input/port_input_bindings.cpp)
    target_include_directories(port_controller_regressions PRIVATE platform/include extern/aurora/include)
    target_compile_definitions(port_controller_regressions PRIVATE TARGET_PC)
    target_link_libraries(port_controller_regressions PRIVATE ${AURORA_SDL3_TARGET})
    add_test(NAME port_controller_regressions COMMAND port_controller_regressions)
    set_tests_properties(port_controller_regressions PROPERTIES TIMEOUT 30 LABELS port)
    # The gyro filter (platform/port_gyro_motion.cpp, MP1's): calibration, manual calibration,
    # spaces, smoothing and tightening over GamepadMotionHelpers. No SDL, Aurora or game.
    add_executable(port_gyro_motion_tests tests/port_gyro_motion.cpp platform/port_gyro_motion.cpp)
    target_include_directories(port_gyro_motion_tests PRIVATE platform/include)
    add_test(NAME port_gyro_motion_tests COMMAND port_gyro_motion_tests)
    set_tests_properties(port_gyro_motion_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The Steam Controller (2026) and Steam Deck reports (platform/port_steam_triton.cpp): state
    # reports captured from a controller, their axes and scaling, the back buttons and the IMU enable
    # request.
    add_executable(port_steam_triton_tests tests/port_steam_triton.cpp platform/port_steam_triton.cpp
        platform/port_gyro_motion.cpp)
    target_include_directories(port_steam_triton_tests PRIVATE platform/include)
    add_test(NAME port_steam_triton_tests COMMAND port_steam_triton_tests)
    set_tests_properties(port_steam_triton_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The box construction kit's arithmetic (platform/include/port_game_ui_math.h, header-only): a
    # box model's zones from its own vertices, and where each vertex goes for another size.
    add_executable(port_game_ui_tests tests/port_game_ui.cpp)
    target_include_directories(port_game_ui_tests PRIVATE platform/include)
    add_test(NAME port_game_ui_tests COMMAND port_game_ui_tests)
    set_tests_properties(port_game_ui_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The drawn button ring's arithmetic (platform/include/port_prompt_ring_math.h, header-only): the
    # ring's profile, display-list parsing, the quad-to-model map, the line ends' circle, the fill's
    # round hole and the ring's fit to its disc.
    add_executable(port_prompt_ring_tests tests/port_prompt_ring.cpp)
    target_include_directories(port_prompt_ring_tests PRIVATE platform/include)
    add_test(NAME port_prompt_ring_tests COMMAND port_prompt_ring_tests)
    set_tests_properties(port_prompt_ring_tests PROPERTIES TIMEOUT 30 LABELS port)
    # The bindings parser/writer (platform/input/port_input_bindings.cpp): a controls file parses
    # into engine bindings and round-trips, with bad input rejected rather than half-applied.
    add_executable(port_input_bindings_tests tests/port_input_bindings.cpp
        platform/input/port_input_bindings.cpp platform/input/port_input_engine.cpp)
    target_include_directories(port_input_bindings_tests PRIVATE platform/include)
    add_test(NAME port_input_bindings_tests COMMAND port_input_bindings_tests)
    set_tests_properties(port_input_bindings_tests PROPERTIES TIMEOUT 30 LABELS port)

    # PrimedGun Echoes: the VR layer's GPU-free tests, as in the Metroid Prime VR fork
    # (cmake/PortTests.cmake's mp_port_test, label "port").
    include(cmake/PortTests.cmake)
    mp_port_test(port_cannon_repair_tests
        SOURCES tests/port_cannon_repair.cpp platform/port_cannon_repair.cpp
        INCLUDES platform/include)
    # The boot's wait for a cold startup compile (platform/include/port_shader_hold.h).
    mp_port_test(port_phone_scan_tests SOURCES tests/port_phone_scan.cpp INCLUDES include)
    mp_port_test(port_shader_hold_tests SOURCES tests/port_shader_hold.cpp INCLUDES platform/include)
    mp_port_test(port_shaders_ready_tests SOURCES tests/port_shaders_ready.cpp INCLUDES platform/include)
    mp_port_test(port_boss_fight_tests SOURCES tests/port_boss_fight.cpp INCLUDES platform/include)
    mp_port_test(port_seg_id_map_tests
        SOURCES tests/port_seg_id_map.cpp src/Kyoto/Animation/CCharAnimMemoryMetrics.cpp
        INCLUDES include extern/aurora/include extern/musyx-port/include
        DEFINITIONS TARGET_PC VERSION=0 BUILD_VERSION=0)
    mp_port_test(port_vr_arm_ik_tests
        SOURCES tests/port_vr_arm_ik.cpp
        INCLUDES platform/include)
    mp_port_test(port_map_batch_tests SOURCES tests/port_map_batch.cpp INCLUDES platform/include)
    mp_port_test(port_offhand_repair_tests
        SOURCES tests/port_offhand_repair.cpp platform/port_offhand_repair.cpp
        INCLUDES platform/include)
    mp_port_test(port_samus_hand_tests
        SOURCES tests/port_samus_hand.cpp platform/port_samus_hand.cpp
        INCLUDES platform/include)
    mp_port_test(port_vr_visibility_tests
        SOURCES tests/port_vr_visibility.cpp
            src/Kyoto/Math/CFrustumPlanes.cpp src/Kyoto/Math/CAABox.cpp
            src/Kyoto/Math/CVector3f.cpp src/Kyoto/Math/CVector2f.cpp
            src/Kyoto/Math/CTransform4f.cpp src/Kyoto/Math/CUnitVector3f.cpp
            src/Kyoto/Math/CPlane.cpp src/Kyoto/Math/RMathUtils.cpp
        INCLUDES platform/include extern/aurora/include extern/musyx-port/include include
        DEFINITIONS TARGET_PC VERSION=0 BUILD_VERSION=0 GC_SECTIONS)
    # The Kyoto math sources read the game's compat.h (MSL's float constants), as mp_game does.
    if(MSVC)
        target_compile_options(port_vr_visibility_tests PRIVATE ${MP_MSVC_GAME_OPTIONS})
    else()
        target_compile_options(port_vr_visibility_tests PRIVATE
            "$<$<COMPILE_LANGUAGE:CXX>:-include${CMAKE_CURRENT_SOURCE_DIR}/platform/compat.h>")
    endif()
    foreach(t stereo look_scan visor_dpad beam_wheel menu options snap_turn action_view camera_transition
              rumble eye_resize directional_move room_scale)
        mp_port_test(port_vr_${t}_tests SOURCES tests/port_vr_${t}.cpp
            INCLUDES platform/include extern/aurora/include extern/aurora/lib)
    endforeach()
    foreach(t wrist_visor controller_layout smooth_turn hand_controller ball_jump jump_control stick_click dodge_flick
              helmet_shell cannon_arm screen_pattern rezbit_reboot swarm_lock
              quick_scan scan_text exit_hold scan_tutorial hint_text recenter)
        mp_port_test(port_vr_${t}_tests SOURCES tests/port_vr_${t}.cpp INCLUDES platform/include)
    endforeach()
    mp_port_test(port_vr_prompt_icons_tests SOURCES tests/port_vr_prompt_icons.cpp INCLUDES platform/include
        ARGS "${CMAKE_CURRENT_SOURCE_DIR}/textures/bindings")
    mp_port_test(port_vr_policy_tests SOURCES tests/port_vr_policy.cpp platform/vr/prime_vr_policy.cpp
        INCLUDES platform/include extern/aurora/include extern/aurora/lib)
    mp_port_test(port_launcher_tests SOURCES tests/port_launcher.cpp
        INCLUDES platform/include extern/aurora/include LIBRARIES primedgun_launcher_core
        ARGS "${CMAKE_CURRENT_BINARY_DIR}/launcher-test-data")
    if(MP_ENABLE_OPENXR AND MP_OPENXR_TARGET)
        mp_port_test(port_vr_panel_pose_tests SOURCES tests/port_vr_panel_pose.cpp
            INCLUDES platform/include DEFINITIONS MP_ENABLE_OPENXR)
        target_link_libraries(port_vr_panel_pose_tests PRIVATE ${MP_OPENXR_TARGET})
    endif()

    # Saved binding presets (platform/input/port_input_user_presets.cpp): the file format round-trips.
    add_executable(port_input_user_presets_tests tests/port_input_user_presets.cpp
        platform/input/port_input_user_presets.cpp
        platform/input/port_input_bindings.cpp platform/input/port_input_engine.cpp)
    target_include_directories(port_input_user_presets_tests PRIVATE platform/include)
    add_test(NAME port_input_user_presets_tests COMMAND port_input_user_presets_tests)
    set_tests_properties(port_input_user_presets_tests PROPERTIES TIMEOUT 30 LABELS port)
endif()

# ---------------------------------------------------------------------------
# The binary. `mp_port_entry` is platform/main.cpp, which is the process entry:
# it brings Aurora up (which is what creates the window), mounts the disc, and calls
# InvokeCMain - see PORT_NOTES.md. So the Echoes binary is those three object
# libraries and Aurora, in the same shape ../MetroidPrimePort uses.
#
# On Android it is a *shared library*, not an executable: SDL's Java activity loads
# `libmetroid_prime2_port.so` and calls `SDL_main` in it. `-Wl,-u,SDL_main` keeps the
# entry point, which nothing in the library references, from being dropped.
# ---------------------------------------------------------------------------
mp_scope_modules(mp_game mp_platform mp_port_entry mp_port_audio mp_port_vr)
if(ANDROID)
    add_library(metroid_prime2_port SHARED)
elseif(IOS)
    # A flat .app: the executable, Info.plist and the textures folder in one directory.
    # tools/ios_package.sh adds the icons, licences and signature (docs/IOS.md).
    file(STRINGS android/app/build.gradle _mp_version_line REGEX "versionName \"[^\"]+\"" LIMIT_COUNT 1)
    string(REGEX REPLACE ".*versionName \"([^\"]+)\".*" "\\1" MP_APP_VERSION "${_mp_version_line}")
    add_executable(metroid_prime2_port MACOSX_BUNDLE platform/port_ios.mm)
    set_source_files_properties(platform/port_ios.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_include_directories(metroid_prime2_port PRIVATE platform/include
        $<TARGET_PROPERTY:${AURORA_SDL3_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)
    target_link_libraries(metroid_prime2_port PRIVATE
        ${AURORA_SDL3_TARGET} "-framework UIKit" "-framework UniformTypeIdentifiers")
    set_target_properties(metroid_prime2_port PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/ios/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.odrannnn.metroidprime2port"
        MACOSX_BUNDLE_BUNDLE_NAME "Metroid Prime 2 Port"
        MACOSX_BUNDLE_EXECUTABLE_NAME "metroid_prime2_port"
        MACOSX_BUNDLE_BUNDLE_VERSION "${MP_APP_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${MP_APP_VERSION}"
        MACOSX_BUNDLE_LONG_VERSION_STRING "${MP_APP_VERSION}")
elseif(MP_VISIONOS)
    # Apple Vision Pro: SwiftUI owns main() and the immersive space, so the game is a framework the
    # app in visionos/ embeds and links, driven through platform/include/visionos/*.h. The game runs
    # on a thread of its own (visionos_host.mm). port_ios.mm supplies the Documents and Caches
    # folders main.cpp's SDL_PLATFORM_IOS paths use; SDL defines that macro on visionOS too.
    add_library(metroid_prime2_port SHARED
        platform/port_ios.mm
        platform/visionos/visionos_host.mm
        platform/visionos/launcher_bridge.cpp)
    set_source_files_properties(platform/port_ios.mm platform/visionos/visionos_host.mm
        PROPERTIES COMPILE_OPTIONS -fobjc-arc)
    set(MP_VISIONOS_FRAMEWORK_NAME "MetroidPrime2Game" CACHE STRING "Name of the game framework")
    set(MP_VISIONOS_FRAMEWORK_ID "org.primedgun.echoes.vision.game" CACHE STRING
        "Bundle identifier of the game framework")
    file(STRINGS android/app/build.gradle _mp_version_line REGEX "versionName \"[^\"]+\"" LIMIT_COUNT 1)
    string(REGEX REPLACE ".*versionName \"([^\"]+)\".*" "\\1" MP_APP_VERSION "${_mp_version_line}")
    set_target_properties(metroid_prime2_port PROPERTIES
        FRAMEWORK TRUE
        OUTPUT_NAME "${MP_VISIONOS_FRAMEWORK_NAME}"
        MACOSX_FRAMEWORK_IDENTIFIER "${MP_VISIONOS_FRAMEWORK_ID}"
        MACOSX_FRAMEWORK_SHORT_VERSION_STRING "${MP_APP_VERSION}"
        MACOSX_FRAMEWORK_BUNDLE_VERSION "${MP_APP_VERSION}"
        INSTALL_NAME_DIR "@rpath"
        BUILD_WITH_INSTALL_NAME_DIR ON
        PUBLIC_HEADER "platform/include/visionos/visionos_host.h;platform/include/visionos/launcher_bridge.h")
    # The host glue's switches and names are Echoes' (MP2_*, settings.cfg).
    set_source_files_properties(platform/visionos/visionos_host.mm PROPERTIES COMPILE_DEFINITIONS
        "MP_VISIONOS_ENV_PREFIX=\"MP2_\";MP_VISIONOS_SETTINGS_FILE=\"settings.cfg\";MP_VISIONOS_PROGRAM_NAME=\"metroid_prime2_port\"")
    set_source_files_properties(platform/visionos/launcher_bridge.cpp PROPERTIES COMPILE_DEFINITIONS
        "MP_VISIONOS_GAME_NAME=\"Metroid Prime 2: Echoes\"")
    target_include_directories(metroid_prime2_port PRIVATE platform/include launcher/core
        $<TARGET_PROPERTY:${AURORA_SDL3_TARGET},INTERFACE_INCLUDE_DIRECTORIES>)
    target_link_libraries(metroid_prime2_port PRIVATE primedgun_launcher_core ${AURORA_SDL3_TARGET}
        "-framework UIKit" "-framework UniformTypeIdentifiers" "-framework GameController"
        "-framework AVFoundation" "-framework AudioToolbox" "-framework CoreAudio")
else()
    add_executable(metroid_prime2_port)
endif()
if(WIN32)
    # A GUI program, so Windows opens no console window next to the game (SDL_main supplies
    # WinMain). main() attaches to the parent terminal's console, if any.
    set_target_properties(metroid_prime2_port PROPERTIES WIN32_EXECUTABLE ON)
    # shell32/ole32/advapi32: finding Dolphin's folder (port_save.cpp).
    # dbghelp: the crash report's stack and dump (port_crash.cpp).
    target_link_libraries(metroid_prime2_port PRIVATE shell32 ole32 advapi32 dbghelp)
    # UTF-8 as the ANSI code page, so the UTF-8 paths SDL returns work with the narrow file APIs.
    target_sources(metroid_prime2_port PRIVATE packaging/metroid_prime2_port.manifest)
    # The icon Explorer and the window show.
    target_sources(metroid_prime2_port PRIVATE packaging/metroid_prime2_port.rc)
    # The DLLs the exe imports (Dawn's) go next to it, so ctest can start it from the build tree.
    include(extern/aurora/cmake/AuroraCopyRuntimeDLLs.cmake)
    aurora_copy_runtime_dlls(metroid_prime2_port)
endif()
set_source_files_properties(${MP_SCOPED_MODULE_OBJECTS} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
target_sources(metroid_prime2_port PRIVATE
    ${MP_SCOPED_MODULE_OBJECTS}
    $<TARGET_OBJECTS:mp_port_entry>
    $<TARGET_OBJECTS:mp_platform>
    $<TARGET_OBJECTS:mp_port_audio>
    $<TARGET_OBJECTS:mp_port_vr>)
target_include_directories(metroid_prime2_port PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/platform/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_definitions(metroid_prime2_port PRIVATE TARGET_PC AURORA)
# PrimedGun Echoes: the OpenXR loader, and the D3D12 bridge's own device calls.
if(MP_ENABLE_OPENXR)
    target_link_libraries(metroid_prime2_port PRIVATE ${MP_OPENXR_TARGET})
    if(WIN32)
        target_link_libraries(metroid_prime2_port PRIVATE d3d12 dxgi)
    endif()
endif()
mp_signed_char(metroid_prime2_port)
mp_websocket_tls(metroid_prime2_port)
if(ANDROID AND OpenSSL_FOUND)
    # The OpenSSL linked in is private to the game library. Exporting its symbols would let them
    # interpose on, or be interposed by, another copy in the process. Only its archives are named:
    # excluding ALL would also hide the JNI entry points in the static SDL archive.
    target_link_options(metroid_prime2_port PRIVATE "-Wl,--exclude-libs,libssl.a:libcrypto.a")
endif()

# A coverage build links libgcov: the counters' writer, and __gcov_dump() for the flush hook.
if(MP_PORT_COVERAGE)
    target_link_options(metroid_prime2_port PRIVATE --coverage)
endif()

# aurora_core (webgpu/gpu.cpp) and aurora_gx reference each other; group them so the
# linker rescans and resolves the cycle. Same construct, same reason, as the Prime 1 port.
if(MP_VISIONOS)
    # Not aurora::main: its SDL main() would start SDL's UIKit application, and SwiftUI owns the
    # process there. platform/main.cpp's main is aurora_main (aurora/main.h), which
    # platform/visionos/visionos_host.mm calls on the game thread. ld64 rescans archives.
    target_link_libraries(metroid_prime2_port PRIVATE mp_game aurora::core aurora::gx)
elseif(MSVC)
    target_link_libraries(metroid_prime2_port PRIVATE mp_game aurora::main aurora::core aurora::gx)
    target_link_options(metroid_prime2_port PRIVATE /INCREMENTAL:NO)
elseif(CMAKE_LINK_GROUP_USING_RESCAN_SUPPORTED OR CMAKE_CXX_LINK_GROUP_USING_RESCAN_SUPPORTED)
    target_link_libraries(metroid_prime2_port PRIVATE
        mp_game
        aurora::main
        "$<LINK_GROUP:RESCAN,aurora::core,aurora::gx>")
    if(ANDROID)
        # `log`: platform code logs through __android_log_print under __ANDROID__.
        # `android`: SDL's own Java-side glue and the native activity's JNI calls.
        # `z`: the vendored zlib-ng/zlib Aurora links is built by Aurora itself, but the
        # port's own disc/font inflation resolves zlib symbols against the platform one.
        target_link_libraries(metroid_prime2_port PRIVATE log android z)
        # SDL's Java activity looks the entry point up by name (dlsym "SDL_main"), which
        # the linker cannot see from inside the library, so keep it against -O2's GC.
        target_link_options(metroid_prime2_port PRIVATE "-Wl,-u,SDL_main")
        # Custom Vulkan drivers (Turnip) through libadrenotools (port_gpu_driver.cpp). Its
        # hook libraries and the shim Dawn loads as libvulkan.so are separate shared
        # libraries, loaded by path: android/app/build.gradle lists them as targets.
        # PrimedGun Echoes: not in the Quest build (MP_ENABLE_OPENXR). The OpenXR runtime
        # creates the Vulkan instance and device there, and linkernsbypass would patch the
        # dynamic linker from a load-time constructor at every start; port_gpu_driver.cpp is
        # then its stubs (MP_NO_CUSTOM_GPU_DRIVERS), as in the Metroid Prime VR fork.
        if(ANDROID_ABI STREQUAL "arm64-v8a" AND MP_ENABLE_OPENXR)
            target_compile_definitions(mp_port_audio PRIVATE MP_NO_CUSTOM_GPU_DRIVERS=1)
            target_link_libraries(metroid_prime2_port PRIVATE vulkan)
        elseif(ANDROID_ABI STREQUAL "arm64-v8a")
            add_subdirectory(extern/adrenotools EXCLUDE_FROM_ALL)
            add_library(mp2_vkshim SHARED platform/android/vkshim.c)
            set_target_properties(mp2_vkshim PROPERTIES C_VISIBILITY_PRESET hidden)
            target_link_libraries(metroid_prime2_port PRIVATE adrenotools)
            # port_gpu_driver.cpp is compiled in mp_port_audio: it needs the headers.
            target_link_libraries(mp_port_audio PRIVATE adrenotools)
        endif()
    else()
        # `platform/main.cpp` installs a SIGSEGV/SIGBUS/SIGILL/SIGFPE handler that calls
        # `backtrace_symbols_fd`, and **without -rdynamic the frames come back as bare
        # addresses** - which is the one form of this output that is not worth having, because
        # the whole point is naming the function that faulted. This is the only place it is
        # needed: the decomp build links no platform code and the gate's port build inherits
        # it from here. Android has no `execinfo`/`backtrace`, so it is desktop-only.
        target_link_options(metroid_prime2_port PRIVATE -rdynamic)
    endif()
elseif(APPLE)
    # ld64 searches every archive again until nothing new resolves, so the cycle needs no
    # group (as in the Prime 1 port). -rdynamic names the crash handler's frames, as above.
    target_link_libraries(metroid_prime2_port PRIVATE
        mp_game
        aurora::main aurora::core aurora::gx)
    target_link_options(metroid_prime2_port PRIVATE -rdynamic)
else()
    message(FATAL_ERROR
        "This port needs an ELF linker with RESCAN support, Apple ld or an MSVC-compatible COFF linker")
endif()

# The per-device button glyphs and the binding icons (tools/make_prompt_glyphs.py). Desktop builds
# (MP_EMBED_RESOURCES) carry them inside the executable, so a packaged folder needs no loose copies and
# a new executable dropped into an old install ignores the stale files left there. Without embedding
# they are loose files the port reads from a `textures` folder beside the executable
# (platform/main.cpp); on Android the APK packs them as assets and the activity unpacks them.
# The pipeline cache seeds, each embedded when it exists: upstream's (tools/pipeline_seed.py) and
# PrimedGun's (tools/primedgun_seed.py), which aurora merges after upstream's (platform/main.cpp).
set(MP_EMBED_SEEDS "")
set(MP_EMBED_SEED_ARGS "")
foreach(_mp_seed IN ITEMS initial_pipeline_cache.db primedgun_pipeline_cache.db)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/${_mp_seed}")
        list(APPEND MP_EMBED_SEEDS "${CMAKE_CURRENT_SOURCE_DIR}/assets/${_mp_seed}")
        list(APPEND MP_EMBED_SEED_ARGS --file "${CMAKE_CURRENT_SOURCE_DIR}/assets/${_mp_seed}" ${_mp_seed})
    endif()
endforeach()
if(MP_EMBED_RESOURCES)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    file(GLOB_RECURSE MP_EMBED_INPUTS CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/textures/*")
    # The file list is an input too, so a deleted texture regenerates the source.
    string(JOIN "\n" MP_EMBED_LIST ${MP_EMBED_INPUTS})
    set(MP_EMBED_LIST_FILE "${CMAKE_CURRENT_BINARY_DIR}/generated/port_embedded_inputs.txt")
    file(CONFIGURE OUTPUT "${MP_EMBED_LIST_FILE}" CONTENT "${MP_EMBED_LIST}\n" @ONLY)
    # The pipeline cache seeds (MP_EMBED_SEED_ARGS, below) ride along; the port_pipeline_seed and
    # port_primedgun_pipeline_seed tests check them. Absent (a first recording builds the binary that
    # makes it), the build embeds textures only.
    set(MP_EMBED_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/port_embedded_data.cpp")
    add_custom_command(
        OUTPUT "${MP_EMBED_SOURCE}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_resources.py"
            "${MP_EMBED_SOURCE}"
            --dir "${CMAKE_CURRENT_SOURCE_DIR}/textures" textures
            ${MP_EMBED_SEED_ARGS}
        DEPENDS ${MP_EMBED_INPUTS} "${MP_EMBED_LIST_FILE}" ${MP_EMBED_SEEDS}
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_resources.py"
        COMMENT "Embedding textures and the pipeline cache seed"
        VERBATIM)
    target_sources(metroid_prime2_port PRIVATE "${MP_EMBED_SOURCE}")
    target_compile_definitions(metroid_prime2_port PRIVATE MP_EMBED_RESOURCES)
    if(TARGET mp_port_audio)
        target_compile_definitions(mp_port_audio PRIVATE MP_EMBED_RESOURCES)
    endif()
elseif(NOT ANDROID)
    # The generated sets are cleared first: copy_directory only adds, and an icon the generator no
    # longer writes would otherwise keep replacing a texture it no longer claims.
    set(PORT_TEXTURE_SETS bindings keyboard playstation switch xbox)
    list(TRANSFORM PORT_TEXTURE_SETS PREPEND "$<TARGET_FILE_DIR:metroid_prime2_port>/textures/")
    add_custom_command(TARGET metroid_prime2_port POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${PORT_TEXTURE_SETS}
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/textures"
            "$<TARGET_FILE_DIR:metroid_prime2_port>/textures"
        COMMENT "Copying texture replacements next to the executable")
elseif(MP_EMBED_SEEDS)
    # Android: the APK carries the textures, but the seeds are still embedded. Lazy mode merges them
    # and queues each area's recorded pipelines when the game prefetches that area.
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    set(MP_EMBED_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/port_embedded_data.cpp")
    add_custom_command(
        OUTPUT "${MP_EMBED_SOURCE}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_resources.py"
            "${MP_EMBED_SOURCE}" ${MP_EMBED_SEED_ARGS}
        DEPENDS ${MP_EMBED_SEEDS} "${CMAKE_CURRENT_SOURCE_DIR}/tools/embed_resources.py"
        COMMENT "Embedding the pipeline cache seeds"
        VERBATIM)
    target_sources(metroid_prime2_port PRIVATE "${MP_EMBED_SOURCE}")
    # Gates only the table in port_embedded.cpp; with no textures/ entries, textures still come
    # from the unpacked APK assets (main.cpp checks PortEmbedded::Under("textures/")).
    target_compile_definitions(metroid_prime2_port PRIVATE MP_EMBED_RESOURCES)
    # port_embedded.cpp is built in mp_port_audio: without the define there its Find() sees no table
    # and the game starts from no seed at all ("No bundled initial pipeline cache found").
    if(TARGET mp_port_audio)
        target_compile_definitions(mp_port_audio PRIVATE MP_EMBED_RESOURCES)
    endif()
endif()

# Install rules (desktop only): the executable, and for Linux menus and software centres the desktop
# entry (Categories=Game), its icon under the app id, and the AppStream metainfo (category Game).
if(NOT ANDROID AND NOT IOS AND NOT MP_VISIONOS)
    include(GNUInstallDirs)
    install(TARGETS metroid_prime2_port RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    if(NOT MP_EMBED_RESOURCES)
        install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/textures DESTINATION ${CMAKE_INSTALL_BINDIR})
    endif()
    if(UNIX AND NOT APPLE)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/io.github.odrannnn.metroidprime2port.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/varia-bolt.svg
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
            RENAME io.github.odrannnn.metroidprime2port.svg)
        install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/packaging/io.github.odrannnn.metroidprime2port.metainfo.xml
            DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
    endif()
endif()
