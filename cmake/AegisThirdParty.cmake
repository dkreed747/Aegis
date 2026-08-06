# Header-only vendored code is wired as a SYSTEM PRIVATE include directory, not
# as an INTERFACE target. A target -- even linked PRIVATE to a shared library --
# is recorded as $<LINK_ONLY:...> in INTERFACE_LINK_LIBRARIES, which makes
# install(EXPORT) demand that it be exported too. A PRIVATE include directory
# never reaches INTERFACE_INCLUDE_DIRECTORIES, so the export set stays clean by
# construction. SYSTEM additionally makes clang-tidy and clangd skip the headers.
#
# The invariant this relies on: no vendored type may appear in any public
# backend/include/aegis/**.hpp. ci/smoke enforces it by consuming the installed
# package with no third-party/ tree present.

function(aegis_use_header_only target name)
  set(_root ${AEGIS_THIRD_PARTY_DIR}/${name})
  if(NOT EXISTS ${_root})
    message(FATAL_ERROR
      "third-party/${name} is missing. Run: git submodule update --init --recursive")
  endif()
  if(EXISTS ${_root}/include)
    target_include_directories(${target} SYSTEM PRIVATE ${_root}/include)
  elseif(EXISTS ${_root}/single_include)
    target_include_directories(${target} SYSTEM PRIVATE ${_root}/single_include)
  else()
    target_include_directories(${target} SYSTEM PRIVATE ${_root})
  endif()
endfunction()

# Declares an Aegis shared library with the standard include, feature, version,
# coverage and install wiring. Sources are always passed explicitly by the
# caller -- file(GLOB) is forbidden project-wide.
function(aegis_add_library name)
  cmake_parse_arguments(ARG "" "" "SOURCES;PUBLIC_DEPS;PRIVATE_DEPS;VENDORED" ${ARGN})

  add_library(aegis-${name} ${ARG_SOURCES})
  add_library(aegis::${name} ALIAS aegis-${name})

  target_compile_features(aegis-${name} PUBLIC cxx_std_20)
  target_include_directories(aegis-${name} PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
  target_link_libraries(aegis-${name}
    PUBLIC ${ARG_PUBLIC_DEPS}
    PRIVATE ${ARG_PRIVATE_DEPS})
  set_target_properties(aegis-${name} PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    EXPORT_NAME ${name}
    OUTPUT_NAME aegis-${name})

  foreach(_dep IN LISTS ARG_VENDORED)
    aegis_use_header_only(aegis-${name} ${_dep})
  endforeach()

  if(AEGIS_COVERAGE)
    # -fprofile-update=atomic is required, not optional: DDS listener callbacks
    # run on Cyclone threads and non-atomic counters race into wrong numbers.
    target_compile_options(aegis-${name} PRIVATE
      --coverage -fprofile-abs-path -fprofile-update=atomic)
    target_link_options(aegis-${name} PUBLIC --coverage)
  endif()

  if(AEGIS_INSTALL)
    install(TARGETS aegis-${name} EXPORT aegisTargets
      LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        COMPONENT runtime NAMELINK_COMPONENT development
      ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT development
      RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT runtime
      INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  endif()
endfunction()
