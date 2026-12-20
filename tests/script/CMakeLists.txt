# XBJam Lua host and engine bindings. Inline Lua only; ScriptAssetTests reads
# the real scripts from $SQUABBLE_ASSETS or $QUARREL_PACKAGE and skips without.
add_executable(squabble_script_tests main.cpp ScriptTests.cpp ScriptAssetTests.cpp EngineLuaManagerTests.cpp)
target_link_libraries(squabble_script_tests PRIVATE squabble_script squabble_test_support)
add_test(NAME script COMMAND squabble_script_tests)
