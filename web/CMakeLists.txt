# The web version: the page around the game (page/) and the browser's importer. The game itself is
# built in src/app. Everything a web server needs ends up in <build>/web/site, apart from the sound
# converter, which web/sound/build.sh puts there. web/build.sh does it all.
set(SITE ${CMAKE_CURRENT_BINARY_DIR}/site)

add_executable(squabble-web-import WebImport.cpp)
target_link_libraries(squabble-web-import PRIVATE squabble_import_lib)
set_target_properties(squabble-web-import PROPERTIES OUTPUT_NAME import RUNTIME_OUTPUT_DIRECTORY ${SITE})
target_link_options(squabble-web-import PRIVATE
  -sENVIRONMENT=worker -sMODULARIZE -sEXPORT_NAME=ImportModule -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=1MB
  -sEXPORTED_RUNTIME_METHODS=ccall,FS,WORKERFS -lworkerfs.js)

if(SQUABBLE_BUILD_GAME)
  set_target_properties(squabble PROPERTIES OUTPUT_NAME game SUFFIX .js RUNTIME_OUTPUT_DIRECTORY ${SITE})
  target_link_options(squabble PRIVATE
    -sENVIRONMENT=web -sMODULARIZE -sEXPORT_NAME=GameModule -sINVOKE_RUN=0 -sALLOW_MEMORY_GROWTH -sSTACK_SIZE=1MB
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
    -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,ENV,callMain -lidbfs.js)
endif()

# Which importer the page expects: game data from another one has to be imported again.
file(MAKE_DIRECTORY ${SITE})
file(GENERATE OUTPUT ${SITE}/build.js CONTENT "const kImporterId = \"${SQUABBLE_IMPORTER_ID}\";\n")

file(GLOB PAGE_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/page/*)
add_custom_target(squabble-web-page ALL
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PAGE_FILES} ${SITE}
  DEPENDS ${PAGE_FILES})
