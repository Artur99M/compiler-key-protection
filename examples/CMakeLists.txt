add_executable(build_smoke build_smoke.cpp)
add_executable(link_smoke link_smoke.cpp)

if(BUILD_TESTING)
    add_test(NAME build_smoke COMMAND build_smoke)
    add_test(NAME link_smoke COMMAND link_smoke smoke)
endif() 