#ifndef SBO_TEST_LOCATION_HPP
#define SBO_TEST_LOCATION_HPP

#include <cstdint>

namespace sbo_test {

inline bool address_in_object(void const* object,
                              std::size_t object_size,
                              void const* pointer,
                              std::size_t pointee_size)
{
    if (pointer == nullptr) {
        return false;
    }
    auto const begin = reinterpret_cast<std::uintptr_t>(object);
    auto const end = begin + object_size;
    auto const inner = reinterpret_cast<std::uintptr_t>(pointer);
    return inner >= begin && inner + pointee_size <= end;
}

} // namespace sbo_test

#endif
