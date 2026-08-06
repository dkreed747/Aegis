# Build-tree only: never installed, never part of the export set.
add_library(aegis-test-utils INTERFACE)
add_library(aegis::test-utils ALIAS aegis-test-utils)

target_include_directories(aegis-test-utils INTERFACE
  ${CMAKE_CURRENT_SOURCE_DIR}/include)

target_link_libraries(aegis-test-utils INTERFACE
  aegis::model
  GTest::gmock)
