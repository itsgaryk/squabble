# The game's version and its date, for the main menu: "1.<commits on main>" and the day of the last commit.
# Both are empty where they can't be known, such as in a shallow clone, and the menu then shows none.
# Read when CMake configures. Set in the cache, so that a project around this one can use them.
set(version "")
set(date "")
find_package(Git QUIET)
if(GIT_FOUND)
  function(squabble_git out)
    execute_process(COMMAND ${GIT_EXECUTABLE} ${ARGN} WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
      OUTPUT_VARIABLE text OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    set(${out} "${text}" PARENT_SCOPE)
  endfunction()
  squabble_git(shallow rev-parse --is-shallow-repository)
  squabble_git(prefix rev-parse --show-prefix)  # not empty in a copy inside somebody else's repository
  if(shallow STREQUAL "false" AND prefix STREQUAL "")
    squabble_git(commits rev-list --count HEAD)
    squabble_git(date show -s --format=%cs HEAD)
    set(version "1.${commits}")
  endif()
endif()
set(SQUABBLE_VERSION "${version}" CACHE INTERNAL "")
set(SQUABBLE_VERSION_DATE "${date}" CACHE INTERNAL "")
message(STATUS "Squabble version: ${version} ${date}")
