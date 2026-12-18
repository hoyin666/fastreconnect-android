#pragma once

#include <string>

namespace fastreconnect {

// 最後一個成功加入過嘅第三方伺服器。
// 唔存密碼、唔存 Xbox token，只存連線用嘅 host / port / 名。
struct ServerInfo {
    std::string host; // e.g. "play.example.com" or "1.2.3.4"
    int port = 19132;
    std::string name; // 伺服器喺列表顯示嘅名，可以係空

    [[nodiscard]] bool isValid() const { return !host.empty() && port > 0 && port <= 65535; }
    void clear() {
        host.clear();
        port = 19132;
        name.clear();
    }
};

} // namespace fastreconnect
