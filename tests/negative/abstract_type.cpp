#include <sbo/fits_inline_storage.hpp>

#include <any>

struct Abstract {
    virtual ~Abstract() = default;
    virtual void f() = 0;
};

constexpr bool query = sbo::fits_inline_storage_v<std::any, Abstract>;

int main()
{
    return query ? 1 : 0;
}
