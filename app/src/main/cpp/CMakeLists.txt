cmake_minimum_required(VERSION 3.22.1)
project(nexus_engine LANGUAGES CXX)

add_library(nexus_engine SHARED
    engine.cpp
    vehicle_physics.cpp
    track_world.cpp
    race_session.cpp
    gltf_asset.cpp
    asset_uri.cpp
    gltf_texture.cpp
    player_controller.cpp
    traffic_signal.cpp
    weapon_system.cpp
    upgrade_system.cpp
    ramp_system.cpp)
target_compile_features(nexus_engine PRIVATE cxx_std_17)
target_compile_options(nexus_engine PRIVATE -Wall -Wextra -Werror=return-type)

find_library(log-lib log)
find_library(gles-lib GLESv3)
find_library(android-lib android)
target_link_libraries(nexus_engine ${log-lib} ${gles-lib} ${android-lib})
