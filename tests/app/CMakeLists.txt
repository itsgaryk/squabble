# Game wiring (src/app, src/script/hosts). AppAssetTests boots the game
# headless on $SQUABBLE_ASSETS and skips without it.
add_executable(squabble_app_tests main.cpp AppTests.cpp AppAssetTests.cpp GameAudioTests.cpp LevelViewTests.cpp MatchTests.cpp OnlineMatchTests.cpp)
target_link_libraries(squabble_app_tests PRIVATE squabble_app squabble_test_support)
add_test(NAME app COMMAND squabble_app_tests)
