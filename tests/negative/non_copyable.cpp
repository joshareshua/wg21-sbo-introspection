#include <sbo/fits_inline_storage.hpp>

#include <any>

struct MoveOnly {
    MoveOnly() = default;
    MoveOnly(MoveOnly&&) = default;
    MoveOnly(MoveOnly const&) = delete;
};

constexpr bool query = sbo::fits_inline_storage_v<std::any, MoveOnly>;

int main()
{
    return query ? 1 : 0;
}
