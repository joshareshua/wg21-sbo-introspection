# Prior art: SBO / SOO introspection

This note records Stage 1 research into existing WG21 papers, mailing-list discussion, and related facilities. It does **not** propose an API.

**Correction (2026-12-31).** Section 2.1 previously summarized `std::function` Throws rules without distinguishing the move constructor. Since C++20 the move constructor is `noexcept` and has no Throws clause. Section 2.2’s “because” sentence is an inference from the `noexcept` move, not a rationale stated in the standard. Both points are corrected below.

**Verification policy.** A finding is marked **verified** when it was read from a primary source (paper PDF/HTML, standard draft, mailing-list archive, or library source). A finding is marked **unverified** when it came only from a secondary summary, a search snippet, or an inaccessible document. Assumptions are labelled as such.

Research date: 2026-12-30.

---

## 1. What the request is asking for

The provisional facility is a compile-time query, written provisionally as:

```cpp
std::fits_inline_storage_v<Wrapper, T>
```

The intended guarantee is stronger than “`T` is small”: a true result should mean that constructing `Wrapper` from `T` stores the target **inline**, without dynamically allocating storage **for the target itself**.

That guarantee is not expressible with `sizeof` alone. Implementations also inspect alignment, exception specifications of copy/move, triviality, and sometimes trivial relocatability. See `implementation_analysis.md`.

The names SBO (small buffer optimization) and SOO (small object optimization) are used interchangeably in WG21 discussion. This note uses SBO unless quoting a source that says SOO.

---

## 2. Standard wording today: SBO is recommended, not queryable

### 2.1 `std::function`

**Verified.** Working draft [func.wrap.func.con](https://eel.is/c++draft/func.wrap.func.con), constructors of `std::function`:

- Copy construction, move construction, and construction from `F` all carry the same *Recommended practice*: implementations should avoid dynamically allocated memory for small callable objects, “for example, where `f`’s target is an object holding only a pointer or reference to an object and a member function pointer.”
- Construction from `F` stores `FD = decay_t<F>`.
- Construction from `F` Throws: nothing if `FD` is a `reference_wrapper` specialization or a function pointer; otherwise `bad_alloc` or any exception from initializing the target.
- Copy construction Throws: nothing if the target is a `reference_wrapper` specialization or a function pointer; otherwise `bad_alloc` or any exception from the target’s copy constructor.
- **Verified, C++20 and later.** The move constructor is declared `function(function&& f) noexcept`. It has postconditions and the SBO recommended practice, and **no** Throws clause. P0771R1 added that `noexcept` and deleted the previous Throws clause; LWG applied the paper at San Diego in November 2018. C++17 wording, including LWG 2565, had allowed the move constructor to throw `bad_alloc` except for function pointers and `reference_wrapper`.
- `function& operator=(function&&)` is not declared `noexcept`.

There is no standard trait, nested type, or `constexpr` query that reports whether a given target will be stored inline.

The standard also does **not** require SBO at all. An implementation that always heap-allocates still conforms, provided the throwing rules are met. An implementation that stores a target inline must still honour the `noexcept` move constructor, so relocation of that inline target cannot throw.

### 2.2 `std::any`

**Verified.** [any.class.general](https://eel.is/c++draft/any.class.general)/3:

> Implementations should avoid the use of dynamically allocated memory for a small contained value. However, any such small-object optimization shall only be applied to types `T` for which `is_nothrow_move_constructible_v<T>` is `true`.

This is the only owning wrapper in the current draft that **normatively restricts** which types may use SBO. **Inference, not a sentence in the standard:** the restriction is explained by `any`’s `noexcept` move constructor. A throwing move of an inline object cannot be recovered from without violating that guarantee. The standard states the nothrow-move restriction; it does not state that rationale in [any.class.general].

### 2.3 `std::move_only_function` and `std::copyable_function`

**Verified.** [func.wrap.move.class](https://eel.is/c++draft/func.wrap.move.class) and [func.wrap.copy.class](https://eel.is/c++draft/func.wrap.copy.class):

> *Recommended practice:* Implementations should avoid the use of dynamically allocated memory for a small contained value.  
> *[Note 1:* Such small-object optimization can only be applied to a type `T` for which `is_nothrow_move_constructible_v<T>` is `true`. — *end note]*

Unlike `std::any`, the nothrow-move condition is a note attached to recommended practice, not a hard “shall”. An implementation could theoretically store a throwing-move type inline if it could still meet the wrapper’s `noexcept` move constructor. In practice, every **callable-wrapper** implementation examined in Stage 1 for `move_only_function` / `copyable_function` treats nothrow-move as a gate. That observation does not apply unchanged to `std::function`: libc++ ABI v1 gates `std::function` on nothrow **copy**, because it relocates small targets by copy.

P3574R1 (2026-11-20) proposes `constexpr` for these wrappers and **repeats** the same SBO recommended practice and note. It does not add introspection.  
Source: [P3574R1](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3574r1.pdf).

### 2.4 Why the standard left SBO unspecified

**Verified, with a design implication.** Allocator support for `std::function` was removed by [P0302R1](https://open-std.org/jtc1/sc22/wg21/docs/papers/2016/p0302r1.html) because the semantics were unclear and implementations diverged. SBO was left as recommended practice for a similar reason: vendors already shipped incompatible buffer sizes and eligibility rules, and those rules are tied to ABI.

That history matters. A portable trait cannot honestly promise a universal size threshold. It can, at most, report the **implementation’s** decision for a given wrapper and target type.

---

## 3. P2966R1 and the SG14 “SOO Thresholds” request

### 3.1 Paper identity

| Item | Value |
| --- | --- |
| Paper | P2966 |
| Title | Making C++ Better for Game Developers — Progress Report |
| Author | Patrice Roy, based on SG14 / game-developer input |
| Dates | R0 and R1 both 2023-09-03 |
| Audience | EWG, SG14 (R0); later tracked as SG14 info |
| Links | [P2966R0 PDF](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2023/p2966r0.pdf), [P2966R1 PDF](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2023/p2966r1.pdf), [wg21.org R1](https://wg21.org/mailing/2023-09/p2966r1/), [GitHub issue 1639](https://github.com/cplusplus/papers/issues/1639) |

**Verified caveat.** The PDF served at the P2966R1 URL, and the PDF reached via `wg21.link/p2966r1`, still carries the internal header `P2966R0` and the R0 wording. The R1 HTML page on wg21.org lists R1 as selected but does not reproduce the body. Stage 1 therefore treats the SOO Thresholds text as **verified in the document published as P2966**, while noting that a distinct R1 body could not be independently confirmed.

No P2966R2 or later revision was found.

### 3.2 What P2966 actually says about SOO thresholds

**Verified.** In the Memory Allocation and Deterministic Behavior table:

> **SOO Thresholds** — Pursued (design space to be explored). Knowing the memory allocation threshold for SOO-enabled types (`std::function`, `std::string` and others), probably through compile-time traits to let programmers avoid resorting to dynamic memory allocation unwillingly and in a portable manner.

The same table separately lists `std::inplace_function` as a never-allocating alternative, because some companies reject `std::function` outright.

P2966 is a progress report. It does **not**:

- propose a trait name or signature;
- distinguish size from alignment, triviality, or exception specifications;
- discuss `std::any`, `move_only_function`, or `copyable_function`;
- claim that a size threshold is sufficient.

### 3.3 Earlier SG14 strawman: a size-only trait

**Verified.** The pre-P2966 SG14 request document *Making C++ Better for Game Developers – Some Requests* ([attachment](https://lists.isocpp.org/sg14/att-0667/Making-Cpp-Better-for-Game-Dev-v1.pdf)) contains the same SOO Thresholds request plus strawman syntax:

```cpp
static_assert(sizeof(F) <= soo_max_size_v<std::function<void()>>);
```

and an `if constexpr` fallback to a homemade `inplace_function`.

That strawman is historically important and technically incomplete. Stage 1 implementation analysis shows that `sizeof(F) <= buffer_size` is neither necessary nor sufficient:

- libc++’s stable `std::function` stores a wrapper object that includes a vptr, so the callable’s own size is not compared with the buffer size.
- libstdc++ `std::function` refuses SBO for a 1-byte callable whose copy constructor is not trivial.
- MSVC `std::function` stores an implementation object, not the bare callable, and also requires nothrow-move.
- Over-aligned types can fail SBO even when they are tiny.

A size-only trait would therefore give false confidence. That is a central Stage 1 finding.

### 3.4 Later SG14 discussion of exposing the threshold

**Verified.** On 2022-10-03, in an SG14 thread about heap-free function wrappers ([attachment](https://lists.isocpp.org/sg14/att-0880/attachment)), Patrice Roy wrote that he had floated exposing the SBO threshold through traits so users could `static_assert` on object size, and that this “did not get much traction yet.” The same thread records the SG14 motivation: there is no programmatic way to know whether a `std::function` instantiation will allocate, and some game companies therefore refuse to use the type.

The thread also contains an alternative suggestion: make the constructor conditionally `noexcept`, because the implementation already knows whether construction will allocate. That is a different design from a trait, and it is recorded here only as prior discussion.

---

## 4. Closest equivalent proposal: November 2024 std-proposals thread

No P-numbered paper proposing SBO introspection was found.

The closest public design discussion is a std-proposals thread from 2024-11-18.

### 4.1 Original request

**Verified.** Robin Savonen Söderholm, [[std-proposals] Query "SOO" from std::function and/or std::inplace_function](https://lists.isocpp.org/std-proposals/2024/11/11567.php):

- Motivation: embedded code that must avoid needless heap allocation.
- Observation: eligibility may depend on both size and alignment.
- Strawman: `std::function_is_inplace_v<FUNCTION, TYPE>`.
- Related ask: a standard `inplace_function`.

### 4.2 Arthur O’Dwyer’s reply

**Verified.** [Reply](https://lists.isocpp.org/std-proposals/2024/11/11568.php):

1. Eligibility can also depend on trivial copyability or trivial relocatability, nothrow-move, and other vendor-specific properties.
2. The queried type is the **decayed** type. A function type is stored as a function pointer.
3. He preferred a member trait, sketched as `F::uses_inplace_storage::value`, used as `static_assert` before construction.
4. Two objections he expected to stall a proposal:
   - naming (`inplace` vs other adjectives; member trait vs `_v` variable template; customization for user wrappers);
   - ABI lock-in: exposing the criterion lets users write compile-time checks, so a vendor cannot later change the criterion without breaking builds. He notes that users already depend on the criterion at runtime, but WG21 treats compile-time breakage as more serious.
5. He stated that `boost::function` did not appear to provide an equivalent query. **Unverified in Stage 1:** Boost headers were not examined.

### 4.3 Follow-up

**Verified.** Marcin Jaczewski, [follow-up](https://lists.isocpp.org/std-proposals/2024/11/11569.php), suggested a configurable `base_func<Signature, Policy>` with tags such as `sbo<16,8>`. That is a different facility: user-controlled storage policy, not introspection of an existing wrapper.

No paper number, LEWG poll, or later revision of this thread was found.

---

## 5. Related WG21 papers that are not equivalent facilities

These papers matter because reviewers will ask “why not use X instead?”. None of them provides a standard query of the form “will this wrapper store this target inline?”.

### 5.1 Never-allocating function wrappers

| Document | Status | Relation |
| --- | --- | --- |
| D0419R0, Carl Cook and Nicolas Fleury, 2016-07-31, *Non-allocating standard functions* | **Verified** as an SG14 draft. Never given a P-number; O’Dwyer states it was never mailed. [PDF](https://github.com/WG21-SG14/SG14/blob/master/Docs/Proposals/NonAllocatingStandardFunction.pdf) | Proposes `inplace_function<Sig, Capacity, Alignment>` with a compile-time `static_assert` that the target fits. Capacity is a **user-chosen** buffer, not a query of `std::function`. |
| SG14 `inplace_function` implementation | Exists in the SG14 repository. Not a standard facility. | Same idea: fail compilation if the target does not fit. |
| Kim J. Smith, *Embedded Function*, SG14 list, August 2026 | **Verified** as mailing-list discussion, not a WG21 paper. [Thread](https://lists.isocpp.org/sg14/2026/08/1339.php) | A heap-free wrapper library. Adjacent motivation; not SBO introspection of standard wrappers. |

A never-allocating wrapper and an SBO query solve different problems. The first refuses large targets. The second reports what an existing allocating wrapper will do.

### 5.2 Callable-wrapper redesigns

| Document | Relation |
| --- | --- |
| [P0288R9](https://wg21.link/p0288r9) `move_only_function` | Adds a move-only owning wrapper. SBO is recommended practice, gated in a note on nothrow-move. No query. |
| [P2548R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2023/p2548r6.pdf) `copyable_function` | Copyable counterpart. Same SBO recommended practice. Suggests, as QoI, that converting `copyable_function` to `move_only_function` need not allocate again. No query. |
| [P0792](https://wg21.link/p0792) `function_ref` | Non-owning. No SBO of an owned target. Out of scope for an inline-storage guarantee. |
| [P3574R1](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3574r1.pdf) | `constexpr` for the owning callable wrappers. Repeats SBO notes. No query. |
| N4159 | Historical `std::function` const-correctness bug. Background for why `copyable_function` exists. Not SBO introspection. |

### 5.3 Other type-erasure and relocation papers

| Document | Relation |
| --- | --- |
| [P3086R5](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2025/p3086r5.html) `std::proxy` | Makes SBO **configurable** through facade constraints (`max_size`, `max_align`, lifetime levels). Explicitly notes that `std::function` / `std::any` have no standard way to configure or query SBO. Different facility. |
| [P3401R0](https://wg21.link/p3401r0) `make_proxy` | Mentioned by P3086 as a way to avoid heap allocation for small objects. Not examined in source form in Stage 1. **Unverified** beyond the P3086 citation. |
| [P2786R4](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2024/p2786r4.pdf) trivial relocatability | Discusses SBO wrappers as a relocation use case, including a sketch where trivial relocatability of a container is contingent on `sizeof(T) > SHORT_OPTIMIZATION_LIMIT`. That sketch is size-only and is not a proposed standard query. |
| [P3411R6](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2026/p3411r6.html) `any_view` | Mentions that SBO conditions are implementation-dependent. Non-owning view; not an owning-wrapper query. |

### 5.4 SSO / string thresholds

P2966’s SOO Thresholds request names `std::string` as well as `std::function`. Stage 1 was scoped to owning type-erasure wrappers (`function`, `any`, `move_only_function`, `copyable_function`). String SSO is a related but separate design space: the “target” is a character sequence whose length is a runtime value, so a compile-time trait on `basic_string` itself cannot answer “will this string allocate?”. That distinction should be kept explicit if the eventual proposal stays focused on wrappers.

**Unverified in Stage 1:** current SSO capacities of libc++, libstdc++, and MSVC `basic_string` were not measured.

---

## 6. Existing implementation facilities

**Verified by header search** on this machine:

- Apple libc++ 19.1.2, Homebrew libc++ 22.1.8, and Homebrew libstdc++ from GCC 16.1.0 contain no public trait named like `fits_inline_storage`, `soo_max_size`, `uses_inplace_storage`, or `function_is_inplace`.
- Each library **does** contain an internal compile-time predicate. Those predicates are undocumented, ABI-specific, and not part of the standard interface. They are analysed in `implementation_analysis.md`.

**Unverified:** whether any shipping standard library provides a vendor extension for this query. None was found in the three libraries above.

Arthur O’Dwyer’s 2019 essay [*The space of design choices for `std::function`*](https://quuxplusone.github.io/blog/2019/03/27/design-space-for-std-function/) is useful background, not a proposal. It records that SBO is user-observable, that libc++ and libstdc++ buffer sizes already differed, and that exposing size/alignment knobs is the `inplace_function` design. Some numeric claims in that essay are now stale relative to current ABIs; Stage 1 relies on current headers and allocation probes instead.

---

## 7. Does an equivalent facility already exist or has it been proposed?

| Question | Answer | Confidence |
| --- | --- | --- |
| Is there a standard trait or query today? | No. SBO is recommended practice, plus a nothrow-move restriction for `any` and a note for the C++23/26 callable wrappers. | Verified |
| Has WG21 published a P-numbered paper proposing such a query? | None found. | Verified by search; absence cannot be proved exhaustively |
| Has the need been recorded in WG21? | Yes. P2966 / SG14 SOO Thresholds; 2022 SG14 discussion; 2024 std-proposals thread. | Verified |
| Has a concrete API been proposed in a paper? | Only strawmen: `soo_max_size_v` (size-only, SG14 request note) and `function_is_inplace_v` / `uses_inplace_storage` (2024 mailing list). | Verified |
| Do implementations already compute the answer internally? | Yes. Each examined wrapper has a compile-time eligibility predicate. | Verified |
| Is `inplace_function` an equivalent facility? | No. It is a different type with a user-specified buffer. | Verified |

---

## 8. Implications for a later proposal

These are Stage 1 observations, not API decisions.

1. **The SG14 request is real and still unserviced.** P2966 marked SOO Thresholds as “design space to be explored.” No follow-up paper was found.
2. **A size-only trait would not match the request.** The request is to avoid unwilling allocation. Allocation depends on more than size.
3. **The query has to be wrapper-specific.** `std::function`, `std::any`, and `std::move_only_function` already disagree, even inside one standard library.
4. **The query has to be implementation-specific.** A true result is a guarantee about *this* standard library, not about every conforming implementation.
5. **ABI lock-in is the main expected objection.** O’Dwyer already stated it. A later paper needs an explicit answer: either the trait is allowed to change with the implementation, or the standard freezes a minimum guarantee.
6. **Decay, cv/ref, and constructor arguments are part of the design space.** The 2024 thread already flagged decay. Construction arguments and `in_place_type` were not resolved there.

Open questions are collected in `open_design_questions.md`.
