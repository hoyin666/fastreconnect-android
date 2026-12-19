#pragma once

// v3 連線地址（anchors）載入器。
//
// 問題：ClientInstance::connectToThirdPartyServer 係遊戲入面嘅 virtual
// 函數，libminecraftpe.so 係 stripped，dlsym 搵唔到佢；BedrockTools
// 1.5.18 亦冇佢嘅 signature。直接估 vtable slot / RVA 係唔可以接受嘅
// （v2 已經因為抄漏一個 "?" 而令成條 pattern 錯位；估錯地址 call 落去
// 輕則閃退，重則叫錯另一個函數）。
//
// 解法（已驗證方法，數字要由工具喺真實 1.26.60.4 二進制上面解出嚟）：
// LiteLDev 官方測試工具 BeDD（LiteLDev/BeDD，android/GameAnchors.cpp）
// 用結構分析由 libminecraftpe.so 入面解出呢啲函數嘅 slot 同 RVA：
// - 由 RTTI typeinfo 名 "14ClientInstance" 搵出 ClientInstance 嘅主 vtable；
// - connectToThirdPartyServer：搵出 _startExternalNetworkWorld 嘅 slot，
//   再喺 vtable 入面搵唯一一個用 BLR 經嗰個 slot 間接呼叫嘅函數；
// - requestLeaveGame / Async：由 .rodata 入面嘅描述字串
//   "virtual void ClientInstance::requestLeaveGame(bool, bool)" 搵 xref；
// - isLeaveGameDone：由 Level::isLeaveGameDone 嘅 forwarder 結構認出嚟；
// - getTopScreenName：由 "pause_screen" 字串嘅 xref 鏈認出嚟；
// - update：由 "textures/ui/pointer" 字串嘅 xref 認出嚟。
// BeDD 仲會用同樣方法驗證埋我哋 v2 已經有嘅 update / getLocalPlayer，
// 所以下面嘅 cross-check 可以話俾我哋知 BeDD 嗰份 anchors 係咪同一個二進制。
//
// 呢個檔案只負責「讀入 + 驗證」嗰份由 BeDD 輸出嘅 JSON，唔會自己估任何
// 地址。JSON 格式就係 BeDD GameAnchors::toJson() 嘅格式（見
// anchors.example.json），再加一個頂層 "mcVersion" 欄位等我哋核對版本。
// 未有有效嘅 anchors.json 之前，connectAvailable() 係 false，
// ReconnectManager 會行返 v2.1 嘅行為（只偵測、只 log，唔會真連）。
//
// 安全規則（fail closed）：
// - mcVersion 唔係 "1.26.60.4" 就唔用（唔同版本嘅 RVA 完全唔同）；
// - 任何一個必要 RVA 係 0 / null / 解析唔到就唔用；
// - 計出嚟嘅絕對地址唔喺 libminecraftpe.so 嘅可執行映射入面就唔用；
// - BeDD 嘅 ciUpdateVa / ciGetLocalPlayerVa 同我哋 pattern 解出嚟嘅地址
//   唔一致，就成份唔用（證明份 JSON 唔係呢個二進制嘅）。
// 上面任何一項唔過，都只係「唔連線」，唔會令個 Mod 載入失敗、唔會閃退。

#include <cstdint>
#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include "mod/McString.h"

namespace fastreconnect {

class Anchors {
public:
    // BeDD GameAnchors::toJson() 嘅 "join" / "world_slot" 入面，我哋要嘅欄位。
    // 全部都係 RVA（相對於 libminecraftpe.so 嘅 load bias），
    // JSON 入面係 "0x..." 格式嘅字串（BeDD formatHexRva）。
    struct Resolved {
        std::uintptr_t connectToThirdPartyServer = 0;
        std::uintptr_t requestLeaveGame = 0;
        std::uintptr_t isLeaveGameDone = 0;
        std::uintptr_t getTopScreenName = 0;
        std::uintptr_t isInGame = 0;
        // Cross-check 用（唔係連線必需，但係用嚟驗證份 JSON 係咪同一個二進制）：
        std::uintptr_t update = 0;
        std::uintptr_t getLocalPlayer = 0;
        int connectToThirdPartyServerSlot = -1;
    };

    // 由檔案讀入並驗證。成功先會將 resolved 寫入，失敗就原封唔動，
    // 回傳 false 並將原因寫入 error（等 log 睇到）。
    bool loadFromFile(std::filesystem::path const& jsonPath, std::string& error);

    [[nodiscard]] bool connectAvailable() const {
        return mLoaded && mResolved.connectToThirdPartyServer != 0 &&
               mResolved.isLeaveGameDone != 0 && mResolved.getTopScreenName != 0 &&
               mResolved.isInGame != 0;
    }
    // 有 anchors 但係 requestLeaveGame hook 嗰個唔齊，都仲可以連線
    // （嗰個 hook 只係 log 驗證用，唔係連線必需）。
    [[nodiscard]] bool leaveGameHookAvailable() const {
        return mLoaded && mResolved.requestLeaveGame != 0;
    }
    [[nodiscard]] Resolved const& resolved() const { return mResolved; }
    [[nodiscard]] bool loaded() const { return mLoaded; }

    // 用 pattern 解出嚟嘅 update / getLocalPlayer 地址做 cross-check。
    // 兩個都對得上（或者 BeDD 嗰邊冇提供）先算通過；唔對就將 mLoaded
    // 打返落 false（fail closed），回傳 false。
    bool crossCheckUpdateAndLocalPlayer(std::uintptr_t updateEntry,
                                        std::uintptr_t getLocalPlayerEntry,
                                        std::string& error);

    // 函數指標類型（對返 BeDD android/BeddGameOps.cpp 嘅 typedef）：
    // - connect：void (ClientInstance*, McLibcxxString const* host, int port)
    //   注意 host 係傳指標（即係 std::string const&），唔係傳值。
    // - requestLeaveGame：void (ClientInstance*, bool switchScreen, bool b2)，
    //   BeDD 嘅 leave op 係咁叫：(ci, true, false)。
    // - getTopScreenName：McLibcxxString (ClientInstance*)，以值回傳。
    using ConnectToThirdPartyServerFn = void (*)(void*, McLibcxxString const*, int);
    using RequestLeaveGameFn = void (*)(void*, bool, bool);
    using BoolFn = bool (*)(void*);
    using GetTopScreenNameFn = McLibcxxString (*)(void*);

    [[nodiscard]] ConnectToThirdPartyServerFn connectFn() const {
        return reinterpret_cast<ConnectToThirdPartyServerFn>(mResolved.connectToThirdPartyServer);
    }
    [[nodiscard]] RequestLeaveGameFn leaveGameFn() const {
        return reinterpret_cast<RequestLeaveGameFn>(mResolved.requestLeaveGame);
    }
    [[nodiscard]] BoolFn isLeaveGameDoneFn() const {
        return reinterpret_cast<BoolFn>(mResolved.isLeaveGameDone);
    }
    [[nodiscard]] BoolFn isInGameFn() const {
        return reinterpret_cast<BoolFn>(mResolved.isInGame);
    }
    [[nodiscard]] GetTopScreenNameFn getTopScreenNameFn() const {
        return reinterpret_cast<GetTopScreenNameFn>(mResolved.getTopScreenName);
    }

    // libminecraftpe.so 嘅 operator delete（_ZdlPv），用嚟 free 遊戲回傳嘅
    // 長字串（見 McString.h）。搵唔到就返 nullptr，readReturnedMcString
    // 嗰陣就唔 free（寧願 leak 都唔好用錯 allocator）。
    [[nodiscard]] McDeleteFn mcDeleteFn() const { return mMcDeleteFn; }

    // 呢個版本淨係接受呢個遊戲版本嘅 anchors。換咗遊戲版本要重新跑 BeDD。
    static constexpr char const* kExpectedMcVersion = "1.26.60.4";

private:
    bool mLoaded = false;
    Resolved mResolved{};
    McDeleteFn mMcDeleteFn = nullptr;
};

// 由 BeDD toJson() 嘅 "0x..." 字串（或者純數字）解析出 RVA。
// 解析唔到回傳 false。
bool parseRva(nlohmann::json const& value, std::uintptr_t& out);

} // namespace fastreconnect
