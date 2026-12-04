# Библиотека ядра анализа: загрузка, распространение меток, отчёт.
add_library(keyguard_core
    analysis/Cleanup.cpp
    analysis/Analysis.cpp
    analysis/AnalysisResult.cpp
    cli/Cli.cpp
    compiler/CompilerSupport.cpp
    reporting/Reporting.cpp
)
target_include_directories(keyguard_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(keyguard_core PRIVATE ${LLVM_DEFINITIONS_LIST})
target_include_directories(keyguard_core PUBLIC ${LLVM_INCLUDE_DIRS})
target_link_libraries(keyguard_core PRIVATE LLVMAnalysis LLVMCore LLVMSupport LLVMIRReader LLVMAsmParser LLVMBitReader)
target_compile_options(keyguard_core PRIVATE ${LLVM_COMPILE_FLAGS})

# Исполняемая утилита keyguard-analyze.
add_executable(keyguard-analyze main.cpp)
target_link_libraries(keyguard-analyze PRIVATE keyguard_core ${LLVM_LIBRARIES})
target_compile_definitions(keyguard-analyze PRIVATE ${LLVM_DEFINITIONS_LIST})
target_include_directories(keyguard-analyze PRIVATE ${LLVM_INCLUDE_DIRS})
target_compile_options(keyguard-analyze PRIVATE ${LLVM_COMPILE_FLAGS})

if(BUILD_TESTING)
  enable_testing()

  # Проверки CLI не зависят от GoogleTest и работают на всех платформах.
  add_test(NAME cli-checks
      COMMAND ${CMAKE_COMMAND}
          "-DKG_ANALYZER=$<TARGET_FILE:keyguard-analyze>"
          "-DKG_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
          "-DKG_TEMP_DIR=${CMAKE_BINARY_DIR}/cli-checks"
          -P "${CMAKE_SOURCE_DIR}/tests/cli_checks.cmake")

  # Тесты (GoogleTest) включаются опцией BUILD_TESTING.
  find_package(GTest QUIET)
  if(GTest_FOUND)
    add_executable(test-analysis ../tests/test_analysis.cpp)
    target_compile_definitions(test-analysis PRIVATE ${LLVM_DEFINITIONS_LIST})
    target_include_directories(test-analysis PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${LLVM_INCLUDE_DIRS})
    target_link_libraries(test-analysis PRIVATE
        keyguard_core GTest::GTest GTest::Main)
    include(GoogleTest)
    gtest_discover_tests(test-analysis
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        NO_PRETTY_VALUES)

    add_executable(test-reporting ../tests/test_reporting.cpp)
    target_compile_definitions(test-reporting PRIVATE ${LLVM_DEFINITIONS_LIST})
    target_include_directories(test-reporting PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR} ${LLVM_INCLUDE_DIRS})
    target_link_libraries(test-reporting PRIVATE
        keyguard_core GTest::GTest GTest::Main)
    add_test(NAME test-reporting COMMAND test-reporting)
    set_tests_properties(test-reporting PROPERTIES
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

    # AppleClang ищет в /usr/local/include раньше путей импортированных целей.
    # Отложим этот путь, чтобы заголовки GTest соответствовали выбранной библиотеке.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang" AND EXISTS "/usr/local/include/gtest/gtest.h")
      foreach(test_target IN ITEMS test-analysis test-reporting)
        target_compile_options(${test_target} PRIVATE "SHELL:-idirafter /usr/local/include")
      endforeach()
    endif()
  else()
    message(STATUS "GTest not found - unit tests will not be built.")
  endif()
endif()
