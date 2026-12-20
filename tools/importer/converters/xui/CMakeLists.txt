# XUI front end (GameProject.xzp): XZP archive and XUR scene/skin decoding.
# Lane: Front end (DECOMP-20).
target_sources(squabble_import_lib PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/XuiFormats.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/XuiSchema.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/XuiConverter.cpp)

if(SQUABBLE_BUILD_TESTS)
  add_executable(squabble_xui_tests tests/XuiTests.cpp)
  target_include_directories(squabble_xui_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/tests)
  target_link_libraries(squabble_xui_tests PRIVATE squabble_import_lib)
  add_test(NAME squabble_xui_tests COMMAND squabble_xui_tests)
endif()
