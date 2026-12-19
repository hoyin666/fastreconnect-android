#include "mod/Anchors.h"

#include <dlfcn.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <vector>

namespace fastreconnect {
namespace {

// libminecraftpe.so 嘅 load bias。
// 注意：Android bionic 冇 glibc 嘅 ::dlinfo / RTLD_DI_LINKMAP，唔可以用
// link_map.l_addr 攞。改為由 /proc/self/maps 搵：第一個 PT_LOAD 段嘅 vaddr
// 係 0，所以 libminecraftpe.so 映射入面最細嗰個起始地址就係 load bias。
// 搵唔到就返 0。
std::uintptr_t getMcpeLoadBias() {
    std::ifstream maps("/proc/self/maps");
    std::string line;
    std::uintptr_t lowest = 0;
    while (std::getline(maps, line)) {
        if (line.find("libminecraftpe.so") == std::string::npos) {
            continue;
        }
        auto dash = line.find('-');
        if (dash == std::string::npos) {
            continue;
        }
        try {
            auto begin = static_cast<std::uintptr_t>(
                std::stoull(line.substr(0, dash), nullptr, 16));
            if (lowest == 0 || begin < lowest) {
                lowest = begin;
            }
        } catch (...) {
            continue;
        }
    }
    return lowest;
}

// 由 /proc/self/maps 搵 libminecraftpe.so 嘅可執行映射範圍。
// 用嚟驗證計出嚟嘅函數地址真係落喺遊戲 .text 入面，唔係亂咁計出嚟。
struct ExecRange {
    std::uintptr_t begin = 0;
    std::uintptr_t end = 0;
};
std::vector<ExecRange> getMcpeExecRanges() {
    std::vector<ExecRange> ranges;
    std::ifstream maps("/proc/self/maps");
    std::string line;
    while (std::getline(maps, line)) {
        if (line.find("libminecraftpe.so") == std::string::npos) {
            continue;
        }
        // 格式：begin-end perms offset dev inode pathname
        std::istringstream iss(line);
        std::string range, perms;
        if (!(iss >> range >> perms)) {
            continue;
        }
        if (perms.size() < 3 || perms[2] != 'x') {
            continue; // 唔係可執行映射，唔係 .text
        }
        auto dash = range.find('-');
        if (dash == std::string::npos) {
            continue;
        }
        try {
            ExecRange r;
            r.begin = static_cast<std::uintptr_t>(
                std::stoull(range.substr(0, dash), nullptr, 16));
            r.end = static_cast<std::uintptr_t>(
                std::stoull(range.substr(dash + 1), nullptr, 16));
            if (r.end > r.begin) {
                ranges.push_back(r);
            }
        } catch (...) {
            continue;
        }
    }
    return ranges;
}

bool isInExecRanges(std::vector<ExecRange> const& ranges, std::uintptr_t va) {
    for (auto const& r : ranges) {
        if (va >= r.begin && va < r.end) {
            return true;
        }
    }
    return false;
}

// 喺 BeDD toJson() 入面搵一個欄位：先試 obj[key]，搵唔到就返 false。
bool findRvaField(nlohmann::json const& obj, char const* key, std::uintptr_t& out) {
    if (!obj.is_object() || !obj.contains(key)) {
        return false;
    }
    return parseRva(obj[key], out);
}

} // namespace

bool parseRva(nlohmann::json const& value, std::uintptr_t& out) {
    try {
        if (value.is_string()) {
            std::string s = value.get<std::string>();
            // BeDD 寫 "0x..."；亦接受冇 0x 嘅十六進制同十進制。
            if (s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0) {
                out = static_cast<std::uintptr_t>(std::stoull(s.substr(2), nullptr, 16));
            } else if (!s.empty() &&
                       std::all_of(s.begin(), s.end(), [](unsigned char c) {
                           return std::isxdigit(c) != 0;
                       })) {
                out = static_cast<std::uintptr_t>(std::stoull(s, nullptr, 16));
            } else {
                out = static_cast<std::uintptr_t>(std::stoull(s, nullptr, 0));
            }
            return true;
        }
        if (value.is_number_unsigned()) {
            out = static_cast<std::uintptr_t>(value.get<std::uint64_t>());
            return true;
        }
        if (value.is_number_integer()) {
            auto v = value.get<std::int64_t>();
            if (v < 0) {
                return false;
            }
            out = static_cast<std::uintptr_t>(v);
            return true;
        }
    } catch (...) {
        return false;
    }
    return false;
}

bool Anchors::loadFromFile(std::filesystem::path const& jsonPath, std::string& error) {
    mLoaded = false;
    mResolved = Resolved{};

    std::ifstream in(jsonPath);
    if (!in) {
        error = "anchors.json not found at " + jsonPath.string() +
                " (connect disabled; see README for how to generate it with BeDD)";
        return false;
    }
    nlohmann::json doc;
    try {
        in >> doc;
    } catch (std::exception const& e) {
        error = std::string("anchors.json is not valid JSON: ") + e.what();
        return false;
    }

    // 1. 版本守門：份 JSON 一定要標明係邊個遊戲版本嘅，唔啱就唔用。
    if (!doc.is_object() || !doc.contains("mcVersion") || !doc["mcVersion"].is_string() ||
        doc["mcVersion"].get<std::string>() != kExpectedMcVersion) {
        error = std::string("anchors.json mcVersion must be \"") + kExpectedMcVersion +
                "\" (this file is for a different game version, refusing to use it)";
        return false;
    }

    // 2. BeDD 嘅 toJson() 要有 canJoin = true，否則 BeDD 自己都解唔出 join 嗰組。
    if (doc.contains("features") && doc["features"].is_object() &&
        doc["features"].contains("canJoin") && doc["features"]["canJoin"].is_boolean() &&
        !doc["features"]["canJoin"].get<bool>()) {
        error = "anchors.json says canJoin=false (BeDD could not resolve the join "
                "anchors for this binary), refusing to use it";
        return false;
    }

    // 3. 搵 load bias。BeDD 嘅 RVA 係相對於呢個值。
    std::uintptr_t loadBias = getMcpeLoadBias();
    if (loadBias == 0) {
        error = "could not find libminecraftpe.so load bias (game .so not loaded?)";
        return false;
    }

    // 4. 讀必要嘅 RVA。任何一個唔見 / 解析唔到就成份唔用。
    Resolved r;
    std::uintptr_t rva = 0;
    nlohmann::json join = doc.contains("join") ? doc["join"] : nlohmann::json();
    nlohmann::json world = doc.contains("world_slot") ? doc["world_slot"] : nlohmann::json();

    auto need = [&](nlohmann::json const& obj, char const* key, std::uintptr_t& slot) -> bool {
        if (!findRvaField(obj, key, rva) || rva == 0) {
            error = std::string("anchors.json is missing or has a zero/invalid RVA for \"") +
                    key + "\"";
            return false;
        }
        slot = loadBias + rva;
        return true;
    };

    if (!need(join, "connectToThirdPartyServer_rva", r.connectToThirdPartyServer)) return false;
    if (!need(join, "requestLeaveGame_rva", r.requestLeaveGame)) return false;
    if (!need(join, "isLeaveGameDone_rva", r.isLeaveGameDone)) return false;
    if (!need(world, "getTopScreenName_rva", r.getTopScreenName)) return false;
    if (!need(world, "isInGame_rva", r.isInGame)) return false;

    // 5. Cross-check 用嘅可選欄位：有就讀，冇就留 0（唔會因此拒絕）。
    if (findRvaField(world, "ciUpdate_rva", rva) && rva != 0) {
        r.update = loadBias + rva;
    }
    if (findRvaField(world, "getLocalPlayer_rva", rva) && rva != 0) {
        r.getLocalPlayer = loadBias + rva;
    }
    if (join.contains("connectToThirdPartyServer_slot") &&
        join["connectToThirdPartyServer_slot"].is_number_integer()) {
        r.connectToThirdPartyServerSlot = join["connectToThirdPartyServer_slot"].get<int>();
    }

    // 6. 地址合理性檢查：4-byte 對齊，而且落喺 libminecraftpe.so 嘅
    //    可執行映射（.text）入面。唔過就唔用。
    std::vector<ExecRange> ranges = getMcpeExecRanges();
    if (ranges.empty()) {
        error = "could not find any executable mapping for libminecraftpe.so in "
                "/proc/self/maps";
        return false;
    }
    std::uintptr_t const mustCheck[] = {
        r.connectToThirdPartyServer, r.requestLeaveGame, r.isLeaveGameDone,
        r.getTopScreenName, r.isInGame,
    };
    for (std::uintptr_t va : mustCheck) {
        if (va == 0 || va % 4 != 0 || !isInExecRanges(ranges, va)) {
            std::ostringstream oss;
            oss << "resolved anchor address 0x" << std::hex << va
                << " is not 4-byte aligned or not inside libminecraftpe.so executable "
                   "mappings, refusing to use anchors";
            error = oss.str();
            return false;
        }
    }

    // 7. operator delete（_ZdlPv），用嚟 free 遊戲回傳嘅長字串。搵唔到唔係
    //    致命錯（readReturnedMcString 嗰陣就唔 free），但係要記低。
    void* delSym = nullptr;
    if (void* h = ::dlopen("libminecraftpe.so", RTLD_NOLOAD | RTLD_NOW)) {
        delSym = ::dlsym(h, "_ZdlPv");
    }
    if (delSym == nullptr) {
        delSym = ::dlsym(RTLD_DEFAULT, "_ZdlPv");
    }
    mMcDeleteFn = reinterpret_cast<McDeleteFn>(delSym);

    mResolved = r;
    mLoaded = true;
    return true;
}

bool Anchors::crossCheckUpdateAndLocalPlayer(std::uintptr_t updateEntry,
                                             std::uintptr_t getLocalPlayerEntry,
                                             std::string& error) {
    if (!mLoaded) {
        return false;
    }
    // BeDD 嗰邊冇提供呢兩個（舊版 toJson 或者手寫 JSON）就跳過檢查，
    // 唔會因此拒絕——上面 loadFromFile 嘅其他檢查已經足夠。
    if (mResolved.update != 0 && mResolved.update != updateEntry) {
        std::ostringstream oss;
        oss << "anchor cross-check FAILED: BeDD ciUpdate_rva resolves to 0x" << std::hex
            << mResolved.update << " but the pattern-resolved ClientInstance::update "
            << "entry is 0x" << updateEntry
            << " (anchors are for a different binary, refusing to use them)";
        error = oss.str();
        mLoaded = false;
        mResolved = Resolved{};
        return false;
    }
    if (mResolved.getLocalPlayer != 0 && mResolved.getLocalPlayer != getLocalPlayerEntry) {
        std::ostringstream oss;
        oss << "anchor cross-check FAILED: BeDD getLocalPlayer_rva resolves to 0x" << std::hex
            << mResolved.getLocalPlayer << " but the pattern-resolved entry is 0x"
            << getLocalPlayerEntry
            << " (anchors are for a different binary, refusing to use them)";
        error = oss.str();
        mLoaded = false;
        mResolved = Resolved{};
        return false;
    }
    return true;
}

} // namespace fastreconnect
