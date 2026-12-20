# squabble_import_lib holds the importer core (sources, converter registry,
# driver) and every converter. It is an OBJECT library so converters that only
# self-register (SQUABBLE_IMPORT_CONVERTER) are never dropped by the linker.
#
# Converters live in converters/<area>/ with their own CMakeLists.txt doing
#   target_sources(squabble_import_lib PRIVATE Foo.cpp)
# so importer lanes don't edit the same file. See core/Converter.h.
add_library(squabble_import_lib OBJECT
  core/Converter.cpp
  core/Importer.cpp
  core/SourceFileSystem.cpp
  core/StfsSource.cpp
  core/ZipSource.cpp)
target_include_directories(squabble_import_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(squabble_import_lib PUBLIC squabble_runtime PRIVATE squabble_miniz)

# miniz 3.0.2 (MIT), vendored unchanged: zip reading for packaged input.
add_library(squabble_miniz STATIC third_party/miniz/miniz.c)
target_include_directories(squabble_miniz PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/third_party/miniz)
target_compile_definitions(squabble_miniz PUBLIC MINIZ_NO_ZLIB_COMPATIBLE_NAMES)
file(GLOB _converter_dirs LIST_DIRECTORIES true ${CMAKE_CURRENT_SOURCE_DIR}/converters/*)
foreach(d IN LISTS _converter_dirs)
  if(IS_DIRECTORY ${d} AND EXISTS ${d}/CMakeLists.txt)
    add_subdirectory(${d})
  endif()
endforeach()

add_executable(squabble-import ImporterMain.cpp)
target_link_libraries(squabble-import PRIVATE squabble_import_lib)
