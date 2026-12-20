# Tests for the XBJam Lua host and the engine bindings. They use inline Lua
# snippets only; ScriptAssetTests reads the real scripts from $SQUABBLE_ASSETS
# or $QUARREL_PACKAGE and skips when neither is set.
enable_testing()
add_executable(squabble_script_tests ScriptTests.cpp ScriptAssetTests.cpp TestMain.cpp)
target_link_libraries(squabble_script_tests PRIVATE squabble_script)
add_test(NAME squabble_script_tests COMMAND squabble_script_tests)
