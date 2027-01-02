# API and semantic design

Stage 2 design note for a compile-time query of small-object optimization (SBO) eligibility in standard owning wrappers. This note recommends an API and provisional semantics. It does **not** implement the trait, modify library headers, or constitute the WG21 paper.

**Verification policy.** A statement is marked **verified** when it was read from a primary source (standard draft, paper, minutes, or library source) or measured in Stage 1. A statement is marked **proposed** when it is a Stage 2 design decision. Inferences are labelled as such. Existing ISO requirements and proposed requirements are kept separate.

Design date: 2026-12-31. Refined: 2026-12-31.

Related notes: `prior_art.md`, `implementation_analysis.md`, `open_design_questions.md`, `design_tradeoffs.md`, `usage_examples.md`.

---

## 1. Objective

The facility answers one question at compile time:

> If this wrapper successfully stores a target of this type, is that target object stored inside the wrapper?

A `true` result is a guarantee about **this** implementation, for **this** wrapper type and **this** stored type. It is not a portable size threshold. It is not a promise that construction performs no dynamic allocation of any kind. It is not a constructibility query for a particular constructor argument list or value category.

The design requirements for Stage 2 are:

- support `std::function`, `std::any`, `std::move_only_function`, and `std::copyable_function`;
- a `true` result guarantees inline storage when the specified construction successfully stores a target;
- evaluate whether `false` means guaranteed external storage or only the absence of an inline-storage guarantee;
- exclude allocations performed by the target itself;
- leave buffer capacities, alignment limits, and relocation strategies unspecified;
- allow results to differ across implementations, versions, platforms, and ABI configurations;
- require zero runtime overhead and no change to existing wrapper layouts;
- prefer exposing existing implementation predicates over duplicating their logic.

The recommended API, `_v` helper, `decay_t` normalization, and two-sided guarantee are retained.

---

## 2. Stage 1 review: verified facts that constrain the API

### 2.1 SBO is recommended practice, except for one `std::any` restriction

**Verified.** Current draft wording:

- `std::function` constructors carry recommended practice that implementations should avoid dynamically allocated memory for small callable objects ([func.wrap.func.con](https://eel.is/c++draft/func.wrap.func.con)).
- `std::any` has the same recommended practice, plus a hard rule: SBO “shall only be applied to types `T` for which `is_nothrow_move_constructible_v<T>` is `true`” ([any.class.general](https://eel.is/c++draft/any.class.general)).
- `std::move_only_function` and `std::copyable_function` have the recommended practice, with a note that SBO can only be applied to nothrow-move-constructible types ([func.wrap.move.class](https://eel.is/c++draft/func.wrap.move.class), [func.wrap.copy.class](https://eel.is/c++draft/func.wrap.copy.class)).

No standard trait currently reports the implementation’s decision.

Recommended practice is encouragement. It is not a requirement that a small target occupy storage inside the wrapper, and it is not a requirement that external storage be obtained from `operator new`.

### 2.2 `std::function` move construction and `bad_alloc`

**Verified, current draft.** [func.wrap.func.general](https://eel.is/c++draft/func.wrap.func) declares `function(function&&) noexcept`. [func.wrap.func.con] gives that constructor postconditions and the SBO recommended practice, and **no** Throws clause. The same wording appears in C++20 ([N4868](https://timsong-cpp.github.io/cppwp/n4868/func.wrap.func.con)). P0771R1 was applied at San Diego in November 2018 ([N4802](https://www.open-std.org/JTC1/SC22/WG21/docs/papers/2019/n4802.pdf), LWG Motion 16).

Copy construction of `std::function`, and construction from `F`, may still throw `bad_alloc`. `function& operator=(function&&)` is not declared `noexcept`.

**Implication.** An implementation cannot let relocation of an inline target throw from the `noexcept` move constructor. It can still choose different relocation strategies. The trait reports the storage decision, not a portable nothrow-move gate.

### 2.3 Implementation predicates already exist and disagree

**Verified, Stage 1.** Each examined wrapper uses a compile-time predicate. The predicates differ by wrapper, library, and ABI. Size alone is neither necessary nor sufficient. Details are in `implementation_analysis.md`.

### 2.4 Target storage is distinct from allocation by the target

**Verified, Stage 1.** If `T` is `std::string`, the `std::string` object can live in the wrapper while the string’s constructor obtains a character buffer. The query is about storage **for the target object**.

### 2.5 External storage is distinct from dynamic heap allocation

**Verified.** The standard’s SBO wording speaks of “dynamically allocated memory”. Dynamic storage duration is associated with objects created by a *new-expression* or with implicitly created objects ([basic.stc.general](https://eel.is/c++draft/basic.stc)). Allocation functions obtain dynamic storage ([basic.stc.dynamic.allocation](https://eel.is/c++draft/basic.stc)).

**Proposed distinction.** The trait is specified in terms of **where the target object lives**:

- **inline storage:** the target object occupies storage that is part of the wrapper object;
- **external storage:** the target object occupies storage that is not part of the wrapper object.

External storage is often obtained from the heap. The standard does not require that implementation choice. An implementation could place an external target in a pool, an arena, or another region that is not the wrapper object. Stage 1 probes observed heap allocation because that is what the examined libraries do. Those probes do not turn the trait into a heap-allocation query.

A `true` result means inline storage of the target object. It does not mean that construction performed no call to `operator new`. A `false` result means external storage of the target object. It does not, by itself, name the allocator that supplied that storage.

---

## 3. Recommended API

**Proposed.**

```cpp
namespace std {
    template<class Wrapper, class T>
    struct fits_inline_storage;

    template<class Wrapper, class T>
    inline constexpr bool fits_inline_storage_v =
        fits_inline_storage<Wrapper, T>::value;
}
```

`fits_inline_storage<Wrapper, T>` meets the Cpp17BinaryTypeTrait requirements ([meta.rqmts](https://eel.is/c++draft/meta.rqmts)). Its base characteristic is `true_type` or `false_type` according to the semantics in Section 4.

**Verified, historical distinction.** Variable templates are a C++14 language feature (`__cpp_variable_templates`). The C++14 library synopsis for `<type_traits>` provides `_t` alias templates and does **not** provide `_v` helpers ([N4140](https://timsong-cpp.github.io/cppwp/n4140/meta.type.synop)). The standard library `_v` variable templates were adopted for C++17 by [P0006R0](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2015/p0006r0.html) at Kona in October 2015. The proposed `_v` helper follows that C++17 library convention.

Example:

```cpp
auto callback = [price = 100] {
    return price;
};

static_assert(
    std::fits_inline_storage_v<
        std::function<int()>,
        decltype(callback)
    >
);
```

The assertion checks stored-type eligibility of the lambda’s closure type. It does not check a particular constructor argument list beyond the type named in the trait.

### 3.1 Header and feature test

**Proposed.**

- The trait is declared in `<type_traits>`.
- Including `<functional>` makes the trait usable for `std::function`, `std::move_only_function`, and `std::copyable_function`.
- Including `<any>` makes the trait usable for `std::any`.
- The feature-test macro is `__cpp_lib_fits_inline_storage`.

Header placement remains a committee question.

### 3.2 Supported wrappers

**Proposed.** Instantiation is ill-formed unless `Wrapper` is a cv-unqualified specialization of `std::function`, `std::any`, `std::move_only_function`, or `std::copyable_function`.

If a library has not implemented `move_only_function` or `copyable_function`, those `Wrapper` arguments are ill-formed.

Out of scope: `std::function_ref`, `std::packaged_task`, `std::basic_string`, and user-defined wrappers.

---

## 4. Provisional semantics

These semantics are **proposed**. They are not yet standard text. Existing wrapper wording is cited only to show what ISO C++ already requires.

### 4.1 Stored-type eligibility versus constructibility

These are different questions.

**Stored-type eligibility** asks: if `Wrapper` successfully stores a target object of type `VT`, is that object stored inline?

**Constructibility** asks: is a particular construction well-formed and valid for particular constructor arguments and value categories?

**Verified.** The constructors already separate those concerns:

- `std::function(F&&)` stores `FD = decay_t<F>`. Callability is checked on `FD&`. The Mandates require `is_copy_constructible_v<FD>` and `is_constructible_v<FD, F>`. Value category and cv of `F` affect whether `FD` can be initialized from `F`. They do not change the stored type.
- `std::any(T&&)` stores `VT = decay_t<T>` and requires `VT` to be copy-constructible.
- `std::any(in_place_type<T>, Args&&...)` stores `decay_t<T>` constructed from `Args`. Constructibility from `Args` is a separate constraint from the stored type.
- `move_only_function` and `copyable_function` likewise store `decay_t<F>`. Their in-place constructors Mandate that `T` is already the decayed type, and separately Constrain constructibility from `Args`.

**Proposed.** `fits_inline_storage<Wrapper, T>` is a stored-type eligibility query:

1. Form `VT = decay_t<T>`.
2. Require that `VT` is a type `Wrapper` is specified to be able to store.
3. Answer where a successfully stored object of type `VT` lives.

The trait does **not** take constructor argument types. It does **not** inspect the value category of a source object. It does **not** answer `is_constructible_v<VT, Args...>`.

Examples of the distinction:

| Expression | Question | Answered by |
| --- | --- | --- |
| `fits_inline_storage_v<function<void()>, F>` | If `function<void()>` stores `decay_t<F>`, is that target inline? | this trait |
| `is_constructible_v<F, F const&>` | Can `F` be copied? | existing trait |
| `function<void()>(f)` for a particular `f` | Is this construction well-formed, and does it store a target? | the constructor |
| `any(in_place_type<F>, args...)` | Can `F` be constructed from `args`? | the in-place constructor |

A type can be eligible for inline storage and still be unusable with a particular constructor call. A type can be constructible from some arguments and still be stored externally.

Value categories matter for constructibility and for whether initialization throws. Stage 1 found that, in the examined libraries, SBO eligibility depended on the decayed stored type. The trait follows that stored type.

### 4.2 Type normalization

**Proposed.** Let `VT` be `decay_t<T>`. The trait answers for `VT`.

Consequences:

- `void()` and `void(*)()` are the same query for a callable wrapper that stores a function pointer;
- `const T`, `T&`, and `T&&` are the same query as `T`;
- arrays decay to pointers.

Decay is part of stored-type normalization. It is not a claim that every expression of type `T` can initialize `VT`. For `std::function`, initialization of `FD` from `F` is a constructor Mandate. That Mandate is outside the trait.

### 4.3 Well-formedness of the trait

**Proposed.** Instantiation is ill-formed if any of the following holds:

1. `Wrapper` is not a supported wrapper type.
2. `Wrapper` or `VT` is incomplete, except that a function type or array type may appear as `T` and decay to a pointer.
3. `VT` is not a storable target type for `Wrapper`.

`VT` is a storable target type when the wrapper’s type requirements on the stored object are met:

| `Wrapper` | Stored-type requirements on `VT` |
| --- | --- |
| `std::function<R(Args...)>` | `VT` is copy-constructible, and `VT&` is invocable with `R(Args...)` in the sense of the `function` constructor constraint |
| `std::any` | `VT` is a complete copy-constructible object type. Nested `std::any` and `in_place_type_t` specializations are valid stored types when construction is in-place. The converting constructor excludes those source types; that exclusion is a constructibility rule, not a stored-type rule. |
| `std::move_only_function<Sig>` | `VT` satisfies `is-callable-from` for `Sig` |
| `std::copyable_function<Sig>` | `VT` is copy-constructible and satisfies `is-callable-from` for `Sig` |

These requirements are properties of the stored type. They are not properties of a constructor argument pack.

Ill-formed is used so that `false` keeps its storage meaning. A non-callable type is not “externally stored”; it is not a target of that wrapper.

The trait does **not** require:

- `is_constructible_v<VT, T>` for the original `T`;
- constructibility of `VT` from any particular `Args...`;
- that a specific source value is non-null.

Those are constructibility or runtime questions. Users who need them combine the trait with `is_constructible`, `is_invocable`, or the constructor itself.

This resolves the earlier inconsistency in which well-formedness was described both as “the distinguished constructor would be ill-formed” and as a stored-type query. Constructor well-formedness depends on arguments and value categories. The trait depends on the stored type.

**Correction (2026-12-31, Stage 3 review).** The earlier table treated nested `std::any` and `in_place_type_t` as invalid `std::any` stored types because the converting constructor excludes those source types. That mixed constructibility with stored-type eligibility. In-place construction can store both types. The trait therefore accepts them when they are complete copy-constructible object types, and reports where a successfully stored object of that type lives. Forwarding construction from `std::any` still copies the wrapper rather than storing a nested `std::any`. That constructor behaviour is outside the trait.

### 4.4 Existing ISO requirements that the proposal does not treat as already sufficient

The following points are **verified** current wording. They do **not** already specify the storage location of the target after every operation.

**`std::function`** ([func.wrap.func.con](https://eel.is/c++draft/func.wrap.func.con)):

- Copy construction copies the target. It may throw `bad_alloc`. SBO is recommended practice only.
- Move construction is `noexcept`. The target of `*this` is equivalent to the former target of `f`. Storage location is unspecified.
- Construction from `F` stores `decay_t<F>` when a target is stored. SBO is recommended practice. `bad_alloc` is permitted except for function pointers and `reference_wrapper`.
- Copy assignment is specified as `function(f).swap(*this)`.
- Move assignment is specified only as “Replaces the target of `*this` with the target of `f`.” It is not specified as construct-and-swap.
- Assignment from `F` is specified as `function(std::forward<F>(f)).swap(*this)`.

**`std::any`** ([any.cons](https://eel.is/c++draft/any.cons), [any.assign](https://eel.is/c++draft/any.assign)):

- Copy construction is equivalent to in-place copy of the contained type.
- Move construction is `noexcept` and may contain the original object or a newly constructed object of the same type.
- In-place construction stores `decay_t<T>`.
- Copy assignment, move assignment, and assignment from `T` are specified using construction and swap.

**`std::move_only_function` and `std::copyable_function`:**

- Forwarding and in-place constructors store `VT`. SBO is recommended practice, with a nothrow-move note.
- Move construction is `noexcept`. Storage location is unspecified.
- Assignment from a wrapper or from `F` is specified as construct-and-swap.

None of these clauses says: if construction stored `VT` inline, then copy, move, assignment, or in-place construction also stores `VT` inline. The proposal must state those guarantees itself.

### 4.5 Proposed operation coverage

**Proposed.** The trait is a property of `(Wrapper, VT)`. When the trait is well-formed, its value applies to every covered operation that successfully stores a target of type `VT`.

Covered operations:

| Wrapper | Covered operations |
| --- | --- |
| `std::function` | construction from a value whose decayed type is `VT`, when a target is stored; copy construction of a `function` holding `VT`; move construction of a `function` holding `VT`; copy assignment from a `function` holding `VT`; move assignment from a `function` holding `VT`; assignment from a value whose decayed type is `VT`, when a target is stored |
| `std::any` | construction from a value whose decayed type is `VT`; in-place construction of `VT`; copy and move construction of an `any` holding `VT`; assignment from `any` or from a value whose decayed type is `VT` |
| `std::move_only_function` | construction from a value whose decayed type is `VT`, when a target is stored; in-place construction of `VT`; move construction and move assignment of a wrapper holding `VT`; assignment from a value whose decayed type is `VT`, when a target is stored |
| `std::copyable_function` | the `move_only_function` operations, plus copy construction and copy assignment of a wrapper holding `VT` |

In-place construction is covered as storage of `VT`. Whether `VT` can be constructed from a particular `Args...` remains a constructor constraint, not part of the trait.

Not covered:

- conversion from one wrapper type to another;
- a runtime query on an already constructed wrapper;
- empty construction, including construction from a null function pointer.

`std::function` has no `in_place_type` constructor. That absence is existing wording, not a gap in the trait.

### 4.6 Meaning of `true`

**Proposed.** If `fits_inline_storage_v<Wrapper, T>` is `true`, then for every covered operation that successfully stores a target object of type `VT`, that target object is stored within the storage occupied by the `Wrapper` object.

Consequences of that **proposed** guarantee:

- The covered operation does not place the target object in external storage.
- The guarantee is about the target object. Construction of `VT` may still allocate, and may still throw.
- The guarantee applies when a target is actually stored.
- Copy or move of a wrapper that holds an inline `VT` leaves the destination holding `VT` in inline storage.
- The guarantee does not make construction `noexcept`.
- The guarantee does not require that external storage, when used for other types, come from the heap.

“Within the storage occupied by the wrapper” does not mention `operator new`, buffer sizes, or pointers.

### 4.7 Meaning of `false`

**Proposed: two-sided guarantee.** If `fits_inline_storage_v<Wrapper, T>` is `false`, then for every covered operation that successfully stores a target object of type `VT`, that target object is stored outside the storage occupied by the `Wrapper` object.

`false` means guaranteed external storage of a successfully stored target of that type, on this implementation.

The one-sided alternative is retained for committee discussion in Section 8 and in `design_tradeoffs.md`. Under that alternative, `true` still guarantees inline storage, and `false` means only that the implementation does not provide that guarantee. Conservative `false` results are safe for fallback code that treats `false` as “do not rely on inline storage.” They can also trigger a fallback even when the implementation would have stored the target inline.

### 4.8 What the trait does not say

The trait does not:

- publish a buffer size, alignment, or relocation rule;
- require the same result on another implementation, library version, or ABI;
- require `true` for function pointers or `reference_wrapper`;
- describe conversion from one wrapper type to another;
- describe constructibility from specific arguments or value categories;
- promise that construction is `noexcept`;
- promise that construction of `VT` performs no allocation;
- promise that external storage is heap storage.

SBO remains recommended practice. An implementation that always uses external storage conforms today and would return `false` for every well-formed query.

### 4.9 Empty wrappers and null callable targets

**Verified.** Constructing a callable wrapper from a null function pointer or a null member pointer yields an empty wrapper and stores no target.

**Proposed.** The trait is a property of types. A null pointer is a runtime value. Empty construction is outside the guarantee, because no target is stored.

### 4.10 Implementation freedom

**Proposed.** The value of the trait is implementation-defined, subject to Sections 4.6 and 4.7.

The implementation is encouraged to define the trait from the same predicate the covered operations already use.

The trait has no runtime representation. Instantiating it does not change `sizeof(Wrapper)` or the layout of the standard wrapper.

### 4.11 Downstream ABI when user code depends on the trait

**Proposed observation, not a new wrapper ABI.** Adding the trait does not change the layout of `std::function`, `std::any`, `move_only_function`, or `copyable_function`.

User code can still make **its own** ABI depend on the trait:

```cpp
using Handler = std::conditional_t<
    std::fits_inline_storage_v<std::function<void()>, Callback>,
    std::function<void()>,
    LocalCallback
>;

template<class T>
struct Slot {
    std::conditional_t<
        std::fits_inline_storage_v<std::any, T>,
        InlineAny<T>,
        HeapAny<T>
    > payload;
};
```

If the trait result appears in a template argument, a conditional type, or a class layout, then a library change that changes the trait also changes:

- the identity of user types;
- mangled names of function templates;
- `sizeof` and member offsets of user classes;
- the ABI of any library that exposes those types.

That is a stronger dependency than a `static_assert`. A failed assertion breaks a build. A changed conditional type can break a binary interface even when the program still compiles.

The proposal does not forbid such uses. It requires the paper to say that the trait is implementation-defined and may change across library versions, and that programs which encode the result in an ABI-visible type accept that risk.

### 4.12 Customization

**Proposed.** The trait is not customizable. A program that specializes `fits_inline_storage` has undefined behaviour, following [meta.rqmts]/4.

If an implementation honours a vendor extension that changes SBO, the trait reports the library’s actual decision.

---

## 5. Recommended answers to the ten design questions

| # | Question | Recommended choice |
| --- | --- | --- |
| 1 | Trait form | Free class template plus `_v` variable template. |
| 2 | Naming | Keep `fits_inline_storage`, specified as stored-type eligibility. |
| 3 | Decay and cv/ref | Decay `T` inside the trait. Wrapper cv-qualification is ill-formed. |
| 4 | Constructor coverage | Covered operations in Section 4.5, including copy, move, assignment, and in-place construction. Wrapper conversions excluded. Constructibility from arguments excluded. |
| 5 | Invalid, incomplete, unsupported | Ill-formed if `Wrapper` cannot store `VT`. Constructibility from particular arguments is a separate check. |
| 6 | Empty wrappers and null targets | Type query. Null values are a runtime empty-wrapper case. |
| 7 | One-sided versus two-sided | Two-sided, implementation-defined. One-sided remains documented. |
| 8 | ABI and compatibility | No standard-wrapper layout change. User types that encode the trait can acquire an ABI dependency. |
| 9 | User customization | Not customizable. |
| 10 | Use alongside `inplace_function` | Remains useful for APIs that require a standard wrapper. |

---

## 6. Rejected alternatives

| Alternative | Why it is rejected for this proposal |
| --- | --- |
| `soo_max_size_v<Wrapper>` | Size is not the eligibility rule. |
| Member trait | Does not extend cleanly to `std::any`. |
| `constexpr` function only | The class template plus C++17-style `_v` helper preserves trait conventions. |
| Runtime query | Answers a different question. |
| Publish buffer size and alignment | Insufficient and ABI-freezing. |
| Portable minimum for function pointers | Constrains implementations. Left as a committee question. |
| Parameterize the trait by constructor arguments | That would make it a constructibility query. Stored-type eligibility does not need the pack. |
| Treat `false` as “heap allocation occurred” | External storage is the location guarantee. Heap allocation is a common implementation of external storage, not the specification. |
| User specialization | Would let a program contradict the library’s decision. |
| Standard `inplace_function` as a substitute | Different facility. |

One-sided `false` is **not** rejected as unsafe. It is not the recommended default, because conservative `false` results can trigger unnecessary fallbacks. It remains a committee alternative.

---

## 7. Implementation guidance, without implementing

A conforming implementation can define the trait as the existing SBO predicate applied to `decay_t<T>`, after checking that `VT` is a storable target type of `Wrapper`.

The same predicate must govern every covered operation in Section 4.5. If in-place construction of `VT` used a different storage rule from forwarding construction of `VT`, the trait could not be a single Boolean.

This proposal does not standardize the predicates themselves.

---

## 8. Unresolved questions for committee feedback

1. **Name.** Does LEWG accept `fits_inline_storage`?
2. **Two-sided versus one-sided `false`.** Two-sided is recommended. One-sided remains available: conservative `false` is safe and may cause unnecessary fallbacks.
3. **Portable minimum.** Should function pointers and `reference_wrapper` be required to yield `true`?
4. **Header.** `<type_traits>`, the wrapper headers, or both?
5. **Invalid stored types.** Ill-formed, as proposed, or well-formed and `false`?
6. **Wrapper conversions.** Later revision?
7. **Always-external implementations.** Acceptable?
8. **Debug modes.** Trait follows the configuration being compiled. MSVC debug mode was not measured.
9. **`std::string`.** Out of scope.
10. **Conditionally `noexcept` construction.** Separate feature.
11. **ABI-visible use.** Should the paper discourage encoding the trait in exported class layouts, or only document the risk?
12. **External storage wording.** Is “outside the storage occupied by the wrapper” acceptable to LWG, given that ISO currently speaks of dynamically allocated memory?

---

## 9. Stage 2 status

The recommended API remains the free trait and `_v` helper. The recommended semantics remain a two-sided, implementation-defined query on the decayed stored type.

**Stage 3/4 note (2026-12-31).** Later implementation work kept this API. Nested `std::any` and `in_place_type_t` are accepted as stored types, as recorded in Section 4.3. Implementation evidence, unsupported configurations, and remaining questions are in `implementation_notes.md` and `implementation_results.md`. This note is still the design record; it is not the WG21 paper.
