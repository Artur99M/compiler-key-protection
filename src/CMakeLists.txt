add_executable(key-protection main.cpp)
target_compile_definitions(key-protection PRIVATE PROJECT_VERSION_TEXT="${PROJECT_VERSION}")
