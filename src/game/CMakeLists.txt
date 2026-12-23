add_library(squabble_game STATIC
    AIData.cpp
    ArtificialController.cpp
    ArtificialTurn.cpp
    ChallengeData.cpp
    EngineData.cpp
    Game.cpp
    Map.cpp
    MapCursor.cpp
    PlayerArtificial.cpp
    PlayerData.cpp
    PlayerHuman.cpp
    Quarrel.cpp
    QuarrelOutcome.cpp
    Random.cpp
    StartingPositions.cpp
    WordList.cpp)
target_include_directories(squabble_game PUBLIC ${PROJECT_SOURCE_DIR}/src)
# squabble_engine provides the imported-asset loaders used by EngineData.cpp.
target_link_libraries(squabble_game PUBLIC squabble_engine squabble_platform)
