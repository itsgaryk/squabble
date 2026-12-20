# XBJam draw engine (DECOMP-22): render manager, render trees, textures,
# models, particles, post-processing, and the OpenGL ES 3.0 / WebGL 2 backend.
add_library(squabble_render STATIC
  AssetSource.cpp
  BitmapText.cpp
  Camera.cpp
  FontGlyphs.cpp
  Json.cpp
  Model.cpp
  NullRenderDevice.cpp
  Objects2D.cpp
  Objects3D.cpp
  Particles.cpp
  PostProcess.cpp
  RenderDevice.cpp
  RenderManager.cpp
  RenderObject.cpp
  RenderTree3D.cpp
  Sprite.cpp
  SpriteBatch.cpp
  Texture.cpp
  Viewport.cpp
  gles3/GLApi.cpp
  gles3/GLES3Device.cpp
  gles3/Shaders.cpp)
target_include_directories(squabble_render PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_render PUBLIC squabble_engine squabble_platform)

if(SQUABBLE_BUILD_TESTS AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
  add_executable(squabble_render_tests tests/RenderTests.cpp)
  target_link_libraries(squabble_render_tests PRIVATE squabble_render)
  add_test(NAME squabble_render_tests COMMAND squabble_render_tests)
  # GPU smoke test: renders a frame through the GLES3 backend when a GL context
  # can be created (skips itself otherwise, e.g. on headless CI).
  add_executable(squabble_render_smoke tests/RenderSmoke.cpp)
  target_link_libraries(squabble_render_smoke PRIVATE squabble_render)
  add_test(NAME squabble_render_smoke COMMAND squabble_render_smoke)
endif()
