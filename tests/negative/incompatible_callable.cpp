#include <sbo/fits_inline_storage.hpp>

#include <functional>

struct NotCallable {
    int value{};
};

constexpr bool query =
    sbo::fits_inline_storage_v<std::function<void()>, NotCallable>;

int main()
{
    return query ? 1 : 0;
}
