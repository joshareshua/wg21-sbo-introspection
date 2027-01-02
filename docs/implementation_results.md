# Implementation results: Stages 3.3–3.6 and Stage 4

This note records the reference-prototype results after Stage 4. It is not the WG21 paper. It does not claim universal portability, novelty, or committee acceptance.

Date: 2026-12-31.

---

## 1. Implementation summary

The standalone prototype provides `sbo::fits_inline_storage` and `sbo::fits_inline_storage_v`.

Implemented specializations:

- `std::any` on libc++ and libstdc++
- `std::function<R(Args...)>` on libc++ ABI v1 and libstdc++
- `std::move_only_function<Sig>` on libstdc++, including cv, ref, and `noexcept` signatures
- `std::copyable_function<Sig>` on libstdc++, including the same signature forms

The query decays `T`, checks stored-type eligibility, and reports the library’s inline-storage decision. Invalid wrappers and invalid stored types are ill-formed. The trait inherits from `std::bool_constant`.

An experimental libc++ patch adds `std::fits_inline_storage` to LLVM 22.1.8 headers. That patch was compiled and tested. It is distinct from the standalone prototype.

The provisional API from Stage 2 was preserved. Nested `std::any` and `in_place_type_t` are accepted as stored types, matching in-place construction. That correction is recorded in `api_design.md`.

---

## 2. Repository structure

```
CMakeLists.txt
README.md
cmake/expect_compile_failure.cmake
docs/
  api_design.md
  design_tradeoffs.md
  implementation_analysis.md
  implementation_notes.md
  implementation_results.md
  libcxx_integration.md
  open_design_questions.md
  prior_art.md
  usage_examples.md
examples/
  any_example.cpp
  function_example.cpp
include/sbo/
  fits_inline_storage.hpp
  detail/common.hpp
  detail/libcxx.hpp
  detail/libstdcxx.hpp
  detail/signature.hpp
patches/
  README.md
  libcxx-22.1.8-fits-inline-storage.patch
tests/
  allocation_tests.cpp
  callable_wrapper_tests.cpp
  compile_time_tests.cpp
  libcxx_integration_smoke.cpp
  storage_location_tests.cpp
  negative/
  support/
```

`third_party/llvm-project/` and `third_party/libcxx-patched/` are local working trees and are gitignored.

---

## 3. Supported wrapper and standard library compatibility matrix

| Wrapper | Apple libc++ 19.1.2 ABI v1 | LLVM 22.1.8 libc++ ABI v1 | libstdc++ GCC 16.1.0 | MSVC STL |
| --- | --- | --- | --- | --- |
| `std::any` | Implemented, reuses `_IsSmallObject` | Implemented, reuses `_IsSmallObject` | Implemented, replica of private `_Internal` | Not implemented |
| `std::function<R(Args...)>` | Implemented, replica of ABI v1 constructor condition using `__func` | Implemented, replica of ABI v1 constructor condition using `__func` | Implemented, reuses public predicate pieces | Not implemented |
| `std::move_only_function` | Unavailable in this library | Unavailable in this library | Implemented, reuses `_S_stored_locally` | Not implemented |
| `std::copyable_function` | Unavailable in this library | Unavailable in this library | Implemented, reuses `_S_stored_locally` | Not implemented |

Additional unexecuted or unsupported configurations:

- libc++ `std::function` ABI v2 / `_LIBCPP_ABI_OPTIMIZED_FUNCTION`: source branch present, not executed
- libc++ versions between 19.1.2 and 22.1.8: not measured
- MSVC: no toolchain on this machine; Stage 1 analysis was source-only
- 32-bit targets: not measured

The standalone prototype rejects a translation unit that is neither libc++ nor libstdc++.

---

## 4. Actual test results

Local toolchains:

- Apple clang 17.0.0, Apple libc++ `_LIBCPP_VERSION` 190102, ABI 1
- Homebrew clang 22.1.8, libc++ `_LIBCPP_VERSION` 220108, ABI 1
- Homebrew GCC 16.1.0, libstdc++ `__GLIBCXX__` 20260430
- CMake 4.4.2

| Build | Compiler / library | Mode | Result |
| --- | --- | --- | --- |
| `build/` | Apple clang 17 / libc++ 19 | C++20 | 15/15 passed |
| `build-asan/` | Apple clang 17 / libc++ 19 | C++20, ASan+UBSan | 14/14 passed; allocation tests omitted |
| `build-cxx23/` | Apple clang 17 / libc++ 19 | C++23 | 15/15 passed |
| `build-llvm22/` | clang 22 / libc++ 22 | C++20 | 15/15 passed |
| `build-llvm22-asan/` | clang 22 / libc++ 22 | C++20, ASan+UBSan | 14/14 passed; allocation tests omitted |
| `build-llvm22-cxx23/` | clang 22 / libc++ 22 | C++23 | 15/15 passed |
| `build-gcc/` | GCC 16 / libstdc++ | C++20 project; callable tests C++26 | 18/18 passed |
| `build-gcc-asan/` | GCC 16 / libstdc++ | ASan+UBSan | 17/17 passed; allocation tests omitted |
| `build-gcc-cxx23/` | GCC 16 / libstdc++ | C++23 project; callable tests C++26 | 18/18 passed |
| `build-gcc-cxx26/` | GCC 16 / libstdc++ | C++26 | 18/18 passed |

Sanitizer builds omit `allocation_tests` because that test replaces `operator new`.

Patched libc++ checks, Homebrew clang 22.1.8, `-nostdinc++ -isystem third_party/libcxx-patched/include`:

- `libcxx_integration_smoke`: passed
- prototype `sbo::` versus patched `std::` comparison: passed
- `storage_location_tests` against patched headers: passed
- `compile_time_tests` against patched headers: passed
- `allocation_tests` against patched headers: passed
- `std::` location smoke for small and large `any` / `function` targets: passed
- CMake `SBO_TEST_LIBCXX_INTEGRATION=ON`: 16/16 passed, including the smoke test

Example observations, implementation-specific:

| Query | libc++ 19 and 22 | libstdc++ 16 |
| --- | --- | --- |
| `Heartbeat` in `std::any` | `true` | `true` |
| `NamedHeartbeat` in `std::any` | `false` | `false` |
| `std::string` object in `std::any` | `true` | `false` |
| `TickHandler` in `std::function<void()>` | `true` | `true` |

Measured sizes on these 64-bit builds:

- libc++ `sizeof(std::any) = 32`, `sizeof(std::function<void()>) = 32`
- libstdc++ `sizeof(std::any) = 16`, `sizeof(std::function<void()>) = 32`
- libstdc++ `sizeof(move_only_function<void()>) = 40`, `sizeof(copyable_function<void()>) = 40`

---

## 5. Evidence supporting or contradicting the proposed semantics

Storage-location tests compared the trait with the observed address of the stored object.

For `std::any` and `std::function`, the observed operations were forwarding construction, copy construction, move construction, copy assignment, move assignment, assignment from a value, and swap. `std::any` also covered in-place construction and `emplace`. On every executed library, a `true` result matched an address inside the wrapper, and a `false` result matched an address outside the wrapper.

For libstdc++ `move_only_function` and `copyable_function`, `LocationProbe` recorded the constructed object address. Forwarding, move, assignment, in-place construction, and swap matched the trait. `copyable_function` also matched on copy construction and copy assignment. Large probes matched external storage. Qualified and `noexcept` signatures matched on the operations that were run.

Allocation tests agreed with the trait for non-allocating small and large targets. `OwnsHeap` allocated its payload even when the wrapper stored the `OwnsHeap` object inline. That supports the distinction between target location and target-owned allocation.

Library differences that the trait preserved:

- libc++ `std::any` inlines a `std::string` object; libstdc++ `std::any` does not
- libc++ ABI v1 `std::function` can inline `ThrowMoveNothrowCopy`; libstdc++ `std::function` does not
- libstdc++ `move_only_function` can inline `ThrowCopy`; libstdc++ `std::function` does not
- libc++ `std::any` inlines `Blob<24>`; libc++ `std::function` does not

No executed case produced a `true` result with external storage, or a `false` result with inline storage. The two-sided guarantee was not contradicted on the tested configurations. One-sided `false` was therefore not adopted.

Limitations of this evidence:

- pointer-range comparison is a practical observation, not a portable language rule
- `move_only_function` and `copyable_function` have no `target()`; location was observed through `LocationProbe`
- allocation counts are supplementary
- unexecuted configurations are not evidence

---

## 6. Remaining limitations and unresolved design questions

Limitations:

1. MSVC is unsupported in the prototype.
2. libc++ does not currently ship `move_only_function` or `copyable_function` on the local builds.
3. libc++ `std::function` ABI v2 was not executed.
4. The standalone libc++ `function` implementation names reserved `__func` types.
5. The standalone libstdc++ `any` implementation replicates a private predicate.
6. GCC 16 `move_only_function` and `copyable_function` have no `emplace`.
7. Copy-only callables are well-formed `std::function` queries, but the tested libraries cannot construct `std::function` from a copy-only type with a deleted move.
8. The experimental libc++ patch was tested only on LLVM 22.1.8 ABI v1.

Unresolved design questions, unchanged from Stage 2 except where noted:

1. Trait name
2. Two-sided versus one-sided `false`
3. Whether function pointers and `reference_wrapper` must yield `true`
4. Header placement
5. Whether invalid stored types should be ill-formed or `false`
6. Wrapper conversions
7. Always-external implementations
8. Debug-mode behaviour, especially MSVC
9. Whether nested `std::any` should remain a well-formed stored-type query
10. Feature-test macro value and meaning
11. ABI-visible use of the trait

---

## 7. Deviations from Stage 2 and their justification

1. **Nested `std::any` and `in_place_type_t` are well-formed stored types.** Stage 2 originally treated them as invalid because the converting constructor excludes those source types. In-place construction can store them. The trait is a stored-type query, so the prototype accepts them. `api_design.md` was corrected.

2. **The standalone spelling is `sbo::fits_inline_storage`.** Ordinary application code must not inject names into `namespace std`. The proposed `std::` spelling appears only in the experimental libc++ patch.

3. **libstdc++ `std::any` uses a replica predicate.** `any::_Internal` is private. The replica restates the header conditions. This is weaker than reuse and is documented as such.

4. **libc++ `std::function` ABI v1 uses a replica of the constructor condition.** That ABI has no named predicate. The replica uses the same `__func` type and buffer comparison as the constructor.

5. **`move_only_function` tests use a second in-place construction instead of `emplace`.** GCC 16 does not provide `emplace` for that wrapper.

No other Stage 2 API change was required. The free trait, `_v` helper, decay, ill-formed invalid queries, and two-sided location semantics were preserved.

---

## 8. Files and patches for review

Prototype headers:

- `include/sbo/fits_inline_storage.hpp`
- `include/sbo/detail/common.hpp`
- `include/sbo/detail/signature.hpp`
- `include/sbo/detail/libcxx.hpp`
- `include/sbo/detail/libstdcxx.hpp`

Tests and examples:

- `tests/compile_time_tests.cpp`
- `tests/storage_location_tests.cpp`
- `tests/allocation_tests.cpp`
- `tests/callable_wrapper_tests.cpp`
- `tests/libcxx_integration_smoke.cpp`
- `tests/negative/`
- `tests/support/`
- `examples/any_example.cpp`
- `examples/function_example.cpp`

Build:

- `CMakeLists.txt`
- `cmake/expect_compile_failure.cmake`

Experimental integration:

- `patches/libcxx-22.1.8-fits-inline-storage.patch`
- `docs/libcxx_integration.md`

Notes:

- `docs/implementation_notes.md`
- `docs/implementation_results.md`
- `docs/api_design.md`
- `docs/design_tradeoffs.md`
- `docs/usage_examples.md`
- `README.md`

No commit, merge, or push was made. Stage 4 stops here for review.
