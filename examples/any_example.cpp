#include <sbo/fits_inline_storage.hpp>

#include <any>
#include <iostream>
#include <string>

struct Heartbeat {
    int sequence;
};

struct NamedHeartbeat {
    int sequence;
    std::string name;
};

int main()
{
    constexpr bool heartbeat_inline =
        sbo::fits_inline_storage_v<std::any, Heartbeat>;
    constexpr bool named_inline =
        sbo::fits_inline_storage_v<std::any, NamedHeartbeat>;
    constexpr bool string_object_inline =
        sbo::fits_inline_storage_v<std::any, std::string>;

    std::cout << std::boolalpha;
    std::cout << "Heartbeat stored inline in std::any: " << heartbeat_inline
              << '\n';
    std::cout << "NamedHeartbeat stored inline in std::any: " << named_inline
              << '\n';
    std::cout << "std::string object stored inline in std::any: "
              << string_object_inline << '\n';

    // The query is about the stored object. Constructing std::string can still
    // obtain a character buffer even when the string object itself is inline.
    std::any payload = NamedHeartbeat{1, std::string(64, 'x')};
    std::cout << "payload holds NamedHeartbeat: "
              << (payload.type() == typeid(NamedHeartbeat)) << '\n';

    if constexpr (heartbeat_inline) {
        std::any value{Heartbeat{7}};
        std::cout << "Heartbeat sequence: "
                  << std::any_cast<Heartbeat>(value).sequence << '\n';
    } else {
        std::cout << "This implementation stores Heartbeat outside std::any\n";
    }

    return 0;
}
