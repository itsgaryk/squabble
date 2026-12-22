add_executable(squabble_tests TestMain.cpp)
target_link_libraries(squabble_tests PRIVATE squabble_runtime)
add_test(NAME squabble_tests COMMAND squabble_tests)

# The changes the owner asked for that differ from the original (docs/DIFFERENCES.md) are still there.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME deliberate_differences
           COMMAND ${Python3_EXECUTABLE} ${PROJECT_SOURCE_DIR}/tools/check_differences.py)
endif()

# Shared header-only harness (support/Check.h) for module test executables.
add_library(squabble_test_support INTERFACE)
target_include_directories(squabble_test_support INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})

# Each module keeps its tests in tests/<module>/ with its own CMakeLists.txt,
# so parallel branches don't edit this file.
file(GLOB _test_dirs LIST_DIRECTORIES true ${CMAKE_CURRENT_SOURCE_DIR}/*)
foreach(d IN LISTS _test_dirs)
  if(IS_DIRECTORY ${d} AND EXISTS ${d}/CMakeLists.txt)
    add_subdirectory(${d})
  endif()
endforeach()
