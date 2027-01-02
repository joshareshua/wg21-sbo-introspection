#ifndef SBO_DETAIL_COMMON_HPP
#define SBO_DETAIL_COMMON_HPP

#include <type_traits>
#include <utility>

namespace sbo {
namespace detail {

template <class...>
inline constexpr bool always_false_v = false;

template <class T, class = void>
inline constexpr bool is_complete_v = false;

template <class T>
inline constexpr bool is_complete_v<T, std::void_t<decltype(sizeof(T))>> = true;

template <class VT>
constexpr void require_complete_object()
{
    static_assert(std::is_object_v<VT>,
                  "sbo::fits_inline_storage: decay_t<T> must be an object type");
    static_assert(is_complete_v<VT>,
                  "sbo::fits_inline_storage: decay_t<T> must be a complete type");
    static_assert(std::is_destructible_v<VT>,
                  "sbo::fits_inline_storage: decay_t<T> must be destructible");
}

} // namespace detail
} // namespace sbo

#endif
