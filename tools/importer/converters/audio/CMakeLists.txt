# XACT audio converter (DECOMP-19): wave banks, sound banks, global settings.
target_sources(squabble_import_lib PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/AudioConverter.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/AudioRegistry.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/WaveDecoder.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/XactGlobalSettings.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/XactSoundBank.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/XactWaveBank.cpp)
target_include_directories(squabble_import_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
find_package(Threads REQUIRED)
target_link_libraries(squabble_import_lib PUBLIC Threads::Threads)

if(EMSCRIPTEN)
  return()
endif()

# Standalone front end (works on a bare media/Audio folder).
add_executable(squabble-import-audio ${CMAKE_CURRENT_SOURCE_DIR}/AudioImportMain.cpp)
target_link_libraries(squabble-import-audio PRIVATE squabble_import_lib)

if(SQUABBLE_BUILD_TESTS)
  add_executable(squabble_audio_import_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/AudioImportTests.cpp)
  target_link_libraries(squabble_audio_import_tests PRIVATE squabble_import_lib)
  add_test(NAME audio_import COMMAND squabble_audio_import_tests)
endif()
