# Lua 5.1.5 (vendored)

* Upstream: Lua 5.1.5 by Lua.org, PUC-Rio, MIT licence (see `COPYRIGHT`).
* Source: the unmodified `lua-5.1.5` tree as mirrored in the `third-party/lua51`
  directory of the lupa 2.4 source distribution (lua.org and the GitHub archive
  were not reachable from the build machine). `LUA_RELEASE` is `"Lua 5.1.5"`.
* Kept: `COPYRIGHT`, `README`, the library sources in `src/` and `etc/lua.hpp`
  (copied to `src/`). Dropped: the stand-alone `lua`/`luac` programs, docs, tests.
* Built by `CMakeLists.txt` as the static library `squabble_lua`, linked into
  `squabble_script`. No source file is modified.

Quarrel itself shipped Lua 5.1.4; 5.1.5 only fixes bugs in it.
