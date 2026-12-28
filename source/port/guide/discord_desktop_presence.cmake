# Build only the first-party loader. The optional adjacent approved bridge
# is loaded at runtime when permitted; absent components leave this dormant.
function(full_auto_add_discord_static_presence target_name)
  if(NOT WIN32 OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "Full Auto Discord loader requires Windows x64.")
  endif()
  target_sources("${target_name}" PRIVATE
    "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/discord_desktop_presence.cpp"
    "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/discord_activity_runtime.cpp")
  target_compile_features("${target_name}" PRIVATE cxx_std_20)
  target_link_libraries("${target_name}" PRIVATE bcrypt)
endfunction()
