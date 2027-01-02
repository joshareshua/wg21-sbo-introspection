# wg21-sbo-introspection

Reference prototype for a proposed C++ standard library facility that reports, at compile time, whether an owning wrapper stores a given target type inline.

This repository is an implementation and design workspace. It is **not** a WG21 paper, and it does **not** claim that the facility is novel or accepted by the committee.

## Proposed query

```cpp
std::fits_inline_storage_v<Wrapper, T>
```

The standalone prototype currently spells the same query as:

```cpp
sbo::fits_inline_storage_v<Wrapper, T>
```

`true` means that a successfully stored object of type `decay_t<T>` lives inside the wrapper. `false` means that such an object lives outside the wrapper. The result is implementation-defined. It is not a portable size threshold, and it is not a constructibility query for a particular constructor argument list.

## What is implemented

- Primary trait and `_v` helper in `namespace sbo`
- Partial specializations for `std::any` and `std::function<R(Args...)>`
- libstdc++ specializations for `std::move_only_function` and `std::copyable_function` when those types are available
- Experimental libc++ integration patch against LLVM 22.1.8
- Compile-time, storage-location, allocation, negative, and example programs

MSVC is not implemented. libc++ `move_only_function` and `copyable_function` are not available on the local libc++ builds.

## Build and test

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Sanitizers:

```bash
cmake -S . -B build-asan -DSBO_ENABLE_SANITIZERS=ON
cmake --build build-asan
ctest --test-dir build-asan --output-on-failure
```

The experimental libc++ integration smoke test requires the patched headers described in `docs/libcxx_integration.md`:

```bash
cmake -S . -B build-libcxx-integration \
  -DCMAKE_CXX_COMPILER=/opt/homebrew/opt/llvm/bin/clang++ \
  -DSBO_TEST_LIBCXX_INTEGRATION=ON
```

## Documentation

| Note | Contents |
| --- | --- |
| `docs/prior_art.md` | Stage 1 prior art |
| `docs/implementation_analysis.md` | Stage 1 library analysis |
| `docs/open_design_questions.md` | Stage 1 open questions |
| `docs/api_design.md` | Stage 2 API and semantics |
| `docs/design_tradeoffs.md` | Stage 2 design alternatives |
| `docs/usage_examples.md` | Usage sketches |
| `docs/implementation_notes.md` | Prototype implementation and TMP notes |
| `docs/libcxx_integration.md` | Experimental libc++ patch |
| `docs/implementation_results.md` | Stage 4 results and compatibility matrix |

## Constraints observed by this prototype

- Installed system headers are not modified.
- Ordinary application code does not inject declarations into `namespace std`.
- Existing wrapper layouts and runtime behaviour are not changed.
- Results are reported only for configurations that were inspected or executed.
