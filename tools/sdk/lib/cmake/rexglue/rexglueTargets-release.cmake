#----------------------------------------------------------------
# Generated CMake target import file for configuration "Release".
#----------------------------------------------------------------

# Commands may need to know the format version.
set(CMAKE_IMPORT_FILE_VERSION 1)

# Import target "rex::base" for configuration "Release"
set_property(TARGET rex::base APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::base PROPERTIES
  IMPORTED_IMPLIB_RELEASE "${_IMPORT_PREFIX}/lib/rexbase.lib"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/bin/rexbase.dll"
  )

list(APPEND _cmake_import_check_targets rex::base )
list(APPEND _cmake_import_check_files_for_rex::base "${_IMPORT_PREFIX}/lib/rexbase.lib" "${_IMPORT_PREFIX}/bin/rexbase.dll" )

# Import target "rex::ppc" for configuration "Release"
set_property(TARGET rex::ppc APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::ppc PROPERTIES
  IMPORTED_IMPLIB_RELEASE "${_IMPORT_PREFIX}/lib/rexppc.lib"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/bin/rexppc.dll"
  )

list(APPEND _cmake_import_check_targets rex::ppc )
list(APPEND _cmake_import_check_files_for_rex::ppc "${_IMPORT_PREFIX}/lib/rexppc.lib" "${_IMPORT_PREFIX}/bin/rexppc.dll" )

# Import target "rex::xenos" for configuration "Release"
set_property(TARGET rex::xenos APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::xenos PROPERTIES
  IMPORTED_LINK_INTERFACE_LANGUAGES_RELEASE "CXX"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/rexxenos.lib"
  )

list(APPEND _cmake_import_check_targets rex::xenos )
list(APPEND _cmake_import_check_files_for_rex::xenos "${_IMPORT_PREFIX}/lib/rexxenos.lib" )

# Import target "rex::kernel" for configuration "Release"
set_property(TARGET rex::kernel APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::kernel PROPERTIES
  IMPORTED_IMPLIB_RELEASE "${_IMPORT_PREFIX}/lib/rexkernel.lib"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/bin/rexkernel.dll"
  )

list(APPEND _cmake_import_check_targets rex::kernel )
list(APPEND _cmake_import_check_files_for_rex::kernel "${_IMPORT_PREFIX}/lib/rexkernel.lib" "${_IMPORT_PREFIX}/bin/rexkernel.dll" )

# Import target "rex::xam" for configuration "Release"
set_property(TARGET rex::xam APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::xam PROPERTIES
  IMPORTED_IMPLIB_RELEASE "${_IMPORT_PREFIX}/lib/rexxam.lib"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/bin/rexxam.dll"
  )

list(APPEND _cmake_import_check_targets rex::xam )
list(APPEND _cmake_import_check_files_for_rex::xam "${_IMPORT_PREFIX}/lib/rexxam.lib" "${_IMPORT_PREFIX}/bin/rexxam.dll" )

# Import target "rex::app" for configuration "Release"
set_property(TARGET rex::app APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::app PROPERTIES
  IMPORTED_IMPLIB_RELEASE "${_IMPORT_PREFIX}/lib/rexapp.lib"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/bin/rexapp.dll"
  )

list(APPEND _cmake_import_check_targets rex::app )
list(APPEND _cmake_import_check_files_for_rex::app "${_IMPORT_PREFIX}/lib/rexapp.lib" "${_IMPORT_PREFIX}/bin/rexapp.dll" )

# Import target "rex::xbdm" for configuration "Release"
set_property(TARGET rex::xbdm APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::xbdm PROPERTIES
  IMPORTED_IMPLIB_RELEASE "${_IMPORT_PREFIX}/lib/rexxbdm.lib"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/bin/rexxbdm.dll"
  )

list(APPEND _cmake_import_check_targets rex::xbdm )
list(APPEND _cmake_import_check_files_for_rex::xbdm "${_IMPORT_PREFIX}/lib/rexxbdm.lib" "${_IMPORT_PREFIX}/bin/rexxbdm.dll" )

# Import target "rex::tlsf" for configuration "Release"
set_property(TARGET rex::tlsf APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::tlsf PROPERTIES
  IMPORTED_LINK_INTERFACE_LANGUAGES_RELEASE "C"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/lib/tlsf.lib"
  )

list(APPEND _cmake_import_check_targets rex::tlsf )
list(APPEND _cmake_import_check_files_for_rex::tlsf "${_IMPORT_PREFIX}/lib/tlsf.lib" )

# Import target "rex::TracyClient" for configuration "Release"
set_property(TARGET rex::TracyClient APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::TracyClient PROPERTIES
  IMPORTED_IMPLIB_RELEASE "${_IMPORT_PREFIX}/lib/TracyClient.lib"
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/bin/TracyClient.dll"
  )

list(APPEND _cmake_import_check_targets rex::TracyClient )
list(APPEND _cmake_import_check_files_for_rex::TracyClient "${_IMPORT_PREFIX}/lib/TracyClient.lib" "${_IMPORT_PREFIX}/bin/TracyClient.dll" )

# Import target "rex::rexglue" for configuration "Release"
set_property(TARGET rex::rexglue APPEND PROPERTY IMPORTED_CONFIGURATIONS RELEASE)
set_target_properties(rex::rexglue PROPERTIES
  IMPORTED_LOCATION_RELEASE "${_IMPORT_PREFIX}/bin/rexglue.exe"
  )

list(APPEND _cmake_import_check_targets rex::rexglue )
list(APPEND _cmake_import_check_files_for_rex::rexglue "${_IMPORT_PREFIX}/bin/rexglue.exe" )

# Commands beyond this point should not need to know the version.
set(CMAKE_IMPORT_FILE_VERSION)
