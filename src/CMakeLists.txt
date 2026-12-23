# Each module is its own static library in its own directory, so parallel work
# touches separate CMakeLists. Add sources to your module's CMakeLists only.
set(SQUABBLE_MODULES platform engine input render audio script game online ui effects app)
foreach(m IN LISTS SQUABBLE_MODULES)
  add_subdirectory(${m})
endforeach()

# Umbrella target squabble_runtime that links every module (tests, tools and the game use it).
add_library(squabble_runtime INTERFACE)
foreach(m IN LISTS SQUABBLE_MODULES)
  target_link_libraries(squabble_runtime INTERFACE squabble_${m})
endforeach()
# The executable is defined in app/CMakeLists.txt.
