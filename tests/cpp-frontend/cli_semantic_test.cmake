if(NOT DEFINED CLI OR NOT DEFINED SOURCE_FILE OR NOT DEFINED MODE OR
   NOT DEFINED EXPECT OR NOT DEFINED EXPECTED_EXIT)
    message(FATAL_ERROR "CLI, SOURCE_FILE, MODE, EXPECT, and EXPECTED_EXIT are required")
endif()

execute_process(
    COMMAND "${CLI}" "${MODE}" "${SOURCE_FILE}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors
)
set(actual "${output}${errors}")

if(NOT result EQUAL EXPECTED_EXIT)
    message(FATAL_ERROR "Expected exit ${EXPECTED_EXIT}, got ${result}\n${actual}")
endif()
if(NOT actual MATCHES "${EXPECT}")
    message(FATAL_ERROR "Output does not contain '${EXPECT}'\n${actual}")
endif()
message(STATUS "Input: ${SOURCE_FILE}; Mode: ${MODE}; Expected: ${EXPECT}; Actual: PASS")
