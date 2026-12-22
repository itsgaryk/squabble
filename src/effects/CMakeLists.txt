# The game's effect entities (DECOMP-206): 3D and 2D effects, particles and the
# ambient effect manager behind the Lua table "AmbientEffectManager".
add_library(squabble_effects STATIC
  Ambient.cpp
  Context.cpp
  Effect3D.cpp
  Effects2D.cpp
  Effects2DMore.cpp
  Props.cpp
  Effects3D.cpp
  Particles3D.cpp)
target_include_directories(squabble_effects PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_effects PUBLIC squabble_engine squabble_render squabble_game squabble_script)

if(SQUABBLE_BUILD_TESTS AND NOT EMSCRIPTEN AND NOT ANDROID AND NOT IOS)
  add_executable(squabble_effects_tests tests/EffectsTests.cpp)
  target_link_libraries(squabble_effects_tests PRIVATE squabble_effects)
  add_test(NAME squabble_effects_tests COMMAND squabble_effects_tests)
endif()
