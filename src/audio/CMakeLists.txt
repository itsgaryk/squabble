add_library(squabble_audio STATIC Module.cpp)
target_include_directories(squabble_audio PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_audio PUBLIC squabble_platform)
