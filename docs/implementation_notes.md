# Implementation notes

This note records the reference prototype of `fits_inline_storage`. It is an implementation and teaching note. It is not the WG21 paper.

The standalone prototype lives in `namespace sbo`. It does not inject declarations into `namespace std`. It does not modify installed system headers. An experimental libc++ integration patch is described separately in `libcxx_integration.md`.

Related notes: `api_design.md`, `design_tradeoffs.md`, `usage_examples.md`, `implementation_analysis.md`, `implementation_results.md`.

---

## 1. What was implemented

```cpp
namespace sbo {

template<class Wrapper, class T>
struct fits_inline_storage;

template<class Wrapper, class T>
inline constexpr bool fits_inline_storage_v =
    fits_inline_storage<Wrapper, T>::value;

}
```

Partial specializations exist for:

- `std::any`
- `std::function<R(Args...)>`
- `std::move_only_function<Sig>`, when `__cpp_lib_move_only_function` is defined
- `std::copyable_function<Sig>`, when `__cpp_lib_copyable_function` is defined

The query is stored-type eligibility: form `VT = decay_t<T>`, require that `Wrapper` can store `VT`, then report whether a successfully stored `VT` lives inside the wrapper object.

Stored-type eligibility is not constructibility from particular arguments. `fits_inline_storage_v<std::any, std::string>` does not check `std::string(8, 'x')`. A copy-only callable can be a well-formed `std::function` query even when a particular library constructor fails to construct that callable from an rvalue.

---

## 2. Primary class templates

A class template is a family of types generated from a pattern:

```cpp
template<class Wrapper, class T>
struct fits_inline_storage;
```

`fits_inline_storage` is not itself a type. `fits_inline_storage<std::any, int>` is a type, produced by **template instantiation**: the compiler substitutes the arguments and generates that specialization.

The unspecialized pattern is the **primary template**. In this prototype the primary template is intentionally unusable:

```cpp
template <class Wrapper, class T>
struct fits_inline_storage {
    static_assert(detail::always_false_v<Wrapper>,
                  "sbo::fits_inline_storage: Wrapper is not a supported owning "
                  "wrapper in this prototype");
};
```

`always_false_v<Wrapper>` is a variable template that is always `false`, but it depends on `Wrapper`. The dependence is a portable way to delay the diagnostic until instantiation.

**CWG 2518.** Before CWG 2518, a non-dependent `static_assert(false)` inside a template could make the program ill-formed even if the template was never instantiated, because no valid specialization could be generated. CWG 2518, folded with P2593R1 and accepted as a defect report in February 2023, changed that rule: a `static_assert` evaluated in the context of a template definition has no effect until the template is instantiated. After that change, `static_assert(false, "...")` in the primary template is well-formed until an unsupported wrapper is actually requested. Clang 17 and GCC 13 implement the defect report, including in C++20 mode. The prototype keeps the dependent form so that older compilers still accept the uninstantiated primary template.

**Why not return `false` for an unsupported wrapper?** Under the provisional two-sided semantics, `false` means the target is stored outside the wrapper. An unsupported wrapper is not an external-storage result. Silent `false` would be a wrong answer. Ill-formed is the Stage 2 rule.

**Hard error, not SFINAE.** A failing `static_assert` generally produces a hard compilation error. It is not a substitution failure. SFINAE applies during template argument deduction when substitution of a deduced context is invalid. `static_assert` is not such a context. A `requires` expression, `void_t` detection idiom, or `std::is_detected` query therefore does **not** turn an unsupported or invalid `fits_inline_storage` instantiation into `false`. The diagnostic still fires. A SFINAE-friendly design would need a separate queryable trait, or constraints that make the specialization disappear without a `static_assert`. Stage 2 chose ill-formed queries so that `false` keeps its storage meaning. This prototype preserves that choice.

---

## 3. Partial specialization and template matching

A **partial specialization** supplies a different definition for a subset of arguments:

```cpp
template <class T>
struct fits_inline_storage<std::any, T>
    : std::bool_constant<
          detail::any_stored_type<std::decay_t<T>>::value> {};
```

When the compiler sees `fits_inline_storage<std::any, int>`, it performs **partial ordering / matching**:

1. The primary template matches any `Wrapper` and `T`.
2. The partial specialization matches `Wrapper = std::any` and any `T`.
3. The partial specialization is more specialized, so it is selected.

`fits_inline_storage<std::any const, int>` does **not** match the partial specialization, because `std::any const` is a different type from `std::any`. The primary template is selected, and instantiation is ill-formed. That matches the Stage 2 rule that `Wrapper` is cv-unqualified.

The `std::function` specialization is also a partial specialization, and it is variadic:

```cpp
template <class R, class... Args, class T>
struct fits_inline_storage<std::function<R(Args...)>, T>
    : std::bool_constant<
          detail::function_stored_type<R(Args...), std::decay_t<T>>::value> {};
```

`R(Args...)` is a function type. The specialization matches `std::function<void()>`, `std::function<int(int, char)>`, and other signatures of that form. It does not match a cv-qualified wrapper.

`move_only_function` and `copyable_function` are parameterized by a signature type `Sig`, which may include cv, ref, and `noexcept`. Those wrappers use:

```cpp
template <class Sig, class T>
struct fits_inline_storage<std::move_only_function<Sig>, T>;
```

**Why partial specialization rather than a function overload?** The facility is a type trait. Users and other templates inspect `::value`, `::type`, and inheritance from `true_type` or `false_type`. A function cannot provide those nested members.

**Trade-off.** Each supported wrapper needs a specialization. That is explicit and matches “unsupported wrappers are ill-formed.” A single primary template that tried to handle every wrapper would hide unsupported cases.

---

## 4. Variable templates and `inline constexpr`

A **variable template** is a family of variables:

```cpp
template <class Wrapper, class T>
inline constexpr bool fits_inline_storage_v =
    fits_inline_storage<Wrapper, T>::value;
```

`fits_inline_storage_v<std::any, int>` is a `bool` constant. It is the C++17 library spelling for “the `value` of this trait.” Variable templates themselves are a C++14 language feature. The standard library `_v` helpers were added for C++17 by P0006R0.

`constexpr` means the variable can be used in constant expressions: `static_assert`, `if constexpr`, array bounds, and template arguments.

`inline` is required for a definition that appears in a header. A namespace-scope `constexpr` variable is implicitly `const`, and a const-qualified namespace-scope variable has **internal linkage** unless it is declared `inline` or `extern`. That rule remains in C++17 and later. C++17 made **static data members** declared `constexpr` implicitly inline. It did **not** make namespace-scope `constexpr` variables implicitly inline. Without `inline`, each translation unit would get its own internal-linkage object. The prototype writes `inline constexpr`, matching the standard library `_v` declarations, so the variable has external linkage and one definition.

**Trade-off.** The `_v` helper is convenient. It still instantiates the class template, so ill-formed queries remain ill-formed. It does not add a second semantics.

---

## 5. `std::integral_constant`, `std::bool_constant`, and trait inheritance

`std::integral_constant<T, v>` is a type that carries a compile-time value:

```cpp
template<class T, T v>
struct integral_constant {
    static constexpr T value = v;
    using value_type = T;
    using type = integral_constant;
    constexpr operator value_type() const noexcept { return value; }
    constexpr value_type operator()() const noexcept { return value; }
};
```

`std::bool_constant<B>` is `integral_constant<bool, B>`. `std::true_type` is `bool_constant<true>`. `std::false_type` is `bool_constant<false>`.

A Cpp17BinaryTypeTrait publicly inherits from `integral_constant` and is not specialized by users. Each implemented specialization inherits from `bool_constant<...>`, so it provides:

- `::value`
- `::value_type`
- `::type`, which is `true_type` or `false_type`, inherited from `bool_constant`
- conversion to `bool`
- `operator()`

**Why inherit rather than only declare `static constexpr bool value`?** Inheritance preserves the standard trait protocol. Generic code can pass the trait type, not only the Boolean. Conversion to `bool` lets the trait appear where a constant Boolean is expected.

**Trade-off.** Inheritance is slightly more machinery than a lone `constexpr` function. The machinery is the existing library convention, and Stage 2 kept it.

The prototype does not declare the trait non-customizable in wording. A later paper would follow `[meta.rqmts]`: user specialization is undefined unless specified otherwise.

---

## 6. `std::decay_t`

`std::decay_t<T>` models by-value argument passing:

- remove reference
- remove top-level cv-qualification
- convert arrays to pointers
- convert functions to function pointers

The wrappers store a decayed type. The trait therefore answers for `decay_t<T>`:

| `T` | `VT` |
| --- | --- |
| `int` | `int` |
| `const int` | `int` |
| `int&` | `int` |
| `int[4]` | `int*` |
| `int()` | `int(*)()` |

**Why decay inside the trait?** Requiring users to decay first is easy to get wrong for function types. `fits_inline_storage<std::any, int()>` would otherwise ask about a function type, which `std::any` cannot store. Decay matches the constructors.

**Trade-off.** Decay hides the original cv and reference. That is correct for stored-type eligibility. It is not a constructibility query. `is_constructible_v<VT, T>` remains a separate check.

Array decay is tested on `std::any`. An array of callables decays to a pointer, and a pointer to a callable object is not itself callable as `void()`, so that query is ill-formed for `std::function`. Function-type decay is tested on `std::function<int()>`.

---

## 7. Variadic templates, parameter packs, and function-signature decomposition

A **parameter pack** is a template parameter that stands for zero or more arguments. `class... Args` in `std::function<R(Args...)>` is a pack. Instantiating `function_stored_type<R(Args...), VT>` expands that pack into `is_invocable_r_v<R, VT&, Args...>`.

`std::function` only accepts signatures of the form `R(Args...)`. `move_only_function` and `copyable_function` accept a richer set:

- `R(Args...)`
- `R(Args...) const`
- `R(Args...) &` and `R(Args...) const &`
- `R(Args...) &&` and `R(Args...) const &&`
- the same forms with `noexcept`

**Function-signature decomposition** recovers those pieces by partial specialization. `detail::signature<Sig>` has twelve specializations, one for each combination. Each specialization records the return type and the cv / ref / noexcept flags, and provides `callable<F>()`.

The callable check follows the wrapper’s invocation rule:

- unqualified or lvalue-ref signatures invoke `F&`
- `const` signatures invoke `F const&`
- rvalue-ref signatures invoke `F&&`
- `noexcept` signatures use `is_nothrow_invocable_r`

**Why decompose rather than hard-code `is_invocable_r_v<R, VT&, Args...>` for every wrapper?** That hard-coded form is correct for `std::function`. It is wrong for `move_only_function<void() const>`, which requires a const call operator, and for `move_only_function<int() noexcept>`, which requires a non-throwing call.

**Trade-off.** Twelve specializations are verbose. The alternative, a recursive parser of function types, is harder to audit. The explicit list matches the signatures those wrappers actually accept.

**Why not use concepts as the public constraint?** A concept can document `callable<F>()`. The prototype still uses `static_assert` at the trait boundary so that a failed check is a hard error attached to the selected wrapper, not a substitution failure that falls back to “unsupported wrapper.”

---

## 8. Callable compatibility and copyability

For `std::function<R(Args...)>`, the stored type must be copy-constructible and `VT&` must be invocable as `R(Args...)`. That matches the constructor constraint. A move-only callable is not “externally stored”; it is not a valid `std::function` target.

For `move_only_function<Sig>`, the stored type must be move-constructible, destructible, and callable from `Sig`. Copyability is not required.

For `copyable_function<Sig>`, the stored type must also be copy-constructible.

These checks are stored-type requirements. They do not check that a particular source value is non-null, and they do not check constructibility from an arbitrary argument pack.

libc++ `std::function` constructors take the callable by value and then move it into the internal `__func`. A copy-only type with a deleted move can therefore be a well-formed trait query and still fail to construct `std::function` on the tested libc++ builds. That is a constructibility observation, not an SBO result. The compile-time tests query `CopyOnly`. The runtime `std::function` tests skip constructing it.

---

## 9. Completeness, invalid targets, and unsupported wrappers

Each specialization requires:

1. `VT` is an object type. `void` fails.
2. `VT` is complete. `sizeof(VT)` must be well-formed.
3. The wrapper’s stored-type requirements hold.

Incomplete class types fail. Abstract classes fail the constructibility check. References and cv-qualification are removed by decay before these checks.

A `requires` clause on the partial specialization would make a failed constraint fall back to the primary template, which would then report “unsupported wrapper.” That diagnostic would be wrong. `static_assert` inside the selected specialization keeps the error attached to the wrapper. A failing `static_assert` is a hard error. It does not participate in SFINAE.

**Why ill-formed rather than `false`?** Same reason as unsupported wrappers: `false` already means external storage.

**Trade-off.** Users cannot write `if constexpr (fits_inline_storage_v<std::any, MoveOnly>)`. They must not query invalid stored types. That matches Stage 2.

If a library has not implemented `move_only_function` or `copyable_function`, those specializations are absent. A query then selects the primary template and is ill-formed.

---

## 10. Type erasure and SBO implementation internals

The wrappers in this prototype are **type-erasing** owners. The wrapper type does not mention the stored type. A manager, handler, or vtable remembers how to copy, move, destroy, and invoke the stored object.

SBO is an implementation strategy for that erased object:

- if the implementation’s predicate accepts `VT`, construct the stored representation inside the wrapper;
- otherwise place that representation outside the wrapper, typically on the heap.

The trait reports the location of the stored target object. It does not report allocations performed by `VT` itself. A `std::string` object can be inline while the string’s character buffer is allocated.

`sizeof(Wrapper)` is not the eligibility rule. libc++ `std::any` is 32 bytes and has a 24-byte buffer. libstdc++ `std::any` is 16 bytes and has an 8-byte buffer. libc++ `std::function` stores an internal `__func`, not the user’s callable, so a 16-byte callable can fit while a 17-byte callable does not.

External storage is a location property. On the tested libraries, external targets were obtained with allocation. The tests treat allocation counts as supplementary evidence, not as the definition of the trait.

---

## 11. How libc++ determines `std::any` SBO eligibility

Both local libc++ builds were inspected read-only.

### 11.1 Shared structure

libc++ `std::any` holds a handler pointer and a storage union. Small targets are constructed in an inline buffer. Large targets are allocated, and the union holds a pointer.

The compile-time decision is `_Handler<_Tp>`:

```cpp
template <class _Tp>
using _Handler = conditional_t<_IsSmallObject<_Tp>::value,
                               _SmallHandler<_Tp>,
                               _LargeHandler<_Tp>>;
```

The same `_Handler<_Tp>::__create` is used by forwarding construction, in-place construction, initializer-list in-place construction, and `emplace`. Copy of a small object copy-constructs into the destination buffer. Move of a small object nothrow-moves into the destination buffer. Assignment and swap follow the same handler choice.

Because every covered operation selects the handler from `_IsSmallObject<VT>`, one Boolean can describe those operations on these libc++ builds.

### 11.2 The predicate, by version

**LLVM 22.1.8** (`_LIBCPP_VERSION` 220108):

```cpp
inline constexpr size_t __small_buffer_size      = 3 * sizeof(void*);
inline constexpr size_t __small_buffer_alignment = alignof(void*);

template <class _Tp>
using _IsSmallObject =
    integral_constant<bool,
                      sizeof(_Tp) <= __small_buffer_size &&
                      alignof(_Tp) <= __small_buffer_alignment &&
                      is_nothrow_move_constructible_v<_Tp>>;
```

**Apple libc++ 19.1.2** (`_LIBCPP_VERSION` 190102):

```cpp
using _Buffer = aligned_storage_t<3 * sizeof(void*), alignof(void*)>;

template <class _Tp>
using _IsSmallObject =
    integral_constant<bool,
                      sizeof(_Tp) <= sizeof(_Buffer) &&
                      alignof(_Buffer) % alignof(_Tp) == 0 &&
                      is_nothrow_move_constructible<_Tp>::value>;
```

The prototype does **not** copy either formula. It reuses `_IsSmallObject`.

The standard requires that `std::any` SBO be used only for nothrow-move-constructible types. Size and alignment are implementation choices. The prototype therefore does not hardcode 24, 8, or any other buffer constant.

### 11.3 Accessibility

`std::__any_imp::_IsSmallObject` is a reserved implementation name. On the two local libc++ builds, a user translation unit can still name it after including `<any>`. That is an accident of this library’s header layout. It is not a portable guarantee.

A library-integrated trait would live next to `_IsSmallObject` and would not need to reach into `__any_imp` from user code. The experimental patch does that.

---

## 12. How libc++ determines `std::function` SBO eligibility

`std::any` and `std::function` do **not** share SBO requirements.

### 12.1 ABI v1, the configuration executed locally

Both local libc++ builds use `_LIBCPP_ABI_VERSION` 1 and do not define `_LIBCPP_ABI_OPTIMIZED_FUNCTION`.

`__value_func` holds a 3-pointer buffer and a pointer. The stored object is `__func`, not the user’s callable.

**LLVM 22.1.8** constructor condition:

```cpp
if (sizeof(_Fun) <= sizeof(__buf_) && is_nothrow_copy_constructible<_Fp>::value)
```

`_Fun` is `__func<_Fp, R(Args...)>`, which holds the callable and a vptr.

**Apple libc++ 19.1.2** constructor condition:

```cpp
if (sizeof(_Fun) <= sizeof(__buf_) && is_nothrow_copy_constructible<_Fp>::value &&
    is_nothrow_copy_constructible<_FunAlloc>::value)
```

`_Fun` is `__func<_Fp, Alloc, R(Args...)>`, which also holds an allocator.

There is no named public predicate. The standalone prototype reconstructs the constructor condition with the same internal `__func` type. It does not invent a 16-byte or 24-byte rule for the user’s callable.

Measured consequences on these builds:

- `Blob<16>` is inline; `Blob<17>` is external, because `__func` grows past the 24-byte buffer.
- A throwing-move / nothrow-copy callable can be inline, because the gate is nothrow **copy**.
- An over-aligned callable is external, because `__func` inherits that alignment and no longer fits the buffer.

The experimental patch extracts the LLVM 22 constructor condition into `__value_func_fits_inline` and reuses that name.

Copy, move, assignment, and swap of a small libc++ `function` clone or move the internal `__func` through the same buffer. Swap of two small functions uses a temporary buffer. The location tests observed that both sides remain inline.

### 12.2 ABI v2, not executed

When `_LIBCPP_ABI_OPTIMIZED_FUNCTION` is defined, libc++ uses `__policy_func` and `__use_small_storage`:

```cpp
sizeof(_Fun) <= sizeof(__policy_storage) &&
alignof(_Fun) <= alignof(__policy_storage) &&
is_trivially_copy_constructible<_Fun>::value &&
is_trivially_destructible<_Fun>::value
```

The buffer is 16 bytes. The callable is stored directly. The predicate is stricter than ABI v1.

The standalone prototype and the patch contain this branch. It was **not executed**, because the local libraries do not enable that ABI. No ABI v2 result is claimed.

### 12.3 Why the prototype names `__func`

A wrong `__func` arity is a hard error, not SFINAE. Apple libc++ 19 uses three template arguments. LLVM 22 uses two. The prototype selects the arity with `_LIBCPP_VERSION < 220000`, matching the two verified local libraries. Intermediate libc++ versions were not measured.

---

## 13. How libstdc++ determines eligibility

### 13.1 `std::any`

libstdc++ keeps the SBO predicate in the private alias `any::_Internal`:

```cpp
sizeof(_Tp) <= sizeof(_Storage) &&
alignof(_Tp) <= alignof(_Storage) &&
is_nothrow_move_constructible_v<_Tp>
```

On the examined Itanium ABI, `_Storage` is a union of `void*` and an 8-byte buffer. `sizeof(std::any)` is 16. A standalone prototype cannot name `_Internal`. The replica restates the conditions read from the header. That replica is version-specific and could drift. It is used only because the real predicate is private.

Measured: `Blob<8>` inline, `Blob<9>` external, `std::string` external, nested `std::any` external.

### 13.2 `std::function`

libstdc++ stores the callable directly. `_Base_manager::_Local_storage` is protected. The public pieces of the same predicate are reused:

```cpp
__is_location_invariant<VT> &&
sizeof(VT) <= _Function_base::_M_max_size &&
alignof(VT) <= _Function_base::_M_max_align &&
(_M_max_align % alignof(VT) == 0)
```

`__is_location_invariant` defaults to trivially copyable. Users may specialize it. `_M_max_size` is 16 and `_M_max_align` is 8 on the examined build.

This is stricter than libc++ ABI v1. `ThrowMoveNothrowCopy` is inline in libc++ `std::function` and external in libstdc++ `std::function`.

### 13.3 `move_only_function` and `copyable_function`

Both wrappers share `__polyfunc::_Storage::_S_stored_locally`:

```cpp
sizeof(_Tp) <= sizeof(_Storage) &&
alignof(_Tp) <= alignof(_Storage) &&
is_nothrow_move_constructible_v<_Tp>
```

The prototype reuses that function. Measured: `Blob<24>` local, `Blob<25>` external, `sizeof(move_only_function<void()>)` 40. A throwing-copy / nothrow-move callable can be local here and external in libstdc++ `std::function`.

GCC 16.1 provides in-place constructors for these wrappers and does not provide `emplace`. The tests use a second in-place construction where `emplace` would otherwise appear.

These types are unavailable on the local libc++ builds. The feature-test macros are commented out. The prototype does not invent a libc++ predicate for them.

---

## 14. ABI-dependent implementation choices

The trait is implementation-defined because the libraries already made different ABI choices:

| Choice | Observed effect |
| --- | --- |
| Buffer size | libc++ `any` 24 bytes; libstdc++ `any` 8 bytes |
| Stored representation | libc++ `function` stores `__func`; libstdc++ `function` stores the callable |
| Relocation rule | libc++ `function` ABI v1: nothrow copy; libstdc++ `function`: location invariance; libstdc++ polyfunc: nothrow move |
| Alignment | pointer alignment on the tested 64-bit libraries; MSVC uses `max_align_t` in source that was not executed |
| libc++ `function` ABI | v1 and v2 use different buffers and predicates |

A portable trait can standardize the question. It cannot standardize one numeric threshold.

The `_LIBCPP_VERSION < 220000` cutoff is an implementation convenience for two measured libraries. It is not a claim about every libc++ release.

---

## 15. Forwarding construction versus in-place construction

These constructors store the same decayed type, but they do not accept the same source types.

**Forwarding constructor** (`any(ValueType&&)`):

- `VT = decay_t<ValueType>`
- excluded when `VT` is `std::any`
- excluded when `ValueType` is an `in_place_type_t`
- requires `VT` to be copy-constructible

`std::any a = other_any;` copies the wrapper. It does not store a nested `std::any`.

**In-place constructor** (`any(in_place_type<T>, Args...)`):

- `VT = decay_t<T>`
- requires `VT` constructible from `Args` and copy-constructible
- does **not** exclude nested `std::any` or `in_place_type_t`

So `std::any nested(std::in_place_type<std::any>, inner);` stores a `std::any` object. `std::any tag(std::in_place_type<std::in_place_type_t<int>>, std::in_place_type<int>);` stores an `in_place_type_t<int>` object.

Stage 2 originally listed nested `std::any` and `in_place_type_t` as invalid stored types, following the converting constructor. Stage 3 measured the in-place path. Those types **are** storable. The trait is a stored-type query covering in-place construction, so this prototype treats copy-constructible nested `std::any` and `in_place_type_t` as well-formed queries. Stage 2 `api_design.md` was corrected accordingly.

On the measured libc++ builds, `sizeof(std::any)` is 32, which does not fit the 24-byte inline buffer, so the nested-`any` query is `false` and storage-location tests observe external storage. On libstdc++, `sizeof(std::any)` is 16, which does not fit the 8-byte buffer, and the nested-`any` query is also `false`. `in_place_type_t<int>` is an empty tag type; the trait result follows the library predicate.

The committee may still want nested `std::any` to be ill-formed, matching the converting constructor. That would make the trait unusable for a type that in-place construction can store. This prototype prefers well-formed stored-type queries.

---

## 16. Compile-time evaluation and instantiation

The trait is evaluated during compilation. After instantiation, `fits_inline_storage_v<std::any, int>` is a constant. There is no runtime branch, no allocation, and no change to `sizeof(std::any)`.

The query can appear in an unevaluated operand or in `if constexpr`. The compiler still instantiates the trait in order to know the constant. It does not construct the wrapper.

An `-O2` assembly check of

```cpp
bool query() { return sbo::fits_inline_storage_v<std::any, int>; }
```

produced a function whose body is `mov w0, #1; ret` on Apple clang. The same check of `std::fits_inline_storage_v` against the patched libc++ headers produced the same body.

**Trade-off.** Instantiation requires `VT` to be complete, because the library predicates use `sizeof` and `alignof`. That is the same completeness needed to store `VT`.

---

## 17. Two-sided guarantee

Provisional semantics:

- `true`: every covered operation that successfully stores `VT` stores that object inside the wrapper
- `false`: every such operation stores that object outside the wrapper

Covered operations include forwarding construction, in-place construction where the wrapper provides it, copy construction where the wrapper is copyable, move construction, assignment, `emplace` where the wrapper provides it, and swap.

On the inspected sources, those operations share one predicate per wrapper. The runtime tests compare the trait with the observed location of the stored object.

**What this substantiates.** For the types and operations exercised on the local libraries, the trait result matched the observed location.

**What this does not substantiate.**

- Other library versions, ABIs, or platforms
- MSVC
- libc++ ABI v2
- libc++ `move_only_function` and `copyable_function`
- Pointer-range comparison is a practical observation. It is not a portable C++ rule for relating addresses of distinct objects

If a later library used one predicate for forwarding construction and another for in-place construction, a single Boolean could not keep the two-sided guarantee. That split was not observed in the inspected headers.

No executed counterexample required replacing the two-sided rule with one-sided `false`.

---

## 18. Storage observation and its limitations

`std::any` location is observed with `any_cast<T>(&a)`. `std::function` location is observed with `target<T>()`. The test then asks whether that address lies inside the wrapper object.

`move_only_function` and `copyable_function` have no `target()`. Those tests use `LocationProbe`, which records `this` when the stored object is constructed. The recorded address is then compared with the wrapper range.

Limitations:

- Pointer-range comparison is a practical observation on these platforms. It is not a portable language rule.
- `LocationProbe` observes the address of the probe object. It does not inspect private wrapper members.
- After a move or swap, the probe records the newly constructed object. A library that relocated bytes without running a constructor would not update the probe. The tested libstdc++ operations did run constructors.
- Allocation counting can show that an inline non-allocating target performed no wrapper allocation. It cannot prove inline storage: a pool or a stack temporary could also avoid `operator new`. Allocation tests are supplementary.
- Target-owned allocations are counted separately with `OwnsHeap`. An inline `OwnsHeap` can still allocate its payload.

---

## 19. Hard-error design versus SFINAE-friendly design

The prototype diagnoses invalid queries with `static_assert`. That is a hard error.

A SFINAE-friendly trait would let `is_detected` or a `requires` clause treat an invalid query as `false`. That would collapse three different situations into one Boolean:

- the target is stored externally;
- the wrapper is unsupported;
- the target cannot be stored at all.

Stage 2 rejected that collapse. Stage 3/4 kept the hard-error design. Concepts remain useful inside helper traits, such as `signature<Sig>::callable<F>()`, but they are not used to make the public query disappear.

---

## 20. Tests

`tests/compile_time_tests.cpp` checks trait protocol, decay, nested `any`, in-place tags, callable signatures, and library-specific boundary observations.

`tests/storage_location_tests.cpp` constructs `std::any` and `std::function` through the covered operations and checks location.

`tests/allocation_tests.cpp` replaces `operator new` and distinguishes wrapper allocations from target-owned allocations. It is disabled under sanitizers, because the replacement allocator conflicts with those runtimes.

`tests/callable_wrapper_tests.cpp` covers `move_only_function` and `copyable_function` on libstdc++.

`tests/negative/` contains ill-formed queries. CMake succeeds those tests only when compilation fails.

`examples/any_example.cpp` and `examples/function_example.cpp` show stored-type queries.

Measured results are in `implementation_results.md`.

---

## 21. Limitations

1. MSVC is not implemented. There is no MSVC toolchain on this machine, and Stage 1 analysis of MSVC was source-only.
2. libc++ `move_only_function` and `copyable_function` are unavailable on the local libc++ builds.
3. libc++ `std::function` ABI v2 is implemented as a source branch and was not executed.
4. The standalone libc++ `function` path names reserved `__func` types. The libstdc++ `any` path replicates a private predicate.
5. Nested `std::any` well-formedness remains a committee choice, even though in-place construction can store that type.
6. Header placement and the feature-test macro value remain committee questions.
7. Debug-mode MSVC was not measured.
8. The two-sided guarantee is substantiated only for the inspected headers and the local runtime checks.
