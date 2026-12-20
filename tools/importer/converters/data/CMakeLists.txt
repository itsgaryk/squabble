# Readable data formats: levels, LittlePeople animations, word lists, game text,
# and files copied as-is (Lua scripts, PNG images). Lane: Importer core (DECOMP-17).
target_sources(squabble_import_lib PRIVATE
  CopyConverter.cpp
  DataConverters.cpp
  TextEncoding.cpp
  Xml.cpp)
