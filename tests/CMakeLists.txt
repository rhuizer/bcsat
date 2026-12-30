add_executable(mappings mappings.cc)
add_dependencies(mappings bc2cnf)

function(add_mapping_test circuit inputs)
  foreach(mode default all)
    add_test(NAME mappings.${circuit}.${mode}
      COMMAND "${CMAKE_COMMAND}"
        "-DBC2CNF=$<TARGET_FILE:bc2cnf>"
        "-DCHECKER=$<TARGET_FILE:mappings>"
        "-DCIRCUIT=${CMAKE_CURRENT_SOURCE_DIR}/circuits/${circuit}.bc"
        "-DMODE=${mode}"
        "-DINPUTS=${inputs}"
        "-DROWS=${ARGN}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/check.cmake")
  endforeach()
endfunction()

# Each row gives input values in the listed order. No rows means UNSAT.
add_mapping_test(constants "a b unused" 100 101)
add_mapping_test(compound "a b c d" 0001 0010 0011 0100 0101 1110)
add_mapping_test(unsatisfiable "a")
