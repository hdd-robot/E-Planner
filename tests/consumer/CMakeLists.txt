# A separate project that uses an installed E-Planner, as a host would
# (architecture, section 8.2). Built by the CI after 'cmake --install'.
cmake_minimum_required(VERSION 3.16)
project(eplanner-consumer LANGUAGES CXX)

find_package(E-Planner 0.0 REQUIRED)

add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE eplanner::eplanner)
