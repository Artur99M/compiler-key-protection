cmake_minimum_required(VERSION 3.16)
project(compiler_key_protection VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(LLVM CONFIG QUIET)
if(NOT LLVM_FOUND)
    # Homebrew устанавливает LLVM отдельно от стандартных путей CMake.
    if(APPLE AND NOT CMAKE_CROSSCOMPILING)
        find_program(HOMEBREW_EXECUTABLE NAMES brew)
        if(HOMEBREW_EXECUTABLE)
            execute_process(
                COMMAND "${HOMEBREW_EXECUTABLE}" --prefix llvm
                RESULT_VARIABLE llvm_prefix_status
                OUTPUT_VARIABLE homebrew_llvm_prefix
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
            if(NOT llvm_prefix_status STREQUAL "0")
                unset(homebrew_llvm_prefix)
            endif()
        endif()
    endif()
    find_package(LLVM CONFIG REQUIRED HINTS ${homebrew_llvm_prefix})
endif()

# LLVM_DEFINITIONS — строка с пробелами; преобразуем в список.
separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND "${LLVM_DEFINITIONS}")

include(CTest)
add_subdirectory(src)
add_subdirectory(examples)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
