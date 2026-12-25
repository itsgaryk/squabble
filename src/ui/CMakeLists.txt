# Front end (DECOMP-26): the XUI subset on the imported scene JSON
# (UI/<Scene>.json from GameProject.xzp), the CXuiScene / CMenuButton
# framework and the game's menu scenes, drawn with squabble_render.
add_library(squabble_ui STATIC
  AchievementsScene.cpp
  AvatarHud.cpp
  BadgeFlight.cpp
  Button.cpp
  ButtonPill.cpp
  CardRows.cpp
  CeremonyHud.cpp
  ConfirmBox.cpp
  CornerButtons.cpp
  EntityText.cpp
  FrontEnd.cpp
  HelpScenes.cpp
  HudCanvas.cpp
  HudTimer.cpp
  InfoBar.cpp
  MatchReview.cpp
  LuaHosts.cpp
  MapHud.cpp
  SlidingPrompt.cpp
  MatchHud.cpp
  MatchSetupScenes.cpp
  NameEntryScene.cpp
  OnlineScenes.cpp
  PointerHit.cpp
  QuarrelHud.cpp
  Scene.cpp
  Scenes.cpp
  SelectionList.cpp
  WordEntry.cpp
  Xui.cpp)
target_include_directories(squabble_ui PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_ui PUBLIC squabble_render squabble_script squabble_engine squabble_game squabble_input squabble_platform squabble_effects)
