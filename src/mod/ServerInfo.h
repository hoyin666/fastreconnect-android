#pragma once

#include <string>

namespace fastreconnect {
struct ServerInfo {
    std::string host;
    int port = 19132;
    std::string name;
    [[nodiscard]] bool isValid() const { return !host.empty() && port > 0 && port <= 65535; }
    void clear() { host.clear(); port = 19132; name.clear(); }
};
} // namespace fastreconnect
