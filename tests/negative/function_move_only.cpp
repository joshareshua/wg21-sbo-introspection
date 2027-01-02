#include <sbo/fits_inline_storage.hpp>

#include <functional>

struct MoveOnly {
    MoveOnly() = default;
    MoveOnly(MoveOnly&&) = default;
    MoveOnly(MoveOnly const&) = delete;
    void operator()() const {}
};

constexpr bool query = sbo::fits_inline_storage_v<std::function<void()>, MoveOnly>;

int main()
{
    return query ? 1 : 0;
}
