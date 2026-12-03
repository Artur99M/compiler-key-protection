execute_process(COMMAND "${PROGRAM}" RESULT_VARIABLE status OUTPUT_VARIABLE output)
if(NOT status STREQUAL "0" OR NOT output STREQUAL "528\n")
    message(FATAL_ERROR "${PROGRAM}: expected checksum 528, got '${output}' (exit ${status})")
endif()
