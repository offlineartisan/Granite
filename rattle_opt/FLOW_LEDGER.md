# Flow Ledger: `Themaister/Granite` (`Granite::SIMD::frustum_cull`)

## Status
- Branch `rattle-opt`: in progress (MIT, permissive)
- Upstream base: `upstream/master` (`efc0d33`)
- Clean topic branch: pending (`fix/frustum-cull-avx`)

## Step 1: Oracle & Reproducer Discovery
- Upstream `tests/simd_test.cpp` and `math/muglm/muglm_test.cpp` compile standalone with zero warnings on both GCC 16.2.1 and Clang 23.1.5 (`-O3 -std=c++14 -msse3 -Wshadow -Wall -Wextra -Wno-comment -Wno-missing-field-initializers -Wno-empty-body`), printing `[INFO]: :D`.
- Confirmed real `-0.0f` false-culling defect on unmodified `upstream/master`:
  - Frustum: `Frustum::build_planes(inverse(ortho(-1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 10.0f)))`
  - Plane 2: `(0 [0x00000000], 0 [0x00000000], -1 [0xbf800000], -0 [0x80000000])`
  - AABB: `AABB(vec3(-0.5f, -0.5f, 0.0f), vec3(0.5f, 0.5f, 0.0f))`
  - `Frustum::intersects_slow`: `1` (visible)
  - `SIMD::frustum_cull` (unmodified SSE3): `0` (falsely culled)
- Confirmed `NaN` sign-bit mismatch:
  - Plane 0 = `(qNaN, 0, 0, 0)`, AABB = `(-1,-1,-1)..(1,1,1)`
  - `Frustum::intersects_slow`: `0` (culled)
  - `SIMD::frustum_cull` (unmodified SSE3): `1` (visible)

## Step 1/2: Exploratory Benchmark (least-busy CPU cores, AMD Ryzen 9 7900X3D)
Scene-gather loop over 4096 AABBs, 30–40 rounds x 200 iters, `-O3 -std=c++14`:
- `g++ -msse3` (CPU 16): `orig` 4.496 ns | `haddps+cmpnge` 4.493 ns (1.00x) | `xor+haddps+cmpnge` 3.834 ns (1.17x) | `xor+shuf+cmpnge` 4.053 ns (1.11x)
- `clang++ -msse3` (CPU 16): `orig` 4.670 ns | `haddps+cmpnge` 4.892 ns (0.95x) | `xor+haddps+cmpnge` 5.269 ns (0.89x) | `xor+shuf+cmpnge` 5.289 ns (0.88x)
- `g++ -mavx2 -mfma` (CPU 2): `orig` 4.909 ns | `sse_fix` 4.898 ns (1.00x) | `avx_cmpgt_pair` 2.471 ns (**1.99x**) | `avx_blend_pair` 2.134 ns (2.30x)
- `clang++ -mavx2 -mfma` (CPU 2): `orig` 4.450 ns | `sse_fix` 4.560 ns (0.98x) | `avx_cmpgt_pair` 2.913 ns (**1.53x**) | `avx_blend_pair` 2.772 ns (1.61x)

Design decision:
1. Keep SSE3 fix minimal (`_mm_cmpnge_ps` + `_mm_or_ps` + `_mm_movemask_ps(...) == 0`) because removing `_mm_hadd_ps` on SSE3 hurt Clang 23 (`0.88x`).
2. Add `#if defined(__AVX__)` path using exact `_mm256_cmp_ps(..., _CMP_GT_OQ)` + `_mm256_blendv_ps` + exact `(x+y)+(z+w)` shuffle-add (no `_mm256_hadd_ps`) + `_CMP_NGE_UQ`. Preserves exact IEEE-754 behavior even for `±inf`, inverted AABBs `(FLT_MAX, -FLT_MAX)`, `-0.0f`, `+0.0f`, and `NaN` while running 1.53x–1.99x faster under AVX2/FMA builds.
3. Avoid `_mm_max_ps(p*lo, p*hi)` because it flips inverted empty AABBs `(FLT_MAX, -FLT_MAX)` from culled to visible.

## Step 2: Rattle Proofs (PASS)
- Crates: `//base:granite_base` (PASS), `//opt:granite_opt` (PASS), `//:granite_bridge` (PASS), `//:libgranite_rattle.so` (PASS)
- Flags: `#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, **0 axioms**, **0 `unsafe {}` blocks** (uses required `#[unsafe(no_mangle)]` attribute on C ABI bridge exports only).
- `bazel test --nocache_test_results //base/... //opt/...`: `//base:granite_base_test PASSED in 0.0s`, `//opt:granite_opt_test PASSED in 0.0s` (6.6s total).
- `dup_scan.py --min 2 --extra rattle_opt`: **0 duplicates** of `dsp_core`.
- `objdump -d bazel-bin/libgranite_rattle.so` (`granite_opt::frustum_cull_batch_opt`): **420 `ymm` instructions**, **0 `ud2` traps**.
- Rattle planted-bug checks:
  - `base/src/lib.rt`: `0.0_f32 <= d0` -> `0.0_f32 < d0` -> **FAILED TO BUILD** (rejected).
  - `opt/src/lib.rt`: `vzero.simd_le(dot)` -> `vzero.simd_lt(dot)` -> **FAILED TO BUILD** (rejected).
- Direct FFI check against unmodified `upstream/master`: `FAIL [ortho-neg-zero-10] idx=0 base=1 opt=1 native=0`.

## Step 3: Native Backport & Verification (in progress)
- Red test on unmodified upstream: pending
- Native planted-bug checks: pending
- ASan+UBSan, `-fstack-usage`, `clang-format`, final pinned benchmarks: pending
