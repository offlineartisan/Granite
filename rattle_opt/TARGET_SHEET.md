# Target Sheet: `Themaister/Granite` (`Granite::SIMD::frustum_cull`)

## 1. Integration & Policy Rules
- **Upstream repo:** `Themaister/Granite` (default branch: `master`, HEAD commit: `efc0d33`)
- **Root license:** MIT (`LICENSE`, Copyright (c) 2017-2026 Hans-Kristian Arntzen)
- **Target file licenses:** MIT (`math/simd.hpp`, `math/simd_headers.hpp`, `math/frustum.hpp`, `math/frustum.cpp`, `math/aabb.hpp`, `math/aabb.cpp`, `tests/simd_test.cpp`)
- **Copyleft status:** Permissive (MIT). `rattle-opt` may be published after running `sanitize_rattle_opt.py`.
- **CONTRIBUTING / AI policy / CLA / DCO:** None present (`CONTRIBUTING*`, `AGENTS*`, `CLAUDE*` absent). No CLA/DCO requirement detected.
- **Formatter:** `.clang-format` present in repo root (tabs, Allman braces).
- **Open overlapping PRs:** 1 open PR (`#163`, unrelated `vulkan: Avoid forcing TRANSFER/CachedHost`).

## 2. Execution Targets, Flags & Shipped Callers
- **CMake defaults (`CMakeLists.txt`):**
  - `CMAKE_CXX_STANDARD 14` (`-std=c++14`)
  - Warnings: `-Wshadow -Wall -Wextra -Wno-comment -Wno-missing-field-initializers -Wno-empty-body` (`-Wno-backslash-newline-escape` on Clang)
  - x86-64 default SIMD flag: **`-msse3`** (line 17)
  - `GRANITE_TARGET_NATIVE` (default `OFF`): adds `-march=native` (enables AVX/AVX2/FMA on modern x86-64)
  - `GRANITE_FAST_MATH` (default `OFF`): precise IEEE-754 math by default
- **Target symbol:** `Granite::SIMD::frustum_cull(const AABB &aabb, const vec4 *planes)` (`math/simd.hpp:34-105`)
- **Shipped callers:**
  - `renderer/scene.cpp:95` (`Scene::gather_visible_renderables`)
  - `renderer/scene.cpp:352` (`Scene::gather_positional_lights`)
  - `renderer/scene.cpp:391` (`Scene::gather_visible_volumetric_diffuse_lights`)
  - `renderer/scene.cpp:411` (`Scene::gather_visible_volumetric_decals`)
  - `renderer/scene.cpp:431` (`Scene::gather_visible_volumetric_fog_regions`)
  - `tests/simd_test.cpp:63` (`test_frustum_cull`)
- **Test executables built standalone (without the 18 external submodules):**
  - `tests/simd_test.cpp` + `math/{frustum,aabb,transforms,interpolation,muglm/muglm}.cpp` + `util/logging.cpp`
  - `math/muglm/muglm_test.cpp` + `math/muglm/muglm.cpp`

## 3. Defects & Optimization Analysis
1. **Correctness bug (`-0.0f` false cull & `NaN` sign-bit mismatch) in `#if defined(__SSE3__)` (`math/simd.hpp:57-60`):**
   - Upstream ORs all 6 plane dot products and checks `_mm_movemask_ps(merged) == 0` (sign bit).
   - When any plane dot product evaluates to `-0.0f` (`0x80000000`), `_mm_movemask_ps` reports it as negative and falsely culls the AABB, disagreeing with `Frustum::intersects_slow` (`>= 0.0f`) and ARM NEON (`>= 0.0f`).
   - Reproduced on a normal `Frustum::build_planes(inverse(ortho(-1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 10.0f)))` frustum with finite `AABB(vec3(-0.5f, -0.5f, 0.0f), vec3(0.5f, 0.5f, 0.0f))` touching the near plane (`z = 0`): `p[2] = (0, 0, -1, -0.0f)`, all 4 terms `-0.0f`, sum `-0.0f`; `intersects_slow` returns `true`, SSE3 `frustum_cull` returns `false`.
   - For a quiet `NaN` with sign bit 0, upstream returns `true` (visible), whereas `intersects_slow` (`>= 0.0f`) and NEON return `false` (culled).
2. **AVX 256-bit optimization (`#if defined(__AVX__)`, active on `GRANITE_TARGET_NATIVE=ON` / `-mavx` / `-mavx2` / `-march=x86-64-v3`):**
   - Evaluates 2 planes per `__m256` register using exact `_mm256_cmp_ps(p, zero, _CMP_GT_OQ)` + `_mm256_blendv_ps(lo, hi, mask)`, replaces all horizontal adds (`_mm_hadd_ps` / `_mm256_hadd_ps`) with exact `(x + y) + (z + w)` shuffle-add reductions, and checks `_CMP_NGE_UQ` (exact `!(dot >= 0.0f)` semantics including `-0.0f`, `+0.0f`, `±inf`, `NaN`).
   - On baseline `-msse3`, replacing `_mm_hadd_ps` with shuffle-add was measured slower on Clang 23 (`0.88x` vs `orig`), so the SSE3 path retains `_mm_hadd_ps` with the minimal `_mm_cmpnge_ps` fix.

## 4. Numerical Contract
- **Regime B (exact IEEE-754 binary32, `-ffp-contract=off`):**
  - P-vertex selection: `p > 0.0f ? hi : lo` per component (exact IEEE-754 comparison).
  - Plane dot product: `(d.x + d.y) + (d.z + d.w)` balanced-tree addition order matching `_mm_hadd_ps`.
  - Visibility predicate: `all_{i=0..5} (dot_i >= 0.0f)` (false for negative or NaN; true for `+0.0f`, `-0.0f`, and positive values).
- Note: `Frustum::intersects_slow` evaluates `((d.x + d.y) + d.z) + d.w` (left-associative); identical on all dyadic/exact-sum cases and matches sign-of-zero/NaN semantics.

## 5. Verification Coverage
- **Native x86-64 Linux (AMD Ryzen 9 7900X3D):**
  - `g++` 16.2.1 and `clang++` 23.1.5, `-O3 -std=c++14` with `-msse3`, `-msse4.1`, `-mavx2 -mfma`.
  - `-fsanitize=address,undefined` on `tests/simd_test.cpp`.
  - `-fstack-usage` audit.
  - `clang-format` check on modified sections.
  - Direct C++ FFI parity + pinned benchmark against `libgranite_rattle.so` (`base` and `opt`).
- **Not tested:** ARM NEON runtime hardware, Windows MSVC, full Vulkan/SDL3 engine build (18 external submodules uninitialized).
