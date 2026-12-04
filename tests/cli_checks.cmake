file(MAKE_DIRECTORY "${KG_TEMP_DIR}")
set(fixture "${KG_SOURCE_DIR}/tests/fixtures/01_secret_branch.ll")

function(check_cli expected_code expected_text)
    execute_process(
        COMMAND "${KG_ANALYZER}" ${ARGN}
        RESULT_VARIABLE status
        OUTPUT_VARIABLE output
        ERROR_VARIABLE errors
    )
    string(FIND "${output}${errors}" "${expected_text}" match)
    if(NOT status STREQUAL "${expected_code}" OR match LESS 0)
        message(FATAL_ERROR "CLI ${ARGN} returned ${status}:\n${output}${errors}")
    endif()
endfunction()

check_cli(0 "--secret-arg" --help)
check_cli(1 "Could not open file" "${KG_TEMP_DIR}/missing.ll" --function secret_cond --secret-arg 0)
check_cli(1 "Invalid secret argument" "${fixture}" --function secret_cond --secret-arg -1)
check_cli(1 "not found in module" "${fixture}" --function secret --secret-arg 0)

foreach(run IN ITEMS first second)
    set(csv "${KG_TEMP_DIR}/${run} report.csv")
    check_cli(0 "secret_branch: 1" "${fixture}" --function=secret_cond --secret-arg=0 --csv "${csv}")
    file(READ "${csv}" "${run}_csv" HEX)
endforeach()

if(NOT first_csv STREQUAL second_csv)
    message(FATAL_ERROR "Repeated analysis produced different CSV files")
endif()
file(READ "${KG_TEMP_DIR}/first report.csv" report)
if(NOT report MATCHES "finding,secret_cond,secret_branch,")
    message(FATAL_ERROR "Missing branch finding in CSV:\n${report}")
endif()

set(input_copy "${KG_TEMP_DIR}/protected.ll")
configure_file("${fixture}" "${input_copy}" COPYONLY)
check_cli(1 "CSV path points to the input file" "${input_copy}" --function secret_cond --secret-arg 0 --csv "${input_copy}")
file(SHA256 "${fixture}" expected_hash)
file(SHA256 "${input_copy}" actual_hash)
if(NOT actual_hash STREQUAL expected_hash)
    message(FATAL_ERROR "Input IR was overwritten")
endif()

check_cli(0 "secret_mask: 1" "${KG_SOURCE_DIR}/examples/masked_access.ll"
    --function read_lanes --secret-arg 0)
