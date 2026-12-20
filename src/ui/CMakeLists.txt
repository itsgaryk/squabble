add_library(squabble_ui STATIC Module.cpp)
target_include_directories(squabble_ui PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(squabble_ui PUBLIC squabble_platform)
