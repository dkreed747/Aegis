cmake_minimum_required(VERSION 3.25)

project(aegis VERSION 0.1.0
        DESCRIPTION "Aegis robot mission monitoring console"
        HOMEPAGE_URL "https://gitlab.bongo-barley.ts.net/poseidon/c4/aegis"
        LANGUAGES CXX)
# NOTE: add C to LANGUAGES when the SQLite amalgamation is vendored for the
# replay reader -- see third-party/sqlite/UPSTREAM.md.

option(AEGIS_BUILD_TESTS     "Build unit and contract tests"                ON)
option(AEGIS_BUILD_DDS_TESTS "Build loopback CycloneDDS integration tests"  OFF)
option(AEGIS_BUILD_TOOLS     "Build backend diagnostic tools"               ON)
option(AEGIS_INSTALL         "Generate install rules for aegis"             ON)
option(AEGIS_COVERAGE        "Instrument for gcov coverage"                 OFF)

set(AEGIS_UMAA_CPP_PROVIDER "submodule"
    CACHE STRING "How to obtain umaa-cpp: submodule|package")
set_property(CACHE AEGIS_UMAA_CPP_PROVIDER PROPERTY STRINGS submodule package)

set(AEGIS_WEB_DIST "" CACHE PATH "Prebuilt frontend dist/ to install as web assets")

set(CMAKE_CXX_STANDARD 20)  # umaa-cpp exports cxx_std_20; C++17 idioms only per CLAUDE.md
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Default visibility, matching umaa-cpp. Hidden visibility would need an
# AEGIS_*_EXPORT macro on every public class for no benefit this project has
# asked for.

# Relocatable install: binaries find sibling libs wherever the prefix is
# unpacked (same convention as umaa-cpp and the umaa-cyclone-cpp package).
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH ON)
set(CMAKE_INSTALL_RPATH "$ORIGIN;$ORIGIN/../lib;$ORIGIN/../lib64")

include(GNUInstallDirs)
include(cmake/AegisThirdParty.cmake)

set(AEGIS_THIRD_PARTY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third-party CACHE INTERNAL "")

find_package(Threads REQUIRED)

# Imported targets created by find_package inside the umaa-cpp subdirectory are
# scoped to that directory and below, so they are NOT visible to backend/.
# Aegis finds its own.
find_package(CycloneDDS CONFIG REQUIRED)      # ddsc, for the builtin-topic reader
find_package(CycloneDDS-CXX CONFIG REQUIRED)  # ddscxx, the ISO C++ PSM
find_package(umaa_cyclone_cpp REQUIRED)       # generated UMAA types
find_package(yaml-cpp CONFIG REQUIRED)

if(AEGIS_UMAA_CPP_PROVIDER STREQUAL "submodule")
  if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/umaa-cpp/CMakeLists.txt)
    message(FATAL_ERROR
      "umaa-cpp submodule is empty. Run: git submodule update --init --recursive")
  endif()
  set(UMAA_CPP_BUILD_TESTS     OFF              CACHE BOOL "" FORCE)
  set(UMAA_CPP_BUILD_DDS_TESTS OFF              CACHE BOOL "" FORCE)
  set(UMAA_CPP_COVERAGE        OFF              CACHE BOOL "" FORCE)
  set(UMAA_CPP_INSTALL         ${AEGIS_INSTALL} CACHE BOOL "" FORCE)
  add_subdirectory(umaa-cpp)
else()
  find_package(umaa-cpp CONFIG REQUIRED)
endif()

if(AEGIS_BUILD_TESTS OR AEGIS_BUILD_DDS_TESTS)
  enable_testing()
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/test-reports ${CMAKE_BINARY_DIR}/contract)
endif()

# umaa-cpp copies CYCLONE_QOS_PROFILES.xml and log4cxx.xml to ${CMAKE_BINARY_DIR}
# root, which in this superbuild is Aegis's build/. Stage Aegis config under
# build/config/ so the two cannot collide.
foreach(_cfg aegis.yml AEGIS_QOS_PROFILES.xml cyclonedds-loopback.xml log4cxx.xml)
  configure_file(config/${_cfg} ${CMAKE_BINARY_DIR}/config/${_cfg} COPYONLY)
endforeach()

add_subdirectory(backend)

if(AEGIS_INSTALL)
  install(FILES
      config/aegis.yml
      config/AEGIS_QOS_PROFILES.xml
      config/cyclonedds-loopback.xml
      config/log4cxx.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/aegis/config COMPONENT runtime)

  if(AEGIS_WEB_DIST)
    install(DIRECTORY ${AEGIS_WEB_DIST}/
      DESTINATION ${CMAKE_INSTALL_DATADIR}/aegis/web COMPONENT runtime)
  endif()

  install(EXPORT aegisTargets
    FILE aegisTargets.cmake
    NAMESPACE aegis::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/aegis COMPONENT development)

  include(CMakePackageConfigHelpers)
  configure_package_config_file(cmake/aegisConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/aegisConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/aegis)
  write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/aegisConfigVersion.cmake
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
  install(FILES
      ${CMAKE_CURRENT_BINARY_DIR}/aegisConfig.cmake
      ${CMAKE_CURRENT_BINARY_DIR}/aegisConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/aegis COMPONENT development)
endif()
