foreach(example IN ITEMS memset_example volatile_example control_example explicit_example)
    if(TARGET ${example})
        add_test(NAME ${example}_checksum
            COMMAND ${CMAKE_COMMAND} "-DPROGRAM=$<TARGET_FILE:${example}>"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/check_checksum.cmake")
    endif()
endforeach()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_program(KG_CLANG NAMES clang HINTS "${LLVM_TOOLS_BINARY_DIR}" NO_DEFAULT_PATH)
add_test(NAME compare-ir
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/test_compare_ir.py"
            "$<TARGET_FILE:keyguard-analyze>" "${KG_CLANG}")

if(KG_CLANG)
    foreach(level IN ITEMS O0 O3)
        add_test(NAME cleanup-check-${level}
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check_cleanup_exit.py"
                    "${KG_CLANG}" "$<TARGET_FILE:keyguard-analyze>"
                    "${PROJECT_SOURCE_DIR}/examples/cleanup_comparison.c" ${level})
    endforeach()
endif()
