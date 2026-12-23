# squabble_add_manifest(target file): puts a manifest in a Windows program.
# Does nothing on other platforms.
function(squabble_add_manifest target file)
  if(MSVC)
    target_sources(${target} PRIVATE ${file})  # merged with the linker's own
  elseif(MINGW)
    set(rc ${CMAKE_CURRENT_BINARY_DIR}/${target}-manifest.rc)
    file(CONFIGURE OUTPUT ${rc} CONTENT "1 24 \"@file@\"\n" @ONLY)
    enable_language(RC)
    target_sources(${target} PRIVATE ${rc})
  endif()
endfunction()
