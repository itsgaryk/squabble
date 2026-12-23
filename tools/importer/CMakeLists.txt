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
  core/Install.cpp
  core/SourceFileSystem.cpp
  core/StfsSource.cpp
  core/ZipSource.cpp)
target_include_directories(squabble_import_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(squabble_import_lib PUBLIC squabble_runtime PRIVATE squabble_miniz)

# ImporterId(): a hash of the importer's sources, so the launcher knows when the
# player's assets come from another version. Line endings don't count.
file(GLOB_RECURSE _id_sources CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/core/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/core/*.h ${CMAKE_CURRENT_SOURCE_DIR}/converters/*.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/converters/*.h)
list(FILTER _id_sources EXCLUDE REGEX "/tests/|/core/Install\\.")
list(SORT _id_sources)
set(_id_hashes "")
foreach(f IN LISTS _id_sources)
  file(READ ${f} _text)
  string(REPLACE "\r\n" "\n" _text "${_text}")
  string(SHA256 _hash "${_text}")
  string(APPEND _id_hashes ${_hash})
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_id_sources})
string(SHA256 _id "${_id_hashes}")
string(SUBSTRING ${_id} 0 16 _id)
set(SQUABBLE_IMPORTER_ID ${_id} CACHE INTERNAL "ImporterId(), for web/CMakeLists.txt")
set_source_files_properties(core/Importer.cpp PROPERTIES COMPILE_DEFINITIONS SQUABBLE_IMPORTER_ID="${_id}")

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

if(EMSCRIPTEN)
  return()  # web/ makes the browser's importer
endif()
add_executable(squabble-import ImporterMain.cpp)
target_link_libraries(squabble-import PRIVATE squabble_import_lib)
squabble_add_manifest(squabble-import ${PROJECT_SOURCE_DIR}/cmake/Utf8.manifest)
