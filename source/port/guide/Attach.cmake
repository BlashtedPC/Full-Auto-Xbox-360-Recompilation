function(full_auto_attach_guide target)
  set(REXLIVELESS_SOURCE "" CACHE PATH "RexLiveless upstream source checkout")
  set(backend "${REXLIVELESS_SOURCE}/src")
  if(NOT EXISTS "${backend}/server_backend.cpp")
    message(FATAL_ERROR "Set REXLIVELESS_SOURCE to the pinned RexLiveless checkout.")
  endif()
  set(here "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")
  set(FULL_AUTO_SETTINGS_MANIFEST "${here}/../recomplauncher.json" CACHE FILEPATH
      "Manifest shared by RecompLauncher, standalone, and the Guide")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${FULL_AUTO_SETTINGS_MANIFEST}")
  file(READ "${FULL_AUTO_SETTINGS_MANIFEST}" settings_manifest)
  string(JSON guide_settings GET "${settings_manifest}" settings)
  string(FIND "${guide_settings}" [=[)FASETTINGS"]=] delimiter_at)
  if(NOT delimiter_at LESS 0)
    message(FATAL_ERROR "Full Auto settings include the embedded string delimiter")
  endif()
  file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/full_auto_settings.inc"
    CONTENT [=[constexpr char kFullAutoSettingsJson[] = R"FASETTINGS(@guide_settings@)FASETTINGS";
]=] @ONLY)

  # Adapt the pinned backend at configure time without changing Profile ABI.
  set(server_original "${backend}/server_backend.cpp")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${server_original}")
  file(READ "${server_original}" server)
  set(login [=[      me_ = std::move(fresh_profile);]=])
  set(sync [=[      me_ = ParseProfile(j["me"]);]=])
  set(signout [=[  void SignOut() override {]=])
  foreach(marker IN ITEMS login sync signout)
    string(FIND "${server}" "${${marker}}" marker_at)
    if(marker_at LESS 0)
      message(FATAL_ERROR "Pinned RexLiveless account hook changed: ${marker}")
    endif()
  endforeach()
  string(PREPEND server "#include \"account_age.h\"\n")
  # path.string() throws on Windows for folder names outside the code page; log UTF-8 instead.
  string(PREPEND server "#include <filesystem>\n#include <string>\nstatic inline std::string LogPath(const std::filesystem::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }\n")
  foreach(shown IN ITEMS "account_path_.parent_path()" "account_path_" "temp")
    string(REPLACE "${shown}.string()" "LogPath(${shown})" server "${server}")
  endforeach()
  set(parsed [=[  p.motto = j.value("motto", "");]=])
  string(FIND "${server}" "${parsed}" parsed_at)
  if(parsed_at LESS 0)
    message(FATAL_ERROR "Pinned RexLiveless profile parser changed")
  endif()
  string(REPLACE "${parsed}" "${parsed}\n  full_auto::account_age::Remember(p.xuid, j);\n  if (const auto z = j.find(\"zone\"); z != j.end() && z->is_string()) rexglue_guide::zones::Remember(p.xuid, z->get<std::string>());" server "${server}")
  # Gamer zone: SetMotto("\x01zone:<name>") posts the zone instead of a motto.
  set(motto_at [=[  void SetMotto(const std::string& motto) override {]=])
  string(FIND "${server}" "${motto_at}" motto_found)
  if(motto_found LESS 0)
    message(FATAL_ERROR "Pinned RexLiveless motto hook changed")
  endif()
  string(REPLACE "${motto_at}" "${motto_at}\n    if (motto.starts_with(\"\\x01zone:\")) {\n      Post(\"POST\", \"/api/profile\", {{\"zone\", motto.substr(6)}}, nullptr);\n      return;\n    }" server "${server}")
  string(PREPEND server "#include \"uno_gamer_zone.h\"\n")
  string(REPLACE "${login}" "${login}\n      full_auto::account_age::Reset(static_cast<Backend*>(this));\n      full_auto::account_age::Observe(static_cast<Backend*>(this), me_.xuid, j.at(\"profile\"));" server "${server}")
  string(REPLACE "${sync}" "${sync}\n      full_auto::account_age::Observe(static_cast<Backend*>(this), me_.xuid, j[\"me\"]);" server "${server}")
  string(REPLACE "${signout}" "${signout}\n    full_auto::account_age::Reset(static_cast<Backend*>(this));" server "${server}")
  include("${here}/guide-rules.cmake")
  set(server_adapter "${CMAKE_CURRENT_BINARY_DIR}/rexliveless-account.cpp")
  file(CONFIGURE OUTPUT "${server_adapter}" CONTENT "${server}" @ONLY)
  include("${here}/r130-host-options.cmake")
  target_sources(${target} PRIVATE
    "${here}/r130_host/guide/guide.cpp"
    "${here}/full_auto_version_gate.cpp"
    "${here}/guide_shell.cpp"
    "${here}/lang/guide_shaper.cpp"
    "${here}/r130_host/native_mouse/native_mouse.cpp"
    "${here}/full_auto_crash.cpp"
    "${here}/uno_keyboard.cpp"
    "${here}/guide_texture.cpp"
    "${here}/uno_themes.cpp"
    "${here}/uno_guide_audio.cpp"
    "${here}/online.cpp"
    "${backend}/http.cpp"
    "${server_adapter}"
    "${backend}/mock_backend.cpp"
  )
  target_include_directories(${target} PRIVATE "${here}" "${here}/compat"
      "${backend}" "${REXLIVELESS_SOURCE}/third_party")
  set(fonts "${REXLIVELESS_SOURCE}/assets/fonts")
  foreach(style IN ITEMS Regular Semibold Light)
    string(TOLOWER "${style}" filename)
    set(font "${fonts}/selawik_${filename}.ttf")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${font}")
    file(READ "${font}" bytes HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
    string(APPEND guide_fonts "constexpr unsigned char kGuide${style}[] = {${bytes}};\n")
  endforeach()
  file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/guide_fonts.inc" CONTENT "${guide_fonts}" @ONLY)
  target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  # Voice chat sound: Opus, and WebRTC's echo cancellation, noise suppression and automatic volume (voice.h).
  if(NOT TARGET uno_apm)
    add_subdirectory("${here}/voice_dsp/libs" "${CMAKE_BINARY_DIR}/voice_dsp" EXCLUDE_FROM_ALL)
  endif()
  target_sources(${target} PRIVATE "${here}/voice_dsp/uno_voice_dsp.cpp")
  target_include_directories(${target} PRIVATE "${here}/voice_dsp")
  target_link_libraries(${target} PRIVATE opus uno_apm)
  find_library(FULL_AUTO_SDL3 NAMES SDL3 HINTS "${rexglue_DIR}/../.." REQUIRED)
  target_link_libraries(${target} PRIVATE "${FULL_AUTO_SDL3}")
  if(WIN32)
    set(soundtrack "${here}/soundtrack")
    set(stock_record "${here}/stock_record")
    target_sources(${target} PRIVATE "${stock_record}/stock_record_native.cpp"
                                    "${stock_record}/sdk_stock_read_evidence.cpp")
    target_include_directories(${target} PRIVATE "${stock_record}" "${here}/challenges")
    target_include_directories("${target}_recompiled" PRIVATE "${stock_record}")
    if(NOT TARGET "${target}_recompiled")
      message(FATAL_ERROR "The local Full Auto soundtrack requires the pinned codegen target.")
    endif()
    target_sources(${target} PRIVATE "${soundtrack}/full_auto_soundtrack.cpp")
    target_include_directories(${target} PRIVATE "${soundtrack}")
    target_include_directories("${target}_recompiled" PRIVATE "${soundtrack}")
    target_link_libraries(${target} PRIVATE bcrypt)
  endif()

  add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${fonts}/OFL.txt" "$<TARGET_FILE_DIR:${target}>/selawik-OFL.txt" VERBATIM)
  include("${here}/GuestBridge.cmake")
  full_auto_attach_guest_bridge(${target} "${backend}" "${here}")
  set(RECOMP_ACHIEVEMENTS_SOURCE "" CACHE PATH "Recomp Achievements source checkout")
  if(RECOMP_ACHIEVEMENTS_SOURCE)
    add_subdirectory("${RECOMP_ACHIEVEMENTS_SOURCE}/sdk"
                     "${CMAKE_CURRENT_BINARY_DIR}/recomp-achievements" EXCLUDE_FROM_ALL)
    target_link_libraries(${target} PRIVATE rl_achievements)
    target_compile_definitions(${target} PRIVATE FULL_AUTO_RECOMP_ACHIEVEMENTS)
    add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${RECOMP_ACHIEVEMENTS_SOURCE}/LICENSE"
      "$<TARGET_FILE_DIR:${target}>/recomp-achievements-LICENSE.txt" VERBATIM)
  endif()
  if(NOT WIN32)
    target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS})
  endif()
endfunction()
