# Audio engine tests (DECOMP-23): synthetic tones only, no game data. The
# RealBanks test runs when SQUABBLE_ASSETS points at an imported asset folder.
add_executable(squabble_audio_tests AudioTests.cpp GameSoundsTests.cpp)
target_link_libraries(squabble_audio_tests PRIVATE squabble_audio squabble_test_support)
add_test(NAME squabble_audio_tests COMMAND squabble_audio_tests)
