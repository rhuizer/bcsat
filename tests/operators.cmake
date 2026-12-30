# Make the result a public input so it must survive simplification. The
# private inputs keep the result in use without restricting the truth table:
# setting _p and _q to opposite values works for either result.
function(add_operator name expression inputs)
  string(STRIP "${inputs} result" projection)
  string(REPLACE "!" "~" expression10 "${expression}")
  set(dir "${CMAKE_CURRENT_BINARY_DIR}/operators")
  file(GENERATE OUTPUT "${dir}/op10_${name}.bc" CONTENT
"BC1.0
same := EQUIV(result, ${expression10});
active := [1,2](result,_p,_q);
ASSIGN same, active;
")
  file(GENERATE OUTPUT "${dir}/op11_${name}.bc" CONTENT
"BC1.1
ASSIGN result == (${expression}), [1,2](result,_p,_q);
")
  add_mapping_test("${dir}/op10_${name}" "${projection}" ${ARGN})
  add_mapping_test("${dir}/op11_${name}" "${projection}" ${ARGN})
endfunction()

# Each row lists the operands followed by the expected result.
add_operator(true T "" 1)
add_operator(false F "" 0)
add_operator(identity a a 00 11)
add_operator(not "NOT(a)" a 01 10)
add_operator(negate "!a" a 01 10)
add_operator(and1 "AND(a)" a 00 11)
add_operator(or1 "OR(a)" a 00 11)
add_operator(equiv1 "EQUIV(a)" a 01 11)
add_operator(odd1 "ODD(a)" a 00 11)
add_operator(even1 "EVEN(a)" a 01 10)

set(conjunction 000 010 100 111)
set(disjunction 000 011 101 111)
set(implication 001 011 100 111)
set(equal 001 010 100 111)
set(different 000 011 101 110)
add_operator(and2 "AND(a,b)" "a b" ${conjunction})
add_operator(and_infix "a & b" "a b" ${conjunction})
add_operator(or2 "OR(a,b)" "a b" ${disjunction})
add_operator(or_infix "a | b" "a b" ${disjunction})
add_operator(imply "IMPLY(a,b)" "a b" ${implication})
add_operator(imply_infix "a => b" "a b" ${implication})
add_operator(equiv2 "EQUIV(a,b)" "a b" ${equal} XCNF)
add_operator(equiv_infix "a == b" "a b" ${equal} XCNF)
add_operator(even2 "EVEN(a,b)" "a b" ${equal} XCNF)
add_operator(odd2 "ODD(a,b)" "a b" ${different} XCNF)
add_operator(xor_infix "a ^ b" "a b" ${different} XCNF)

add_operator(and3 "AND(a,b,c)" "a b c"
  0000 0010 0100 0110 1000 1010 1100 1111)
add_operator(or3 "OR(a,b,c)" "a b c"
  0000 0011 0101 0111 1001 1011 1101 1111)
add_operator(equiv3 "EQUIV(a,b,c)" "a b c"
  0001 0010 0100 0110 1000 1010 1100 1111)
add_operator(even3 "EVEN(a,b,c)" "a b c"
  0001 0010 0100 0111 1000 1011 1101 1110 XCNF)
add_operator(odd3 "ODD(a,b,c)" "a b c"
  0000 0011 0101 0110 1001 1010 1100 1111 XCNF)
add_operator(ite "ITE(a,b,c)" "a b c"
  0000 0011 0100 0111 1000 1010 1101 1111)

# Include one bound beyond the arity to check both a redundant upper bound
# and an impossible lower bound. Count the ones in each input row directly.
function(add_cardinalities inputs)
  string(REPLACE " " ";" names "${inputs}")
  list(LENGTH names arity)
  list(JOIN names "," operands)
  math(EXPR limit "${arity} + 1")
  foreach(lower RANGE 0 ${limit})
    foreach(upper RANGE ${lower} ${limit})
      set(rows)
      foreach(bits IN LISTS ARGN)
        string(REPLACE "0" "" ones "${bits}")
        string(LENGTH "${ones}" count)
        if(count LESS lower OR count GREATER upper)
          list(APPEND rows "${bits}0")
        else()
          list(APPEND rows "${bits}1")
        endif()
      endforeach()
      add_operator(count${arity}_${lower}_${upper}
        "[${lower},${upper}](${operands})" "${inputs}" ${rows})
    endforeach()
  endforeach()
endfunction()

add_cardinalities("a" 0 1)
add_cardinalities("a b" 00 01 10 11)
add_cardinalities("a b c" 000 001 010 011 100 101 110 111)
