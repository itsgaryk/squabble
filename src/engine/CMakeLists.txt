add_library(squabble_engine STATIC Module.cpp)
target_include_directories(squabble_engine PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_engine PUBLIC squabble_platform)
add_subdirectory(data)
