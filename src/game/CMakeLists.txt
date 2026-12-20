add_library(squabble_game STATIC
    AIData.cpp
    Game.cpp
    Map.cpp
    PlayerArtificial.cpp
    Quarrel.cpp
    Random.cpp
    WordList.cpp)
target_include_directories(squabble_game PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_game PUBLIC squabble_platform)
