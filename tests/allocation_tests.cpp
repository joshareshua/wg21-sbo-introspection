#include <sbo/fits_inline_storage.hpp>

#include "support/types.hpp"

#include <any>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <new>
#include <utility>
#include <version>

namespace {

std::size_t g_allocs = 0;
bool g_count = false;
int g_failures = 0;

void expect(bool condition, char const* message)
{
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++g_failures;
    }
}

struct CountGuard {
    CountGuard()
    {
        g_allocs = 0;
        g_count = true;
    }
    ~CountGuard() { g_count = false; }
};

} // namespace

void* operator new(std::size_t size)
{
    if (g_count) {
        ++g_allocs;
    }
    if (void* p = std::malloc(size == 0 ? 1 : size)) {
        return p;
    }
    throw std::bad_alloc();
}

void operator delete(void* p) noexcept
{
    std::free(p);
}

void operator delete(void* p, std::size_t) noexcept
{
    std::free(p);
}

void* operator new[](std::size_t size)
{
    return ::operator new(size);
}

void operator delete[](void* p) noexcept
{
    ::operator delete(p);
}

void operator delete[](void* p, std::size_t) noexcept
{
    ::operator delete(p);
}

int main()
{
    using namespace sbo_test;

    {
        CountGuard guard;
        std::any small{TrivialSmall{1}};
        std::size_t const wrapper_allocs = g_allocs;
        if (sbo::fits_inline_storage_v<std::any, TrivialSmall>) {
            expect(wrapper_allocs == 0,
                   "inline std::any of a non-allocating type performed a wrapper allocation");
        } else {
            expect(wrapper_allocs >= 1,
                   "external std::any of a non-allocating type performed no allocation");
        }
    }

    {
        CountGuard guard;
        std::any owned{OwnsHeap{}};
        std::size_t const total = g_allocs;
        expect(total >= 1, "OwnsHeap construction should allocate its payload");
        if (sbo::fits_inline_storage_v<std::any, OwnsHeap>) {
            expect(total == 1,
                   "inline OwnsHeap should allocate only the target-owned payload");
        }
    }

    {
        CountGuard guard;
        std::function<void()> small{TrivialSmall{1}};
        std::size_t const wrapper_allocs = g_allocs;
        if (sbo::fits_inline_storage_v<std::function<void()>, TrivialSmall>) {
            expect(wrapper_allocs == 0,
                   "inline std::function of a non-allocating type performed a wrapper allocation");
        } else {
            expect(wrapper_allocs >= 1,
                   "external std::function of a non-allocating type performed no allocation");
        }
    }

    {
        CountGuard guard;
        std::function<void()> large{Large{}};
        expect(!sbo::fits_inline_storage_v<std::function<void()>, Large>,
               "Large is expected to be external on the tested libraries");
        expect(g_allocs >= 1, "external Large callable should allocate");
    }

    {
        CountGuard guard;
        std::function<void()> owned{OwnsHeap{}};
        std::size_t const total = g_allocs;
        expect(total >= 1, "OwnsHeap construction should allocate its payload");
        if (sbo::fits_inline_storage_v<std::function<void()>, OwnsHeap>) {
            expect(total == 1,
                   "inline OwnsHeap callable should allocate only the target-owned payload");
        }
    }

#if defined(__cpp_lib_move_only_function)
    {
        CountGuard guard;
        std::move_only_function<void()> small{TrivialSmall{1}};
        std::size_t const wrapper_allocs = g_allocs;
        if (sbo::fits_inline_storage_v<std::move_only_function<void()>, TrivialSmall>) {
            expect(wrapper_allocs == 0,
                   "inline move_only_function of a non-allocating type performed a wrapper allocation");
        } else {
            expect(wrapper_allocs >= 1,
                   "external move_only_function of a non-allocating type performed no allocation");
        }
    }
    {
        CountGuard guard;
        std::move_only_function<void()> large{Large{}};
        expect(!sbo::fits_inline_storage_v<std::move_only_function<void()>, Large>,
               "Large is expected to be external on the tested libstdc++");
        expect(g_allocs >= 1, "external Large move_only_function target should allocate");
    }
#endif

#if defined(__cpp_lib_copyable_function)
    {
        CountGuard guard;
        std::copyable_function<void()> small{TrivialSmall{1}};
        std::size_t const wrapper_allocs = g_allocs;
        if (sbo::fits_inline_storage_v<std::copyable_function<void()>, TrivialSmall>) {
            expect(wrapper_allocs == 0,
                   "inline copyable_function of a non-allocating type performed a wrapper allocation");
        } else {
            expect(wrapper_allocs >= 1,
                   "external copyable_function of a non-allocating type performed no allocation");
        }
    }
#endif

    if (g_failures != 0) {
        std::cerr << g_failures << " allocation check(s) failed\n";
        return 1;
    }
    std::cout << "allocation_tests: wrapper allocations matched the trait; "
                 "target-owned allocations were counted separately\n";
    return 0;
}
