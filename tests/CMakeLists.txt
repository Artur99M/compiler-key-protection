foreach(example IN ITEMS memset_example volatile_example control_example explicit_example)
    if(TARGET ${example})
        add_test(NAME ${example}_checksum
            COMMAND ${CMAKE_COMMAND} "-DPROGRAM=$<TARGET_FILE:${example}>"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/check_checksum.cmake")
    endif()
endforeach()
