cmake_minimum_required(VERSION 4.0)
project(bcsat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(BISON REQUIRED)
find_package(FLEX REQUIRED)

bison_target(bcsat_parser parser.y parser.cc OPTIONS -p bcp_)
flex_target(bcsat_lexer lexer.lex lexer.cc OPTIONS -L -Pbcp_)
add_flex_bison_dependency(bcsat_lexer bcsat_parser)

bison_target(bcsat_parser11 parser11.y parser11.cc OPTIONS -p bcp11_)
flex_target(bcsat_lexer11 lexer11.lex lexer11.cc OPTIONS -L -Pbcp11_)
add_flex_bison_dependency(bcsat_lexer11 bcsat_parser11)

add_library(bcsat OBJECT
  defs.cc bc.cc gate.cc gatehash.cc handle.cc timer.cc heap.cc
  defs.hh bc.hh gate.hh gatehash.hh handle.hh timer.hh heap.hh hashset.hh
  ${BISON_bcsat_parser_OUTPUTS} ${FLEX_bcsat_lexer_OUTPUTS}
  ${BISON_bcsat_parser11_OUTPUTS} ${FLEX_bcsat_lexer11_OUTPUTS})
target_include_directories(bcsat PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

foreach(tool IN ITEMS bc2cnf bc2edimacs edimacs2bc bc2iscas89)
  add_executable(${tool} ${tool}.cc)
  target_link_libraries(${tool} PRIVATE bcsat)
endforeach()

add_subdirectory(zchaff.2008.10.12)
add_executable(bczchaff bczchaff.cc bczchaff_solve.cc)
target_compile_definitions(bczchaff PRIVATE BC_HAS_ZCHAFF)
target_link_libraries(bczchaff PRIVATE bcsat sat)

add_subdirectory(minisat-2.2.0)
foreach(variant IN ITEMS core simp)
  set(tool bcminisat2${variant})
  string(TOUPPER "${variant}" suffix)
  add_executable(${tool} bcminisat.cc bcminisat220_solve.cc)
  target_compile_definitions(${tool} PRIVATE BC_HAS_MINISAT MINISAT220${suffix})
  target_include_directories(${tool} PRIVATE
    "${minisat_SOURCE_DIR}/minisat/${variant}")
  target_link_libraries(${tool} PRIVATE bcsat minisat-lib-shared)
endforeach()

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
