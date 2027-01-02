# Compile SOURCE with the configured compiler. Succeed only when compilation
# fails. A successful compile means the negative test did not diagnose the
# ill-formed query.

if(NOT DEFINED COMPILER)
  message(FATAL_ERROR "COMPILER is required")
endif()
if(NOT DEFINED SOURCE)
  message(FATAL_ERROR "SOURCE is required")
endif()
if(NOT DEFINED INCLUDE_DIR)
  message(FATAL_ERROR "INCLUDE_DIR is required")
endif()
if(NOT DEFINED OUTPUT)
  message(FATAL_ERROR "OUTPUT is required")
endif()
if(NOT DEFINED STD)
  set(STD c++20)
endif()

set(command
    "${COMPILER}"
    -std=${STD}
    -c
    "${SOURCE}"
    -I "${INCLUDE_DIR}"
    -I "${TEST_INCLUDE_DIR}"
    -o "${OUTPUT}")

if(DEFINED EXTRA_FLAGS AND NOT EXTRA_FLAGS STREQUAL "")
  separate_arguments(extra UNIX_COMMAND "${EXTRA_FLAGS}")
  list(APPEND command ${extra})
endif()

execute_process(
  COMMAND ${command}
  RESULT_VARIABLE status
  OUTPUT_VARIABLE stdout
  ERROR_VARIABLE stderr)

if(status EQUAL 0)
  message(FATAL_ERROR
          "Expected compilation to fail, but it succeeded:\n${SOURCE}")
endif()

message(STATUS "Compilation failed as expected for ${SOURCE}")
