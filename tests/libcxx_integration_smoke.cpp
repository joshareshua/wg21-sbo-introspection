#include <any>
#include <functional>
#include <type_traits>
#include <version>

#ifndef __cpp_lib_fits_inline_storage
#  error "missing __cpp_lib_fits_inline_storage"
#endif

struct Small {
    int value;
    void operator()() const {}
};

struct Large {
    unsigned char bytes[64];
    void operator()() const {}
};

static_assert(std::fits_inline_storage_v<std::any, int>);
static_assert(!std::fits_inline_storage_v<std::any, Large>);
static_assert(std::fits_inline_storage_v<std::any, int> ==
              std::__any_imp::_IsSmallObject<int>::value);

static_assert(std::fits_inline_storage_v<std::function<void()>, Small>);
static_assert(!std::fits_inline_storage_v<std::function<void()>, Large>);
static_assert(std::is_base_of_v<std::true_type, std::fits_inline_storage<std::any, int>> ||
              std::is_base_of_v<std::false_type, std::fits_inline_storage<std::any, int>>);

int main()
{
    std::any a{Small{1}};
    std::function<void()> f{Small{1}};
    return (a.has_value() && static_cast<bool>(f)) ? 0 : 1;
}
