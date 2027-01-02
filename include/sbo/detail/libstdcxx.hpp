#ifndef SBO_DETAIL_LIBSTDCXX_HPP
#define SBO_DETAIL_LIBSTDCXX_HPP

#include <sbo/detail/common.hpp>
#include <sbo/detail/signature.hpp>

#include <any>
#include <functional>
#include <type_traits>

namespace sbo {
namespace detail {

// libstdc++ std::any keeps the SBO predicate in a private nested alias
// any::_Internal. A standalone prototype cannot name that alias. The replica
// below restates the conditions read from the libstdc++ any header:
// nothrow-move, sizeof(_Tp) <= sizeof(_Storage), alignof(_Tp) <= alignof(_Storage).
// On the examined Itanium ABI, _Storage is a union of void* and a buffer of
// sizeof(void*) bytes, so sizeof(_Storage) == sizeof(void*).
template <class VT>
inline constexpr bool libstdcxx_any_fits_v =
    std::is_nothrow_move_constructible_v<VT> &&
    sizeof(VT) <= sizeof(void*) &&
    alignof(VT) <= alignof(void*);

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

    static constexpr bool value = libstdcxx_any_fits_v<VT>;
};

// libstdc++ std::function stores the callable locally when
// _Base_manager::_Local_storage is true. That alias is protected. The public
// pieces of the same predicate are reused here: __is_location_invariant,
// _Function_base::_M_max_size, and _Function_base::_M_max_align.
template <class VT>
inline constexpr bool libstdcxx_function_fits_v =
    std::__is_location_invariant<VT>::value &&
    sizeof(VT) <= std::_Function_base::_M_max_size &&
    alignof(VT) <= std::_Function_base::_M_max_align &&
    (std::_Function_base::_M_max_align % alignof(VT) == 0);

template <class Sig, class VT>
struct function_stored_type;

template <class R, class... Args, class VT>
struct function_stored_type<R(Args...), VT> {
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

    static constexpr bool value = libstdcxx_function_fits_v<VT>;
};

#if defined(__cpp_lib_move_only_function) || defined(__cpp_lib_copyable_function)
template <class VT>
inline constexpr bool libstdcxx_polyfunc_fits_v =
    std::__polyfunc::_Storage::_S_stored_locally<VT>();
#endif

template <class Sig, class VT, bool Copyable>
struct polyfunc_stored_type {
    static_assert(std::is_object_v<VT>,
                  "sbo::fits_inline_storage: decay_t<T> must be an object type");
    static_assert(is_complete_v<VT>,
                  "sbo::fits_inline_storage: decay_t<T> must be a complete type");
    static_assert(std::is_destructible_v<VT>,
                  "sbo::fits_inline_storage: decay_t<T> must be destructible");
    static_assert(Copyable ? std::is_copy_constructible_v<VT>
                           : std::is_move_constructible_v<VT>,
                  "sbo::fits_inline_storage: stored type does not meet the "
                  "wrapper's constructibility requirement");
    static_assert(signature<Sig>::template callable<VT>(),
                  "sbo::fits_inline_storage: stored type is not callable from "
                  "the wrapper signature");

#if defined(__cpp_lib_move_only_function) || defined(__cpp_lib_copyable_function)
    static constexpr bool value = libstdcxx_polyfunc_fits_v<VT>;
#else
    static constexpr bool value = false;
#endif
};

} // namespace detail
} // namespace sbo

#endif
