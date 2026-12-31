# Implementation analysis: inline storage in standard wrappers

This note records how current standard libraries decide whether an owning wrapper stores its target inline. It is Stage 1 research. It does **not** implement or specify `std::fits_inline_storage_v`.

**Correction (2026-12-31).** Section 12 previously over-generalized `std::function` exception rules and treated “throwing-move type stored inline” as always incorrect. Current wording makes the `std::function` **move constructor** `noexcept` with no Throws clause; construction from `F` and copy construction may still throw `bad_alloc`. libc++ ABI v1 can store a throwing-move target inline when copy is nothrow, because it relocates by copy. The Stage 1 “throwing move” probe type also had a throwing copy constructor. Section 2.2 and Section 12 are corrected below.

**Do not treat `sizeof(Wrapper)` or `sizeof(T)` as the eligibility rule.** Every implementation examined uses a compile-time predicate that also inspects alignment and type properties. Several implementations store an internal wrapper object, not the user’s `T`.

---

## 1. Sources examined

### 1.1 Locally available implementations

| Library | Version | How obtained | Wrappers present |
| --- | --- | --- | --- |
| Apple libc++ | `_LIBCPP_VERSION` 190102 (LLVM 19.1.2), `_LIBCPP_ABI_VERSION` 1 | Xcode / Command Line Tools SDK headers | `function`, `any`. `move_only_function` and `copyable_function` are **not** implemented. Feature-test macros are commented out. |
| Upstream-style libc++ | `_LIBCPP_VERSION` 220108 (LLVM 22.1.8), ABI version 1 | Homebrew LLVM | Same availability as Apple libc++ for these wrappers. |
| libstdc++ | GCC 16.1.0, `__GLIBCXX__` 20260430 | Homebrew GCC | `function`, `any`, `move_only_function`, `copyable_function`. |
| MSVC STL | `main` branch of [microsoft/STL](https://github.com/microsoft/STL), fetched 2026-12-30 | Public headers only. **Not compiled.** No MSVC toolchain on this machine. | `function`, `any`, `move_only_function`. `copyable_function` is **not** in `stl/inc/functional` on `main`; [issue 3803](https://github.com/microsoft/STL/issues/3803) remains open. |

System headers were read, not modified.

### 1.2 Empirical probes

Allocation behaviour was measured with a replaced global `operator new` / aligned `operator new`, compiled at `-O0`. The probe counted allocations during construction of the wrapper. It did not inspect private members.

Probe caveats:

- `-O0` avoids allocation elision, but a library could still allocate in a constructor of `T` itself. Test types used here do not allocate.
- The probe observes “did construction allocate?”, which is the user-visible question. It does not prove *why* without the source predicate.
- libc++ ABI version 2 could not be executed: both local libc++ builds hard-code ABI version 1 in `__config_site`. ABI-v2 `std::function` is analysed from source only.

### 1.3 Platform constants used below

Measured on this machine (Apple arm64):

| Constant | Apple clang + libc++ | GCC + libstdc++ |
| --- | --- | --- |
| `sizeof(void*)` | 8 | 8 |
| `alignof(std::max_align_t)` | 8 | 16 |
| `__STDCPP_DEFAULT_NEW_ALIGNMENT__` | 16 | 16 |
| `sizeof(void (C::*)())` | 16 | 16 |
| `sizeof(std::function<void()>)` | 32 | 32 |
| `sizeof(std::any)` | 32 | 16 |
| `sizeof(std::move_only_function<void()>)` | n/a | 40 |
| `sizeof(std::copyable_function<void()>)` | n/a | 40 |

`sizeof(wrapper)` is **not** the inline-storage capacity.

---

## 2. Concepts needed to read the implementations

### 2.1 Type erasure and SBO

A wrapper such as `std::function<void()>` has a fixed size. The callable stored in it does not. The usual implementation is:

1. Store a pointer to a manager / vtable that knows how to call, copy, move, and destroy the real type.
2. Store either the target object itself, or a pointer to a heap copy of the target.

Step 2 is SBO. If the target is stored inside the wrapper, constructing the wrapper need not allocate storage for the target. If not, construction typically calls `operator new`.

SBO is an optimization, not a semantic requirement, except for the `std::any` rule that SBO may be used only for nothrow-move-constructible types.

### 2.2 Why move and copy exception specifications matter

**Verified.** Current draft wording declares the move constructors of `std::function`, `std::any`, `std::move_only_function`, and `std::copyable_function` as `noexcept`. For `std::function`, that has been true since C++20 (P0771R1). The `std::function` move constructor has no Throws clause. Copy construction of `std::function`, and construction of `std::function` from `F`, may still throw `bad_alloc`.

If the target lives inside the wrapper, moving the wrapper must relocate the target. If that relocation can throw, the wrapper cannot honour `noexcept`: a throw from a `noexcept` function calls `std::terminate`. Implementations therefore refuse SBO unless **the relocation operation they actually use** is known not to throw. That operation is not always the target’s move constructor.

Common ways to make relocation non-throwing include:

| Strategy | Typical requirement | Who uses it |
| --- | --- | --- |
| Copy-clone on move | `is_nothrow_copy_constructible` | libc++ ABI v1 `std::function` |
| Trivial copy / memcpy | trivially copyable, or trivial copy + trivial destructor | libstdc++ `std::function`; libc++ ABI v2 `std::function` |
| Nothrow move | `is_nothrow_move_constructible` | `std::any` on all three libraries; libstdc++ and MSVC `move_only_function`; MSVC `std::function` |
| Stronger: trivial relocation | currently approximated as trivial move + trivial destructor | libc++ `__small_buffer`, intended for `move_only_function` |

A type can be small, aligned, and still miss SBO because its copy or move can throw.

### 2.3 Decay, cv, and references

The standard constructors store a decayed type:

- `std::function(F&&)` stores `decay_t<F>`.
- `std::any(ValueType&&)` stores `decay_t<ValueType>`.
- `move_only_function(F&&)` stores `decay_t<F>`.

Decay turns arrays and functions into pointers, and strips top-level cv and references. So:

```cpp
void f();
std::function<void()> a = f;     // stores void(*)(), not void()
std::function<void()> b = &f;    // same stored type
```

A query that inspects `F` rather than `decay_t<F>` would answer the wrong question for function types.

`const` on the **wrapper** is a separate issue. `std::function::operator()` is always `const` and invokes the target as an lvalue. `move_only_function<R(Args...) const>` requires the target to be callable as `const`. That affects whether construction is well-formed. It does not, in the implementations examined, change the SBO predicate: eligibility is a property of the stored object type.

### 2.4 Template metaprogramming pattern

Every predicate below is a compile-time Boolean computed from type traits:

```cpp
sizeof(T) <= BufferSize
&& alignof(T) <= BufferAlign
&& some_relocation_trait<T>::value
```

The library then uses that Boolean in `if constexpr` or in a class-template partial specialization to pick the inline path or the heap path. That is ordinary C++: the decision is made when the constructor is instantiated, not when it runs.

`std::integral_constant<bool, ...>`, `conditional_t`, and `if constexpr` are the mechanisms. There is no runtime “does it fit?” test in the eligibility decision. Runtime checks exist only for empty/null targets.

### 2.5 Two different allocations

The provisional guarantee is: construction does not dynamically allocate storage **for the target itself**.

That is not the same as “construction performs zero allocations”. If `T` is `std::string`, constructing the `std::string` target may allocate even when the `std::string` object itself lives in the wrapper’s inline buffer. Stage 1 probes confirmed this distinction:

- libc++ `std::any{std::string("hi")}`: 0 wrapper allocations; libc++ `std::string` SSO holds `"hi"`.
- libstdc++ `std::any{std::string("hi")}`: 1 allocation, because libstdc++ `std::any` SBO capacity is one pointer, so the `std::string` object itself is heap-allocated. The string’s own SSO is a separate matter.

A later specification must say which of these allocations the trait is talking about.

---

## 3. libc++ `std::function`

libc++ currently ships **two** implementations, selected by ABI.

### 3.1 ABI version 1: `__value_func` (Apple and default LLVM)

This is the implementation used by Apple libc++ 19 and Homebrew libc++ 22. Both set `_LIBCPP_ABI_VERSION` to 1, which leaves `_LIBCPP_ABI_OPTIMIZED_FUNCTION` undefined.

**Inline storage representation.**  
`__value_func` holds:

- `aligned_storage<3 * sizeof(void*)>::type __buf_`
- `__base<Signature>* __f_` pointing either into `__buf_` or to a heap object

The object stored in the buffer is **not** the user’s callable. It is libc++’s `__func<Fp, Signature>`, which inherits a vtable pointer and holds the callable.

On Apple ABI v1, `__func` also carries an allocator via `__alloc_func` / `__compressed_pair`. On LLVM 22 ABI v1, allocator support has been removed and `__func` holds just `_Fp __func_`.

**Buffer size and alignment.**

- Size: `3 * sizeof(void*)` = 24 bytes on this 64-bit platform.
- Alignment: default `aligned_storage` alignment for length 24. On Apple arm64 this behaved as 8-byte alignment in probes: a callable with alignment 16 already allocated.

**Eligibility predicate (LLVM 22, ABI v1):**

```cpp
sizeof(_Fun) <= sizeof(__buf_) && is_nothrow_copy_constructible<_Fp>::value
```

Source: `/opt/homebrew/Cellar/llvm/22.1.8/include/c++/v1/__functional/function.h`, `__value_func` constructor.

**Eligibility predicate (Apple libc++ 19):**

```cpp
sizeof(_Fun) <= sizeof(__buf_)
&& is_nothrow_copy_constructible<_Fp>::value
&& is_nothrow_copy_constructible<_FunAlloc>::value
```

Source: SDK `usr/include/c++/v1/__functional/function.h`.

Note what is **absent**: there is no explicit `alignof` check in the predicate. Alignment is enforced only insofar as `__buf_`’s alignment and `sizeof(_Fun)` interact with the platform ABI. Over-aligned targets allocated in the probe.

**Why nothrow copy, not nothrow move.**  
On ABI v1, moving a small `std::function` does not steal the inline object. It copy-constructs the target into the destination buffer, because the source object’s address is inside the source wrapper. The move constructor is `noexcept`, so the copy must be nothrow.

**Empirical results, Apple clang + libc++ 19, `std::function<void()>`:**

| Target | Allocations |
| --- | --- |
| empty lambda, function pointer, lambda capturing one `int` | 0 |
| trivially copyable `Blob<16>` | 0 |
| trivially copyable `Blob<17>` | 1 |
| small type with throwing copy | 1 |
| small type with throwing move | 1 |
| alignment 16 or 32 | 1 |

The probe type used for “throwing move” also had a throwing copy constructor. libc++ ABI v1 gates SBO on nothrow **copy**, so that row does not independently show that a throwing-move / nothrow-copy type would allocate.

`Blob<16>` fitting is explained by the stored object being `__func`, not `Blob`: vptr (8) + 16 bytes = 24, which equals the buffer size. `Blob<17>` becomes size 24 after padding, plus vptr, which exceeds 24.

**Construction and destruction.**

- Constructor takes `_Fp` by value, so the argument is decayed before `__value_func` sees it.
- Null function pointers, null member pointers, and empty `std::function` produce an empty wrapper and do not allocate.
- Small targets are placement-newed into `__buf_`. Large targets are `new __func`.
- Destructor destroys in place if `__f_` points at `__buf_`; otherwise `destroy_deallocate`.
- Copy of a small target clones into the destination buffer. Move of a small target also clones, then destroys the source.

**ABI configuration.**  
The 24-byte `__value_func` layout is the stable ABI. Changing the buffer size or the eligibility rule would change which programs allocate, and would change object layout only if `__buf_` or the pointer changed. Apple has kept ABI version 1.

### 3.2 ABI version 2: `__policy_func` (source only)

When `_LIBCPP_ABI_VERSION >= 2`, libc++ defines `_LIBCPP_ABI_OPTIMIZED_FUNCTION` and `std::function` uses `__policy_func`.

**Inline storage representation.**  
The user’s callable is stored **directly**, not inside a vtable-bearing `__func`. Invocation goes through a function pointer; copy/destroy go through a `__policy` table.

```cpp
union __policy_storage {
  mutable char __small[sizeof(void*) * 2];  // 16 bytes on LP64
  void* __large;
};
```

**Eligibility predicate:**

```cpp
sizeof(_Fun) <= sizeof(__policy_storage)
&& alignof(_Fun) <= alignof(__policy_storage)
&& is_trivially_copy_constructible<_Fun>::value
&& is_trivially_destructible<_Fun>::value
```

Source: LLVM 22 `function.h`, `__use_small_storage`.

This is a stricter and smaller SBO than ABI v1:

- capacity 16 bytes, not 24;
- the callable itself must fit, with no extra vptr inside the buffer;
- the callable must be trivially copy-constructible and trivially destructible.

A later trait implemented against ABI v1 headers would be wrong for Fuchsia, Chromium, or any other libc++ build that uses ABI v2. **Unverified here:** which production platforms currently ship ABI v2. Fuchsia and Chromium are documented users of ABI v2; that was not re-checked on those platforms.

---

## 4. libc++ `std::any`

### 4.1 Representation

Both examined libc++ versions store:

- a handler function pointer `__h_`;
- a union of `void* __ptr` and an inline buffer of `3 * sizeof(void*)` bytes, aligned to `alignof(void*)`.

`sizeof(std::any)` is 32 on this platform: handler pointer + 24-byte buffer.

### 4.2 Eligibility

**LLVM 22:**

```cpp
sizeof(_Tp) <= 3 * sizeof(void*)
&& alignof(_Tp) <= alignof(void*)
&& is_nothrow_move_constructible_v<_Tp>
```

**Apple libc++ 19:**

```cpp
sizeof(_Tp) <= sizeof(_Buffer)
&& alignof(_Buffer) % alignof(_Tp) == 0
&& is_nothrow_move_constructible<_Tp>::value
```

where `_Buffer` is `aligned_storage_t<3 * sizeof(void*), alignof(void*)>`.

The two alignment checks are equivalent when the buffer alignment is a power of two: `alignof(T) <= alignof(buffer)` iff `alignof(buffer) % alignof(T) == 0`.

The stored type is `decay_t<ValueType>`. `in_place_type<T>` also decays `T`.

### 4.3 Construction, move, destruction

- Small objects are constructed in the inline buffer. The handler pointer is set only after construction succeeds.
- Large objects are allocated with `__libcpp_allocate`, constructed, and only then published. An exception guard deallocates if construction throws.
- Move of a small object nothrow-moves into the destination and destroys the source.
- Move of a large object steals the pointer.
- Copy of a small object copy-constructs; copy of a large object allocates and copies.

`std::any` requires the stored type to be copy-constructible. A move-only type is not a valid `std::any` target, regardless of SBO.

### 4.4 Empirical results, libc++ `std::any`

| Target | Allocations |
| --- | --- |
| `int`, pointer, `Blob<8>`, `Blob<16>`, `Blob<24>` | 0 |
| `Blob<25>` | 1 |
| throwing-move type of size 1 | 1 |
| alignment 16 or 32 | 1 |
| `in_place_type<Blob<8>>` | 0 |

This matches the 24-byte buffer and the nothrow-move gate. A 24-byte trivially copyable object fits in `std::any` and does **not** fit in libc++ `std::function`, because `function` stores a larger internal `__func`.

---

## 5. libc++ `move_only_function` and `copyable_function`

**Verified unavailable** in both local libc++ builds:

- `__cpp_lib_move_only_function` is commented out in `version`.
- `__cpp_lib_copyable_function` is commented out.
- No `move_only_function.h` / `copyable_function.h` is installed.

libc++ has already landed the helper `__small_buffer`, described in the header as infrastructure for `move_only_function`.

### 5.1 `__small_buffer` (LLVM 22)

Source: `/opt/homebrew/Cellar/llvm/22.1.8/include/c++/v1/__utility/small_buffer.h`.

```cpp
template <class _Tp, class _Decayed = decay_t<_Tp>>
static constexpr bool __fits_in_buffer =
    is_trivially_move_constructible_v<_Decayed>
    && is_trivially_destructible_v<_Decayed>
    && sizeof(_Decayed) <= _BufferSize
    && alignof(_Decayed) <= _BufferAlignment;
```

The header comment says the buffer stores only trivially relocatable objects so that `__small_buffer` itself can be trivially relocatable. Until a language definition of trivial relocatability is available, libc++ approximates that property as trivial move plus trivial destructor.

If the type fits, `__alloc` returns a pointer into the inline buffer. Otherwise it heap-allocates and stores the pointer in the buffer. Construction uses an exception guard that deallocates if the constructor throws.

### 5.2 Unmerged `move_only_function` design

**Verified as an open pull request, not as shipped code.** [llvm-project PR 94670](https://github.com/llvm/llvm-project/pull/94670) describes:

- buffer size `3 * sizeof(void*)`;
- alignment `alignof(void*)`;
- SBO only for trivially relocatable targets;
- an explicit decision **not** to store merely nothrow-move-constructible types, so that `move_only_function` itself can remain trivially relocatable.

That design is stricter than the standard’s note, which only requires nothrow-move. If this PR lands unchanged, a type such as a small callable with a non-trivial but noexcept move would heap-allocate in libc++ `move_only_function` and would **not** heap-allocate in libstdc++.

**Unverified:** the final landed predicate. The PR was still open as of the last observed update in 2026.

`copyable_function` is unimplemented in libc++; [issue 105387](https://github.com/llvm/llvm-project/issues/105387) was still open in September 2026.

---

## 6. libstdc++ `std::function`

Source: `/opt/homebrew/Cellar/gcc/16.1.0/include/c++/16/bits/std_function.h`.

### 6.1 Representation

`_Function_base` stores:

- `_Any_data _M_functor`: a union whose inline buffer is `sizeof(_Nocopy_types)` bytes;
- a manager function pointer;
- an invoker function pointer.

`_Nocopy_types` is a union of `void*`, function pointer, and member pointer. On this Itanium ABI, a member function pointer is 16 bytes, so `_M_max_size` is 16 and `_M_max_align` is 8.

The callable is stored **directly** in that 16-byte buffer when eligible. There is no extra vptr inside the buffer; the manager pointer lives beside it.

### 6.2 Eligibility predicate

```cpp
__is_location_invariant<_Functor>::value
&& sizeof(_Functor) <= _M_max_size
&& __alignof__(_Functor) <= _M_max_align
&& (_M_max_align % __alignof__(_Functor) == 0)
```

`__is_location_invariant` defaults to `is_trivially_copyable`. The header documents that users may specialize it. That customization point is a libstdc++ extension, not a standard trait.

Trivial copyability is stronger than nothrow-copy. A type with a user-provided but noexcept copy constructor is **not** trivially copyable, so libstdc++ heap-allocates it even if it is one byte.

### 6.3 Empirical results, `std::function<void()>`

| Target | Allocations |
| --- | --- |
| empty lambda, function pointer | 0 |
| trivially copyable `Blob<16>` | 0 |
| trivially copyable `Blob<17>` | 1 |
| small type with throwing copy | 1 |
| small type with throwing move | 1 |
| alignment 16 or 32 | 1 |

The probe type used for “throwing move” also had a throwing copy constructor. libstdc++ gates `std::function` SBO on trivial copyability, so that row does not independently isolate the move constructor.

`Blob<16>` fits here and also fitted in libc++ ABI v1, but for different reasons. The same 16-byte object would be expected to fit in libc++ ABI v2 as well, because ABI v2 also has a 16-byte buffer and stores the callable directly. That ABI v2 expectation is **source-based, not measured**.

### 6.4 Construction, move, destruction

- The constructor decays the functor, rejects non-copy-constructible targets, and treats null function pointers / member pointers / empty `function` as empty.
- Local storage: placement-new into `_M_functor`.
- Heap storage: `new Functor`, store the pointer.
- Move of `std::function` is a bitwise steal of the buffer plus nulling the source manager. For trivially copyable local objects this is valid. Non-trivial objects are never stored locally, so the noexcept move does not need to run a throwing move.
- The constructor is conditionally `noexcept` when the target is stored locally and construction from the argument is nothrow.

---

## 7. libstdc++ `std::any`

Source: `/opt/homebrew/Cellar/gcc/16.1.0/include/c++/16/any`.

### 7.1 Representation

```cpp
union _Storage {
  void* _M_ptr;
  unsigned char _M_buffer[sizeof(_M_ptr)];
};
```

Inline capacity is **one pointer**, 8 bytes on this platform. `sizeof(std::any)` is 16: manager pointer + storage.

This is the most important cross-wrapper difference inside libstdc++: `std::function` can inline 16 bytes; `std::any` can inline 8.

### 7.2 Eligibility

```cpp
is_nothrow_move_constructible_v<_Tp>
&& sizeof(_Tp) <= sizeof(_Storage)
&& alignof(_Tp) <= alignof(_Storage)
```

### 7.3 Empirical results

| Target | Allocations |
| --- | --- |
| `int`, pointer, `Blob<8>` | 0 |
| `Blob<16>`, `Blob<24>` | 1 |
| throwing-move type | 1 |
| alignment 16 | 1 |
| `std::string("hi")` | 1 |

A 16-byte lambda can be stored inline in libstdc++ `std::function` and still cause `std::any` to allocate. Wrapper identity is part of the query.

---

## 8. libstdc++ `move_only_function` and `copyable_function`

Both are implemented and share `__polyfunc::_Storage` in `bits/funcwrap.h`.

### 8.1 Representation

```cpp
struct _Delegate { void (_Storage::*__pfm)(); _Storage* __obj; };
union {
  _Ptrs _M_ptrs;
  alignas(_Delegate) alignas(void(*)())
  unsigned char _M_bytes[sizeof(_Delegate)];
};
```

The comment says the buffer is sized to hold a simple delegate: member function pointer plus object pointer. On this ABI that is 16 + 8 = 24 bytes. Probes match: `Blob<24>` allocated 0 times, `Blob<25>` allocated once.

`sizeof(move_only_function<void()>)` is 40, again larger than the inline buffer.

### 8.2 Eligibility

```cpp
sizeof(_Tp) <= sizeof(_Storage)
&& alignof(_Tp) <= alignof(_Storage)
&& is_nothrow_move_constructible_v<_Tp>
```

This matches the standard’s note. It is weaker than libstdc++ `std::function`, which requires trivial copyability, and weaker than the proposed libc++ `move_only_function`, which wants trivial relocatability.

A small type with a throwing copy but noexcept move allocated **0** times in `move_only_function` and `copyable_function`, and **1** time in `std::function`. That is a verified, user-visible divergence between wrappers in the same library.

### 8.3 Construction

- Function pointers are stored in the pointer union, not as ordinary objects.
- `in_place_type<Tp>` requires `decay_t<Tp>` to be `Tp`.
- Null function pointers and null member pointers produce an empty wrapper.
- Local non-trivial objects are move-constructed on wrapper move. Local trivially copyable objects can be copied as bytes.

`copyable_function` uses the same storage predicate. Copying a non-trivial local target may allocate or throw according to the target’s copy constructor; the SBO decision itself is still the nothrow-move / size / alignment predicate above.

---

## 9. MSVC STL (source only; not compiled)

Headers fetched from `microsoft/STL` `main` on 2026-12-30:

- [`stl/inc/functional`](https://github.com/microsoft/STL/blob/main/stl/inc/functional)
- [`stl/inc/any`](https://github.com/microsoft/STL/blob/main/stl/inc/any)
- [`stl/inc/typeinfo`](https://github.com/microsoft/STL/blob/main/stl/inc/typeinfo)

No MSVC binary was available, so none of the MSVC predicates were confirmed by allocation probes.

### 9.1 Shared buffer constant

```cpp
// size in pointers of std::function and std::any
_INLINE_VAR constexpr int _Small_object_num_ptrs = 6 + 16 / sizeof(void*);
```

On LP64 this is 8. On 32-bit Windows it is 10. The comment says the size is chosen so that a `std::string` can be stored, including debug-build string layout.

### 9.2 `std::function`

```cpp
_Space_size = (_Small_object_num_ptrs - 1) * sizeof(void*);  // 56 on LP64

_Is_large<_Impl> =
    sizeof(_Impl) > _Space_size
    || alignof(_Impl) > alignof(max_align_t)
    || !_Impl::_Nothrow_move::value;
```

`_Impl` is `_Func_impl_no_alloc<Callable, ...>`, which contains a vptr and the callable. The 56-byte budget therefore applies to the **implementation object**, not to the bare callable. The last pointer slot of the 8-pointer storage holds the pointer to the implementation object.

`_Nothrow_move` is `is_nothrow_move_constructible<Callable>`.

MSVC therefore differs from both libc++ ABI v1 and libstdc++:

- much larger inline budget;
- stores an implementation object with a vptr, like classic libc++, but with a larger buffer;
- gates on nothrow **move**, not nothrow copy and not trivial copyability.

The often-quoted “MSVC stores 48 bytes of callable” figure is a derived estimate, not a number that appears in the predicate. Stage 1 does not treat it as verified.

MSVC `std::function` historically used the allocator-extended constructors. Current `main` still contains allocator-aware `_Reset_alloc` paths. Whether a user-supplied allocator changes SBO is **unverified** without compiling.

### 9.3 `std::any`

MSVC `any` has **three** representations:

```cpp
_Any_trivial_space_size = (_Small_object_num_ptrs - 1) * sizeof(void*); // 56 on LP64
_Any_is_trivial = alignof(T) <= alignof(max_align_t)
               && is_trivially_copyable_v<T>
               && sizeof(T) <= _Any_trivial_space_size;

_Any_small_space_size = (_Small_object_num_ptrs - 2) * sizeof(void*);   // 48 on LP64
_Any_is_small = alignof(T) <= alignof(max_align_t)
             && is_nothrow_move_constructible_v<T>
             && sizeof(T) <= _Any_small_space_size;
```

Trivially copyable objects can use the full 56-byte region and are relocated with `memcpy`. Non-trivial nothrow-move objects get 48 bytes, because one pointer of the region is reserved for a small-object RTTI table. Everything else is heap-allocated.

This is a different design from libc++ and libstdc++, where `any` has a single SBO tier.

### 9.4 `move_only_function`

```cpp
_Large_function_engaged<_Vt> =
    alignof(_Vt) > alignof(max_align_t)
    || sizeof(_Vt) > _Function_data::_Buf_size<_Vt>
    || !is_nothrow_move_constructible_v<_Vt>;
```

`_Function_data` is an array of `_Small_object_num_ptrs` pointers, aligned to `max_align_t`. The first pointer is an emulated vtable pointer. The callable is stored after that pointer, so `_Buf_size` depends on the callable’s alignment:

```cpp
_Buf_offset = alignof(Fn) <= sizeof(_Impl) ? sizeof(_Impl) : alignof(Fn);
_Buf_size   = sizeof(_Pointers) - _Buf_offset<Fn>;
```

On LP64, a callable with alignment ≤ 8 has offset 8 and a remaining budget of 56 bytes. A more-aligned callable consumes extra padding and has a smaller budget. Alignment therefore affects **capacity**, not only a yes/no alignment check.

On 32-bit MSVC, the source comments that `max_align_t` alignment is stricter than pointer alignment, and that converting a small `std::function` into a `move_only_function` may allocate. That is an ABI-specific interaction. It was not executed here.

### 9.5 `copyable_function`

Not present in the fetched `main` header. No MSVC SBO predicate can be reported.

---

## 10. Cross-vendor comparison

The table uses LP64 sizes. MSVC numbers are from source, not from a compiled probe.

| Wrapper | Library | Inline buffer | What is stored | Extra eligibility gates |
| --- | --- | --- | --- | --- |
| `function` | libc++ ABI v1 | 24 B, align `void*` | `__func` = vptr + callable [+ allocator on Apple] | nothrow copy of callable |
| `function` | libc++ ABI v2 | 16 B | callable directly | trivial copy + trivial destructor + alignment |
| `function` | libstdc++ | 16 B | callable directly | trivially copyable (location-invariant) + alignment |
| `function` | MSVC | 56 B for impl object | vptr + callable | nothrow move of callable + `max_align_t` |
| `any` | libc++ | 24 B | `T` directly | nothrow move + alignment |
| `any` | libstdc++ | 8 B | `T` directly | nothrow move + alignment |
| `any` | MSVC | 56 B trivial / 48 B small | `T` directly | trivial copyable, or nothrow move; `max_align_t` |
| `move_only_function` | libc++ | not shipped; planned 24 B | planned: `T` directly | planned: trivial relocate |
| `move_only_function` | libstdc++ | 24 B | `T` directly | nothrow move + alignment |
| `move_only_function` | MSVC | ~56 B after vptr, alignment-dependent | `T` after impl pointer | nothrow move + `max_align_t` |
| `copyable_function` | libstdc++ | same as `move_only_function` | same | same |
| `copyable_function` | libc++, MSVC | not available | — | — |

### 10.1 Differences that affect a portable trait

1. **Capacity is not portable.** On this LP64 host, inline capacity ranged from 8 bytes (`libstdc++ any`) to a 56-byte MSVC budget. A trait that hard-codes a size is wrong.

2. **The compared type is not always `T`.** Classic libc++ and MSVC `std::function` compare an internal implementation object. A trait that only checks `sizeof(T)` will disagree with the library.

3. **Relocation requirements are not portable.** For the same small callable:
   - libstdc++ `function` wants trivial copyability;
   - libc++ ABI v1 `function` wants nothrow copy;
   - MSVC `function` wants nothrow move;
   - libstdc++ `move_only_function` wants nothrow move;
   - planned libc++ `move_only_function` wants trivial relocatability.

4. **Wrappers in one library disagree.** libstdc++ `function` inlines a 16-byte trivial lambda; libstdc++ `any` does not inline a 16-byte object. libc++ `function` ABI v1 does not inline a 24-byte object that libc++ `any` will inline.

5. **Alignment models differ.** libstdc++ and libc++ `any` compare against pointer alignment. MSVC compares against `max_align_t`, and for `move_only_function` alignment also reduces the remaining buffer size. On Apple arm64, `max_align_t` is 8; on this Homebrew libstdc++ build it is 16. A portable trait cannot publish one alignment constant.

6. **ABI flags change the answer inside one vendor.** libc++ ABI v1 and ABI v2 implement `std::function` SBO differently. A trait must follow the ABI the program is actually compiled with.

7. **Null targets and decay are shared, SBO is not.** All examined callable wrappers decay the target and treat null function pointers as empty. After that, eligibility diverges.

### 10.2 What *is* portable

These statements are supported by the standard and by the examined implementations:

- If the implementation uses SBO for `std::any`, the stored type is nothrow-move-constructible.
- Function pointers and, for `std::function`, `reference_wrapper` are the standard’s own examples of small targets. All examined libraries store function pointers inline.
- A true “fits inline” answer can only be an implementation guarantee for a specific wrapper type and a specific decayed target type.

---

## 11. Conditions that trigger dynamic allocation

For the wrappers examined, construction allocates storage for the target when any of the following holds:

1. The stored object, or the library’s internal wrapper around it, is larger than the inline buffer.
2. The stored object’s alignment is stricter than the buffer alignment, or, on MSVC `move_only_function`, alignment padding makes it too large.
3. The type fails the library’s relocation gate: throwing copy, throwing move, non-trivial copy, or non-trivial relocation, depending on the wrapper.
4. The target is empty/null: **no** allocation; the wrapper becomes empty. This is not an SBO success in the “stores the target” sense, because there is no target.

Copying a wrapper whose target is already on the heap allocates again. Moving a heap target usually steals the pointer and does not allocate. Moving an inline target relocates it and does not allocate storage for the target.

Assignment is typically construct-and-swap or equivalent, so it has the same allocation behaviour as construction of the new target.

---

## 12. Exception safety notes relevant to a trait

- If SBO is used, construction of the wrapper can still throw if construction of `T` throws. The trait’s guarantee is about allocation of target storage, not about `noexcept`.
- If SBO is not used, construction of `std::function` from `F` may throw `bad_alloc` even when `T`’s constructor is noexcept. The same permission exists for `move_only_function` and `copyable_function`, except for function pointers and `reference_wrapper`. `std::any` Throws clauses currently mention only exceptions from `VT`; LWG 3416 records that those clauses omit allocation.
- **Verified.** Construction of `std::function` from `F` is required to be non-throwing only for function pointers and `reference_wrapper`. Copy construction has the same special case. The **move constructor** of `std::function` is unconditionally `noexcept` since C++20 and has no Throws clause. A trait can be true for types other than function pointers and `reference_wrapper`; those constructions from `F` are still allowed to throw if `T` throws.
- Because the wrapper move constructors are `noexcept`, an implementation cannot let **relocation of an inline target** throw. That does not mean every throwing-move type is excluded from SBO. libc++ ABI v1 relocates small `std::function` targets by nothrow copy, so a throwing-move type can be stored inline if copy is nothrow. The Stage 1 “throwing move” probe type also had a throwing copy constructor, so the observed allocation on libc++ and libstdc++ `std::function` is explained by those libraries’ copy / trivial-copy gates. The trait must report the implementation’s actual decision, including whichever relocation strategy that implementation uses.

---

## 13. Inaccessible or unverified items

| Item | Status |
| --- | --- |
| MSVC allocation probes | Not run. No MSVC toolchain. |
| MSVC debug vs release buffer sizes | Not measured. Headers use the same `_Small_object_num_ptrs` formula; debug `std::string` layout is the stated reason for the large buffer. |
| libc++ ABI v2 runtime behaviour | Source analysed; not executed. |
| libc++ `move_only_function` final predicate | PR 94670 still the available design; not shipped. |
| libc++ / MSVC `copyable_function` | Not implemented in the examined sources. |
| 32-bit MSVC `function` to `move_only_function` conversion allocation | Documented in MSVC source comments; not executed. |
| Other platforms (Windows Itanium differences, 32-bit libstdc++, AIX, etc.) | Not examined. |
| Whether user specialization of libstdc++ `__is_location_invariant` is used in the wild | Not investigated. |

---

## 14. Stage 1 conclusion from the implementations

A useful standard trait cannot be “`sizeof(T) <= N`”. The implementations already compute a richer predicate, and they do not compute the same predicate.

The engineering content of a later proposal is therefore:

- name the wrapper and the decayed target type;
- ask the implementation whether **that** construction stores the target inline;
- specify the guarantee in terms of allocation of target storage, not in terms of a published buffer size.

The remaining specification problems are listed in `open_design_questions.md`.
