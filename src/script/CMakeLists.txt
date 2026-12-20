add_library(squabble_script STATIC Module.cpp)
target_include_directories(squabble_script PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_script PUBLIC squabble_platform)
