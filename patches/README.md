# Patches

## `libcxx-22.1.8-fits-inline-storage.patch`

Experimental libc++ integration of `std::fits_inline_storage`.

- Base: `llvm-project` `llvmorg-22.1.8`, commit `ca7933e47d3a3451d81e72ac174dcb5aa28b59d1`
- Apply from the `llvm-project` root with `patch -p1`
- Status: **tested** on Homebrew clang 22.1.8 with libc++ ABI v1

See `docs/libcxx_integration.md` for the tested commands, header-placement notes, and untested configurations.

This patch is not an upstream LLVM submission.
