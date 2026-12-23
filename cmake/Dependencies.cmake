# Third-party dependencies, fetched at configure time.
# Pin every dependency to a tag; bump deliberately.
include(FetchContent)

if(ANDROID)
  # SDLActivity's JNI entry points live in libSDL3.so.
  set(SDL_SHARED ON CACHE BOOL "" FORCE)
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
else()
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
endif()
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
  GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
  GIT_TAG release-3.4.8
  GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SDL3)

# The connection to the room server (src/online/WebSocket.cpp). Elsewhere online matches are not there yet.
if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
  option(SQUABBLE_ONLINE "Build the connection for online matches (libcurl)" ON)
endif()
if(SQUABBLE_ONLINE)
  # A function, so that BUILD_SHARED_LIBS and the like stay curl's.
  function(squabble_add_curl)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_STATIC_LIBS ON)
    set(BUILD_TESTING OFF)
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    # Only HTTP and WebSocket, with the system's own certificates on Windows (Schannel).
    foreach(p DICT FILE FTP GOPHER IMAP IPFS LDAP LDAPS MQTT POP3 RTSP SMB SMTP TELNET TFTP)
      set(CURL_DISABLE_${p} ON)
    endforeach()
    if(WIN32)
      set(CURL_USE_SCHANNEL ON)
      set(CURL_STATIC_CRT ON)
    else()
      set(CURL_USE_OPENSSL ON)
    endif()
    foreach(o BUILD_CURL_EXE BUILD_LIBCURL_DOCS BUILD_MISC_DOCS ENABLE_CURL_MANUAL CURL_USE_LIBPSL
              CURL_USE_LIBSSH2 USE_NGHTTP2 USE_LIBIDN2)
      set(${o} OFF)
    endforeach()
    foreach(o CURL_ZLIB CURL_BROTLI CURL_ZSTD)  # no option()s, so a normal variable is lost
      set(${o} OFF CACHE STRING "" FORCE)
    endforeach()
    set(CURL_DISABLE_INSTALL ON)
    FetchContent_Declare(curl
      GIT_REPOSITORY https://github.com/curl/curl.git
      GIT_TAG curl-8_24_0
      GIT_SHALLOW TRUE
      EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(curl)
  endfunction()
  squabble_add_curl()
endif()
