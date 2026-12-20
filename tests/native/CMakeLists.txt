cmake_minimum_required(VERSION 3.16)
project(nexus_physics_tests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_executable(vehicle_physics_tests
    vehicle_physics_tests.cpp
    ../../app/src/main/cpp/vehicle_physics.cpp)
target_include_directories(vehicle_physics_tests PRIVATE ../../app/src/main/cpp)
enable_testing()
add_test(NAME vehicle_physics_tests COMMAND vehicle_physics_tests)

# Keep regression assertions enabled even when CI configures Release (NDEBUG).
target_compile_options(vehicle_physics_tests PRIVATE -UNDEBUG)
