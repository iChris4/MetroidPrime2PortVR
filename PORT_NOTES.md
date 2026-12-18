## 2026-12-01: provisional VR Screw Attack heading fix (issue #4)

**Untested in a VR headset.** This is a provisional fix for player testing.
The Screw Attack forward-motion check now uses the upright headset heading
instead of the tracking-base camera direction. The retail angle, jump-count,
item, fluid and Rezbit checks remain in place.

Windows compilation, automated heading regressions and a non-VR gameplay smoke
test passed before integration with the latest OpenXR branch. Physical turning,
snap turning and Screw Attack gameplay still need headset verification.
Sanctuary Fortress Vault issue #3 remains unresolved and is not fixed by this change.

## 2026-11-23: recover pinned Dawn downloads

Ported Prime 1 commit 18f3712's dependency recovery to Echoes. Desktop Dawn now
comes from google/dawn at the same pinned revision and SHA-256. Quest keeps its
older, patched 1155e0ed revision and original SHA-256; only its download host changes.
Automatic provider selection uses an explicitly supplied package, installed Dawn,
or verified source. Explicit package builds without a URL report recovery steps.

Windows x64 CI builds and caches our patched Vulkan/OpenXR Dawn package. macOS
and Windows ARM64 build pinned source. Windows package builds accept a Microsoft
DXIL DLL override and retain the shader-model fallback probes on older SDKs.
The runtime rendering code and dependency versions are unchanged.

Local validation: script syntax, workflow YAML, pinned source archive checksums,
and Windows configuration with the existing patched package. Fresh hosted CI,
macOS and a complete Dawn rebuild still require validation after pushing.

# Metroid Prime 2: Echoes native port — how it works

Notes for the native-PC port of **Metroid Prime 2: Echoes** (`G2ME01`, USA v1.00): the
[PrimeDecomp/echoes](https://github.com/PrimeDecomp/echoes) matching decompilation is compiled
against [Aurora](https://github.com/encounter/aurora), an MIT GameCube SDK/GX compatibility layer,
and runs on the GPU directly — no emulator, no static recompilation. No game content is included;
the port reads a user-supplied disc image.

Current position: `docs/STATUS.md` (port); decomp method: `docs/DECOMP_README.md`, `docs/DECOMP_WORKFLOW.md`. Build and run commands:
`README.md`, `docs/RUNNING.md`. The September 2026 bring-up log that used to fill this file (link-gap
measurements, the shim queue, the 7.1% coverage table, next steps) is kept verbatim in
`docs/history/PORT_NOTES-to-2026-10-29.md`; its numbers are stale.

## REL modules are the structural difference from Prime 1

Echoes splits gameplay across `main.dol` plus 86 REL modules (one per enemy, boss and script
family). The port compiles every module into the executable and implements the REL runtime itself
(`platform/rel.cpp`, `platform/include/port_rel.h`, covered by `port_rel_tests`), since Aurora
declares `OSLink`/`OSLinkFixed` but implements neither.

**The modules we compile in.** On the cube every REL is its own symbol namespace, so modules define
the same `RELMain`/`RELExit`, module-local `Load*` functions that also exist as DOL trampolines, and
weak template copies. The host build keeps that: `tools/gen_files_cmake.py` emits one
`MP_MODULE_<Name>_SOURCES` list per `Rel("<Name>", ...)` block in `configure.py` (plus `MP_MODULES`)
into `files.cmake`; CMake compiles each as an OBJECT library `mp_mod_<Name>` with the game's flags,
and `tools/scope_module.py scope` (target `mp_modules`) runs `ld.bfd -r` per module into
`build-port/modules/<Name>.o`, renames `RELMain`/`RELExit` to `mp_rel_<Name>_prolog`/`_epilog`, and
`objcopy --localize-symbols` every other defined symbol except those an object outside the module
references that nothing outside defines. The scoped objects link into the executable.
`scope_module.py registry` writes `build-port/generated/compiled_modules.inc` (name, prolog, epilog
per module, `configure.py` order), which `platform/compiled_modules.cpp` includes; `platform/main.cpp`
runs it either side of `InvokeCMain`. `src/REL/REL_Setup.cpp` (console `_prolog`/`_epilog` glue) is
excluded from the host build. `-Wl,--allow-multiple-definition` was the alternative and is worse: it
would green the link while one module's entry point ran and the rest were silently skipped.
`docs/MODULES.md` lists which modules compile.

## `TARGET_PC`, and the rule for port edits

The port defines `TARGET_PC`; the matching build does not. Port edits to decomp sources follow:

- Port-only behaviour goes behind `#ifdef TARGET_PC`.
- A declaration that would change a class's vtable (adding a virtual) is guarded too, because the
  matching build measures those layouts.
- Nothing else under `src/` or `include/` may diverge from upstream.

Examples: the port-only part of `CDvdFile` lives in `DolphinCDvdFile.cpp` behind `TARGET_PC` (an
adapter callback and pointer-width arguments), with the header back to the console's `u32`.
`CGameState` and `CPersistentOptions` use upstream's layout on the host too (no opaque byte layout).
The `gpTweak*` globals are `rstl::single_ptr<CTweakX>` and are defined in
`src/MetroidPrime/Tweaks/TweakGlobals.cpp`; `ScriptLoader/Tweaks.cpp` is generated upstream and defines every
`SLdrTweak*` constructor, so `SLdrStructMembers.cpp` must not (200+ duplicate symbols). Upstream
selects versions with `-DVERSION=<n>` against `include/GameVersions.h`; `CMakeLists.txt` passes
`VERSION=0 BUILD_VERSION=0` to `mp_game`.

**`operator delete` routes by address.** On the host `rs_new` is plain `new`, but `CMemory::Alloc` is
the game heap carved from the Aurora arena, and `Matching` units pair the two (`CResLoader::AddGroupCache`
puts a `CMemory::Alloc` buffer in an `rstl::auto_ptr`). glibc aborts on that `delete`.
`src/Kyoto/Alloc/PortMwccNew.cpp` therefore defines every global `operator delete`: a pointer inside
`[gPortGameHeapLo, gPortGameHeapHi)` (set in `platform/main.cpp` from `OSGetArenaLo/Hi` before
`CMemorySys` is built) goes to `CMemory::Free`, anything else to `std::free`.

`COsContext::COsContext` also calls `OSInit()`, which nothing else in the port calls and which is
load-bearing: it maps MEM1 and sets the arena bounds. Without it `OSGetArenaLo/Hi` are null and
`CGameAllocator::Initialize` throws `std::bad_alloc` (retail gets this from `CBasics::Init()`).

## Two builds

- **Matching build** (measures the decompilation; uses the Prime 1 toolchain under `../MetroidPrimePort/build/`):
  `python3 configure.py --version G2ME01 --compilers ../MetroidPrimePort/build/compilers --dtk ../MetroidPrimePort/build/tools/dtk --wrapper ../MetroidPrimePort/build/tools/wibo --build-dir build && ninja`.
  The result must stay byte-identical to retail. Method: `docs/DECOMP_WORKFLOW.md`.
- **Port build** (compiles the same sources for the host):
  `cmake -S . -B build-port-link -G Ninja -DMP_SDK_HEADERS_ONLY=OFF` then
  `cmake --build build-port-link --target metroid_prime2_port`. `MP_SDK_HEADERS_ONLY=ON` (the CMake
  default) compiles against Aurora's headers without linking Aurora.
- `tools/probe_sources.sh` syntax-checks every source without a configure (`-v` prints errors).


## Echoes offhand port (December 2026)

Ported PrimedGun commits `cf6aa1c63` through `6dd391ab9` on top of Echoes
`c320ca1a0a51`. Includes controller-driven native arms/fingers, adaptive shoulder
and elbow placement, support grips, two-hand aiming, the six-button quick panel,
height calibration persistence, arm sizing, resource residency and scan-safe
hand/panel rendering. Echoes' map-world custom binding and existing VR fixes remain.

Echoes uses linear poses, a shared grapple skeleton and Varia/Dark/Light suit skins,
so the port builds native linear poses and swaps native CMDL/CSKR resources rather
than importing Prime 1 character indices or skeleton assets. The arm fade is a
render-only pose override. Gameplay poses, grapple forces and collision shapes stay
native. Boundary repairs require the retail fingerprint and compatible matrix banks;
unsafe cross-bank boundaries (including the Dark Suit's) retain their native mesh.
Existing shader configuration bits remain in place; fade uses a spare padding bit.

Validation: Windows OpenXR build, port regression tests, GX/graphics recording tests,
and isolated landing-site runs with all three suits, reach assertions and quick-panel
screenshots. Synthetic reach checks keep the tracked wrist within 1 mm. No disc assets
or smoke screenshots are committed. Real controller/headset use, active grappling and
Quest execution still require playtesting; no APK was built for this port.


### Closed fingers and PC performance follow-up

Echoes' three-joint fingers now split the imported middle bend 65/35 across the
middle/tip phalanges. The total curl stays unchanged, rather than leaving tips rigid
or adding a third full bend. Thumb tip motion retains the existing 60% coupling.
Native cannon-support animation blending still applies to every joint.

Removed an unused per-tick animation evaluation on the visible rig, retained its
joint workspace, reused the two render poses, and stopped advancing the native
support animation while the hand is free. The last change resumes immediately for
grip/attachment or a support blend in progress.

PC measurements: isolated landing-site runs, D3D12 desktop, warm cache, one fixed
simulation tick per uncapped rendered frame, 1,800 updates. The original offhand-on
runs took 10.8 s of gameplay versus 10.2 s off (~6% overhead). Optimized runs remained
within a similar range; these measurements do not establish a significant FPS gain,
nor measure headset frame pacing. The user's PC VR log reports 3,664 pipelines ready
at 5.0 s with 13,780 Dawn hits / zero misses, and low GPU-memory use. Shader compilation
can explain initial startup hitches, but is not evidence for a sustained slowdown.
A headset before/after frame-time comparison is still required to explain a larger
reported PC VR regression. No resolution, pacing or visual-quality settings changed.
