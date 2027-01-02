#include <sbo/fits_inline_storage.hpp>

#include "support/location.hpp"
#include "support/types.hpp"

#include <any>
#include <functional>
#include <iostream>
#include <string>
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

template <class T>
bool any_target_inside(std::any& wrapper)
{
    T* object = std::any_cast<T>(&wrapper);
    return sbo_test::address_in_object(&wrapper, sizeof(wrapper), object, sizeof(T));
}

template <class Wrapper, class T>
bool function_target_inside(Wrapper& wrapper)
{
    T* object = wrapper.template target<T>();
    return sbo_test::address_in_object(&wrapper, sizeof(wrapper), object, sizeof(T));
}

template <class T>
void check_any(std::any& wrapper, char const* operation)
{
    bool const predicted = sbo::fits_inline_storage_v<std::any, T>;
    bool const inside = any_target_inside<T>(wrapper);
    if (predicted != inside) {
        std::cerr << "FAIL: std::any " << operation << " predicted "
                  << (predicted ? "inline" : "external") << ", observed "
                  << (inside ? "inline" : "external") << '\n';
        ++g_failures;
    }
}

template <class T>
void check_function(std::function<void()>& wrapper, char const* operation)
{
    bool const predicted = sbo::fits_inline_storage_v<std::function<void()>, T>;
    bool const inside = function_target_inside<std::function<void()>, T>(wrapper);
    if (predicted != inside) {
        std::cerr << "FAIL: std::function " << operation << " predicted "
                  << (predicted ? "inline" : "external") << ", observed "
                  << (inside ? "inline" : "external") << '\n';
        ++g_failures;
    }
}

template <class T>
void exercise_any(T const& sample, char const* name)
{
    std::any forwarded{sample};
    check_any<T>(forwarded, name);

    std::any copied{forwarded};
    check_any<T>(copied, "copy construction");

    std::any moved{std::move(copied)};
    check_any<T>(moved, "move construction");

    std::any assigned;
    assigned = forwarded;
    check_any<T>(assigned, "copy assignment");

    std::any move_assigned;
    move_assigned = std::move(assigned);
    check_any<T>(move_assigned, "move assignment");

    std::any value_assigned;
    value_assigned = sample;
    check_any<T>(value_assigned, "assignment from value");

    std::any in_place{std::in_place_type<T>, sample};
    check_any<T>(in_place, "in-place construction");

    std::any emplaced;
    emplaced.emplace<T>(sample);
    check_any<T>(emplaced, "emplace");

    std::any swapped_a{sample};
    std::any swapped_b;
    swapped_a.swap(swapped_b);
    check_any<T>(swapped_b, "swap");
}

template <class T>
void exercise_function(T const& sample, char const* name)
{
    std::function<void()> forwarded{sample};
    check_function<T>(forwarded, name);

    std::function<void()> copied{forwarded};
    check_function<T>(copied, "copy construction");

    std::function<void()> moved{std::move(copied)};
    check_function<T>(moved, "move construction");

    std::function<void()> assigned;
    assigned = forwarded;
    check_function<T>(assigned, "copy assignment");

    std::function<void()> move_assigned;
    move_assigned = std::move(assigned);
    check_function<T>(move_assigned, "move assignment");

    std::function<void()> value_assigned;
    value_assigned = sample;
    check_function<T>(value_assigned, "assignment from value");

    std::function<void()> swapped_a{sample};
    std::function<void()> swapped_b;
    swapped_a.swap(swapped_b);
    check_function<T>(swapped_b, "swap");
}

} // namespace

int main()
{
    using namespace sbo_test;

    TrivialSmall trivial{1};
    Large large{};
    OverAligned over{1};
    NothrowMove nothrow_move{1};
    ThrowMove throw_move{1};
    ThrowCopy throw_copy{1};
    CopyOnly copy_only{1};
    NonTrivial non_trivial{1};
    int integer = 42;
    Blob<8> blob8{};
    Blob<16> blob16{};
    Blob<17> blob17{};

    exercise_any(trivial, "TrivialSmall");
    exercise_any(large, "Large");
    exercise_any(over, "OverAligned");
    exercise_any(nothrow_move, "NothrowMove");
    exercise_any(throw_move, "ThrowMove");
    exercise_any(throw_copy, "ThrowCopy");
    exercise_any(non_trivial, "NonTrivial");
    exercise_any(integer, "int");
    exercise_any(blob8, "Blob<8>");
    exercise_any(Blob<24>{}, "Blob<24>");
    exercise_any(Blob<25>{}, "Blob<25>");
    exercise_any(Blob<8, 8>{}, "Blob<8,8>");
    exercise_any(ThrowMoveNothrowCopy{1}, "ThrowMoveNothrowCopy");
    {
        std::any copy_only_any{copy_only};
        check_any<CopyOnly>(copy_only_any, "CopyOnly");
    }

    exercise_function(trivial, "TrivialSmall");
    exercise_function(large, "Large");
    exercise_function(over, "OverAligned");
    exercise_function(nothrow_move, "NothrowMove");
    exercise_function(throw_move, "ThrowMove");
    exercise_function(throw_copy, "ThrowCopy");
    exercise_function(ThrowMoveNothrowCopy{1}, "ThrowMoveNothrowCopy");
    exercise_function(non_trivial, "NonTrivial");
    // CopyOnly is a valid stored-type query: std::function requires copy
    // constructibility. Apple libc++ 19's function constructor takes the
    // callable by value and then moves it, so a deleted move makes that
    // construction ill-formed. That is constructibility, not SBO. The
    // compile-time tests still query CopyOnly.
    (void)copy_only;
    exercise_function(blob8, "Blob<8>");
    exercise_function(blob16, "Blob<16>");
    exercise_function(blob17, "Blob<17>");

    auto lambda = [x = 1] {
        (void)x;
    };
    exercise_function(lambda, "capturing lambda");
    auto noncapturing = [] {};
    exercise_function(noncapturing, "noncapturing lambda");
    auto fnptr = +[] {};
    exercise_function(fnptr, "function pointer");
    exercise_function(Blob<8, 8>{}, "Blob<8,8>");
    exercise_function(Blob<8, 16>{}, "Blob<8,16>");

    TrivialSmall target{3};
    exercise_function(std::ref(target), "reference_wrapper");

    std::string payload(64, 'x');
    std::any string_any{payload};
    check_any<std::string>(string_any, "std::string object location");
    expect(std::any_cast<std::string>(string_any) == payload,
           "std::string payload remains intact");

    std::any inner{7};
    std::any nested{std::in_place_type<std::any>, inner};
    check_any<std::any>(nested, "nested std::any in-place");

    std::any tag{std::in_place_type<std::in_place_type_t<int>>,
                 std::in_place_type<int>};
    check_any<std::in_place_type_t<int>>(tag, "in_place_type_t in-place");

    if (g_failures != 0) {
        std::cerr << g_failures << " storage-location check(s) failed\n";
        return 1;
    }
    std::cout << "storage_location_tests: all checks matched the trait\n";
    return 0;
}
