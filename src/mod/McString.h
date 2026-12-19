#pragma once

// Minecraft Bedrock（Android，libc++）嘅 std::string 記憶體佈局，
// 24 bytes，3 個 64-bit word。對返 LiteLDev/BeDD 官方實作
// （android/BeddGameOps.cpp：McLibcxxString、buildConstMcString、
// callGetTopScreenName），唔係估出嚟。
//
// - 短字串（SSO，<= 22 字元）：words[0] 嘅最低 bit = 0；
//   長度 = (words[0] & 0xFF) >> 1；內容由 words + 1 開始，之後一個 NUL。
// - 長字串：words[0] 最低 bit = 1；words[0] = ((size + 16) & ~1) | 1；
//   words[1] = size；words[2] = 指向字元緩衝區嘅指標。
//   buildConstMcString 嘅長字串形式係「借用」傳入 std::string 嘅 c_str()，
//   唔會另外配置、唔會 free；呼叫期間傳入嘅 std::string 一定要仲在生。

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace fastreconnect {

// 24-byte libc++ std::string，與遊戲入面嘅 std::string 二進制兼容。
// static_assert 喺下面保證大細；對齊 8。
struct alignas(8) McLibcxxString {
    std::uint64_t words[3]{};

    McLibcxxString() = default;
    McLibcxxString(McLibcxxString const&) = delete;
    McLibcxxString& operator=(McLibcxxString const&) = delete;
    // 唔可以有 destructor 做任何嘢：呢個 struct 只係一個 24-byte 緩衝區，
    // 內容可能係借用返嚟嘅指標，free 錯咗會搞爛遊戲記憶體。
    ~McLibcxxString() = default;
};
static_assert(sizeof(McLibcxxString) == 24, "McLibcxxString must match libc++ std::string size");

// 將 std::string 寫入一個 McLibcxxString 緩衝區，等遊戲函數用。
// 短字串（<= 22 字元）用 SSO，成個字串 copy 入緩衝區；
// 長字串用借用形式（words[2] 指住 src.c_str()），src 喺呼叫期間要仲在生。
// 目標伺服器 host 通常短過 22 字元（例如 mc.lincubby.com 係 15 字元），
// 所以實際上行 SSO。
inline void buildConstMcString(std::string const& src, McLibcxxString& dst) noexcept {
    dst.words[0] = 0;
    dst.words[1] = 0;
    dst.words[2] = 0;
    if (src.size() <= 22u) {
        auto* bytes = reinterpret_cast<std::uint8_t*>(dst.words);
        bytes[0] = static_cast<std::uint8_t>(src.size() << 1u);
        if (!src.empty()) {
            std::memcpy(bytes + 1, src.data(), src.size());
        }
        bytes[1u + src.size()] = 0;
    } else {
        dst.words[0] = ((static_cast<std::uint64_t>(src.size()) + 16ULL) & ~1ULL) | 1ULL;
        dst.words[1] = static_cast<std::uint64_t>(src.size());
        dst.words[2] = static_cast<std::uint64_t>(
            reinterpret_cast<std::uintptr_t>(src.c_str())
        );
    }
}

// 讀返遊戲函數以值回傳嘅 McLibcxxString（例如 getTopScreenName）。
// 短字串直接 copy；長字串 copy 之後用 libminecraftpe.so 嘅 operator delete
// （_ZdlPv）free 返個 heap 緩衝區——呢個係 BeDD 嘅做法：
// 遊戲配置返嚟嘅字串係遊戲自己嘅 allocator 配置，唔可以用我哋嘅 free。
// deleteFn 傳入 nullptr 嗰陣，長字串唔會被 free（寧願 leak 少少記憶體，
// 都唔好用錯 allocator free，否則會 crash）。
// 畫面名通常短過 22 字元（例如 "disconnect_screen" 係 17 字元），行 SSO。
using McDeleteFn = void (*)(void*);
inline std::string readReturnedMcString(McLibcxxString const& raw, McDeleteFn deleteFn) {
    if ((raw.words[0] & 1ULL) == 0ULL) {
        // SSO。
        std::size_t const len =
            std::min<std::size_t>(static_cast<std::size_t>((raw.words[0] & 0xFFULL) >> 1u), 22u);
        auto const* buf = reinterpret_cast<char const*>(raw.words) + 1;
        return std::string(buf, len);
    }
    // 長字串。
    std::size_t const len = static_cast<std::size_t>(raw.words[1]);
    auto* ptr = reinterpret_cast<char*>(raw.words[2]);
    std::string out;
    if (ptr != nullptr) {
        std::size_t const safeLen = std::min<std::size_t>(len, 4096u);
        out.assign(ptr, safeLen);
        if (deleteFn != nullptr) {
            deleteFn(ptr);
        }
    }
    return out;
}

} // namespace fastreconnect
