#include <sbo/fits_inline_storage.hpp>

#include <functional>
#include <iostream>

struct TickHandler {
    int instrument_id;
    int* last_price;

    void operator()() const
    {
        *last_price = instrument_id;
    }
};

int main()
{
    constexpr bool handler_inline =
        sbo::fits_inline_storage_v<std::function<void()>, TickHandler>;

    std::cout << std::boolalpha;
    std::cout << "TickHandler stored inline in std::function<void()>: "
              << handler_inline << '\n';

    int last_price = 0;
    TickHandler handler{7, &last_price};
    if constexpr (handler_inline) {
        std::function<void()> callback{handler};
        callback();
        std::cout << "last_price: " << last_price << '\n';
    } else {
        std::cout << "This implementation stores TickHandler outside std::function\n";
    }
    return 0;
}
