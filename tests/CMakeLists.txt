add_executable(mappings mappings.cc)
add_dependencies(mappings bc2cnf)

function(add_mapping_case mode options circuit inputs)
  cmake_path(GET circuit FILENAME name)
  cmake_path(ABSOLUTE_PATH circuit
    BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/circuits")
  add_test(NAME mappings.${name}.${mode}
    COMMAND "${CMAKE_COMMAND}"
      "-DBC2CNF=$<TARGET_FILE:bc2cnf>"
      "-DCHECKER=$<TARGET_FILE:mappings>"
      "-DCIRCUIT=${circuit}.bc"
      "-DOPTIONS=${options}"
      "-DINPUTS=${inputs}"
      "-DROWS=${ARGN}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/check.cmake")
endfunction()

function(add_mapping_test circuit inputs)
  cmake_parse_arguments(PARSE_ARGV 2 test "XCNF" "" "")
  set(args "${circuit}" "${inputs}" ${test_UNPARSED_ARGUMENTS})
  add_mapping_case(default "" ${args})
  add_mapping_case(all -all ${args})
  add_mapping_case(nosimplify -nosimplify ${args})
  add_mapping_case(nocoi -nocoi ${args})
  add_mapping_case(nots -nots ${args})
  add_mapping_case(polarity -polarity_cnf ${args})
  add_mapping_case(all_polarity "-all;-polarity_cnf" ${args})
  add_mapping_case(all_nosimplify "-all;-nosimplify" ${args})
  add_mapping_case(all_permuted "-all;-permute_cnf=17" ${args})
  if(test_XCNF)
    add_mapping_case(xcnf -xcnf ${args})
    add_mapping_case(all_xcnf "-all;-xcnf" ${args})
  endif()
endfunction()

# Each row gives input values in the listed order. No rows means UNSAT.
add_mapping_test(constants "a b unused" 100 101)
add_mapping_test(quoted [["foo <-> bar" foo]] 00 01 11)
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

# Both orders of complement cancellation make d false. Its mark on x
# must not count towards the separate constraint on y and !y.
add_mapping_test(cardinality_marks "x y" 11)
add_mapping_test(cardinality_marks_reversed "x y" 11)

# Folding ITE(v,F,T) exposes a double negation until the next pass.
add_mapping_test(cardinality_nested_marks "a b c x" 0101)
add_mapping_test(cardinality_nested_one "x" 0)
add_mapping_test(cardinality_nested_two "x" 1)
add_mapping_test(cardinality_nested_unsat "x")

add_mapping_test(parity "a b c d" 0001 0110 1010 1011 1100 1101 XCNF)

include(operators.cmake)

add_executable(parity_absorption parity_absorption.cc)
target_link_libraries(parity_absorption PRIVATE bcsat)
add_test(NAME simplify.parity_absorption COMMAND parity_absorption)

add_executable(test_export export.cc)
target_link_libraries(test_export PRIVATE bcsat)
add_dependencies(test_export mappings edimacs2bc)
add_test(NAME consistency.forced COMMAND test_export check)

function(add_export_test name inputs)
  cmake_parse_arguments(PARSE_ARGV 2 test "" "ACTION" "")
  set(args)
  if(NOT name STREQUAL forced)
    set(args "${CMAKE_CURRENT_SOURCE_DIR}/circuits/${name}.bc" ${test_ACTION})
  endif()
  foreach(format IN ITEMS bc edimacs)
    set(decode)
    if(format STREQUAL edimacs)
      set(decode "-DEDIMACS2BC=$<TARGET_FILE:edimacs2bc>")
    endif()
    add_test(NAME export.${name}.${format}
      COMMAND "${CMAKE_COMMAND}"
        "-DEXPORT=$<TARGET_FILE:test_export>"
        "-DARGS=${format};${args}" ${decode}
        "-DINPUTS=${inputs}" "-DROWS=${test_UNPARSED_ARGUMENTS}"
        "-DBC2CNF=$<TARGET_FILE:bc2cnf>"
        "-DCHECKER=$<TARGET_FILE:mappings>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/roundtrip.cmake")
  endforeach()
endfunction()

add_export_test(forced "")
add_export_test(simplify_conflict "" ACTION conflict)
add_export_test(share_conflict "" ACTION share)
add_export_test(normalize_conflict "" ACTION normalize)
add_export_test(unsatisfiable "")
add_export_test(assign_conflict "")
add_export_test(assign_false "g1" 0)
add_export_test(assign_true "g1" 1 ACTION mir)

add_executable(empty_print empty_print.cc)
target_link_libraries(empty_print PRIVATE bcsat)
add_test(NAME export.empty.bc COMMAND empty_print)

add_executable(coi_handles coi_handles.cc)
target_link_libraries(coi_handles PRIVATE bcsat)
add_test(NAME coi.handles COMMAND coi_handles)

add_executable(downward_bcp downward_bcp.cc)
target_link_libraries(downward_bcp PRIVATE bcsat)
add_test(NAME simplify.downward_bcp COMMAND downward_bcp)

add_executable(input_identity input_identity.cc)
target_link_libraries(input_identity PRIVATE bcsat)
add_test(NAME simplify.input_identity COMMAND input_identity)

add_executable(unary_equiv unary_equiv.cc)
target_link_libraries(unary_equiv PRIVATE bcsat)
add_test(NAME consistency.unary_equiv COMMAND unary_equiv)

add_executable(parity_consistency parity_consistency.cc)
target_link_libraries(parity_consistency PRIVATE bcsat)
add_test(NAME consistency.parity COMMAND parity_consistency)

add_executable(operand_consistency operand_consistency.cc)
target_link_libraries(operand_consistency PRIVATE bcsat)
add_test(NAME consistency.operands COMMAND operand_consistency)

add_executable(justification justification.cc)
target_link_libraries(justification PRIVATE bcsat)
add_test(NAME consistency.justification COMMAND justification)

add_executable(ref_polarity ref_polarity.cc)
target_link_libraries(ref_polarity PRIVATE bcsat)
add_test(NAME polarity.ref COMMAND ref_polarity)

add_executable(polarity_clauses polarity_clauses.cc)
target_link_libraries(polarity_clauses PRIVATE bcsat)
add_test(NAME polarity.clauses COMMAND polarity_clauses)

add_test(NAME edimacs.structure
  COMMAND "${CMAKE_COMMAND}"
    "-DEDIMACS2BC=$<TARGET_FILE:edimacs2bc>"
    "-DBC2CNF=$<TARGET_FILE:bc2cnf>"
    "-DCHECKER=$<TARGET_FILE:mappings>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/edimacs.cmake")

# The negated impossible ATLEAST is true for both values of its input.
add_test(NAME edimacs.atleast_free
  COMMAND "${CMAKE_COMMAND}"
    "-DEXPORT=$<TARGET_FILE:edimacs2bc>"
    "-DARGS=${CMAKE_CURRENT_SOURCE_DIR}/circuits/atleast_free.edi"
    "-DBC2CNF=$<TARGET_FILE:bc2cnf>"
    "-DCHECKER=$<TARGET_FILE:mappings>"
    "-DINPUTS=g1" "-DROWS=0;1"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/roundtrip.cmake")

add_test(NAME edimacs.equiv3
  COMMAND "${CMAKE_COMMAND}"
    "-DEXPORT=$<TARGET_FILE:bc2edimacs>"
    "-DARGS=-nosimplify;${CMAKE_CURRENT_SOURCE_DIR}/circuits/equiv3.bc"
    "-DEDIMACS2BC=$<TARGET_FILE:edimacs2bc>"
    "-DBC2CNF=$<TARGET_FILE:bc2cnf>"
    "-DCHECKER=$<TARGET_FILE:mappings>"
    "-DINPUTS=g2 g3 g4" "-DROWS=000;111"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/roundtrip.cmake")

# Both a and b map to variable 1, which no gate needs to reference.
add_test(NAME edimacs.shared_input
  COMMAND "${CMAKE_COMMAND}"
    "-DEXPORT=$<TARGET_FILE:bc2edimacs>"
    "-DARGS=-all;${CMAKE_CURRENT_SOURCE_DIR}/circuits/shared_input.bc"
    "-DEDIMACS2BC=$<TARGET_FILE:edimacs2bc>"
    "-DBC2CNF=$<TARGET_FILE:bc2cnf>"
    "-DCHECKER=$<TARGET_FILE:mappings>"
    "-DINPUTS=g1" "-DROWS=0;1"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/roundtrip.cmake")
