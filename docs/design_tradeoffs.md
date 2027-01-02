# Design tradeoffs

Stage 2 analysis of the ten design questions, refined after review. Each section lists alternatives, technical advantages and disadvantages, the recommended choice, ISO C++ and WG21 precedent, and likely objections from SG14, LEWG, and standard library implementers.

Recommended choices are **proposed**. Facts drawn from the standard, papers, or Stage 1 measurements are marked **verified**. Existing ISO requirements are not treated as already providing the proposed storage guarantees.

The recommended API and provisional semantics are in `api_design.md`.

---

## 1. Free type trait versus member trait versus `constexpr` function

### Alternatives

1. Free class template: `std::fits_inline_storage<Wrapper, T>`, with `_v`.
2. Member trait: `Wrapper::fits_inline_storage<T>`.
3. `constexpr` function template.
4. Nested variable on the wrapper.
5. Runtime member query on a constructed wrapper.

### Advantages and disadvantages

A free trait names both types. Eligibility depends on the wrapper and the stored type. `std::any` is not a callable-wrapper family, so a free trait gives it the same spelling as `std::function`.

A member trait keeps the query next to the wrapper. O’Dwyer’s 2024 reply preferred that form. It requires nested names on four class templates, including `any`.

A `constexpr` function can return `bool`. It does not provide `::value` or a `true_type` base.

A runtime query reports whether a live wrapper currently holds its target inline. That is a different question from stored-type eligibility at compile time.

### Recommendation

**Proposed.** Free class template plus `_v` variable template.

### Precedent

**Verified.** [meta.rqmts] defines Cpp17BinaryTypeTrait as a class template derived from `integral_constant`.

**Verified, historical distinction.** Variable templates entered the language in C++14. The C++14 `<type_traits>` synopsis in [N4140](https://timsong-cpp.github.io/cppwp/n4140/meta.type.synop) includes `_t` alias templates such as `decay_t` and does not include `_v` helpers such as `is_integral_v`. [P0006R0](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2015/p0006r0.html) adopted the library `_v` variable templates for C++17. The paper states that language support for variable templates “arrived too late to confidently make this change for C++14.” LWG Motion 4 at Kona, October 2015, applied P0006R0.

The earlier Stage 2 wording that “C++14 added `_v` variable templates” conflated the C++14 language feature with the C++17 library helpers.

### Likely objections

- **LEWG:** a `constexpr` function is simpler. Response: `_v` is already a Boolean constant, and the class template preserves trait conventions.
- **Implementers:** a free trait must see wrapper predicates. Header placement remains open.
- **SG14 / O’Dwyer:** a member trait is closer to the wrapper. Response: `std::any` favours a free trait.

---

## 2. Naming, and whether `fits_inline_storage` implies physical capacity alone

### Alternatives

`fits_inline_storage`, `stores_inline`, `uses_inline_storage`, `function_is_inplace`, `soo_max_size`, `avoids_target_allocation`.

### Advantages and disadvantages

`fits_inline_storage` can be misread as a size check. `stores_inline` describes the outcome more directly. `soo_max_size` is the wrong interface. A name that mentions allocation has to define allocation, and external storage is not specified as heap allocation.

### Recommendation

**Proposed.** Keep `fits_inline_storage`, specified as stored-type eligibility: whether a successfully stored target lives inside the wrapper. The name is not a capacity check and not a heap-allocation check.

### Precedent

P2966 asked for compile-time traits and did not choose a name. Later strawmen used `soo_max_size_v`, `function_is_inplace_v`, and `uses_inplace_storage`.

### Likely objections

- **LEWG:** “fits” implies capacity. Response: naming remains a committee question.
- **Implementers:** the name should not freeze a buffer size. Response: the API publishes no size.

---

## 3. Type normalization using `std::decay_t` and cv/ref qualifiers

### Alternatives

1. Decay `T` inside the trait.
2. Require `T` to be already decayed.
3. Use `T` as written.
4. Use `remove_cvref_t`.
5. Treat cv/ref of the source as part of the storage answer.

### Advantages and disadvantages

**Verified.** All four wrappers store a decayed type. Function types and arrays become pointers.

Decay answers stored-type eligibility. It does not answer constructibility. `std::function(F&&)` Mandates `is_constructible_v<FD, F>`. A `const` source, an lvalue, and an rvalue can differ in whether that Mandate holds, and in whether initialization throws. They store the same `FD` when construction succeeds.

`remove_cvref_t` would leave function and array types unchanged. Those types are not the stored types.

**Verified, Stage 1.** In the examined libraries, SBO eligibility followed the stored object type. The wrapper signature affects callability.

### Recommendation

**Proposed.**

- Decay `T` to `VT` and answer for `VT`.
- `const T`, `T&`, and `T&&` are the same stored-type query as `T`.
- `Wrapper` is cv-unqualified.
- The wrapper signature participates in whether `VT` is a storable target type.
- Value category of a source object is a constructibility question, not a trait parameter.

### Precedent

**Verified.** The forwarding constructors specify `decay_t`. In-place constructors also decay, and `move_only_function` / `copyable_function` Mandate that the in-place `T` is already decayed.

### Likely objections

- **LEWG:** silent decay hides constructibility failures. Response: those failures belong to the constructor and to `is_constructible`. The trait answers a different question.
- **Implementers:** function types must decay. Response: agreed.

---

## 4. Constructor coverage, including forwarding constructors, in-place construction, and wrapper conversions

### Alternatives

1. One forwarding constructor only.
2. Every operation that stores `VT`, including in-place construction.
3. Also cover copy, move, and assignment of a wrapper holding `VT`.
4. Also cover wrapper conversions.
5. Parameterize the trait by constructor arguments and value categories.

### Advantages and disadvantages

**Verified.** Forwarding constructors store a decayed type. In-place constructors of `std::any`, `move_only_function`, and `copyable_function` also store a decayed type, then construct it from `Args`. Constructibility from `Args` is a separate constraint.

**Verified.** Existing ISO wording does **not** already guarantee that copy, move, assignment, or in-place construction preserve the storage location chosen at first construction:

- `std::function` copy and move constructors specify the target object, not its storage location. SBO is recommended practice.
- `std::function` move assignment is specified as “Replaces the target of `*this` with the target of `f`,” not as construct-and-swap.
- `std::function` assignment from `F` is specified as construct-and-swap.
- `std::any` copy construction is specified as in-place copy. Move construction may reuse the contained object or construct a new one of the same type.
- `move_only_function` and `copyable_function` assignment is specified as construct-and-swap. Their move constructors specify the target object, not storage location.

If the proposal covered only forwarding construction, a `true` result would not tell the user what copy, move, assignment, or in-place construction do. Those guarantees have to be proposed explicitly.

Wrapper conversions can allocate even when both wrappers would store the original callable inline. Stage 1 recorded an MSVC source comment about 32-bit `function` to `move_only_function` conversion. A Boolean on `(Wrapper, VT)` does not describe that conversion.

Parameterizing by constructor arguments would turn the trait into a constructibility query. Stage 1 found that examined SBO predicates depended on the stored type.

### Recommendation

**Proposed.** One Boolean for `(Wrapper, VT)` covers:

- forwarding construction that stores `VT`;
- in-place construction of `VT`, where those constructors exist;
- copy and move construction of a wrapper holding `VT`;
- assignment that stores `VT` or transfers a wrapper holding `VT`.

The proposed guarantee is stated for each of those operations. It is not inferred from current ISO wording.

Wrapper conversions are excluded. Constructor argument packs are excluded. Constructibility from a particular value category is excluded.

### Precedent

**Verified.** `is_constructible<T, Args...>` takes argument types because constructibility depends on them. Stored-type eligibility, in the examined libraries, does not.

### Likely objections

- **LEWG:** copy and move need explicit wording. Response: agreed; Section 4.5 of `api_design.md` lists the covered operations.
- **Implementers:** in-place and forwarding construction already share a predicate. Response: the proposal requires that they continue to do so.
- **SG14:** they care about the operation they call. Response: covering copy, move, assignment, and in-place construction matches that concern.

---

## 5. Invalid targets, incomplete types, and unsupported wrappers

### Alternatives

1. Ill-formed unless `VT` is a storable target type of `Wrapper`.
2. Well-formed and `false` for invalid stored types.
3. Ill-formed only when a particular constructor call would be ill-formed.
4. Ignore callability and answer storage only.
5. Add a second well-formedness trait.

### Advantages and disadvantages

Returning `false` for an unsupported wrapper looks like an external-storage result.

Making the trait ill-formed whenever “the constructor” would be ill-formed mixes two questions. `function<void()>(f)` can be ill-formed because `F` is not constructible from the source type, even when `decay_t<F>` would be a valid stored type if it could be initialized. In-place construction can be ill-formed because `Args` do not match, even when `VT` is a valid stored type.

**Verified.** SBO predicates use `sizeof` and `alignof`, which require complete object types.

A storage-only trait that ignored callability could answer `true` for a type the wrapper cannot store.

### Recommendation

**Proposed.** Ill-formed if:

- `Wrapper` is unsupported;
- `Wrapper` or `VT` is incomplete, with decay of function and array types;
- `VT` is not a storable target type of `Wrapper`, using the stored-type requirements in `api_design.md` §4.3.

The trait is well-formed even if some particular constructor call with some particular arguments would be ill-formed. Users check that separately.

This replaces the earlier rule “ill-formed if the distinguished constructor would be ill-formed,” which depended on unspecified constructor arguments.

### Precedent

**Verified.** Many property traits require complete types. `std::function` construction has Constraints on callability of the decayed type and Mandates on constructibility from the source type. Those Mandates are constructibility requirements.

### Likely objections

- **LEWG:** traits should return `false`. Response: `false` already means external storage. Invalid stored types remain a committee question.
- **Implementers:** checking callability duplicates constructor constraints on the stored type. Response: that check is stored-type eligibility. Argument-dependent Mandates stay with the constructor.

---

## 6. Empty wrappers and null callable targets

### Alternatives

1. Type property; null values are a runtime case.
2. `true` if construction stores inline or stores nothing.
3. `false` for pointer types, because null produces empty.
4. Runtime query.

### Advantages and disadvantages

**Verified.** A null function pointer produces an empty wrapper and stores no target. A non-null function pointer is stored.

Mixing “no target” with “inline target” would make the trait answer a runtime question.

### Recommendation

**Proposed.** The trait describes storage of a successfully stored target of type `VT`. Null values are outside the guarantee.

### Precedent

Constructors already separate empty postconditions from stored-target postconditions.

### Likely objections

- **LEWG:** users may assert on a function-pointer type and then store `nullptr`. Response: the assertion is about stored targets.

---

## 7. One-sided versus two-sided guarantees

### Alternatives

1. **One-sided.** `true` guarantees inline storage. `false` means only that the implementation does not provide that guarantee.
2. **Two-sided.** `true` guarantees inline storage. `false` guarantees external storage.
3. Three-state “unknown.”
4. One-sided `true` only, with `false` meaning “do not `static_assert`.”

### Advantages and disadvantages

Both one-sided and two-sided designs can make `true` a guarantee.

A one-sided trait is easier to keep flexible. An implementation may return `false` whenever it is unsure.

**Corrected fallback analysis.** Conservative `false` results are **safe** for fallback code of the form:

```cpp
if constexpr (std::fits_inline_storage_v<Wrapper, T>) {
    // rely on inline storage
} else {
    // do not rely on inline storage
}
```

The `else` branch never assumes inline storage. The cost is that `false` may occur even when the implementation would have stored `T` inline. The fallback then runs unnecessarily. The earlier wording that the `else` branch was “unreliable,” or that users “cannot trust” it, overstated the problem. The `else` branch is sound. It is conservative.

A two-sided trait avoids those unnecessary fallbacks, because `false` means the implementation actually uses external storage. The cost is stronger source and ABI coupling: a library change that starts inlining a type changes the `if constexpr` branch, and a change that stops inlining a type breaks a `static_assert` that required `true`.

A three-state trait is unnecessary if the implementation already knows the answer at compile time. Stage 1 found that the examined libraries do know it, apart from the runtime empty/null case.

### Recommendation

**Proposed.** Two-sided, implementation-defined guarantee:

- `true`: a successfully stored target of type `VT` is stored inside the wrapper;
- `false`: a successfully stored target of type `VT` is stored outside the wrapper.

The one-sided alternative remains documented for committee discussion. It is safe for conservative fallbacks. It is weaker for users who want `false` to mean that this implementation uses external storage.

### Precedent

Implementation-defined compile-time constants already exist. SBO is already observable at runtime. O’Dwyer noted that WG21 treats compile-time breakage as more serious than a runtime allocation change.

### Likely objections

- **LEWG / implementers:** two-sided `false` freezes SBO for programs that query it. Response: the result is implementation-defined and may change across versions.
- **SG14:** they want `false` to mean external storage, so they can switch wrappers without unnecessary fallbacks. Response: that is the two-sided design.
- **Committee members who prefer one-sided:** conservative `false` is safe. Response: agreed; the remaining cost is unnecessary fallbacks, not unsoundness.

---

## 8. ABI compatibility, source compatibility, and implementation freedom

### Alternatives

1. Implementation-defined Boolean, allowed to change with the implementation.
2. Minimum portable guarantee for a specified set of types.
3. Published minimum buffer size and alignment.
4. No trait; only a never-allocating wrapper.
5. Require that a `true` result remain `true` in future versions of the same library.

### Advantages and disadvantages

**Verified.** SBO is already observable at runtime. Examined capacities and predicates differ by library and ABI.

Adding the trait does not change the layout of the standard wrappers. That is only the first ABI question.

**Downstream ABI.** Users can write:

```cpp
using Selected = std::conditional_t<
    fits_inline_storage_v<std::function<void()>, F>,
    std::function<void()>,
    LocalCallback>;

template<bool Inline = fits_inline_storage_v<std::any, T>>
class Holder;
```

If the trait result is a template argument, a conditional type, or a class member type, a change in the trait changes user-visible types, mangled names, and class layouts. That is an ABI break for the **user’s** types, even though `sizeof(std::function)` is unchanged.

A `static_assert` failure is a source-compatibility break. An ABI-visible conditional type is a binary-compatibility break. The paper must discuss both.

A portable minimum would help users and constrain implementations. Stage 2 does not add that requirement.

### Recommendation

**Proposed.**

- Implementation-defined results.
- No published capacity, alignment, or relocation strategy.
- No layout change to existing standard wrappers.
- No requirement that results remain stable across library versions.
- Explicit warning that encoding the trait in template arguments, conditional types, or class layouts makes user ABI depend on the trait.
- Zero runtime overhead.

### Precedent

Allocator support was removed from `std::function` because implementations diverged. SBO was left as recommended practice. `std::conditional_t` is an existing way to make a type depend on a compile-time Boolean.

### Likely objections

- **Implementers:** users will treat the trait as ABI. Response: the paper must say that wrapper layout is unchanged and that user types can still become ABI-dependent.
- **LEWG:** compile-time breakage is worse than runtime allocation. Response: programs that export types based on the trait accept a stronger risk than programs that only `static_assert`.
- **SG14:** they asked for a portable manner. Response: the query form is portable; the Boolean result is local to the implementation.

---

## 9. Whether the trait should be customizable by users

### Alternatives

1. Not customizable.
2. Customizable for program-defined wrappers.
3. Customizable for program-defined target types.
4. Standardize a vendor hook such as `__is_location_invariant`.

### Advantages and disadvantages

If users could specialize the trait, a program could report `true` while the wrapper used external storage. Customization for user wrappers is a larger facility. A target-type opt-out would change wrapper behaviour.

### Recommendation

**Proposed.** Not customizable. User-defined wrappers are out of scope. Vendor extensions that already affect SBO remain implementation details; the trait reports the resulting decision.

### Precedent

**Verified.** [meta.rqmts]/4 makes user specialization of type traits undefined unless otherwise specified. `uses_allocator` is an explicit exception.

### Likely objections

- **Library authors:** in-house wrappers want the same query. Response: a later customization protocol can be designed separately.

---

## 10. Why this facility remains useful alongside `inplace_function`

### Alternatives

1. Standardize only a never-allocating wrapper.
2. Standardize only the trait.
3. Standardize both, separately.
4. Do neither.

### Advantages and disadvantages

**Verified.** P2966 listed `inplace_function` and SOO Thresholds as separate items. A never-allocating wrapper has a user-chosen capacity and is not `std::function`. Existing APIs that take a standard wrapper still need a query of that wrapper’s storage decision.

This note does not claim adoption or performance improvement.

### Recommendation

**Proposed.** Proceed with the trait. Treat a never-allocating wrapper as a separate proposal.

### Precedent

`inplace_vector<T, N>` did not remove the need to understand `vector` allocation.

### Likely objections

- **SG14:** some users want `inplace_function` instead. Response: that does not answer the query for APIs that still take `std::function`.

---

## 11. External storage versus dynamic heap allocation

### Alternatives

1. Specify the trait as “construction does not call `operator new` for the target.”
2. Specify the trait as “the target object occupies storage that is part of the wrapper.”
3. Specify both.

### Advantages and disadvantages

**Verified.** Current SBO wording says implementations should avoid “dynamically allocated memory.” Dynamic storage is associated with *new-expression*s and allocation functions ([basic.stc](https://eel.is/c++draft/basic.stc)).

Stage 1 probes replaced `operator new` and observed heap allocation. That is evidence about the examined libraries. It is not a requirement that every conforming implementation obtain external storage from the heap.

If the trait were specified as “no `operator new`,” an implementation that placed an external target in a pool could return `true` while the target still lived outside the wrapper. If the trait is specified as location of the target object, pool storage outside the wrapper is `false`, and inline storage is `true`, regardless of which allocator supplied any external region.

Target-internal allocation remains a third category: the target object can be inline while `VT`’s constructor obtains further storage.

### Recommendation

**Proposed.** Specify location of the target object. Do not specify heap allocation. Document that examined implementations typically use the heap for external targets, and that the guarantee is still about location.

### Precedent

Recommended practice already uses allocation wording. The proposed trait uses storage-location wording so that it remains accurate if an implementation does not call `operator new`.

### Likely objections

- **SG14:** users care about heap allocation. Response: external storage of the target is the portable form of that concern. Heap allocation by the target itself is excluded by the Stage 2 requirements.
- **LWG:** “within the storage occupied by the wrapper” needs a precise definition of the wrapper object’s storage. Response: that wording task remains.

---

## 12. Cross-cutting tradeoff: expose the predicate, do not republish the rules

A paper that specified size, alignment, and nothrow-move as the eligibility rule would disagree with existing libraries. The recommended specification talks about where the target object is stored. Each implementation maps that specification onto the predicate it already uses, for every covered operation.

---

## 13. Stage 3/4 implementation evidence

The later prototype kept the Stage 2 recommendations: free trait, `_v` helper, decay of `T`, ill-formed invalid queries, and two-sided location semantics.

Measured support for those choices, limited to the executed configurations:

- libc++ `std::any` and `std::function`, and libstdc++ `std::any`, `std::function`, `std::move_only_function`, and `std::copyable_function`, used one storage decision across the covered operations that were observed.
- The same stored type can be inline in one wrapper and external in another wrapper of the same library. A portable size rule would hide that.
- No executed counterexample required weakening the two-sided guarantee to one-sided `false`.

Unsupported or unexecuted configurations, including MSVC, libc++ `move_only_function`, and libc++ ABI v2 `std::function`, are listed in `implementation_results.md`. Those gaps are not evidence for or against the two-sided rule.
