#include <sbo/fits_inline_storage.hpp>

#include "support/types.hpp"

#include <functional>
#include <version>

#if !defined(__cpp_lib_copyable_function)
#error copyable_function required
#endif

constexpr bool query =
    sbo::fits_inline_storage_v<std::copyable_function<void()>, sbo_test::MoveOnly>;

int main()
{
    return query ? 1 : 0;
}
