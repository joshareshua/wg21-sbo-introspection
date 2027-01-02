#include <sbo/fits_inline_storage.hpp>

#include "support/types.hpp"

#include <any>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>

namespace {

using sbo_test::Blob;
using sbo_test::CopyOnly;
using sbo_test::Large;
using sbo_test::NothrowMove;
using sbo_test::OverAligned;
using sbo_test::ThrowCopy;
using sbo_test::ThrowMove;
using sbo_test::ThrowMoveNothrowCopy;
using sbo_test::TrivialSmall;

template <class Trait>
constexpr bool trait_protocol()
{
    static_assert(std::is_same_v<typename Trait::value_type, bool>);
    static_assert(std::is_same_v<typename Trait::type, std::bool_constant<Trait::value>>);
    static_assert(std::is_base_of_v<std::integral_constant<bool, Trait::value>, Trait>);
    static_assert(Trait{}() == Trait::value);
    static_assert(static_cast<bool>(Trait{}) == Trait::value);
    return true;
}

static_assert(trait_protocol<sbo::fits_inline_storage<std::any, int>>());
static_assert(trait_protocol<sbo::fits_inline_storage<std::function<void()>, TrivialSmall>>());

static_assert(sbo::fits_inline_storage_v<std::any, int> ==
              sbo::fits_inline_storage<std::any, int>::value);

// Decay: const, reference, array, function.
static_assert(sbo::fits_inline_storage_v<std::any, const int> ==
              sbo::fits_inline_storage_v<std::any, int>);
static_assert(sbo::fits_inline_storage_v<std::any, int&> ==
              sbo::fits_inline_storage_v<std::any, int>);
static_assert(sbo::fits_inline_storage_v<std::any, int&&> ==
              sbo::fits_inline_storage_v<std::any, int>);
static_assert(sbo::fits_inline_storage_v<std::any, int[4]> ==
              sbo::fits_inline_storage_v<std::any, int*>);
static_assert(sbo::fits_inline_storage_v<std::function<int()>, decltype(sbo_test::free_function)> ==
              sbo::fits_inline_storage_v<std::function<int()>, int (*)()>);

// Nested any and in-place tags are valid stored types. The Boolean result is
// implementation-defined; well-formedness is the portable requirement.
static_assert(std::is_same_v<decltype(sbo::fits_inline_storage_v<std::any, std::any>),
                            const bool>);
static_assert(std::is_same_v<decltype(sbo::fits_inline_storage_v<std::any, std::in_place_type_t<int>>),
                            const bool>);
static_assert(sbo::fits_inline_storage_v<std::any, std::any const&> ==
              sbo::fits_inline_storage_v<std::any, std::any>);

// any and function do not share SBO requirements. These assertions record
// implementation-specific observations from the local libraries; the runtime
// tests check the two-sided guarantee independently of these Booleans.
static_assert(sbo::fits_inline_storage_v<std::any, int>);
static_assert(!sbo::fits_inline_storage_v<std::any, Large>);
static_assert(!sbo::fits_inline_storage_v<std::any, OverAligned>);
static_assert(!sbo::fits_inline_storage_v<std::any, ThrowMove>);

static_assert(sbo::fits_inline_storage_v<std::function<void()>, TrivialSmall>);
static_assert(!sbo::fits_inline_storage_v<std::function<void()>, Large>);
static_assert(!sbo::fits_inline_storage_v<std::function<void()>, OverAligned>);
static_assert(!sbo::fits_inline_storage_v<std::function<void()>, ThrowCopy>);

// libc++ ABI v1 std::function gates on nothrow copy, so a throwing-move /
// nothrow-copy callable can still be stored inline. libstdc++ requires trivial
// copyability, so the same type is stored externally. The trait must follow
// the selected library rather than a portable rule.
static_assert(std::is_same_v<decltype(sbo::fits_inline_storage_v<std::function<void()>,
                                                                ThrowMoveNothrowCopy>),
                            const bool>);
static_assert(std::is_same_v<decltype(sbo::fits_inline_storage_v<std::function<void()>, CopyOnly>),
                            const bool>);

static_assert(sbo::fits_inline_storage_v<std::function<int()>, int (*)()>);
static_assert(sbo::fits_inline_storage_v<std::any, int*>);
static_assert(std::is_same_v<decltype(sbo::fits_inline_storage_v<std::function<int(int)>, Blob<8>>),
                            const bool>);
static_assert(sbo::fits_inline_storage_v<std::any, Blob<8>[2]> ==
              sbo::fits_inline_storage_v<std::any, Blob<8>*>);
static_assert(sbo::fits_inline_storage_v<std::function<int()>, int()> ==
              sbo::fits_inline_storage_v<std::function<int()>, int (*)()>);

static_assert(sbo::fits_inline_storage_v<std::function<void()>, decltype([] {})>);
static_assert(sbo::fits_inline_storage_v<std::function<void()>, Blob<8, 8>> ||
              !sbo::fits_inline_storage_v<std::function<void()>, Blob<8, 8>>);
static_assert(!sbo::fits_inline_storage_v<std::function<void()>, Blob<8, 16>>);
static_assert(!sbo::fits_inline_storage_v<std::any, Blob<8, 16>>);

#if defined(_LIBCPP_VERSION)
static_assert(sbo::fits_inline_storage_v<std::any, Blob<24>>);
static_assert(!sbo::fits_inline_storage_v<std::any, Blob<25>>);
static_assert(sbo::fits_inline_storage_v<std::function<void()>, Blob<16>>);
static_assert(!sbo::fits_inline_storage_v<std::function<void()>, Blob<17>>);
static_assert(sbo::fits_inline_storage_v<std::function<void()>, ThrowMoveNothrowCopy>);
static_assert(!sbo::fits_inline_storage_v<std::any, std::string> ||
              sbo::fits_inline_storage_v<std::any, std::string>);
#elif defined(__GLIBCXX__)
static_assert(sbo::fits_inline_storage_v<std::any, Blob<8>>);
static_assert(!sbo::fits_inline_storage_v<std::any, Blob<9>>);
static_assert(sbo::fits_inline_storage_v<std::function<void()>, Blob<16>>);
static_assert(!sbo::fits_inline_storage_v<std::function<void()>, Blob<17>>);
static_assert(!sbo::fits_inline_storage_v<std::function<void()>, ThrowMoveNothrowCopy>);
static_assert(!sbo::fits_inline_storage_v<std::any, std::string>);
static_assert(!sbo::fits_inline_storage_v<std::any, std::any>);
#if defined(__cpp_lib_move_only_function)
static_assert(trait_protocol<sbo::fits_inline_storage<std::move_only_function<void()>, TrivialSmall>>());
static_assert(sbo::fits_inline_storage_v<std::move_only_function<void()>, Blob<24>>);
static_assert(!sbo::fits_inline_storage_v<std::move_only_function<void()>, Blob<25>>);
static_assert(sbo::fits_inline_storage_v<std::move_only_function<void()>, Blob<8, 8>>);
static_assert(!sbo::fits_inline_storage_v<std::move_only_function<void()>, Blob<8, 16>>);
static_assert(sbo::fits_inline_storage_v<std::move_only_function<void()>, ThrowCopy>);
static_assert(!sbo::fits_inline_storage_v<std::move_only_function<void()>, ThrowMove>);
static_assert(sbo::fits_inline_storage_v<std::move_only_function<void() const>, sbo_test::ConstCallable>);
static_assert(sbo::fits_inline_storage_v<std::move_only_function<void() &>, TrivialSmall>);
static_assert(sbo::fits_inline_storage_v<std::move_only_function<void() &&>, TrivialSmall>);
static_assert(sbo::fits_inline_storage_v<std::move_only_function<int() noexcept>, sbo_test::NothrowCall>);
#endif
#if defined(__cpp_lib_copyable_function)
static_assert(trait_protocol<sbo::fits_inline_storage<std::copyable_function<void()>, TrivialSmall>>());
static_assert(sbo::fits_inline_storage_v<std::copyable_function<void()>, Blob<24>>);
static_assert(!sbo::fits_inline_storage_v<std::copyable_function<void()>, Blob<25>>);
static_assert(sbo::fits_inline_storage_v<std::copyable_function<void() const>, sbo_test::ConstCallable>);
#endif
#endif

} // namespace

int main()
{
    return 0;
}
