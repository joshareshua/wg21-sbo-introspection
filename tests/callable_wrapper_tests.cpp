#include <sbo/fits_inline_storage.hpp>

#include "support/location.hpp"
#include "support/types.hpp"

#include <functional>
#include <iostream>
#include <type_traits>
#include <utility>

namespace {

int g_failures = 0;

void expect(bool condition, char const* message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++g_failures;
    }
}

template <class Wrapper, class Probe>
void check_probe(Wrapper& wrapper, char const* operation)
{
    bool const predicted = sbo::fits_inline_storage_v<Wrapper, Probe>;
    bool const inside = sbo_test::address_in_object(
        &wrapper, sizeof(wrapper), Probe::last_address, sizeof(Probe));
    if (predicted != inside) {
        std::cerr << "FAIL: " << operation << " predicted "
                  << (predicted ? "inline" : "external") << ", observed "
                  << (inside ? "inline" : "external") << '\n';
        ++g_failures;
    }
}

} // namespace

int main()
{
    using namespace sbo_test;

#if defined(__cpp_lib_move_only_function)
    static_assert(sbo::fits_inline_storage_v<std::move_only_function<void()>, TrivialSmall>);
    static_assert(!sbo::fits_inline_storage_v<std::move_only_function<void()>, Large>);
    static_assert(sbo::fits_inline_storage_v<std::move_only_function<void()>, MoveOnly>);
    static_assert(sbo::fits_inline_storage_v<std::move_only_function<void() const>, ConstCallable>);
    static_assert(sbo::fits_inline_storage_v<std::move_only_function<int() noexcept>, NothrowCall>);
    static_assert(sbo::fits_inline_storage_v<std::move_only_function<void() &>, TrivialSmall>);
    static_assert(sbo::detail::signature<void() const>::callable<ConstCallable>());
    static_assert(!sbo::detail::signature<void() const>::callable<MutableOnly>());
    static_assert(sbo::detail::signature<int() noexcept>::callable<NothrowCall>());
    static_assert(!sbo::detail::signature<int() noexcept>::callable<ThrowingCall>());

    {
        std::move_only_function<void()> f{MoveOnly{1}};
        // move_only_function has no target(). LocationProbe records the address
        // of the most recently constructed stored object.
        std::move_only_function<void()> probe{LocationProbe{1}};
        check_probe<std::move_only_function<void()>, LocationProbe>(
            probe, "move_only_function forwarding");

        std::move_only_function<void()> moved{std::move(probe)};
        check_probe<std::move_only_function<void()>, LocationProbe>(
            moved, "move_only_function move construction");

        std::move_only_function<void()> assigned;
        assigned = std::move(moved);
        check_probe<std::move_only_function<void()>, LocationProbe>(
            assigned, "move_only_function move assignment");

        std::move_only_function<void()> in_place{std::in_place_type<LocationProbe>, 2};
        check_probe<std::move_only_function<void()>, LocationProbe>(
            in_place, "move_only_function in-place");

        // GCC 16.1 libstdc++ provides in_place constructors for
        // move_only_function and does not provide emplace.
        std::move_only_function<void()> in_place_again{
            std::in_place_type<LocationProbe>, 3};
        check_probe<std::move_only_function<void()>, LocationProbe>(
            in_place_again, "move_only_function second in-place");

        std::move_only_function<void()> swapped{LocationProbe{4}};
        std::move_only_function<void()> other;
        swapped.swap(other);
        check_probe<std::move_only_function<void()>, LocationProbe>(
            other, "move_only_function swap");

        std::move_only_function<void()> large{LargeLocationProbe{1}};
        check_probe<std::move_only_function<void()>, LargeLocationProbe>(
            large, "move_only_function large forwarding");

        std::move_only_function<void() const> const_qualified{LocationProbe{5}};
        check_probe<std::move_only_function<void() const>, LocationProbe>(
            const_qualified, "move_only_function const signature");

        std::move_only_function<void() &> lvalue_qualified{LocationProbe{6}};
        check_probe<std::move_only_function<void() &>, LocationProbe>(
            lvalue_qualified, "move_only_function lvalue signature");

        std::move_only_function<void() &&> rvalue_qualified{LocationProbe{7}};
        check_probe<std::move_only_function<void() &&>, LocationProbe>(
            rvalue_qualified, "move_only_function rvalue signature");

        std::move_only_function<void() noexcept> noexcept_qualified{
            NothrowLocationProbe{8}};
        check_probe<std::move_only_function<void() noexcept>, NothrowLocationProbe>(
            noexcept_qualified, "move_only_function noexcept signature");

        expect(static_cast<bool>(f), "move_only_function stored MoveOnly");
        expect(!sbo::fits_inline_storage_v<std::move_only_function<void()>, LargeLocationProbe>,
               "LargeLocationProbe is external on libstdc++");
    }
#else
    std::cout << "callable_wrapper_tests: move_only_function unavailable\n";
#endif

#if defined(__cpp_lib_copyable_function)
    static_assert(sbo::fits_inline_storage_v<std::copyable_function<void()>, TrivialSmall>);
    static_assert(!sbo::fits_inline_storage_v<std::copyable_function<void()>, Large>);
    static_assert(sbo::fits_inline_storage_v<std::copyable_function<void() const>, ConstCallable>);

    std::copyable_function<void()> copied_src{LocationProbe{5}};
    check_probe<std::copyable_function<void()>, LocationProbe>(
        copied_src, "copyable_function forwarding");
    std::copyable_function<void()> copied{copied_src};
    check_probe<std::copyable_function<void()>, LocationProbe>(
        copied, "copyable_function copy construction");

    std::copyable_function<void()> moved{std::move(copied)};
    check_probe<std::copyable_function<void()>, LocationProbe>(
        moved, "copyable_function move construction");

    std::copyable_function<void()> assigned;
    assigned = copied_src;
    check_probe<std::copyable_function<void()>, LocationProbe>(
        assigned, "copyable_function copy assignment");

    std::copyable_function<void()> move_assigned;
    move_assigned = std::move(assigned);
    check_probe<std::copyable_function<void()>, LocationProbe>(
        move_assigned, "copyable_function move assignment");

    std::copyable_function<void()> in_place{std::in_place_type<LocationProbe>, 9};
    check_probe<std::copyable_function<void()>, LocationProbe>(
        in_place, "copyable_function in-place");

    std::copyable_function<void()> swapped{LocationProbe{10}};
    std::copyable_function<void()> other;
    swapped.swap(other);
    check_probe<std::copyable_function<void()>, LocationProbe>(
        other, "copyable_function swap");

    std::copyable_function<void()> large{LargeLocationProbe{2}};
    check_probe<std::copyable_function<void()>, LargeLocationProbe>(
        large, "copyable_function large forwarding");

    std::copyable_function<void() const> const_qualified{LocationProbe{11}};
    check_probe<std::copyable_function<void() const>, LocationProbe>(
        const_qualified, "copyable_function const signature");
#endif

    if (g_failures != 0) {
        std::cerr << g_failures << " callable-wrapper check(s) failed\n";
        return 1;
    }
    std::cout << "callable_wrapper_tests: completed\n";
    return 0;
}
