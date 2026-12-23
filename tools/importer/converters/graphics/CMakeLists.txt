# Graphics converters: XBJam texture packs and XBG models.
target_sources(squabble_import_lib PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/TexturePack.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/FontDescription.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/XbgModel.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/GltfWriter.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/GraphicsConverter.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/GraphicsRegistry.cpp)
target_include_directories(squabble_import_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

if(EMSCRIPTEN)
  return()
endif()

add_executable(squabble-graphics GraphicsTool.cpp)
target_link_libraries(squabble-graphics PRIVATE squabble_import_lib)

if(SQUABBLE_BUILD_TESTS)
  add_executable(squabble_graphics_tests tests/GraphicsTests.cpp)
  target_link_libraries(squabble_graphics_tests PRIVATE squabble_import_lib)
  add_test(NAME squabble_graphics_tests COMMAND squabble_graphics_tests)
endif()
