#include <sbo/fits_inline_storage.hpp>

#include <any>

constexpr bool query = sbo::fits_inline_storage_v<std::any const, int>;

int main()
{
    return query ? 1 : 0;
}
