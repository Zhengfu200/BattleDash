cmake_minimum_required(VERSION 3.25)
project(BattleDash VERSION 0.30.0 LANGUAGES CXX)

if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "BattleDash currently targets 64-bit Windows.")
endif()

if(NOT DEFINED GEODE_SDK)
    set(GEODE_SDK "$ENV{GEODE_SDK}")
endif()
if(NOT GEODE_SDK)
    message(FATAL_ERROR "Set GEODE_SDK to the Geode v6.1.0 source directory.")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)

add_subdirectory("${GEODE_SDK}" "${CMAKE_CURRENT_BINARY_DIR}/geode")
add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    src/Arena.cpp
    src/ArenaAppearance.cpp
    src/ArenaAvatarEffects.cpp
    src/ArenaHitEffects.cpp
    src/ArenaHud.cpp
    src/ArenaLevel.cpp
    src/ArenaLobby.cpp
    src/ArenaMaps.cpp
    src/ArenaResultPopup.cpp
    src/ArenaRoomUi.cpp
    src/ArenaSkillEffects.cpp
    src/ArenaSwordEffects.cpp
    src/EmbeddedRelay.cpp
    src/MatchClient.cpp
    src/MatchClientSync.cpp
    src/RelayClient.cpp
    src/RoomBrowser.cpp
    src/UdpSocket.cpp
)
set_source_files_properties(src/UdpSocket.cpp src/EmbeddedRelay.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
target_link_libraries(${PROJECT_NAME} ws2_32 iphlpapi)
target_compile_options(${PROJECT_NAME} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
# Keep Geode's static hook registrations when linking with MSVC.
target_link_options(${PROJECT_NAME} PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/OPT:NOREF>)
include(cmake/RelayResources.cmake)
setup_geode_mod(${PROJECT_NAME} DONT_INSTALL)
