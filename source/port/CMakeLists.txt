cmake_minimum_required(VERSION 3.25)
project(full_auto LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(rexglue 0.16.0.0 EXACT REQUIRED CONFIG)
rexglue_project(full_auto OUTPUT_DIR generated/default)

add_executable(full_auto WIN32 guide/main.cpp)
rexglue_setup_target(full_auto)
include(guide/Attach.cmake)
full_auto_attach_guide(full_auto)


# Full Auto Windows 0.15 isolated adapter staging
target_sources(full_auto PRIVATE guide/r130_host/manual_wheel_title/manual_wheel_title.cpp)
target_include_directories(full_auto PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-MenuReadiness/achievement-toast-shared" "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WiiIrNavigation-QA")
target_link_libraries(full_auto PRIVATE crypt32 gdiplus)
target_include_directories(full_auto PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-MenuReadiness"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-NativePrompts/pointer-focus-current"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-PauseNative-Next"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-ShiftDispatch-QA/optional-native-app-stage"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-ShiftDispatch-QA"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-InputOwnerBridge"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WheelAudit/current-wheel-sdk-rebase/cumulative-wii-motion"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WheelAudit/current-wheel-sdk-rebase"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WheelAudit/current-wheel-sdk-rebase/core"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WheelAudit/current-wheel-sdk-rebase/sdl"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-NativeMouse/arcade-all-cards-current-merge/source-only-contained-inset-candidate/port/guide"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-NativeMouse/arcade-all-cards-current-merge/port/guide"
)
target_include_directories(full_auto_recompiled PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/guide"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-MenuReadiness"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-NativePrompts/pointer-focus-current"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-PauseNative-Next"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-ShiftDispatch-QA/optional-native-app-stage"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-ShiftDispatch-QA"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-InputOwnerBridge"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WheelAudit/current-wheel-sdk-rebase/cumulative-wii-motion"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WheelAudit/current-wheel-sdk-rebase"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WheelAudit/current-wheel-sdk-rebase/core"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-WheelAudit/current-wheel-sdk-rebase/sdl"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-NativeMouse/arcade-all-cards-current-merge/source-only-contained-inset-candidate/port/guide"
  "${CMAKE_CURRENT_SOURCE_DIR}/guide/port_inputs/FullAuto-NativeMouse/arcade-all-cards-current-merge/port/guide"
)


# Add in the Full Auto title after its target exists.
if(WIN32)
  target_sources(full_auto PRIVATE guide/full_auto_obs_server.cpp)
  target_link_libraries(full_auto PRIVATE ws2_32)
  include("${CMAKE_CURRENT_SOURCE_DIR}/guide/discord_desktop_presence.cmake")
  full_auto_add_discord_static_presence(full_auto)
endif()

