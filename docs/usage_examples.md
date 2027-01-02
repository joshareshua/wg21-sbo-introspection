# Usage examples

Stage 2 examples for the recommended query:

```cpp
std::fits_inline_storage_v<Wrapper, T>
```

These examples show how the trait would be used. They do **not** claim a performance improvement, a latency number, or an adoption rate. Whether a given `static_assert` holds depends on the standard library, version, platform, and ABI.

The snippets below keep the proposed `std::` spelling. This repository implements a standalone prototype as `sbo::fits_inline_storage_v`. An experimental libc++ patch provides the `std::` spelling for one tested LLVM 22.1.8 configuration. The snippets remain usage sketches. A `true` or `false` result in a comment is an implementation-specific observation, not a portable requirement.

Semantics used below are the refined Stage 2 recommendations in `api_design.md`:

- the trait is a stored-type eligibility query on `decay_t<T>`;
- `true` means that a successfully stored target of that type is stored inside the wrapper, for every covered operation;
- `false` means that such a target is stored outside the wrapper;
- constructibility from particular arguments and value categories is a separate question;
- allocations performed by the target object itself are outside the query;
- external storage is a location property, not a synonym for heap allocation;
- the result is implementation-defined.

---

## 1. Compile-time enforcement with `static_assert`

```cpp
#include <functional>
#include <type_traits>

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

`decltype(callback)` is the lambda’s closure type. The trait decays that type and asks where a successfully stored closure lives in `std::function<int()>`.

The assertion does not inspect `sizeof(callback)`. A closure can be small and still be stored externally if the implementation’s relocation rule rejects it.

The same stored-type query applies to the other wrappers:

```cpp
static_assert(std::fits_inline_storage_v<std::any, decltype(callback)>);

static_assert(
    std::fits_inline_storage_v<
        std::move_only_function<int()>,
        decltype(callback)
    >
);

static_assert(
    std::fits_inline_storage_v<
        std::copyable_function<int()>,
        decltype(callback)
    >
);
```

Those assertions can disagree on one implementation. Stage 1 found that wrappers in one library already disagree.

A function type is queried as the decayed pointer:

```cpp
int price() { return 100; }

static_assert(
    std::fits_inline_storage_v<std::function<int()>, decltype(price)>
);
```

`decltype(price)` is `int()`. The stored type is `int(*)()`. Whether that pointer is stored inline is an implementation check.

### 1.1 Stored-type eligibility is not constructibility

```cpp
struct MoveOnly {
    MoveOnly() = default;
    MoveOnly(MoveOnly&&) = default;
    MoveOnly(MoveOnly const&) = delete;
    void operator()() const {}
};

// Ill-formed under the refined recommendation:
// MoveOnly is not a storable target type of std::function,
// because std::function requires a copy-constructible target.
// static_assert(std::fits_inline_storage_v<std::function<void()>, MoveOnly>);

static_assert(
    std::fits_inline_storage_v<std::move_only_function<void()>, MoveOnly>
);
```

`MoveOnly` can be a valid stored type for `move_only_function` and still be an invalid stored type for `std::function`. That is stored-type eligibility.

A different question is whether a particular source can initialize the stored type:

```cpp
struct Counted {
    Counted() = default;
    Counted(Counted const&) = default;
    void operator()() const {}
};

Counted const source{};

// Stored-type query: Counted, after decay.
constexpr bool counted_inline =
    std::fits_inline_storage_v<std::function<void()>, Counted const&>;

// Constructibility of the stored type from this source is a constructor Mandate:
static_assert(std::is_constructible_v<Counted, Counted const&>);

std::function<void()> f = source; // value category and cv of the source
```

`fits_inline_storage_v<function<void()>, Counted const&>` and `fits_inline_storage_v<function<void()>, Counted>` are the same stored-type query. Whether `source` can initialize `Counted` is constructibility. The trait does not take the value category of `source`.

In-place construction has the same split:

```cpp
std::any a(std::in_place_type<std::string>, 8, 'x');

constexpr bool string_object_inline =
    std::fits_inline_storage_v<std::any, std::string>;
```

`string_object_inline` asks where a stored `std::string` object lives. It does not ask whether `std::string` can be constructed from `(8, 'x')`. That constructibility check belongs to the in-place constructor.

`move_only_function` and `copyable_function` Mandate that the in-place type is already decayed. The trait still accepts `Counted const&` and decays it. The in-place constructor `in_place_type<Counted const>` is a separate, ill-formed call.

---

## 2. Low-latency trading callbacks

A market-data API may already take `std::function`. The application can refuse to compile a handler type that this library would store outside the wrapper.

```cpp
#include <cstdint>
#include <functional>
#include <type_traits>

struct Tick {
    std::int64_t instrument_id;
    std::int64_t price;
    std::int32_t quantity;
};

void subscribe_ticks(std::function<void(Tick const&)> handler);

struct TickHandler {
    std::int64_t instrument_id;
    std::int64_t* last_price;

    void operator()(Tick const& tick) const
    {
        if (tick.instrument_id == instrument_id) {
            *last_price = tick.price;
        }
    }
};

void register_handler(std::int64_t instrument_id, std::int64_t& last_price)
{
    TickHandler handler{instrument_id, &last_price};

    static_assert(
        std::fits_inline_storage_v<
            std::function<void(Tick const&)>,
            TickHandler
        >
    );

    subscribe_ticks(handler);
}
```

The assertion checks stored-type eligibility of `TickHandler`. It does not claim a latency improvement, and it does not claim that `subscribe_ticks` performs no other allocation.

If the handler later captures a large state object, the assertion fails on implementations that then use external storage.

A move-only API uses a separate query:

```cpp
void subscribe_ticks_mo(std::move_only_function<void(Tick const&)> handler);

static_assert(
    std::fits_inline_storage_v<
        std::move_only_function<void(Tick const&)>,
        TickHandler
    >
);
```

---

## 3. Embedded and real-time systems

Embedded code often registers a callback through an API that already takes `std::function`. The registration path should not place the callback object in external storage unless the program has accepted that storage choice.

The earlier Stage 2 example used `volatile bool` as a completion flag. That example was incorrect as a synchronization pattern. **Verified:** a data race on a non-atomic object is undefined behaviour ([intro.races](https://eel.is/c++draft/intro.races)). Accesses through volatile glvalues do not establish inter-thread synchronization. `volatile` is not a substitute for `std::atomic`.

Corrected example:

```cpp
#include <atomic>
#include <functional>
#include <type_traits>

void set_dma_complete_callback(std::function<void()> callback);

struct DmaComplete {
    std::atomic<bool>* flag;

    void operator()() const noexcept
    {
        flag->store(true, std::memory_order_release);
    }
};

void arm_dma(std::atomic<bool>& complete)
{
    DmaComplete callback{&complete};

    static_assert(
        std::fits_inline_storage_v<std::function<void()>, DmaComplete>
    );

    set_dma_complete_callback(callback);
}

void wait_for_dma(std::atomic<bool> const& complete)
{
    while (!complete.load(std::memory_order_acquire)) {
    }
}
```

The assertion checks storage of the `DmaComplete` object. The atomic flag is a separate correctness requirement for communication between the callback and the waiter. The trait does not check interrupt latency, and it does not check allocations that `set_dma_complete_callback` might perform for other reasons.

If the product also stores configuration in `std::any`:

```cpp
#include <any>

struct ChannelConfig {
    int channel;
    int sample_rate;
};

static_assert(
    std::fits_inline_storage_v<std::any, ChannelConfig>
);
```

A `ChannelConfig` that is stored inline in one wrapper may be stored externally in another wrapper on the same library.

---

## 4. Compile-time fallback with `if constexpr`

When the program can choose a different wrapper, the recommended two-sided trait makes both branches precise:

```cpp
#include <functional>
#include <type_traits>
#include <utility>

template<class Sig, std::size_t Capacity>
class local_callback;

template<class R, class... Args, std::size_t Capacity>
class local_callback<R(Args...), Capacity> {
public:
    template<class F>
    explicit local_callback(F&& f);

    R operator()(Args... args) const;
};

template<class F>
auto make_handler(F&& f)
{
    using Handler = std::decay_t<F>;
    using Wrapper = std::function<void()>;

    if constexpr (std::fits_inline_storage_v<Wrapper, Handler>) {
        return Wrapper{std::forward<F>(f)};
    } else {
        return local_callback<void(), 64>{std::forward<F>(f)};
    }
}
```

On the recommended two-sided semantics, the first branch is compiled when this implementation stores `Handler` inline in `std::function<void()>`. The second branch is compiled when this implementation stores `Handler` externally.

`local_callback` is a stand-in for a never-allocating type the program already owns. The example does not claim that 64 is a standard or sufficient capacity.

The two branches return different types. Callers that need one static type still have to pick a wrapper.

### 4.1 One-sided `false` and conservative fallbacks

If the committee chose a one-sided trait, `true` would still guarantee inline storage, and `false` would mean only that the implementation does not provide that guarantee.

The same `if constexpr` fallback would remain **safe**: the `else` branch would never assume inline storage. Conservative `false` results could still trigger the fallback when the implementation would have stored `Handler` inline. The cost is an unnecessary fallback, not an unsound reliance on inline storage.

The recommended two-sided trait avoids those unnecessary fallbacks.

A second form keeps `std::function` as the return type and only records the storage decision:

```cpp
template<class F>
std::function<void()> make_std_handler(F&& f)
{
    using Handler = std::decay_t<F>;

    if constexpr (!std::fits_inline_storage_v<std::function<void()>, Handler>) {
        // This implementation stores Handler outside std::function.
        // External storage is often heap storage; the trait guarantees location,
        // not the allocator.
    }

    return std::function<void()>{std::forward<F>(f)};
}
```

That form does not change the storage decision. It makes the decision visible at compile time.

---

## 5. Existing APIs that require standard library wrappers

### 5.1 Callback registration

```cpp
#include <functional>
#include <type_traits>
#include <utility>

class Session {
public:
    void on_close(std::function<void()> callback);
};

template<class F>
void set_close_handler(Session& session, F&& f)
{
    using Handler = std::decay_t<F>;

    static_assert(
        std::fits_inline_storage_v<std::function<void()>, Handler>
    );

    session.on_close(std::forward<F>(f));
}
```

`Session::on_close` requires `std::function<void()>`. The assertion checks the handler’s stored type against that wrapper.

The call `session.on_close(std::forward<F>(f))` still has its own constructibility requirements. The trait does not replace them.

### 5.2 Type-erased payload

```cpp
#include <any>
#include <string>
#include <type_traits>

void post_event(std::any payload);

struct Heartbeat {
    int sequence;
};

void post_heartbeat(int sequence)
{
    static_assert(std::fits_inline_storage_v<std::any, Heartbeat>);
    post_event(Heartbeat{sequence});
}
```

If `Heartbeat` is stored inline, the `Heartbeat` object occupies storage in the `any`. If the payload type is `std::string`, construction of the string can still obtain a character buffer. The trait excludes that second allocation.

```cpp
struct NamedHeartbeat {
    int sequence;
    std::string name;
};

constexpr bool heartbeat_object_is_inline =
    std::fits_inline_storage_v<std::any, NamedHeartbeat>;
```

`heartbeat_object_is_inline` is about the `NamedHeartbeat` object. It is not about the string buffer owned by `name`.

### 5.3 Move-only task queues

```cpp
#include <functional>
#include <type_traits>
#include <utility>

class TaskQueue {
public:
    void push(std::move_only_function<void()> task);
};

template<class F>
void enqueue(TaskQueue& queue, F&& f)
{
    using Task = std::decay_t<F>;

    static_assert(
        std::fits_inline_storage_v<
            std::move_only_function<void()>,
            Task
        >
    );

    queue.push(std::forward<F>(f));
}
```

A move-only lambda cannot be stored in `std::function`. That is a stored-type restriction of `std::function`, not an SBO result.

### 5.4 Copy, move, assignment, and in-place construction

Under the refined proposal, a `true` result also covers later operations that store the same type. Existing ISO wording does not already provide that coverage; the proposal would.

```cpp
static_assert(
    std::fits_inline_storage_v<std::any, ChannelConfig>
);

std::any a(std::in_place_type<ChannelConfig>, 1, 48'000);
std::any b = a;             // copy construction
std::any c = std::move(b);  // move construction
a = ChannelConfig{2, 44'100}; // assignment from the stored type
```

If the assertion holds, each of those operations stores `ChannelConfig` inside the `any`. Whether `ChannelConfig` can be constructed from `(1, 48'000)` is checked by the in-place constructor.

The same idea applies to `std::function` copy and move. The current standard specifies the target object of those operations. It does not specify that an inline target remains inline. The proposed trait would add that guarantee.

### 5.5 Boundary between a local wrapper and a standard wrapper

```cpp
template<class F>
void submit_to_std_api(F&& f)
{
    using Handler = std::decay_t<F>;

    static_assert(
        std::fits_inline_storage_v<
            std::copyable_function<void()>,
            Handler
        >
    );

    existing_copyable_api(std::copyable_function<void()>{std::forward<F>(f)});
}
```

Conversion from one wrapper type to another is outside the trait. Construction of `copyable_function` from `Handler` is covered.

---

## 6. ABI-visible dependence on the trait

The trait does not change the layout of `std::function`. User code can still make its own ABI depend on the result:

```cpp
template<class F>
using SelectedHandler = std::conditional_t<
    std::fits_inline_storage_v<std::function<void()>, F>,
    std::function<void()>,
    local_callback<void(), 64>
>;

template<class F>
struct HandlerSlot {
    SelectedHandler<F> handler;
};
```

If a later library version changes `fits_inline_storage_v<std::function<void()>, F>`, then `SelectedHandler<F>` and `HandlerSlot<F>` change type and layout. That is a user ABI change. A `static_assert` on the same trait would only break the build.

The examples in this note prefer `static_assert` and local `if constexpr` fallbacks. Exporting a type that encodes the trait is possible and ABI-sensitive.

---

## 7. Cases the examples deliberately do not treat as `true`

### 7.1 Target-internal allocation

```cpp
std::any value = std::string(1024, 'x');
```

If `std::string` is stored inline in `std::any`, the trait for `(std::any, std::string)` is `true`. Construction of the string still obtains a character buffer.

### 7.2 External storage is not defined as heap allocation

A `false` result means the target object lives outside the wrapper. Examined libraries typically obtain that external storage from the heap. The trait does not require that implementation choice.

### 7.3 Null callable

```cpp
void (*fp)() = nullptr;
std::function<void()> f = fp; // empty; no target stored
```

The trait for `void(*)()` describes a stored function pointer. The null value produces an empty wrapper.

### 7.4 Unsupported wrapper

```cpp
// Ill-formed under the Stage 2 recommendation:
// std::fits_inline_storage_v<std::function_ref<void()>, void(*)()>
```

`std::function_ref` is non-owning and is not in the supported set.

---

## 8. What a reader should take from these examples

The examples use the trait to observe stored-type eligibility at compile time. They do not use it to change that decision, and they do not use it as a constructibility trait.

A program that needs a portable never-allocating wrapper still needs a type whose storage policy is part of the type. A program that must call an API taking a standard owning wrapper can use the trait to accept or reject a stored type on the implementation it is compiling against.
