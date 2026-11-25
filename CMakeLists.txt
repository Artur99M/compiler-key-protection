cmake_minimum_required(VERSION 3.16)
project(compiler_key_protection VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# LLVM подключается через CONFIG-режим (find_package(LLVM CONFIG)).
find_package(LLVM CONFIG REQUIRED)

# LLVM_DEFINITIONS — строка с пробелами; преобразуем в список.
separate_arguments(LLVM_DEFINITIONS_LIST NATIVE_COMMAND "${LLVM_DEFINITIONS}")

include(CTest)
add_subdirectory(src)
add_subdirectory(examples)