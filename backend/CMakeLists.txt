# aegis-model links no DDS and no UMAA. That is enforced by the linker, not by
# convention: if a UMAA type ever reaches VehicleState or the health model, this
# target fails to link, which is exactly the feedback we want.
aegis_add_library(model
  SOURCES
    src/core/Guid.cpp
    src/core/GuidHash.cpp
    src/core/JsonWriter.cpp
    src/core/SampleDispatcher.cpp
    src/core/SteadyMonotonicClock.cpp
    src/core/WallClock.cpp
    src/health/DiscoveryInventory.cpp
    src/health/FreshnessPolicy.cpp
    src/health/HealthRegistry.cpp
    src/health/TopicHealthRecorder.cpp
    src/state/BodyFrame.cpp
    src/state/ChannelCatalog.cpp
    src/state/ChannelSeries.cpp
    src/state/ChannelStore.cpp
    src/state/StateStore.cpp
    src/state/VehicleId.cpp
    src/api/ChannelHistorySerializer.cpp
    src/api/SnapshotSerializer.cpp
    src/api/StateDocSerializer.cpp
  PUBLIC_DEPS
    Threads::Threads)

# aegis-config keeps yaml-cpp out of aegis-model: only the loader .cpp sees
# the parser, so a yaml-cpp upgrade can never ripple into the state model.
aegis_add_library(config
  SOURCES
    src/config/ConfigLoader.cpp
  PUBLIC_DEPS
    aegis::model
  PRIVATE_DEPS
    yaml-cpp::yaml-cpp)

# aegis-ingest is everything that includes dds/dds.hpp or a UMAA header.
# umaa-cpp is linked PUBLIC only from here, so its ~30 flat include directories
# never reach aegis-model or the API layer.
aegis_add_library(ingest
  SOURCES
    src/dds/BuiltinDiscoveryReader.cpp
    src/dds/DdsParticipant.cpp
    src/dds/ListeningReader.cpp
    src/dds/QosCatalog.cpp
    src/umaa/CircleObjectiveHandler.cpp
    src/umaa/ConditionalReportRuntime.cpp
    src/umaa/ConditionalSetAssembler.cpp
    src/umaa/ElevationDecoder.cpp
    src/umaa/GlobalPoseDecoder.cpp
    src/umaa/MissionComposer.cpp
    src/umaa/ObjectiveExecutionDecoder.cpp
    src/umaa/ObjectivePool.cpp
    src/umaa/ObjectiveTracker.cpp
    src/umaa/RouteObjectiveHandler.cpp
    src/umaa/SASConfigDecoder.cpp
    src/umaa/SASStatusDecoder.cpp
    src/umaa/ShapeDecoder.cpp
    src/umaa/SpecializationIndex.cpp
    src/umaa/SpecializationRegistry.cpp
    src/umaa/SpeedDecoder.cpp
    src/umaa/TaskStateTable.cpp
    src/umaa/UmaaIdentity.cpp
    src/umaa/UmaaTypeCatalog.cpp
    src/umaa/VelocityDecoder.cpp
    src/umaa/WaterZoneHandler.cpp
    src/umaa/WaypointListAssembler.cpp
  PUBLIC_DEPS
    aegis::model
    aegis::config
    umaa-cpp::umaa-cpp
    CycloneDDS-CXX::ddscxx
    CycloneDDS::ddsc)

# -include is guaranteed-first, so no header ordering can beat it: every
# ingest TU sees the passive redefinitions of UMAA_LOG_* before umaa-cpp's
# Logger.h, keeping LargeSet/LargeList from publishing LogReports onto the
# bus this monitor is supposed to only observe.
target_compile_options(aegis-ingest PRIVATE
  -include ${CMAKE_CURRENT_SOURCE_DIR}/include/aegis/umaa/PassiveLogMacros.hpp)

# aegis-http is the only place cpp-httplib appears, and it appears only in the
# .cpp behind a pimpl -- see third-party/README.md.
aegis_add_library(http
  SOURCES
    src/http/HealthCheck.cpp
    src/http/HttpServer.cpp
  PUBLIC_DEPS
    aegis::model
  PRIVATE_DEPS
    Threads::Threads
  VENDORED
    cpp-httplib)

add_executable(aegisd apps/aegisd/main.cpp)
# --version reports the project version, so the two cannot drift.
target_compile_definitions(aegisd PRIVATE AEGIS_VERSION="${PROJECT_VERSION}")
target_link_libraries(aegisd PRIVATE aegis::config aegis::ingest aegis::http)

if(AEGIS_BUILD_TOOLS)
  # Tools use the flat "clients/Name.hpp" include style per CLAUDE.md.
  add_executable(aegis-vehicle-sim
    tools/clients/MissionScenario.cpp
    tools/clients/VehicleSimulator.cpp
    tools/clients/simMain.cpp)
  target_include_directories(aegis-vehicle-sim PRIVATE tools)
  target_link_libraries(aegis-vehicle-sim PRIVATE aegis::ingest)
endif()

install(DIRECTORY include/aegis
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  COMPONENT development
  FILES_MATCHING PATTERN "*.hpp")

if(AEGIS_INSTALL)
  install(TARGETS aegisd EXPORT aegisTargets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT runtime)
  if(AEGIS_BUILD_TOOLS)
    install(TARGETS aegis-vehicle-sim EXPORT aegisTargets
      RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT runtime)
  endif()
endif()

if(AEGIS_BUILD_TESTS OR AEGIS_BUILD_DDS_TESTS)
  find_package(GTest CONFIG REQUIRED)
  add_subdirectory(test-utils)
  add_subdirectory(test)
endif()
