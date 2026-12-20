# Input tests (DECOMP-36, DECOMP-27): fake devices and synthetic SDL events,
# no game data and no real controllers.
add_executable(squabble_input_tests InputTests.cpp)
target_link_libraries(squabble_input_tests PRIVATE squabble_input squabble_test_support)
add_test(NAME squabble_input_tests COMMAND squabble_input_tests)
