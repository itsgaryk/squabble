# "Squabble Launcher.exe": imports the player's game file, checks it, and starts
# the game in the chosen window mode and resolution. Plain Win32, no toolkit.
enable_language(RC)
add_executable(squabble-launcher WIN32 Launcher.cpp Launcher.rc)
set_target_properties(squabble-launcher PROPERTIES OUTPUT_NAME "Squabble Launcher")
target_compile_definitions(squabble-launcher PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(squabble-launcher PRIVATE squabble_import_lib comctl32 comdlg32 shell32 ole32)
squabble_add_manifest(squabble-launcher ${CMAKE_CURRENT_SOURCE_DIR}/Launcher.manifest)
if(MINGW)
  target_link_options(squabble-launcher PRIVATE -municode)
endif()
