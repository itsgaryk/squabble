# Engine library: everything except the entry point, so tests and tools can link it.
add_library(squabble_engine STATIC
  platform/Platform.cpp
)
target_include_directories(squabble_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(squabble_engine PUBLIC SDL3::SDL3)

if(SQUABBLE_BUILD_GAME)
  add_executable(squabble app/Main.cpp)
  target_link_libraries(squabble PRIVATE squabble_engine)
  if(EMSCRIPTEN)
    set_target_properties(squabble PROPERTIES SUFFIX ".html")
  endif()
endif()
