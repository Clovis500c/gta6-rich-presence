cmake_minimum_required(VERSION 3.21)
project(GTA6RichPresence CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "ViceHook plugins are x64 only")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redist needed

# The SDK folder of a ViceHook release zip (0.12.0 or newer). Point this at a newer one to build against it.
set(VICEHOOK_SDK "${CMAKE_SOURCE_DIR}/SDK" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")

set(COMMON_DEFS NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
set(COMMON_OPTS /W4 /WX /utf-8)

# The plugin: GTA6RichPresence.asi
add_library(GTA6RichPresence SHARED src/plugin.cpp)
set_target_properties(GTA6RichPresence PROPERTIES SUFFIX ".asi")
target_include_directories(GTA6RichPresence PRIVATE "${VICEHOOK_SDK}/inc" src)
target_link_libraries(GTA6RichPresence PRIVATE "${VICEHOOK_SDK}/lib/ViceHook.lib")
target_compile_definitions(GTA6RichPresence PRIVATE ${COMMON_DEFS})
target_compile_options(GTA6RichPresence PRIVATE ${COMMON_OPTS})

# Tests of the card's text, without the game.
add_executable(presence_test tests/presence_test.cpp)
target_include_directories(presence_test PRIVATE src)
target_compile_definitions(presence_test PRIVATE ${COMMON_DEFS})
target_compile_options(presence_test PRIVATE ${COMMON_OPTS})

# A sample card on Discord, without the game, to check the .ini.
add_executable(rpc_test tools/rpc_test.cpp)
target_include_directories(rpc_test PRIVATE src)
target_compile_definitions(rpc_test PRIVATE ${COMMON_DEFS})
target_compile_options(rpc_test PRIVATE ${COMMON_OPTS})
