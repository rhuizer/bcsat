cmake_minimum_required(VERSION 4.0)
project(zchaff LANGUAGES CXX)

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  zchaff_wrapper.wrp)
file(READ zchaff_wrapper.wrp wrapper)
string(REPLACE "EXTERN" "extern \"C\"" c_wrapper "${wrapper}")
string(REPLACE "EXTERN" "" cpp_wrapper "${wrapper}")
file(GENERATE OUTPUT zchaff_c_wrapper.cpp CONTENT "${c_wrapper}")
file(GENERATE OUTPUT zchaff_cpp_wrapper.cpp CONTENT "${cpp_wrapper}")

set(LIBSAT_SOURCES
  zchaff_utils.cpp zchaff_solver.cpp zchaff_base.cpp zchaff_dbase.cpp
  "${CMAKE_CURRENT_BINARY_DIR}/zchaff_c_wrapper.cpp"
  "${CMAKE_CURRENT_BINARY_DIR}/zchaff_cpp_wrapper.cpp")

add_library(sat SHARED ${LIBSAT_SOURCES})
add_library(sat_static STATIC ${LIBSAT_SOURCES})
foreach(lib IN ITEMS sat sat_static)
  target_include_directories(${lib} PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()
