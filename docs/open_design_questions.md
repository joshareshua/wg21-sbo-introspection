# Open design questions

Stage 1 does not choose an API. This note records the technical questions that a later design must answer, and why each question is forced by the standard or by implementation practice.

**Correction (2026-12-31).** Section 6.3 previously claimed that moving a `std::function` may throw `bad_alloc` unless the target is a function pointer or `reference_wrapper`. That claim described C++17-era wording. Since C++20, [func.wrap.func.con] declares `function(function&& f) noexcept` and gives the move constructor no Throws clause. The corrected text is below. See also the Stage 2 review notes in `api_design.md`.

The provisional spelling `std::fits_inline_storage_v<Wrapper, T>` is used only as a placeholder.

---

## 1. What guarantee would a `true` result actually give?

The project objective says: a true result should guarantee that constructing the wrapper stores the target inline, without dynamically allocating storage for the target itself.

That sentence still hides several choices.

### 1.1 Which construction?

Possible meanings:

- `Wrapper(T)` / `Wrapper(F&&)` after decay;
- `Wrapper(in_place_type<T>, args...)`;
- copy-construction of a wrapper that already holds a `T`;
- conversion from another wrapper, for example `move_only_function(copyable_function&&)`.

These are not equivalent. `in_place_type` constructs `T` from constructor arguments rather than from an existing `T`. Conversion between wrappers may unwrap and reuse storage, or may allocate even when both wrappers would have stored the original callable inline. MSVC source comments document such an allocation on 32-bit targets when converting a small `std::function` into `move_only_function`.

**Question.** Does the trait describe one distinguished constructor, every constructor that stores a `T`, or a named operation set?

### 1.2 Allocation of the target versus allocation by the target

If `T` is `std::string`, the `std::string` object can live in the wrapper while the string’s own constructor allocates a character buffer.

**Question.** Is the guarantee “the wrapper does not call `operator new` for the target object”, or “constructing the wrapper performs no dynamic allocation at all”?

The first is implementable from the wrapper’s SBO predicate. The second is not, unless `T` itself is allocation-free. SG14’s original request was about unwilling allocation by the wrapper. Mixing the two guarantees would make the trait false for many types that *are* stored inline.

### 1.3 Empty targets

Constructing `std::function` from a null function pointer yields an empty wrapper and does not allocate.

**Question.** Is that a `true` result, a `false` result, or a separate case? The target is not stored at all.

### 1.4 Is `false` allowed to be conservative?

An implementation could return `false` whenever it is unsure, and return `true` only when it can prove inline storage.

That would be safe for `static_assert` users and useless for `if constexpr` fallbacks that want to take the allocating path only when needed.

**Question.** Must `true` mean “will store inline”, and must `false` mean “will not”, or may the trait be a one-sided guarantee?

A one-sided trait is easier to keep ABI-flexible. A two-sided trait is what users writing fallbacks will expect.

---

## 2. Physical capacity versus guaranteed inline storage

P2966 and the earlier SG14 note speak of an “allocation threshold” and sketch `soo_max_size_v`. Implementations show why a published capacity is the wrong primary interface.

### 2.1 Capacity is not a single number

On one LP64 host, measured or sourced inline capacities included 8, 16, 24, and 56 bytes, depending on library and wrapper. Alignment can shrink the usable capacity, as in MSVC `move_only_function`.

### 2.2 The object placed in the buffer is not always `T`

libc++ ABI v1 `std::function` compares `sizeof(__func<T>)` with a 24-byte buffer. MSVC `std::function` compares an implementation object containing a vptr and `T` with a 56-byte budget. A user who writes `sizeof(T) <= 24` will mis-predict both.

### 2.3 Capacity without the relocation gate is a false guarantee

A 1-byte type with a throwing copy constructor is heap-allocated by libc++ ABI v1 `std::function` and by libstdc++ `std::function`. Size is not sufficient.

**Question.** Should the standard expose:

- only the Boolean eligibility query;
- also size/alignment constants;
- or a size constant plus extra traits for the relocation gate?

Exposing size looks convenient and recreates the strawman error unless the other gates are also exposed. Exposing every gate freezes more implementation detail.

A Boolean query can be implemented from the same predicate the constructor already uses. That is the option that matches “will this construction allocate storage for the target?”.

---

## 3. Type decay and cv/ref qualifiers

### 3.1 Decay is required for the stored type

All examined owning wrappers store `decay_t<F>`. Function types and array types are stored as pointers. If the trait takes `T` as written by the user, it must decay `T` before asking the implementation predicate. If it does not, `fits<function<void()>, void()>` would be meaningless: `void()` cannot be stored.

**Question.** Does the trait decay `T`, require `T` to already be decayed, or accept both and decay internally?

Requiring a decayed type is simpler to specify and easier to get wrong in user code. Decaying internally matches the constructors.

### 3.2 cv-qualification of the target

`const T` decays to `T`. Passing `const T` or `T` should therefore give the same answer if the trait decays.

A `const` member function on the *wrapper* is different. `std::function` always invokes as `const`. `move_only_function<void() const>` requires a const-callable target. That is a well-formedness constraint, not an SBO constraint, in the implementations examined.

**Question.** If `Wrapper` is `move_only_function<void() const>` and `T` is callable only as non-const, is the trait ill-formed, `false`, or still a storage query?

Storage and callability are separate. A storage trait that silently answers for an unusable combination may surprise users. Making the trait ill-formed when `Wrapper` cannot store `T` is closer to the constructors’ constraints.

### 3.3 Reference wrappers and pointers

`std::reference_wrapper<F>` is a small, trivially copyable object. All examined `std::function` implementations store it inline. The standard already promises that constructing `std::function` from a `reference_wrapper` does not throw.

**Question.** Should the trait be specified to be `true` for function pointers and `reference_wrapper`, as a portable minimum, even though SBO itself is only recommended practice?

A portable minimum would help users. It would also constrain implementations that currently could, in theory, heap-allocate those targets. No examined implementation does so.

### 3.4 Wrapper cv/ref/noexcept signature

`std::function<R(Args...)>` has one signature form. `move_only_function` and `copyable_function` have cv, ref, and noexcept variants. The stored target type does not change with those variants in the implementations examined; the invoker does.

**Question.** Is the trait parameterized by the full wrapper type, including signature, or by a wrapper family? Using the full wrapper type is the provisional spelling and matches “this construction”.

---

## 4. Construction arguments and value categories

### 4.1 Value category of the source object

For `std::function`, SBO eligibility in the examined libraries depends on the decayed type, not on whether the source is an lvalue or rvalue. The probe confirmed that lvalue, rvalue, and const lvalue `Blob<8>` all allocated zero times.

Value category still matters for:

- whether construction of `T` throws;
- whether a move-only target can be used with `move_only_function`;
- whether `std::function` copies or moves into the stored object.

**Question.** Is the trait purely a property of `(Wrapper, decayed T)`, or can it depend on the constructor argument types?

The project wording “stores the target inline” is a property of the stored type. Constructor arguments affect whether construction is valid and whether it throws, not usually whether the library *attempts* SBO.

### 4.2 `in_place_type` and multi-argument construction

`std::any`, `move_only_function`, and `copyable_function` can construct `T` in place from arguments. The SBO decision is still based on `T`, not on the arguments. The arguments can themselves allocate.

**Question.** Should the trait accept only a target type, or also a constructor-argument pack? A pack is unnecessary for the SBO decision and necessary only if the guarantee is “no allocation whatsoever”.

### 4.3 Initializer-list constructors

The same issue appears for `in_place_type<T>(initializer_list<U>, args...)`. Eligibility follows `T`.

---

## 5. Unsupported wrappers and invalid target types

### 5.1 Which wrappers are in scope?

Candidates with owning SBO:

- `std::function`
- `std::any`
- `std::move_only_function`
- `std::copyable_function`

Non-candidates, or at least different facilities:

- `std::function_ref` — non-owning;
- `std::packaged_task` — owning, type-erasing, historically SBO-capable in some libraries, not examined in Stage 1;
- `std::basic_string` — SSO depends on runtime length;
- user-defined wrappers — no standard predicate exists.

**Question.** Is the first version limited to the four owning standard wrappers, with a rule that other `Wrapper` arguments are ill-formed?

Ill-formed is better than `false` for an unsupported wrapper. `false` would look like “this allocates”.

### 5.2 Invalid targets

Examples:

- `std::function` target that is not copy-constructible or not callable;
- `std::any` target that is not copy-constructible;
- `move_only_function` target that is not callable with the wrapper’s cv/ref signature;
- incomplete types, for which `sizeof` is ill-formed;
- `void`, references, or abstract classes for `std::any`.

**Question.** Does the trait inherit the constructor’s constraints / mandates, or is it a pure storage query that is ill-formed only when the implementation predicate cannot be instantiated?

If the trait is usable in a `static_assert` before construction, diagnosing invalid targets at the trait is friendlier. If the trait is only a storage query, invalid targets can remain the constructor’s problem.

### 5.3 Incomplete types

SBO predicates use `sizeof` and `alignof`. Those require complete object types.

**Question.** Is the trait ill-formed for incomplete `T`, matching the constructors’ usual need for a complete target?

### 5.4 User-defined wrappers

O’Dwyer’s 2024 reply asked whether user wrappers must opt in. A trait that works only for standard wrappers can be specified without a customization point. A trait that accepts any `Wrapper` needs either a user specialization protocol or a concept.

**Question.** Is customization in scope for the first proposal? Stage 1 found no existing standard customization point for SBO. Adding one is a separate design.

---

## 6. Exception safety

### 6.1 The trait itself

A type trait or variable template is a compile-time constant. It does not throw. The exception-safety issue is the meaning of the guarantee, not the evaluation of the trait.

### 6.2 Interaction with `noexcept` constructors

If the trait is `true`, construction can still throw if `T`’s constructor throws. The standard already allows that, except for the special `std::function` cases of function pointers and `reference_wrapper`.

**Question.** Should a later paper also propose a conditionally `noexcept` constructor? That was suggested on the 2022 SG14 thread. It is a different feature. It would make “this construction cannot throw `bad_alloc`” visible in the type system, but only for targets whose own constructors are noexcept.

### 6.3 Why implementations refuse some small types

**Verified.** Current draft [func.wrap.func.general] declares `function(function&&) noexcept`. [func.wrap.func.con] gives that constructor postconditions and recommended practice, and **no** Throws clause. The same `noexcept` move constructor appears in C++20 [N4868 func.wrap.func.con](https://timsong-cpp.github.io/cppwp/n4868/func.wrap.func.con). P0771R1 was applied to the C++ working paper at the November 2018 San Diego meeting ([N4802](https://www.open-std.org/JTC1/SC22/WG21/docs/papers/2019/n4802.pdf), LWG Motion 16). The adopted draft change added `noexcept` to the move constructor and deleted the previous Throws clause ([cplusplus/draft#2466](https://github.com/cplusplus/draft/pull/2466)).

The pre-C++20 Throws clause, retained for C++17 by LWG 2565, allowed the move constructor to throw `bad_alloc` or an exception from the stored callable unless the target was a function pointer or `reference_wrapper`. That rule is **not** current wording.

Related current facts, which must not be collapsed into the move-constructor rule:

- Copy construction of `std::function` may still throw `bad_alloc` or an exception from the target’s copy constructor, except for function pointers and `reference_wrapper`.
- Construction of `std::function` from `F` may still throw `bad_alloc` or an exception from initializing the target, except when `decay_t<F>` is a function pointer or `reference_wrapper`.
- `function& operator=(function&&)` is **not** declared `noexcept`. P0771R1 removed a proposed `noexcept` move-assignment because allocator-aware assignment could copy.
- `std::any`, `std::move_only_function`, and `std::copyable_function` also declare `noexcept` move constructors.

Because the `std::function` move constructor is unconditionally `noexcept`, an implementation cannot let relocation of an inline target throw: a throw from a `noexcept` function calls `std::terminate`. Implementations meet that requirement in different ways. libc++ ABI v1 relocates a small `std::function` target by **nothrow copy**. libstdc++ stores only trivially copyable targets inline and relocates them as bytes. MSVC gates `std::function` SBO on nothrow **move**. A throwing-move type can therefore still be stored inline if the implementation relocates it by a nothrow copy or a trivial copy. The Stage 1 probe type used for “throwing move” also had a throwing copy constructor, so it does not independently measure that case.

`std::any` and the C++23/26 callable wrappers mention nothrow-move in their SBO text. `std::function` wording does not mention nothrow-move; implementations invented their own gates.

**Question.** If the trait is `true`, must the implementation also guarantee that moving the wrapper relocates the target without allocating separate storage for that target? Users will assume that. For inline storage, a throwing relocate is exactly what implementations are trying to avoid, because the wrapper move is `noexcept`. Separate from that, construction of `std::function` from `F` may still throw `bad_alloc` when the implementation chooses external storage.

This remains a wording trap. “Construction does not allocate storage for the target” does not automatically specify every later operation. The Stage 2 design treats a `true` result as a guarantee about the stored target’s location, including that copy and move of a wrapper holding such a target do not allocate storage for the target.

---

## 7. ABI compatibility and future implementations

This is the objection most likely to be raised in LEWG.

### 7.1 What is already observable

SBO is already observable at runtime: allocation counts, addresses of captured state after a move, and performance. Users already write non-portable assumptions about it. The new step is making the assumption **compile-time**, so a library change can break a build rather than only a runtime budget.

### 7.2 What a trait would freeze

If user code says:

```cpp
static_assert(fits_inline_storage_v<std::function<void()>, MyCallback>);
```

then a vendor cannot later stop inlining `MyCallback` without breaking that build. Vendors have changed these rules before: libc++ has two `std::function` ABIs; MSVC retuned `std::function` SBO before VS 2015 froze ABI.

### 7.3 Possible specification strategies

These are options to evaluate later, not recommendations.

1. **Implementation-defined Boolean.** The trait reports the current implementation. Changing SBO can change the trait. Document that the value is not portable and not stable across library versions.
2. **Minimum portable guarantee.** The trait is `true` at least for a specified set, such as function pointers and `reference_wrapper`. Beyond that it is implementation-defined.
3. **Published capacity.** Standardize a minimum buffer size. This fights existing ABI diversity and still would not be sufficient, because of relocation gates.
4. **No trait; only `inplace_function`.** Users who need a guarantee choose a type that never allocates. This matches some SG14 preference, and does not help code that must keep using `std::function`.

**Question.** Which stability model is acceptable to LEWG and to implementers? Stage 1 cannot answer that. It can say that strategy 3 is technically inadequate, and that strategy 1 matches how SBO already works.

### 7.4 Inline namespaces, ABI tags, and debug modes

libstdc++ and libc++ already use ABI tags and inline namespaces for other layout changes. MSVC `std::function` / `std::any` buffer size is tied to debug `std::string` layout in the source comment.

**Question.** If debug and release builds ever disagreed on SBO, would the trait be allowed to differ? Stage 1 did not measure MSVC debug mode.

### 7.5 Would exposing eligibility constrain implementations unnecessarily?

Yes, if the trait is two-sided and treated as stable. An implementation that currently inlines a type would be reluctant to stop. An implementation that currently heap-allocates a type could start inlining it without breaking a `static_assert` that required inline storage; the reverse change is the breaking one.

A one-sided trait (`true` is a guarantee, `false` means “no guarantee”) constrains implementations less, and is weaker for users.

Not exposing size and alignment constants constrains implementations less than publishing those constants.

Keeping the trait out of the ABI of the wrapper itself — a pure compile-time query, not a new data member — avoids a layout break. The constraint is source compatibility, not object layout.

---

## 8. Naming and API shape, left open

Stage 1 records the existing naming suggestions without choosing among them:

| Source | Suggested form |
| --- | --- |
| Project provisional API | `std::fits_inline_storage_v<Wrapper, T>` |
| SG14 request note | `soo_max_size_v<Wrapper>` |
| 2024 std-proposals request | `std::function_is_inplace_v<Function, Type>` |
| O’Dwyer reply | `Wrapper::uses_inplace_storage` as a member trait |

Open naming issues:

- `inline` already means several things in C++;
- `inplace` is now used by `inplace_vector`;
- SBO / SOO are jargon;
- a member trait does not extend cleanly to `std::any`, which is not a callable wrapper family in the same way;
- a free trait works for `function` and `any` alike.

Also open:

- trait versus `constexpr` function;
- whether a runtime query on an already-constructed wrapper is needed. A constructed wrapper already knows whether *this object* is inline, but that is a different question from “will construction from `T` be inline?”. No examined library exposes the runtime question either.

---

## 9. Specification technique

If a later paper proceeds, the wording will need answers to:

1. Is the trait `true` if and only if a specified constructor stores the target in storage that is part of the wrapper object?
2. How is “storage that is part of the wrapper object” defined without mentioning buffers, pointers, or `operator new`?
3. Does the trait apply when the constructor is not instantiated, for example in an unevaluated operand?
4. Are `Wrapper` and `T` required to be complete?
5. Is the trait allowed to be `true` for an implementation that never heap-allocates any target?
6. Is the trait allowed to be `false` for every target, if an implementation chooses never to use SBO? That would conform to today’s recommended practice and would make the trait honest but weak.

Defining the guarantee without mentioning `operator new` is possible: “the target object is stored within the storage occupied by the wrapper.” That formulation also covers implementations that use a memory pool rather than the global heap. The project objective currently speaks of dynamic allocation; those are close but not identical.

---

## 10. Questions that Stage 1 cannot close

1. LEWG’s preferred stability model: implementation-defined query versus minimum portable guarantee.
2. Whether SG14 still prefers a never-allocating wrapper over introspection of `std::function`. The 2022 thread suggested more appetite for the former; the 2024 thread asked for both.
3. Whether `std::string` belongs in the same proposal. Compile-time SSO introspection is a different problem.
4. Final libc++ predicates for `move_only_function` and `copyable_function`.
5. MSVC runtime confirmation, including debug mode and 32-bit conversion behaviour.
6. Whether LWG would require the trait to be `true` for the standard’s existing “small callable” examples.

---

## 11. Stage 1 position, without finalizing the API

The evidence supports these constraints on any later design:

- The query must name both the wrapper type and the target type.
- The target type must be interpreted as the constructors interpret it, which means decay.
- Size-only answers are incorrect.
- A `true` result must be an implementation guarantee about inline storage of the target object, not a portable size threshold.
- Unsupported wrappers and invalid targets need an explicit ill-formedness rule.
- The paper must confront ABI / compile-time stability directly.

The next stage should not start until these questions have been reviewed and a design direction has been explicitly approved.
