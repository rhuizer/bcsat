cmake_minimum_required(VERSION 4.0)

function(reject name gates)
  file(WRITE structure.edi "p noncnf 3\n${gates}\n")
  file(WRITE structure.bc "unchanged")
  execute_process(COMMAND "${EDIMACS2BC}" structure.edi structure.bc
    RESULT_VARIABLE status ERROR_VARIABLE error)
  file(READ structure.bc output)
  file(REMOVE structure.edi structure.bc)
  if(NOT status STREQUAL "1" OR NOT error OR NOT output STREQUAL "unchanged")
    message(SEND_ERROR
      "${name}: status ${status}, error: ${error}, got: ${output}")
  endif()
endfunction()

reject(undefined "2 -1 1 0")
reject(input_range "3 -1 3 -4 0")
reject(output_range "2 -1 4 0\n2 -1 3 0")
reject(duplicate "2 -1 3 0\n1 -1 -3 0")
reject(self "3 -1 3 -3 0")
reject(cycle "3 -1 3 1 0\n3 -1 -1 2 0\n3 -1 2 3 0")
reject(disconnected "2 -1 3 0\n3 -1 1 2 0\n3 -1 2 1 0")

# Forward references, signed outputs and repeated operands are legal.
file(WRITE structure.edi "p noncnf 3\n4 -1 3 2 2 0\n3 -1 -2 1 0\n")
execute_process(
  COMMAND "${EDIMACS2BC}" structure.edi
  COMMAND "${BC2CNF}" -all
  COMMAND "${CHECKER}" all cnf "g1" 1
  RESULTS_VARIABLE results)
file(REMOVE structure.edi)
if(NOT results STREQUAL "0;0;0")
  message(FATAL_ERROR "Forward reference failed: ${results}")
endif()
