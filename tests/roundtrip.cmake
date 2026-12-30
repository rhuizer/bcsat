cmake_minimum_required(VERSION 4.0)

set(pipeline COMMAND "${EXPORT}" ${ARGS})
if(DEFINED EDIMACS2BC)
  list(APPEND pipeline COMMAND "${EDIMACS2BC}")
endif()

execute_process(
  ${pipeline}
  COMMAND "${BC2CNF}" -all
  COMMAND "${CHECKER}" all cnf "${INPUTS}" ${ROWS}
  COMMAND_ERROR_IS_FATAL ANY)
