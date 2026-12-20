# Audio engine (DECOMP-23): replaces XAudio2 and XACT 3 with an SDL3 audio
# stream fed by a software mixer that plays the importer's converted banks.
add_library(squabble_audio STATIC
  AudioDevice.cpp
  AudioManager.cpp
  GameSounds.cpp
  Mixer.cpp
  MusicManager.cpp
  SoundBank.cpp
  StbVorbis.c
  WaveData.cpp
  XactData.cpp
  XactEngine.cpp)
target_include_directories(squabble_audio PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_audio PUBLIC squabble_platform squabble_engine)
# stb_vorbis (public domain / MIT, vendored in third_party/) is noisy under -Wall.
set_source_files_properties(StbVorbis.c PROPERTIES COMPILE_OPTIONS
  "$<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-w>;$<$<C_COMPILER_ID:MSVC>:/w>")
