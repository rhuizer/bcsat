add_executable(mappings mappings.cc)
add_dependencies(mappings bc2cnf)

function(add_mapping_case mode options circuit inputs)
  add_test(NAME mappings.${circuit}.${mode}
    COMMAND "${CMAKE_COMMAND}"
      "-DBC2CNF=$<TARGET_FILE:bc2cnf>"
      "-DCHECKER=$<TARGET_FILE:mappings>"
      "-DCIRCUIT=${CMAKE_CURRENT_SOURCE_DIR}/circuits/${circuit}.bc"
      "-DMODE=${mode}"
      "-DOPTIONS=${options}"
      "-DINPUTS=${inputs}"
      "-DROWS=${ARGN}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/check.cmake")
endfunction()

function(add_mapping_test)
  add_mapping_case(default "" ${ARGV})
  add_mapping_case(all -all ${ARGV})
  add_mapping_case(nosimplify -nosimplify ${ARGV})
  add_mapping_case(nocoi -nocoi ${ARGV})
  add_mapping_case(nots -nots ${ARGV})
  add_mapping_case(polarity -polarity_cnf ${ARGV})
  add_mapping_case(all_polarity "-all;-polarity_cnf" ${ARGV})
  add_mapping_case(all_nosimplify "-all;-nosimplify" ${ARGV})
  add_mapping_case(all_permuted "-all;-permute_cnf=17" ${ARGV})
endfunction()

# Each row gives input values in the listed order. No rows means UNSAT.
add_mapping_test(constants "a b unused" 100 101)
add_mapping_test(compound "a b c d" 0001 0010 0011 0100 0101 1110)
add_mapping_test(unsatisfiable "a")
add_mapping_test(aliases "a b c d e" 00101 00110 00111 11000 11001 11010)
add_mapping_test(cone "a b c fixed unused" 00110 00111 01010 01011 10010 10011)
add_mapping_test(forward "a b c d" 0110 1001 1010 1011 1100 1101)
add_mapping_test(nested "a b c d" 0001 0010 0100 1011 1101 1110)

# Even when d alone satisfies the other use of the shared gate, its
# definition must still determine a in both directions.
add_mapping_test(shared_positive "a b c d" 0001 0011 1110 1111)
add_mapping_test(shared_negative "a b c d" 0000 0001 1100 1110)

set(parity_table "a b c d" 0001 0110 1010 1011 1100 1101)
add_mapping_test(parity ${parity_table})
add_mapping_case(xcnf -xcnf parity ${parity_table})
add_mapping_case(all_xcnf "-all;-xcnf" parity ${parity_table})
