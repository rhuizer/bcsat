get_filename_component(name "${CIRCUIT}" NAME_WE)
set(cnf "${CMAKE_CURRENT_BINARY_DIR}/${name}.${MODE}.cnf")
set(scope default)
set(format cnf)
foreach(option ${OPTIONS})
  if(option STREQUAL "-all")
    set(scope all)
  elseif(option STREQUAL "-xcnf")
    set(format xcnf)
  endif()
endforeach()

execute_process(COMMAND "${BC2CNF}" ${OPTIONS} "${CIRCUIT}"
                OUTPUT_FILE "${cnf}" RESULT_VARIABLE status)
if(status STREQUAL "0")
  execute_process(COMMAND "${CHECKER}" "${scope}" "${format}"
                          "${INPUTS}" ${ROWS}
                  INPUT_FILE "${cnf}" RESULT_VARIABLE status)
endif()
file(REMOVE "${cnf}")

if(NOT status STREQUAL "0")
  message(FATAL_ERROR "${name}.bc (${MODE}) failed: ${status}")
endif()
