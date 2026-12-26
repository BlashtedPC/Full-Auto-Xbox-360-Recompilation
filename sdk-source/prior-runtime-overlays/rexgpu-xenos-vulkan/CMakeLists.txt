
cmake_minimum_required(VERSION 3.25)
project(full_auto_vulkan_companion_015 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(FA_SDK_SRC "" CACHE PATH "Pinned upstream ReXGlue 0.15.0")
set(FA_SDK_BIN "" CACHE PATH "Pinned official 0.15.0 SDK")
find_package(rexglue 0.15.0 EXACT REQUIRED CONFIG)
set(REXGLUE_GPU_D3D12 ON)
# rexgpu-xenos-base, the shared Xenos code, and the null, Vulkan and D3D12 driver modules

set(REXGPU_XENOS_BASE_SOURCES
    pipeline/shader/shader.cpp
    sampler_info.cpp
    xenos_graphics_driver_base.cpp
    command_processor.cpp
    draw_extent_estimator.cpp
    draw_state.cpp
    index_conversion.cpp
    primitive_processor.cpp
    pipeline/render_target/cache.cpp
    shared_memory.cpp
    pipeline/texture/cache.cpp
    host/imgui_overlay.cpp
    host/surface.cpp
    host/xenos_presentation.cpp
    pipeline/shader/interpreter.cpp
    pipeline/shader/translator.cpp
    pipeline/shader/translator_disasm.cpp
)

# SPIR-V shader translation
set(REXGPU_XENOS_SPIRV_SOURCES
    pipeline/shader/spirv_builder.cpp
    pipeline/shader/spirv.cpp
    pipeline/shader/spirv_translator.cpp
    pipeline/shader/spirv_translator_alu.cpp
    pipeline/shader/spirv_translator_fetch.cpp
    pipeline/shader/spirv_translator_memexport.cpp
    pipeline/shader/spirv_translator_rb.cpp
)

# Vulkan driver
set(REXGPU_XENOS_VULKAN_SOURCES
    vulkan/vulkan_xenos_graphics_driver.cpp
    vulkan/vulkan_xenos_provider.cpp
    vulkan/deferred_command_buffer.cpp
    vulkan/command_processor.cpp
    vulkan/pipeline_cache.cpp
    vulkan/primitive_processor.cpp
    vulkan/render_target_cache.cpp
    vulkan/shader.cpp
    vulkan/shared_memory.cpp
    vulkan/tessellation_glsl.cpp
    vulkan/texture_cache.cpp
)

# D3D12 driver
if (REXGLUE_GPU_D3D12)
  set(REXGPU_XENOS_DXBC_THIRDPARTY_SOURCES ${FA_SDK_SRC}/thirdparty/dxbc/DXBCChecksum.cpp)

  set(REXGPU_XENOS_DXBC_SOURCES
      pipeline/shader/dxbc.cpp pipeline/shader/dxbc_translator.cpp
      pipeline/shader/dxbc_translator_alu.cpp pipeline/shader/dxbc_translator_fetch.cpp
      pipeline/shader/dxbc_translator_memexport.cpp pipeline/shader/dxbc_translator_om.cpp
  )

  set(REXGPU_XENOS_D3D12_SOURCES
      d3d12/d3d12_xenos_graphics_driver.cpp
      d3d12/d3d12_xenos_provider.cpp
      d3d12/command_processor.cpp
      d3d12/primitive_processor.cpp
      d3d12/render_target_cache.cpp
      d3d12/shader.cpp
      d3d12/shared_memory.cpp
      d3d12/texture_cache.cpp
      d3d12/deferred_command_list.cpp
      d3d12/pipeline_cache.cpp
  )
endif ()

set(REXGPU_XENOS_HOST_SOURCES host/graphics_upload_buffer_pool.cpp host/fixed_point.cpp
                              host/immediate_drawer.cpp host/presenter.cpp host/renderdoc_api.cpp
)

set(REXGPU_XENOS_HOST_VULKAN_SOURCES
    host/vulkan/linked_type_descriptor_set_allocator.cpp
    host/vulkan/vulkan_moltenvk.cpp
    host/vulkan/single_layout_descriptor_set_pool.cpp
    host/vulkan/ui_sampler.cpp
    host/vulkan/vulkan_device.cpp
    host/vulkan/vulkan_immediate_drawer.cpp
    host/vulkan/vulkan_instance.cpp
    host/vulkan/vulkan_mem_alloc.cpp
    host/vulkan/vulkan_presenter.cpp
    host/vulkan/vulkan_provider.cpp
    host/vulkan/vulkan_submission_tracker.cpp
    host/vulkan/vulkan_upload_buffer_pool.cpp
    host/vulkan/vulkan_objects.cpp
)

list(APPEND REXGPU_XENOS_BASE_SOURCES ${REXGPU_XENOS_HOST_SOURCES})

set(REXGPU_XENOS_VULKAN_ALL ${REXGPU_XENOS_VULKAN_SOURCES} ${REXGPU_XENOS_SPIRV_SOURCES}
                            ${REXGPU_XENOS_HOST_VULKAN_SOURCES}
)

if (REXGLUE_GPU_D3D12)
  set(REXGPU_XENOS_HOST_D3D12_SOURCES
      host/d3d12/d3d12_cpu_descriptor_pool.cpp
      host/d3d12/d3d12_descriptor_heap_pool.cpp
      host/d3d12/d3d12_immediate_drawer.cpp
      host/d3d12/d3d12_presenter.cpp
      host/d3d12/d3d12_provider.cpp
      host/d3d12/d3d12_submission_tracker.cpp
      host/d3d12/d3d12_upload_buffer_pool.cpp
      host/d3d12/d3d12_objects.cpp
  )
  set(REXGPU_XENOS_D3D12_ALL ${REXGPU_XENOS_DXBC_THIRDPARTY_SOURCES} ${REXGPU_XENOS_DXBC_SOURCES}
                             ${REXGPU_XENOS_D3D12_SOURCES} ${REXGPU_XENOS_HOST_D3D12_SOURCES}
  )
endif ()


# Use only the official renderer source lists and the two rebuilt DX12 objects sets.
set(_xenos "${CMAKE_CURRENT_SOURCE_DIR}/src/gpu/xenos")
foreach(_list REXGPU_XENOS_BASE_SOURCES REXGPU_XENOS_VULKAN_ALL)
  set(_sources "")
  foreach(_src IN LISTS ${_list})
    if(IS_ABSOLUTE "${_src}")
      list(APPEND _sources "${_src}")
    else()
      list(APPEND _sources "${_xenos}/${_src}")
    endif()
  endforeach()
  set(${_list} "${_sources}")
endforeach()

add_library(rexgpu-official SHARED IMPORTED)
set_target_properties(rexgpu-official PROPERTIES
  IMPORTED_IMPLIB "${CMAKE_CURRENT_SOURCE_DIR}/rexgpu-official015-import.lib"
  IMPORTED_LOCATION "${FA_SDK_BIN}/bin/rexgpu.dll")
add_library(xxhash-pinned STATIC "${FA_SDK_SRC}/thirdparty/xxHash/xxhash.c")
target_include_directories(xxhash-pinned PUBLIC "${FA_SDK_SRC}/thirdparty/xxHash")
set(_inc "${CMAKE_CURRENT_SOURCE_DIR}/src" "${FA_SDK_SRC}/src"
  "${FA_SDK_SRC}/thirdparty/renderdoc" "${FA_SDK_SRC}/thirdparty/dxc/include" "${FA_SDK_SRC}")
add_library(fa-xenos-base STATIC ${REXGPU_XENOS_BASE_SOURCES})
target_include_directories(fa-xenos-base PRIVATE ${_inc})
target_compile_definitions(fa-xenos-base PRIVATE REX_BUILDING_GPU_XENOS NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(fa-xenos-base PUBLIC rex::base rex::xenos rexgpu-official xxhash-pinned dxgi)

set(ENABLE_GLSLANG_BINARIES OFF CACHE BOOL "" FORCE)
set(ENABLE_SPVREMAPPER OFF CACHE BOOL "" FORCE)
set(ENABLE_OPT OFF CACHE BOOL "" FORCE)
set(GLSLANG_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(ENABLE_HLSL OFF CACHE BOOL "" FORCE)
set(SKIP_GLSLANG_INSTALL ON CACHE BOOL "" FORCE)
set(ENABLE_RTTI ON CACHE BOOL "" FORCE)
set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
set(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT OFF)
add_subdirectory("${FA_SDK_SRC}/thirdparty/glslang" "${CMAKE_CURRENT_BINARY_DIR}/glslang" EXCLUDE_FROM_ALL)
if(NOT TARGET glslang::SPIRV)
  add_library(glslang::SPIRV ALIAS SPIRV)
endif()
add_library(rexgpu-xenos-vulkan SHARED ${REXGPU_XENOS_VULKAN_ALL})
target_include_directories(rexgpu-xenos-vulkan PRIVATE ${_inc}
  "${FA_SDK_SRC}/thirdparty/VulkanMemoryAllocator/include"
  "${FA_SDK_SRC}/thirdparty/Vulkan-Headers/include"
  "${FA_SDK_SRC}/thirdparty/glslang")
target_compile_definitions(rexgpu-xenos-vulkan PRIVATE REX_GPU_XENOS_STATIC NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(rexgpu-xenos-vulkan PRIVATE fa-xenos-base rexgpu-official xxhash-pinned
  glslang::SPIRV glslang MachineIndependent GenericCodeGen OSDependent OGLCompiler)
rexglue_link_host_allocator(rexgpu-xenos-vulkan)
