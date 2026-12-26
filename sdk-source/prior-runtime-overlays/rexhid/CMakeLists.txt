
cmake_minimum_required(VERSION 3.25)
project(full_auto_hid_core_015 LANGUAGES CXX)
find_package(rexglue 0.15.0 EXACT REQUIRED CONFIG)
set(REXGLUE_SOURCE "" CACHE PATH "Pinned upstream 0.15.0")
add_library(rexhid SHARED assignment.cpp binding.cpp idle_pad.cpp input_module.cpp
            input_system.cpp key_capture.cpp keyboard_mouse_pad.cpp keystroke.cpp merge.cpp
            module_entry.cpp private-module-export.cpp)
target_compile_features(rexhid PRIVATE cxx_std_23)
target_compile_definitions(rexhid PRIVATE REX_BUILDING_HID NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(rexhid PRIVATE -Werror=return-type)
target_include_directories(rexhid PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${REXGLUE_SOURCE}/src" "${REXGLUE_SOURCE}/thirdparty")
target_link_libraries(rexhid PRIVATE rex::base)
rexglue_link_host_allocator(rexhid)
