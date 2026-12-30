cmake_minimum_required(VERSION 4.0)
project(minisat LANGUAGES CXX)

option(STATIC_BINARIES "Link binaries statically." ON)
option(USE_SORELEASE "Use SORELEASE in shared library filename." ON)

find_package(ZLIB REQUIRED)

set(MINISAT_LIB_SOURCES
  minisat/utils/Options.cc
  minisat/utils/System.cc
  minisat/core/Solver.cc
  minisat/simp/SimpSolver.cc)

add_library(minisat-lib-static STATIC ${MINISAT_LIB_SOURCES})
add_library(minisat-lib-shared SHARED ${MINISAT_LIB_SOURCES})
foreach(lib IN ITEMS minisat-lib-static minisat-lib-shared)
  target_compile_features(${lib} PUBLIC cxx_std_11)
  target_include_directories(${lib} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
  target_link_libraries(${lib} PUBLIC ZLIB::ZLIB)
  set_target_properties(${lib} PROPERTIES OUTPUT_NAME minisat)
endforeach()

set(abi_major 2)
set(abi_version "${abi_major}.1")
if(USE_SORELEASE)
  string(APPEND abi_version ".0")
endif()
set_target_properties(minisat-lib-shared PROPERTIES
  VERSION "${abi_version}"
  SOVERSION "${abi_major}")

if(STATIC_BINARIES)
  set(minisat_library minisat-lib-static)
else()
  set(minisat_library minisat-lib-shared)
endif()

foreach(variant IN ITEMS core simp)
  add_executable(minisat_${variant} minisat/${variant}/Main.cc)
  target_link_libraries(minisat_${variant} PRIVATE ${minisat_library})
endforeach()

install(TARGETS minisat-lib-static minisat-lib-shared minisat_core minisat_simp
  RUNTIME DESTINATION bin
  LIBRARY DESTINATION lib
  ARCHIVE DESTINATION lib)

install(DIRECTORY minisat/mtl minisat/utils minisat/core minisat/simp
  DESTINATION include/minisat
  FILES_MATCHING PATTERN "*.h")
