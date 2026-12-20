# Engine core tests (DECOMP-21). No game data needed.
add_executable(squabble_engine_tests EngineTests.cpp)
target_link_libraries(squabble_engine_tests PRIVATE squabble_engine)
add_test(NAME squabble_engine_tests COMMAND squabble_engine_tests)

# Smoke test: the game boots headless with the no-op managers and runs frames.
if(TARGET squabble)
  add_test(NAME squabble_headless_smoke COMMAND squabble --headless --frames 5)
  set_tests_properties(squabble_headless_smoke PROPERTIES
    ENVIRONMENT "SQUABBLE_PREF_PATH=${CMAKE_CURRENT_BINARY_DIR}/pref/;SQUABBLE_ASSETS=${CMAKE_CURRENT_BINARY_DIR}/assets/"
    TIMEOUT 30)
endif()
