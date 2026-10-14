# Runs the minilab CLI with INPUT piped to stdin and fails unless its output
# matches EXPECTED exactly. Usage:
#   cmake -DCLI=<exe> -DINPUT=<file.m> -DEXPECTED=<file.out> -P run_cli_test.cmake
execute_process(
  COMMAND "${CLI}"
  INPUT_FILE "${INPUT}"
  OUTPUT_VARIABLE actual
  RESULT_VARIABLE exit_code
)
file(READ "${EXPECTED}" expected)
if(NOT exit_code EQUAL 0)
  message(FATAL_ERROR "CLI exited with code ${exit_code}")
endif()
if(NOT actual STREQUAL expected)
  message(FATAL_ERROR "CLI output differs.\n--- expected ---\n${expected}--- actual ---\n${actual}")
endif()
