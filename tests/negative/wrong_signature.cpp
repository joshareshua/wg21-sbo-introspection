#include <sbo/fits_inline_storage.hpp>

#include <functional>

struct ReturnsInt {
    int operator()() const { return 1; }
};

constexpr bool query =
    sbo::fits_inline_storage_v<std::function<void(int, int)>, ReturnsInt>;

int main()
{
    return query ? 1 : 0;
}
