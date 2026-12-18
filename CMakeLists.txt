cmake_minimum_required(VERSION 3.25)

project(CyberRichPresence VERSION 1.1.0 LANGUAGES CXX)

set(CRP_GAME "2.51" CACHE STRING "Target game version: 2.31, 2.50 or 2.51")
set_property(CACHE CRP_GAME PROPERTY STRINGS "2.31" "2.50" "2.51")

set(CRP_NATIVE_TYPE_PARAM 0)
if(CRP_GAME STREQUAL "2.31")
  set(CRP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/extern/RED4ext.SDK-2.31")
  set(CRP_RUNTIME "RED4EXT_V1_RUNTIME_VERSION_2_31")
elseif(CRP_GAME STREQUAL "2.50")
  set(CRP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/extern/RED4ext.SDK-2.50")
  set(CRP_RUNTIME "RED4EXT_V1_RUNTIME_VERSION_2_50")
elseif(CRP_GAME STREQUAL "2.51")
  set(CRP_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/extern/RED4ext.SDK-2.51")
  set(CRP_RUNTIME "RED4EXT_V1_RUNTIME_VERSION_2_51")
  set(CRP_NATIVE_TYPE_PARAM 1)
else()
  message(FATAL_ERROR "CRP_GAME must be 2.31, 2.50 or 2.51, got '${CRP_GAME}'")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(RED4EXT_HEADER_ONLY ON CACHE BOOL "" FORCE)
add_subdirectory("${CRP_SDK_DIR}" RED4ext.SDK EXCLUDE_FROM_ALL)

add_library(CyberRichPresence SHARED
  src/Main.cpp
  src/Config.cpp
  src/Config.hpp
  src/Template.cpp
  src/Template.hpp
  src/DiscordIpc.cpp
  src/DiscordIpc.hpp
  src/Presence.cpp
  src/Presence.hpp
  src/Log.hpp
  src/Version.rc
)

target_link_libraries(CyberRichPresence PRIVATE RED4ext::SDK)
target_compile_definitions(CyberRichPresence PRIVATE
  WIN32_LEAN_AND_MEAN
  NOMINMAX
  CRP_RUNTIME=${CRP_RUNTIME}
  CRP_NATIVE_TYPE_PARAM=${CRP_NATIVE_TYPE_PARAM}
  CRP_GAME_LABEL="${CRP_GAME}"
  CRP_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
  CRP_VERSION_MINOR=${PROJECT_VERSION_MINOR}
  CRP_VERSION_PATCH=${PROJECT_VERSION_PATCH}
  CRP_VERSION_STRING="${PROJECT_VERSION}"
)
target_compile_options(CyberRichPresence PRIVATE /utf-8 /W4 /permissive- /EHsc)
