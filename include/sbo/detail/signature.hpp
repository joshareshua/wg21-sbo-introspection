#ifndef SBO_DETAIL_SIGNATURE_HPP
#define SBO_DETAIL_SIGNATURE_HPP

#include <type_traits>

namespace sbo {
namespace detail {

// Function-signature decomposition. A callable wrapper is parameterized by a
// function type such as R(Args...), R(Args...) const, or R(Args...) && noexcept.
// Partial specialization peels the return type, argument pack, cv, ref, and
// noexcept pieces so the trait can apply the wrapper's is-callable-from rule.

template <class Sig>
struct signature;

template <class R, class... Args>
struct signature<R(Args...)> {
    using result_type = R;
    static constexpr bool is_const = false;
    static constexpr bool is_lvalue_ref = false;
    static constexpr bool is_rvalue_ref = false;
    static constexpr bool is_noexcept = false;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_invocable_r_v<R, F&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) const> {
    using result_type = R;
    static constexpr bool is_const = true;
    static constexpr bool is_lvalue_ref = false;
    static constexpr bool is_rvalue_ref = false;
    static constexpr bool is_noexcept = false;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_invocable_r_v<R, F const&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...)&> {
    using result_type = R;
    static constexpr bool is_const = false;
    static constexpr bool is_lvalue_ref = true;
    static constexpr bool is_rvalue_ref = false;
    static constexpr bool is_noexcept = false;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_invocable_r_v<R, F&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) const&> {
    using result_type = R;
    static constexpr bool is_const = true;
    static constexpr bool is_lvalue_ref = true;
    static constexpr bool is_rvalue_ref = false;
    static constexpr bool is_noexcept = false;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_invocable_r_v<R, F const&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) &&> {
    using result_type = R;
    static constexpr bool is_const = false;
    static constexpr bool is_lvalue_ref = false;
    static constexpr bool is_rvalue_ref = true;
    static constexpr bool is_noexcept = false;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_invocable_r_v<R, F&&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) const&&> {
    using result_type = R;
    static constexpr bool is_const = true;
    static constexpr bool is_lvalue_ref = false;
    static constexpr bool is_rvalue_ref = true;
    static constexpr bool is_noexcept = false;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_invocable_r_v<R, F const&&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) noexcept> {
    using result_type = R;
    static constexpr bool is_const = false;
    static constexpr bool is_lvalue_ref = false;
    static constexpr bool is_rvalue_ref = false;
    static constexpr bool is_noexcept = true;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_nothrow_invocable_r_v<R, F&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) const noexcept> {
    using result_type = R;
    static constexpr bool is_const = true;
    static constexpr bool is_lvalue_ref = false;
    static constexpr bool is_rvalue_ref = false;
    static constexpr bool is_noexcept = true;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_nothrow_invocable_r_v<R, F const&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) & noexcept> {
    using result_type = R;
    static constexpr bool is_const = false;
    static constexpr bool is_lvalue_ref = true;
    static constexpr bool is_rvalue_ref = false;
    static constexpr bool is_noexcept = true;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_nothrow_invocable_r_v<R, F&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) const & noexcept> {
    using result_type = R;
    static constexpr bool is_const = true;
    static constexpr bool is_lvalue_ref = true;
    static constexpr bool is_rvalue_ref = false;
    static constexpr bool is_noexcept = true;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_nothrow_invocable_r_v<R, F const&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) && noexcept> {
    using result_type = R;
    static constexpr bool is_const = false;
    static constexpr bool is_lvalue_ref = false;
    static constexpr bool is_rvalue_ref = true;
    static constexpr bool is_noexcept = true;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_nothrow_invocable_r_v<R, F&&, Args...>;
    }
};

template <class R, class... Args>
struct signature<R(Args...) const && noexcept> {
    using result_type = R;
    static constexpr bool is_const = true;
    static constexpr bool is_lvalue_ref = false;
    static constexpr bool is_rvalue_ref = true;
    static constexpr bool is_noexcept = true;

    template <class F>
    static constexpr bool callable()
    {
        return std::is_nothrow_invocable_r_v<R, F const&&, Args...>;
    }
};

} // namespace detail
} // namespace sbo

#endif
