#include <sbo/fits_inline_storage.hpp>

// Instantiation must be ill-formed. A false result would look like external
// storage for a wrapper this prototype does not support.
constexpr bool query = sbo::fits_inline_storage_v<int, int>;

int main()
{
    return query ? 1 : 0;
}
