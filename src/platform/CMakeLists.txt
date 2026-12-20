add_library(squabble_platform STATIC Platform.cpp)
target_include_directories(squabble_platform PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_platform PUBLIC SDL3::SDL3)
