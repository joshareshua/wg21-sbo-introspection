#ifndef SBO_TEST_TYPES_HPP
#define SBO_TEST_TYPES_HPP

#include <cstddef>
#include <memory>
#include <utility>

namespace sbo_test {

template <std::size_t N, std::size_t Align = 1>
struct Blob {
    alignas(Align) unsigned char bytes[N]{};
    void operator()() const {}
    int operator()(int x) const { return x; }
};

struct TrivialSmall {
    int value{};
    void operator()() const {}
};

struct Large {
    unsigned char bytes[64]{};
    void operator()() const {}
};

struct alignas(16) OverAligned {
    int value{};
    void operator()() const {}
};

struct NothrowMove {
    int value{};
    NothrowMove() = default;
    explicit NothrowMove(int v) : value(v) {}
    NothrowMove(NothrowMove const&) = default;
    NothrowMove(NothrowMove&&) noexcept = default;
    void operator()() const {}
};

struct ThrowMove {
    int value{};
    ThrowMove() = default;
    explicit ThrowMove(int v) : value(v) {}
    ThrowMove(ThrowMove const& other) : value(other.value) {}
    ThrowMove(ThrowMove&& other) : value(other.value) {}
    void operator()() const {}
};

struct ThrowCopy {
    int value{};
    ThrowCopy() = default;
    explicit ThrowCopy(int v) : value(v) {}
    ThrowCopy(ThrowCopy const& other) : value(other.value) {}
    ThrowCopy(ThrowCopy&&) noexcept = default;
    void operator()() const {}
};

struct ThrowMoveNothrowCopy {
    int value{};
    ThrowMoveNothrowCopy() = default;
    explicit ThrowMoveNothrowCopy(int v) : value(v) {}
    ThrowMoveNothrowCopy(ThrowMoveNothrowCopy const&) noexcept = default;
    ThrowMoveNothrowCopy(ThrowMoveNothrowCopy&& other) : value(other.value) {}
    void operator()() const {}
};

struct CopyOnly {
    int value{};
    CopyOnly() = default;
    explicit CopyOnly(int v) : value(v) {}
    CopyOnly(CopyOnly const&) = default;
    CopyOnly(CopyOnly&&) = delete;
    void operator()() const {}
};

struct MoveOnly {
    int value{};
    MoveOnly() = default;
    explicit MoveOnly(int v) : value(v) {}
    MoveOnly(MoveOnly&&) noexcept = default;
    MoveOnly(MoveOnly const&) = delete;
    void operator()() const {}
};

struct NonTrivial {
    int value{};
    NonTrivial() = default;
    explicit NonTrivial(int v) : value(v) {}
    NonTrivial(NonTrivial const& other) : value(other.value) {}
    NonTrivial(NonTrivial&& other) noexcept : value(other.value) {}
    ~NonTrivial() {}
    void operator()() const {}
};

struct OwnsHeap {
    std::unique_ptr<int> payload;
    OwnsHeap() : payload(std::make_unique<int>(1)) {}
    OwnsHeap(OwnsHeap const& other)
        : payload(std::make_unique<int>(*other.payload))
    {
    }
    OwnsHeap(OwnsHeap&&) noexcept = default;
    OwnsHeap& operator=(OwnsHeap const&) = delete;
    void operator()() const {}
};

struct LocationProbe {
    static inline void* last_address = nullptr;
    int value{};

    LocationProbe() { last_address = this; }
    explicit LocationProbe(int v) : value(v) { last_address = this; }
    LocationProbe(LocationProbe const& other) : value(other.value)
    {
        last_address = this;
    }
    LocationProbe(LocationProbe&& other) noexcept : value(other.value)
    {
        last_address = this;
    }
    void operator()() const {}
};

struct LargeLocationProbe {
    static inline void* last_address = nullptr;
    unsigned char bytes[64]{};

    LargeLocationProbe() { last_address = this; }
    explicit LargeLocationProbe(int) { last_address = this; }
    LargeLocationProbe(LargeLocationProbe const&) { last_address = this; }
    LargeLocationProbe(LargeLocationProbe&&) noexcept { last_address = this; }
    void operator()() const {}
};

struct NothrowLocationProbe {
    static inline void* last_address = nullptr;
    int value{};

    NothrowLocationProbe() { last_address = this; }
    explicit NothrowLocationProbe(int v) : value(v) { last_address = this; }
    NothrowLocationProbe(NothrowLocationProbe const& other) : value(other.value)
    {
        last_address = this;
    }
    NothrowLocationProbe(NothrowLocationProbe&& other) noexcept : value(other.value)
    {
        last_address = this;
    }
    void operator()() const noexcept {}
};

inline int free_function()
{
    return 1;
}

struct ConstCallable {
    int operator()() const { return 1; }
};

struct MutableOnly {
    int operator()() { return 1; }
};

struct ThrowingCall {
    int operator()() { return 1; }
};

struct NothrowCall {
    int operator()() noexcept { return 1; }
};

} // namespace sbo_test

#endif
