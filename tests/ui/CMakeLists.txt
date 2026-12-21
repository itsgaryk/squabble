# Front end (src/ui). UiAssetTests reads $SQUABBLE_ASSETS/UI and skips without it.
add_executable(squabble_ui_tests main.cpp UiTests.cpp PointerTests.cpp)
target_link_libraries(squabble_ui_tests PRIVATE squabble_ui squabble_test_support)
add_test(NAME ui COMMAND squabble_ui_tests)

# GPU smoke test on imported data (SKIP without $SQUABBLE_ASSETS or GL).
add_executable(squabble_ui_smoke UiSmoke.cpp)
target_link_libraries(squabble_ui_smoke PRIVATE squabble_ui)
add_test(NAME ui_smoke COMMAND squabble_ui_smoke)
