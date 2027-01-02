#include <sbo/fits_inline_storage.hpp>

#include <functional>
#include <version>

#if !defined(__cpp_lib_move_only_function)
#error move_only_function required
#endif

struct MutableOnly {
    void operator()() {}
};

constexpr bool query =
    sbo::fits_inline_storage_v<std::move_only_function<void() const>, MutableOnly>;

int main()
{
    return query ? 1 : 0;
}
