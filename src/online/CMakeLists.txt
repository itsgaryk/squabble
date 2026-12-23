add_library(squabble_online STATIC
    Feed.cpp
    MatchCore.cpp
    Protocol.cpp
    Referee.cpp)
target_include_directories(squabble_online PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_online PUBLIC squabble_game)
