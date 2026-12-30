cmake_minimum_required(VERSION 4.0)

set(scope default)
if("-all" IN_LIST OPTIONS)
  set(scope all)
endif()

set(format cnf)
if("-xcnf" IN_LIST OPTIONS)
  set(format xcnf)
endif()

execute_process(
  COMMAND "${BC2CNF}" ${OPTIONS} "${CIRCUIT}"
  COMMAND "${CHECKER}" "${scope}" "${format}" "${INPUTS}" ${ROWS}
  COMMAND_ERROR_IS_FATAL ANY)
