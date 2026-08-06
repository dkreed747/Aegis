cmake_minimum_required(VERSION 3.25)
project(aegis-smoke LANGUAGES CXX)

# Consumes the INSTALLED Aegis package the way a downstream project would.
# Built in CI against a freshly unpacked prefix with NO third-party/ tree
# present, which is what proves that no vendored header (cpp-httplib,
# nlohmann/json) leaked into a public Aegis header and that the export set is
# complete.
find_package(aegis CONFIG REQUIRED)

add_executable(aegis-smoke main.cpp)
target_link_libraries(aegis-smoke PRIVATE aegis::model)
