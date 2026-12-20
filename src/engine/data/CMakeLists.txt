# Runtime loaders for the formats squabble-import writes (JSON, levels,
# LittlePeople animations, string tables, dictionaries). Lane: Importer core
# (DECOMP-17).
target_sources(squabble_engine PRIVATE
  Dictionary.cpp
  Json.cpp
  LevelData.cpp
  LittlePersonAnimation.cpp
  StringTable.cpp)
