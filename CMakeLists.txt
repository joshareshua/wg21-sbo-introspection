cmake_minimum_required(VERSION 3.20)
project(sbo_introspection LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SBO_ENABLE_SANITIZERS "Build tests with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

add_library(sbo INTERFACE)
target_include_directories(sbo INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(sbo INTERFACE cxx_std_20)

if(SBO_ENABLE_SANITIZERS)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

enable_testing()

function(sbo_add_exe name)
  add_executable(${name} ${ARGN})
  target_link_libraries(${name} PRIVATE sbo)
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
endfunction()

sbo_add_exe(compile_time_tests tests/compile_time_tests.cpp)
add_test(NAME compile_time_tests COMMAND compile_time_tests)

sbo_add_exe(storage_location_tests tests/storage_location_tests.cpp)
add_test(NAME storage_location_tests COMMAND storage_location_tests)

if(NOT SBO_ENABLE_SANITIZERS)
  sbo_add_exe(allocation_tests tests/allocation_tests.cpp)
  add_test(NAME allocation_tests COMMAND allocation_tests)
endif()

sbo_add_exe(any_example examples/any_example.cpp)
add_test(NAME any_example COMMAND any_example)

sbo_add_exe(function_example examples/function_example.cpp)
add_test(NAME function_example COMMAND function_example)

function(sbo_check_feature out_var std source_text)
  set(src ${CMAKE_CURRENT_BINARY_DIR}/feature_${out_var}.cpp)
  file(WRITE ${src} "${source_text}")
  execute_process(
    COMMAND ${CMAKE_CXX_COMPILER} -std=${std} -c ${src} -o ${CMAKE_CURRENT_BINARY_DIR}/feature_${out_var}.o
    RESULT_VARIABLE status
    OUTPUT_QUIET
    ERROR_QUIET)
  if(status EQUAL 0)
    set(${out_var} TRUE PARENT_SCOPE)
    message(STATUS "${out_var}: available with -std=${std}")
  else()
    set(${out_var} FALSE PARENT_SCOPE)
    message(STATUS "${out_var}: unavailable with -std=${std}")
  endif()
endfunction()

sbo_check_feature(SBO_HAS_MOVE_ONLY_FUNCTION c++23 "
#include <functional>
#include <version>
#if !defined(__cpp_lib_move_only_function)
#error no move_only_function
#endif
int main() { std::move_only_function<void()> f; }
")

sbo_check_feature(SBO_HAS_COPYABLE_FUNCTION c++26 "
#include <functional>
#include <version>
#if !defined(__cpp_lib_copyable_function)
#error no copyable_function
#endif
int main() { std::copyable_function<void()> f; }
")

if(SBO_HAS_MOVE_ONLY_FUNCTION OR SBO_HAS_COPYABLE_FUNCTION)
  if(SBO_HAS_COPYABLE_FUNCTION)
    set(SBO_CALLABLE_STD 26)
    set(SBO_CALLABLE_STD_FLAG c++26)
  else()
    set(SBO_CALLABLE_STD 23)
    set(SBO_CALLABLE_STD_FLAG c++23)
  endif()

  set_target_properties(compile_time_tests PROPERTIES CXX_STANDARD ${SBO_CALLABLE_STD})
  if(TARGET allocation_tests)
    set_target_properties(allocation_tests PROPERTIES CXX_STANDARD ${SBO_CALLABLE_STD})
  endif()

  sbo_add_exe(callable_wrapper_tests tests/callable_wrapper_tests.cpp)
  set_target_properties(callable_wrapper_tests PROPERTIES CXX_STANDARD ${SBO_CALLABLE_STD})
  add_test(NAME callable_wrapper_tests COMMAND callable_wrapper_tests)

  if(SBO_HAS_MOVE_ONLY_FUNCTION)
    add_test(
      NAME negative.const_signature
      COMMAND ${CMAKE_COMMAND}
        -DCOMPILER=${CMAKE_CXX_COMPILER}
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/negative/const_signature.cpp
        -DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include
        -DTEST_INCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests
        -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/negative_const_signature.o
        -DEXTRA_FLAGS=${CMAKE_CXX_FLAGS}
        -DSTD=${SBO_CALLABLE_STD_FLAG}
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/expect_compile_failure.cmake)
  endif()

  if(SBO_HAS_COPYABLE_FUNCTION)
    add_test(
      NAME negative.copyable_move_only
      COMMAND ${CMAKE_COMMAND}
        -DCOMPILER=${CMAKE_CXX_COMPILER}
        -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/negative/copyable_move_only.cpp
        -DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include
        -DTEST_INCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests
        -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/negative_copyable_move_only.o
        -DEXTRA_FLAGS=${CMAKE_CXX_FLAGS}
        -DSTD=c++26
        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/expect_compile_failure.cmake)
  endif()
endif()

option(SBO_TEST_LIBCXX_INTEGRATION
       "Compile and run tests against the patched libc++ headers" OFF)
set(SBO_LIBCXX_PATCHED_INCLUDE
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/libcxx-patched/include"
    CACHE PATH "Patched libc++ include directory")

if(SBO_TEST_LIBCXX_INTEGRATION)
  if(NOT EXISTS "${SBO_LIBCXX_PATCHED_INCLUDE}/__config_site")
    message(FATAL_ERROR
            "SBO_TEST_LIBCXX_INTEGRATION requires patched libc++ headers with __config_site")
  endif()
  add_executable(libcxx_integration_smoke tests/libcxx_integration_smoke.cpp)
  target_compile_options(libcxx_integration_smoke PRIVATE
      -nostdinc++ -isystem ${SBO_LIBCXX_PATCHED_INCLUDE} -Wall -Wextra -Wpedantic)
  target_include_directories(libcxx_integration_smoke PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/tests)
  add_test(NAME libcxx_integration_smoke COMMAND libcxx_integration_smoke)
endif()

set(SBO_NEGATIVE_TESTS
    unsupported_wrapper
    cv_qualified_wrapper
    incomplete_type
    non_copyable
    void_target
    abstract_type
    incompatible_callable
    function_move_only
    function_incomplete
    wrong_signature)

foreach(test_name IN LISTS SBO_NEGATIVE_TESTS)
  add_test(
    NAME negative.${test_name}
    COMMAND ${CMAKE_COMMAND}
      -DCOMPILER=${CMAKE_CXX_COMPILER}
      -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/tests/negative/${test_name}.cpp
      -DINCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/include
      -DTEST_INCLUDE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests
      -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/negative_${test_name}.o
      -DEXTRA_FLAGS=${CMAKE_CXX_FLAGS}
      -DSTD=c++20
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/expect_compile_failure.cmake)
endforeach()
