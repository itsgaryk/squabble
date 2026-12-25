#pragma once
// The address of the room server for online matches (docs/ROOM_SERVER.md): the project's own, unless the player
// has given another one in the launcher or with --online-server.
#include <string>
#include <string_view>

namespace XBJam {

inline constexpr char kDefaultServer[] = "wss://squabble-rooms.itsgaryk.workers.dev";

// What to connect to for an address as somebody types it: "rooms.example.com", "https://rooms.example.com/" or
// "ws://192.168.0.2:8787". Without ws:// or http:// the connection is a secure one. The default for nothing;
// empty if it can't be an address.
std::string CleanServerAddress(std::string_view typed);

// The same for the player to read: without wss://.
std::string ShownServerAddress(std::string_view address);

} // namespace XBJam
