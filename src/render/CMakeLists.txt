add_library(squabble_render STATIC Module.cpp)
target_include_directories(squabble_render PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_render PUBLIC squabble_platform)
