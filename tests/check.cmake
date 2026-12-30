get_filename_component(name "${CIRCUIT}" NAME_WE)
set(cnf "${CMAKE_CURRENT_BINARY_DIR}/${name}.${MODE}.cnf")
if(MODE STREQUAL "all")
  set(options -all)
endif()

execute_process(COMMAND "${BC2CNF}" ${options} "${CIRCUIT}"
                OUTPUT_FILE "${cnf}" RESULT_VARIABLE status)
if(status STREQUAL "0")
  execute_process(COMMAND "${CHECKER}" "${MODE}" "${INPUTS}" ${ROWS}
                  INPUT_FILE "${cnf}" RESULT_VARIABLE status)
endif()
file(REMOVE "${cnf}")

if(NOT status STREQUAL "0")
  message(FATAL_ERROR "${name}.bc (${MODE}) failed: ${status}")
endif()
