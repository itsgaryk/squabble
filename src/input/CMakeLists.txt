# Input (DECOMP-36, DECOMP-27): the XBJam input manager reconstructed over an
# XInput-like device layer, its SDL3 backend (gamepads, keyboard, mouse,
# touch), front-end pad repeat, the game's input gate and rumble patterns.
add_library(squabble_input STATIC
  FrontEndInput.cpp
  GameInput.cpp
  InputKind.cpp
  InputManager.cpp
  PointerInput.cpp
  SdlInputDevices.cpp
  TextInput.cpp
  TactileFeedback.cpp)
target_include_directories(squabble_input PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_input PUBLIC squabble_platform squabble_engine)
