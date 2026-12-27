# XBJam engine core (DECOMP-21): system and managers, main loop, timing,
# entities, scene stack, file loading, save storage.
add_library(squabble_engine STATIC
  App.cpp
  Debug.cpp
  Entity.cpp
  EntityManager.cpp
  File.cpp
  PlayerName.cpp
  SoundVolumes.cpp
  ServerAddress.cpp
  Globals.cpp
  SceneStack.cpp
  Storage.cpp
  Random.cpp
  System.cpp
  TitleStorage.cpp
  Timer.cpp)
target_include_directories(squabble_engine PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_engine PUBLIC squabble_platform)
add_subdirectory(data)
