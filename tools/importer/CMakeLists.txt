# Converters live in converters/<area>/ with their own CMakeLists adding sources
# to squabble_import_lib, so importer lanes don't edit the same file.
add_library(squabble_import_lib STATIC ImporterLib.cpp)
target_include_directories(squabble_import_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(squabble_import_lib PUBLIC squabble_runtime)
file(GLOB _converter_dirs LIST_DIRECTORIES true ${CMAKE_CURRENT_SOURCE_DIR}/converters/*)
foreach(d IN LISTS _converter_dirs)
  if(IS_DIRECTORY ${d} AND EXISTS ${d}/CMakeLists.txt)
    add_subdirectory(${d})
  endif()
endforeach()

add_executable(squabble-import ImporterMain.cpp)
target_link_libraries(squabble-import PRIVATE squabble_import_lib)
