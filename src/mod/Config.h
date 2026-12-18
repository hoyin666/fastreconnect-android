#pragma once

#include <string>
#include <string_view>

#include <pl/Config.hpp>

namespace fastreconnect {

struct ModConfig {
    int version = 2;
    bool enabled = true;
    // 斷線之後等幾多秒先試第一次。伺服器重開通常要 10-60 秒，
    // 設 5 秒係平衡：唔會即刻撞返去未開好嘅伺服器，唔會等太耐。
    double delaySeconds = 5.0;
    // 連續失敗最多試幾多次。5 秒 x 20 次 = 最多等 100 秒。
    int maxAttempts = 20;
    // 被 Kick 都試唔試。true = 試，false = 只試 Timeout / 網絡錯。
    bool reconnectOnKick = true;
    std::string message = "FastReconnect Android loaded";
};

nlohmann::json makeDefaultConfigJson();
nlohmann::json makeConfigSchemaJson();

} // namespace fastreconnect

template <> struct pl::config::Schema<fastreconnect::ModConfig> {
    static constexpr std::string_view title = "FastReconnect Android";
    static constexpr std::string_view description = "Auto-reconnect to the last third-party server after a kick / timeout.";

    static constexpr FieldSchema field(std::string_view name) {
        if (name == "version") return {.title = "Version", .readOnly = true};
        if (name == "enabled")
            return {.title = "Enabled", .description = "Turns auto-reconnect on or off."};
        if (name == "delaySeconds")
            return {.title = "Delay (seconds)", .description = "Wait this long before the first reconnect attempt."};
        if (name == "maxAttempts")
            return {.title = "Max attempts", .description = "Give up after this many failed attempts in a row."};
        if (name == "reconnectOnKick")
            return {.title = "Reconnect on kick", .description = "Also reconnect when kicked, not only on timeout / network error."};
        if (name == "message") return {.title = "Message", .description = "Message written to the log when the mod is enabled."};
        return {};
    }
};
