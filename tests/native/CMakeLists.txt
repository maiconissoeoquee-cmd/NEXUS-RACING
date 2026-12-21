cmake_minimum_required(VERSION 3.16)
project(nexus_native_tests LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

enable_testing()

add_executable(vehicle_physics_tests
    vehicle_physics_tests.cpp
    ../../app/src/main/cpp/vehicle_physics.cpp
    ../../app/src/main/cpp/track_world.cpp)
target_include_directories(vehicle_physics_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(vehicle_physics_tests PRIVATE -UNDEBUG)
add_test(NAME vehicle_physics_tests COMMAND vehicle_physics_tests)

add_executable(race_session_tests
    race_session_tests.cpp
    ../../app/src/main/cpp/race_session.cpp)
target_include_directories(race_session_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(race_session_tests PRIVATE -UNDEBUG)
add_test(NAME race_session_tests COMMAND race_session_tests)

add_executable(track_world_tests
    track_world_tests.cpp
    ../../app/src/main/cpp/track_world.cpp
    ../../app/src/main/cpp/vehicle_physics.cpp)
target_include_directories(track_world_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(track_world_tests PRIVATE -UNDEBUG)
add_test(NAME track_world_tests COMMAND track_world_tests)

add_executable(gltf_asset_tests
    gltf_asset_tests.cpp
    ../../app/src/main/cpp/gltf_asset.cpp
    ../../app/src/main/cpp/asset_uri.cpp)
target_include_directories(gltf_asset_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(gltf_asset_tests PRIVATE -UNDEBUG)
add_test(NAME gltf_asset_tests COMMAND gltf_asset_tests)

add_executable(gltf_texture_tests gltf_texture_tests.cpp ../../app/src/main/cpp/gltf_texture.cpp)
target_include_directories(gltf_texture_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(gltf_texture_tests PRIVATE -UNDEBUG)
add_test(NAME gltf_texture_tests COMMAND gltf_texture_tests)

add_executable(player_controller_tests
    player_controller_tests.cpp
    ../../app/src/main/cpp/player_controller.cpp
    ../../app/src/main/cpp/track_world.cpp)
target_include_directories(player_controller_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(player_controller_tests PRIVATE -UNDEBUG)
add_test(NAME player_controller_tests COMMAND player_controller_tests)

add_executable(traffic_signal_tests traffic_signal_tests.cpp ../../app/src/main/cpp/traffic_signal.cpp)
target_include_directories(traffic_signal_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(traffic_signal_tests PRIVATE -UNDEBUG)
add_test(NAME traffic_signal_tests COMMAND traffic_signal_tests)

add_executable(weapon_system_tests weapon_system_tests.cpp ../../app/src/main/cpp/weapon_system.cpp)
target_include_directories(weapon_system_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(weapon_system_tests PRIVATE -UNDEBUG)
add_test(NAME weapon_system_tests COMMAND weapon_system_tests)

add_executable(asset_uri_tests asset_uri_tests.cpp ../../app/src/main/cpp/asset_uri.cpp)
target_include_directories(asset_uri_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(asset_uri_tests PRIVATE -UNDEBUG)
add_test(NAME asset_uri_tests COMMAND asset_uri_tests)

add_executable(weapon_catalog_tests weapon_catalog_tests.cpp ../../app/src/main/cpp/weapon_system.cpp)
target_include_directories(weapon_catalog_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(weapon_catalog_tests PRIVATE -UNDEBUG)
add_test(NAME weapon_catalog_tests COMMAND weapon_catalog_tests)

add_executable(upgrade_system_tests
    upgrade_system_tests.cpp
    ../../app/src/main/cpp/upgrade_system.cpp
    ../../app/src/main/cpp/vehicle_physics.cpp
    ../../app/src/main/cpp/track_world.cpp)
target_include_directories(upgrade_system_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(upgrade_system_tests PRIVATE -UNDEBUG)
add_test(NAME upgrade_system_tests COMMAND upgrade_system_tests)

add_executable(ramp_system_tests ramp_system_tests.cpp ../../app/src/main/cpp/ramp_system.cpp)
target_include_directories(ramp_system_tests PRIVATE ../../app/src/main/cpp)
target_compile_options(ramp_system_tests PRIVATE -UNDEBUG)
add_test(NAME ramp_system_tests COMMAND ramp_system_tests)
