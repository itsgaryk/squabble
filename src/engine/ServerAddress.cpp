#include "engine/ServerAddress.h"

#include <algorithm>

namespace XBJam {

namespace {

constexpr std::string_view kSecure = "wss://", kPlain = "ws://";

bool TakePrefix(std::string& s, std::string_view prefix) {
    if (!std::string_view(s).starts_with(prefix)) return false;
    s.erase(0, prefix.size());
    return true;
}

bool IsAddressChar(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ':' || c == '/' || c == '_';
}

}  // namespace

std::string CleanServerAddress(std::string_view typed) {
    std::string s;
    for (const char c : typed)
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') s += c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
    if (s.empty()) return kDefaultServer;
    const bool plain = TakePrefix(s, kPlain) || TakePrefix(s, "http://");
    if (!plain && !TakePrefix(s, kSecure)) TakePrefix(s, "https://");
    while (!s.empty() && s.back() == '/') s.pop_back();
    if (s.empty() || s.front() == '/' || s.front() == ':' || s.front() == '-' || s.find("//") != s.npos ||
        !std::all_of(s.begin(), s.end(), IsAddressChar))
        return {};
    return std::string(plain ? kPlain : kSecure) + s;
}

std::string ShownServerAddress(std::string_view address) {
    return std::string(address.starts_with(kSecure) ? address.substr(kSecure.size()) : address);
}

} // namespace XBJam
