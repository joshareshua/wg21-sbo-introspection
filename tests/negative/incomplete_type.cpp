#include <sbo/fits_inline_storage.hpp>

#include <any>

struct Incomplete;

constexpr bool query = sbo::fits_inline_storage_v<std::any, Incomplete>;

int main()
{
    return query ? 1 : 0;
}
