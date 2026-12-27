# Game wiring (DECOMP-44/45/51): connects the engine, draw, audio, script and
# game modules the way CGlobals and the loading steps did, plus the executable.
add_library(squabble_app STATIC
  AchievementPopup.cpp
  Achievements.cpp
  BadgeExtras.cpp
  FrontEndHost.cpp
  GameAudio.cpp
  GameGlobals.cpp
  LevelView.cpp
  LittlePeople.cpp
  SpeechBubble.cpp
  SpoilsMeter.cpp
  GameCamera.cpp
  MatchAvatars.cpp
  LevelPanel.cpp
  MatchCeremony.cpp
  MatchChests.cpp
  MatchConfirm.cpp
  MatchHost.cpp
  MatchReviewData.cpp
  MatchInput.cpp
  MatchMap.cpp
  Selector.cpp
  TerritoryVisual.cpp
  MatchState.cpp
  MatchTips.cpp
  MatchTurn.cpp
  OnlineMatch.cpp
  OnlineRoom.cpp
  OwnText.cpp
  PlayerProfile.cpp
  IntroView.cpp
  PlayPalView.cpp
  Popup.cpp
  QuarrelCeremony.cpp
  QuarrelResult.cpp
  QuarrelScreen.cpp
  ScriptRenderer.cpp
  Screenshot.cpp
  Version.cpp)
set_source_files_properties(Version.cpp PROPERTIES COMPILE_DEFINITIONS
  "SQUABBLE_VERSION=\"${SQUABBLE_VERSION}\";SQUABBLE_VERSION_DATE=\"${SQUABBLE_VERSION_DATE}\"")
target_include_directories(squabble_app PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_app PUBLIC
  squabble_engine squabble_render squabble_audio squabble_script squabble_game squabble_online squabble_input squabble_ui squabble_effects squabble_platform)

if(SQUABBLE_BUILD_GAME)
  if(ANDROID)
    # SDLActivity loads libmain.so and calls SDL_main in it.
    add_library(squabble SHARED Main.cpp)
    set_target_properties(squabble PROPERTIES OUTPUT_NAME main)
  else()
    add_executable(squabble Main.cpp)
  endif()
  target_link_libraries(squabble PRIVATE squabble_runtime)
  squabble_add_manifest(squabble ${PROJECT_SOURCE_DIR}/cmake/Utf8.manifest)
endif()
