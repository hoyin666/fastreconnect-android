#pragma once

#include <string>
#include <string_view>

#include <pl/Config.hpp>

namespace fastreconnect {

struct ModConfig {
    int version = 3;
    bool enabled = true;
    // 斷線之後等幾多秒先試第一次。伺服器重開通常要 10-60 秒，
    // 設 5 秒係平衡：唔會即刻撞返去未開好嘅伺服器，唔會等太耐。
    double delaySeconds = 5.0;
    // 連續失敗最多試幾多次。5 秒 x 20 次 = 最多等 100 秒。
    int maxAttempts = 20;
    // 被 Kick 都試唔試。true = 試，false = 只試 Timeout / 網絡錯。
    // 注意：Android 攞唔到真正嘅斷線原因，Hook 嗰條路永遠係 Unknown，
    // 所以呢個設定喺 v3 仍然未能完全做到——v3 用畫面名去分
    // 「伺服器斷連」同「自己離開」（見 ReconnectManager），
    // 而唔係用真正嘅 DisconnectFailReason。
    bool reconnectOnKick = true;
    // 目標伺服器。v2 要手動填，因為 Android 冇已驗證嘅方法
    // 自動記低最後伺服器嘅 host / port（Windows 版係 Hook
    // ClientInstance::setGameConnectionInfo 攞 Social::GameConnectionInfo，
    // 但係 BedrockTools 成個 repo 都冇呢個函數嘅 signature）。
    // 喺 LeviLauncher 嘅 Mod 設定入面填你成日玩嗰個伺服器，例：
    // lastServerHost = "play.example.com"，lastServerPort = 19132。
    // 留空 = 唔知連返邊度，斷線嗰陣唔會試。
    std::string lastServerHost;
    int lastServerPort = 19132;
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
        if (name == "lastServerHost")
            return {.title = "Server host", .description = "Third-party server to reconnect to, e.g. play.example.com. Leave empty to disable."};
        if (name == "lastServerPort")
            return {.title = "Server port", .description = "Port of the server above, usually 19132."};
        if (name == "message") return {.title = "Message", .description = "Message written to the log when the mod is enabled."};
        return {};
    }
};
