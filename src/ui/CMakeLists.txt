# Front end (DECOMP-26): the XUI subset on the imported scene JSON
# (UI/<Scene>.json from GameProject.xzp), the CXuiScene / CMenuButton
# framework and the game's menu scenes, drawn with squabble_render.
add_library(squabble_ui STATIC
  Button.cpp
  CeremonyHud.cpp
  EntityText.cpp
  FrontEnd.cpp
  LuaHosts.cpp
  MatchHud.cpp
  MatchSetupScenes.cpp
  PointerHit.cpp
  Scene.cpp
  Scenes.cpp
  SelectionList.cpp
  WordEntry.cpp
  Xui.cpp)
target_include_directories(squabble_ui PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_ui PUBLIC squabble_render squabble_script squabble_engine squabble_game squabble_platform)
