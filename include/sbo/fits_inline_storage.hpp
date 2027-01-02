#ifndef SBO_FITS_INLINE_STORAGE_HPP
#define SBO_FITS_INLINE_STORAGE_HPP

// Standalone prototype of the proposed compile-time SBO query.
// Declarations live in namespace sbo. This header does not inject names
// into namespace std and does not modify installed library headers.

#include <sbo/detail/common.hpp>
#include <sbo/detail/signature.hpp>

#include <any>
#include <functional>
#include <type_traits>
#include <utility>
#include <version>

#if defined(_LIBCPP_VERSION)
#  include <sbo/detail/libcxx.hpp>
#elif defined(__GLIBCXX__)
#  include <sbo/detail/libstdcxx.hpp>
#else
#  error "sbo::fits_inline_storage: this prototype supports libc++ and libstdc++ only"
#endif

namespace sbo {

// Primary template. Instantiation is ill-formed unless a partial
// specialization matches Wrapper. Returning false here would look like an
// external-storage result for a wrapper this prototype does not support.
template <class Wrapper, class T>
struct fits_inline_storage {
    static_assert(detail::always_false_v<Wrapper>,
                  "sbo::fits_inline_storage: Wrapper is not a supported owning "
                  "wrapper in this prototype");
};

template <class T>
struct fits_inline_storage<std::any, T>
    : std::bool_constant<detail::any_stored_type<std::decay_t<T>>::value> {};

template <class R, class... Args, class T>
struct fits_inline_storage<std::function<R(Args...)>, T>
    : std::bool_constant<
          detail::function_stored_type<R(Args...), std::decay_t<T>>::value> {};

#if defined(__cpp_lib_move_only_function)
template <class Sig, class T>
struct fits_inline_storage<std::move_only_function<Sig>, T>
    : std::bool_constant<
          detail::polyfunc_stored_type<Sig, std::decay_t<T>, false>::value> {};
#endif

#if defined(__cpp_lib_copyable_function)
template <class Sig, class T>
struct fits_inline_storage<std::copyable_function<Sig>, T>
    : std::bool_constant<
          detail::polyfunc_stored_type<Sig, std::decay_t<T>, true>::value> {};
#endif

template <class Wrapper, class T>
inline constexpr bool fits_inline_storage_v =
    fits_inline_storage<Wrapper, T>::value;

} // namespace sbo

#endif
