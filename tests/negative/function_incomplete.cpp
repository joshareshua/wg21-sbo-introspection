#include <sbo/fits_inline_storage.hpp>

#include <functional>

struct Incomplete;

constexpr bool query =
    sbo::fits_inline_storage_v<std::function<void()>, Incomplete>;

int main()
{
    return query ? 1 : 0;
}
