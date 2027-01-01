#pragma once
#include <string>
#include <cstdlib>
#if defined(SLIPSTREAM_PLAYTEST) && defined(__linux__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
#include <arpa/inet.h>
#include <charconv>
#endif

namespace playtest {
// Only the private Linux preview opts in, for this process only. Neither
// a missing endpoint nor an invalid one falls back to the public relay.
inline std::string roomURL(const char *setting) {
#if defined(SLIPSTREAM_PLAYTEST) && defined(__linux__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    if (!setting) return {};
    std::string input(setting);
    const auto colon = input.find(':');
    if (colon == std::string::npos) return {};
    in_addr addr{};
    const std::string ip = input.substr(0, colon);
    if (inet_pton(AF_INET, ip.c_str(), &addr) != 1) return {};
    auto n = ntohl(addr.s_addr);
    if (n != 0x7f000001u && n >> 24 != 10 && n >> 20 != 0xac1 && n >> 16 != 0xc0a8) return {};
    unsigned port = 0;
    auto end = input.data() + input.size();
    auto result = std::from_chars(input.data() + colon + 1, end, port);
    if (result.ec != std::errc{} || result.ptr != end || port < 1024 || port > 65535) return {};
    return "http://" + ip + ":" + std::to_string(port) + "/slipstream/rooms/";
#else
    (void)setting;
    return {};
#endif
}
inline const std::string &relay() {
#ifdef SLIPSTREAM_PLAYTEST
    static const std::string address = roomURL(std::getenv("SLIPSTREAM_LAN_ROOM"));
#else
    static const std::string address;
#endif
    return address;
}
}
