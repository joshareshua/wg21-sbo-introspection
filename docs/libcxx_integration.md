# Experimental libc++ integration

This note describes an experimental libc++ patch for `std::fits_inline_storage`. It is not an upstream LLVM change, and it is not a proposal paper.

## Status

**Tested integration patch**, for one identified source revision and one local compiler:

| Item | Value |
| --- | --- |
| Source | `llvm-project` tag `llvmorg-22.1.8` |
| Commit | `ca7933e47d3a3451d81e72ac174dcb5aa28b59d1` |
| Compiler | Homebrew clang 22.1.8 |
| ABI | `_LIBCPP_ABI_VERSION` 1, `_LIBCPP_ABI_OPTIMIZED_FUNCTION` undefined |
| Patch | `patches/libcxx-22.1.8-fits-inline-storage.patch` |

The patch was applied to a copy of the 22.1.8 headers. Installed system headers were not modified. The patched tree also needs the generated `__config_site` and `__assertion_handler` headers from the matching Homebrew LLVM 22 installation; those files are not part of the source tag.

Anything outside that configuration is untested. In particular:

- Apple libc++ 19 was not patched.
- libc++ ABI v2 / `_LIBCPP_ABI_OPTIMIZED_FUNCTION` was not executed.
- `move_only_function` and `copyable_function` are not present in this libc++ revision, so the patch does not specialize them.

## What the patch changes

1. Adds `libcxx/include/__type_traits/fits_inline_storage.h` with the primary trait and `_v` helper, gated on `_LIBCPP_STD_VER >= 20`.
2. Includes that header from `<type_traits>`.
3. Specializes the trait for `std::any` in `<any>`, reusing `__any_imp::_IsSmallObject`.
4. Extracts the ABI v1 `std::function` constructor condition into `__function::__value_func_fits_inline` and uses that name in both the constructor and the trait.
5. Specializes the trait for `std::function<R(Args...)>` in `__functional/function.h`. ABI v1 uses the extracted predicate. The ABI v2 branch, which was not executed, would reuse `__use_small_storage`.
6. Defines `__cpp_lib_fits_inline_storage` as `202612L` in the C++20 block of `<version>`. That date is a prototype placeholder, not a committee-assigned value.
7. Adds a module-map entry for the new type-traits header.

The patch does not change wrapper layout, allocation strategy, or constructor semantics, except that the ABI v1 constructor now names the extracted predicate instead of repeating the same condition.

## Reuse of existing predicates

`std::any` reuses `_IsSmallObject`. The trait does not restate size, alignment, or nothrow-move checks.

`std::function` ABI v1 had no named predicate. The constructor compared `sizeof(__func<...>)` with the 3-pointer buffer and required nothrow copy of the callable. The patch names that existing condition. It does not invent a new eligibility rule.

A library-integrated trait can name reserved internals. The standalone prototype cannot do that for every library, which is why the prototype and the patch are separate artifacts.

## Header placement

The primary template lives in `<type_traits>`, matching other binary traits. Each specialization lives in the wrapper header, next to the predicate it reuses.

Consequences:

- `#include <type_traits>` makes the primary template visible. Instantiating it for `std::any` without including `<any>` selects the primary template and is ill-formed.
- `#include <any>` includes the primary header and the `any` specialization.
- `#include <functional>` includes the primary header and the `function` specialization.

This is a proposed placement, not a committee decision. An alternative is to declare the trait only in the wrapper headers. That would make `<type_traits>` unnecessary and would make a query ill-formed unless the wrapper header is included.

## Feature-test macro

The patch defines:

```cpp
#define __cpp_lib_fits_inline_storage 202612L
```

when `_LIBCPP_STD_VER >= 20`. The macro is a prototype convenience. A paper would need a committee-assigned value, and would need to decide whether the macro requires every supported wrapper header or only the primary trait.

## How the patch was tested

Homebrew clang 22.1.8 was invoked with `-nostdinc++ -isystem` pointing at the patched include tree.

Executed checks:

- `tests/libcxx_integration_smoke.cpp`, which uses `std::fits_inline_storage_v`
- compile-time comparison of `sbo::fits_inline_storage_v` and `std::fits_inline_storage_v`
- `tests/storage_location_tests.cpp` against the patched headers
- `tests/compile_time_tests.cpp` against the patched headers
- `tests/allocation_tests.cpp` against the patched headers
- a small `std::any` / `std::function` location check using the `std::` trait
- `-O2` assembly of a function that returns the trait: the generated body is `mov w0, #1; ret`

CMake option `SBO_TEST_LIBCXX_INTEGRATION=ON` builds and runs the smoke test. The other patched-header checks were run manually and are recorded in `implementation_results.md`.

## Application

From an `llvm-project` checkout at `llvmorg-22.1.8`:

```bash
patch -p1 < /path/to/patches/libcxx-22.1.8-fits-inline-storage.patch
```

The checked-in patch is the tested artifact. The ignored directory `third_party/libcxx-patched/` is a local working copy used to compile against those headers.
