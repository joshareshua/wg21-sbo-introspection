#ifndef SBO_DETAIL_LIBCXX_HPP
#define SBO_DETAIL_LIBCXX_HPP

#include <sbo/detail/common.hpp>

#include <any>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace sbo {
namespace detail {

// libc++ std::any exposes the SBO decision as std::__any_imp::_IsSmallObject.
// The name is reserved. The standalone prototype reuses it rather than
// duplicating size, alignment, and nothrow-move checks.
template <class VT>
inline constexpr bool libcxx_any_fits_v =
    std::__any_imp::_IsSmallObject<VT>::value;

template <class VT>
struct any_stored_type {
    static_assert(std::is_object_v<VT>,
                  "sbo::fits_inline_storage<std::any, T>: decay_t<T> must be an "
                  "object type");
    static_assert(is_complete_v<VT>,
                  "sbo::fits_inline_storage<std::any, T>: decay_t<T> must be a "
                  "complete type");
    static_assert(std::is_copy_constructible_v<VT>,
                  "sbo::fits_inline_storage<std::any, T>: std::any requires a "
                  "copy-constructible stored type");

    static constexpr bool value = libcxx_any_fits_v<VT>;
};

// Apple libc++ 19 (_LIBCPP_VERSION 190102) uses __func<Fp, Alloc, Sig>.
// LLVM 22 (_LIBCPP_VERSION 220108) uses __func<Fp, Sig>. The unused form
// cannot be named: a wrong template-argument count is a hard error, not a
// substitution failure. The cutoff below matches the two verified local
// libraries. Intermediate libc++ versions were not measured.
#if !defined(_LIBCPP_ABI_OPTIMIZED_FUNCTION) && defined(_LIBCPP_VERSION) && \
    _LIBCPP_VERSION < 220000
inline constexpr bool libcxx_func_has_alloc_v = true;
#else
inline constexpr bool libcxx_func_has_alloc_v = false;
#endif

template <class VT, class Sig>
struct libcxx_function_impl_type {
#if !defined(_LIBCPP_ABI_OPTIMIZED_FUNCTION) && defined(_LIBCPP_VERSION) && \
    _LIBCPP_VERSION < 220000
    using type = std::__function::__func<VT, std::allocator<VT>, Sig>;
#else
    using type = std::__function::__func<VT, Sig>;
#endif
};

// ABI v1 has no named SBO predicate. The constructor compares sizeof(__func)
// with a private 3-pointer buffer and requires nothrow-copy of the callable
// (and of the rebound allocator, when present). This replica uses those same
// internal types. It is not a portable buffer-size rule.
template <class VT, class Sig>
constexpr bool libcxx_function_abi_v1_fits()
{
    using impl = typename libcxx_function_impl_type<VT, Sig>::type;
    constexpr std::size_t buffer_size = 3 * sizeof(void*);
    bool fits = sizeof(impl) <= buffer_size &&
                std::is_nothrow_copy_constructible_v<VT>;
    if constexpr (libcxx_func_has_alloc_v) {
        using rebound = typename std::allocator_traits<std::allocator<VT>>::
            template rebind_alloc<impl>;
        fits = fits && std::is_nothrow_copy_constructible_v<rebound>;
    }
    return fits;
}

template <class Sig, class VT>
struct function_stored_type;

template <class R, class... Args, class VT>
struct function_stored_type<R(Args...), VT> {
    using sig = R(Args...);

    static_assert(std::is_object_v<VT>,
                  "sbo::fits_inline_storage<std::function, T>: decay_t<T> must be "
                  "an object type");
    static_assert(is_complete_v<VT>,
                  "sbo::fits_inline_storage<std::function, T>: decay_t<T> must be "
                  "a complete type");
    static_assert(std::is_copy_constructible_v<VT>,
                  "sbo::fits_inline_storage<std::function, T>: std::function "
                  "requires a copy-constructible stored type");
    static_assert(std::is_invocable_r_v<R, VT&, Args...>,
                  "sbo::fits_inline_storage<std::function, T>: stored type must "
                  "be invocable as R(Args...)");

#if defined(_LIBCPP_ABI_OPTIMIZED_FUNCTION)
    static constexpr bool value =
        std::__function::__use_small_storage<VT>::value;
#else
    static constexpr bool value = libcxx_function_abi_v1_fits<VT, sig>();
#endif
};

} // namespace detail
} // namespace sbo

#endif
