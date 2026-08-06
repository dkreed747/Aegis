# Absolute --gtest_output path: umaa-cpp uses a relative one, which lands in
# whichever binary dir the add_test was declared in. One deterministic glob for
# CI is worth the explicitness.
function(aegis_add_test name)
  cmake_parse_arguments(ARG "" "" "SOURCES;DEPS;LABELS;VENDORED" ${ARGN})
  add_executable(${name} ${ARG_SOURCES})
  target_link_libraries(${name} PRIVATE
    ${ARG_DEPS} aegis::test-utils GTest::gmock_main)
  # Fixtures include each other by "http/Name.hpp", mirroring the source tree.
  target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  # A test may drive a vendored client (httplib) that the library keeps behind
  # its pimpl. Build-tree only: never installed, never in the export set, so the
  # "no vendored type in a public Aegis header" invariant is untouched.
  foreach(_dep IN LISTS ARG_VENDORED)
    aegis_use_header_only(${name} ${_dep})
  endforeach()
  add_test(NAME ${name}
    COMMAND ${name} --gtest_output=xml:${CMAKE_BINARY_DIR}/test-reports/${name}.xml)
  set_tests_properties(${name} PROPERTIES LABELS "${ARG_LABELS}" TIMEOUT 180)
endfunction()

if(AEGIS_BUILD_TESTS)
  aegis_add_test(aegis-model-test
    LABELS "unit"
    DEPS aegis::model
    SOURCES
      core/Guid_test.cpp
      core/GuidHash_test.cpp
      core/JsonWriter_test.cpp
      core/SampleQueue_test.cpp
      health/DiscoveryInventory_test.cpp
      health/FreshnessPolicy_test.cpp
      health/TopicHealthRecorder_test.cpp
      state/BodyFrame_test.cpp
      state/ChannelSeries_test.cpp
      state/StateStore_test.cpp
      state/StateStoreKinematics_test.cpp
      api/ChannelHistorySerializer_test.cpp
      api/SnapshotSerializer_test.cpp
      api/StateDocSerializer_test.cpp)

  aegis_add_test(aegis-config-test
    LABELS "unit"
    DEPS aegis::config
    SOURCES
      config/ConfigLoader_test.cpp)

  # Label "unit", not "integration": integration is coupled to AEGIS_BUILD_DDS_TESTS
  # and this must run in the default preset like every other unit test. It binds a
  # socket, but only on 127.0.0.1 port 0 -- no fixed port, so no RESOURCE_LOCK is
  # needed and ctest -j stays safe by construction.
  aegis_add_test(aegis-http-test
    LABELS "unit"
    DEPS aegis::http Threads::Threads
    VENDORED cpp-httplib
    SOURCES
      http/HealthCheck_test.cpp
      http/HttpServer_routes_test.cpp
      http/HttpServer_static_test.cpp
      http/HttpServer_stream_test.cpp)

  # UMAA translation tests: they construct UMAA samples in memory and assert on
  # a MockStateSink. No participant, no discovery, no network -- so the bulk of
  # UMAA field-mapping coverage runs in milliseconds and cannot flake.
  aegis_add_test(aegis-umaa-test
    LABELS "unit;umaa"
    DEPS aegis::ingest
    SOURCES
      umaa/CircleObjectiveHandler_test.cpp
      umaa/ConditionalSetAssembler_test.cpp
      umaa/GlobalPoseDecoder_test.cpp
      umaa/MissionComposer_test.cpp
      umaa/ObjectivePool_test.cpp
      umaa/ObjectiveTracker_test.cpp
      umaa/RouteObjectiveHandler_test.cpp
      umaa/SASConfigDecoder_test.cpp
      umaa/SASStatusDecoder_test.cpp
      umaa/SpecializationRegistry_test.cpp
      umaa/SpeedDecoder_test.cpp
      umaa/UmaaIdentity_test.cpp
      umaa/UmaaTypeCatalog_test.cpp
      umaa/VelocityDecoder_test.cpp
      umaa/WaterZoneHandler_test.cpp
      umaa/WaypointListAssembler_test.cpp)
endif()

if(AEGIS_BUILD_DDS_TESTS)
  aegis_add_test(aegis-dds-test
    LABELS "dds;integration"
    DEPS aegis::ingest
    SOURCES
      dds/BuiltinDiscovery_dds_test.cpp
      dds/ListeningReader_dds_test.cpp
      dds/SpecializationSpine_dds_test.cpp
      dds/UmaaTypeCatalog_dds_test.cpp)

  # RESOURCE_LOCK, not RUN_SERIAL: DDS tests serialise against each other while
  # unit tests still run in parallel with them under ctest -j.
  #
  # CYCLONEDDS_URI matters more than usual here -- it is unset by default in the
  # dev container, which means multicast on every interface, so an unguarded run
  # would discover (and be discovered by) anything else on the LAN or tailnet.
  set_tests_properties(aegis-dds-test PROPERTIES
    RESOURCE_LOCK dds
    ENVIRONMENT "CYCLONEDDS_URI=file://${CMAKE_SOURCE_DIR}/config/cyclonedds-loopback.xml")
endif()
