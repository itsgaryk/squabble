# Lua 5.1.5 (MIT, see COPYRIGHT), unmodified sources from the official release.
# Quarrel linked Lua 5.1.4 statically; 5.1.5 is the bug-fix release of the same
# language and C API. Only the core and the libraries the game opens are built:
# base (with coroutine), string, table and math. io, os, package and linit are
# left out on purpose (the original never opened them and os.execute does not
# exist on iOS).
add_library(squabble_lua STATIC
  src/lapi.c src/lcode.c src/ldebug.c src/ldo.c src/ldump.c src/lfunc.c
  src/lgc.c src/llex.c src/lmem.c src/lobject.c src/lopcodes.c src/lparser.c
  src/lstate.c src/lstring.c src/ltable.c src/ltm.c src/lundump.c src/lvm.c
  src/lzio.c src/lauxlib.c src/lbaselib.c src/ldblib.c src/lmathlib.c
  src/lstrlib.c src/ltablib.c)
set_target_properties(squabble_lua PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
target_include_directories(squabble_lua PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
if(MSVC)
  target_compile_options(squabble_lua PRIVATE /w)
else()
  target_compile_options(squabble_lua PRIVATE -w)
endif()
