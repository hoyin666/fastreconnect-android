# FastReconnect Android — Starter v1

Android auto-reconnect mod for Minecraft Bedrock on LeviLauncher.
Target: Minecraft 1.26.70.3, LeviLauncher Android 1.7.8, ARM64.

> 老實講先：呢個係 Starter v1，唔係即裝即用嘅完成品。
> 佢會編譯、會入 Game、會記 Config、會行 Reconnect 嘅狀態機，
> 但係真正「斷線 → 熄畫面 → 重新連入伺服器」嗰一步，
> 要對返 Minecraft 1.26.70 嘅 Signature 先做到，呢個版本留咗 TODO 位俾你 / 我之後補。

## 呢個 Starter 做到咩

- [x] 用官方 Template 結構，CMake + Preloader SDK 0.2.2
- [x] `Config`: `enabled`, `delaySeconds` (預設 5.0), `maxAttempts` (預設 20), `reconnectOnKick`
- [x] `ReconnectManager`: 純 C++ 狀態機，唔依賴 Minecraft 內部 header，所以一定編譯到
  - 記低最後一個伺服器 (host / port / name)
  - 斷線原因分類：自己離開、版本唔啱、被 Ban → 唔試；Kicked / Timeout / 網絡錯 → 試
  - 計 Attempts，超過 `maxAttempts` 就停
  - `scheduleAttempt()` + `tryConnect()` 骨架
- [x] GitHub Actions 自動 Build `.levipack` (arm64-v8a)
- [ ] TODO: Hook `ClientInstanceUpdate` / 斷線畫面 / `connectToThirdPartyServer`
  - 參考 BedrockTools 做法：用 `pl::memory` + Signature Scan 搵 `libminecraftpe.so` 入面嘅 function
  - 檔案：`src/mod/ReconnectManager.cpp` 入面 `// TODO(HOOK)` 嗰幾行
  - 未搵到 1.26.70 啱用嘅 Signature 之前，唔好亂填，否則會閃退

## 點樣用（手機做到）

### 1. Upload 呢啲檔案去你個 Repo

你個 Repo 已經係：https://github.com/hoyin666/fastreconnect-android

喺 GitHub 網頁：
1. 入 Repo → `Add file` → `Upload files`
2. Upload 呢個 Starter 入面嘅檔案，**覆蓋**原本同名檔案：
   - `CMakeLists.txt` → 覆蓋
   - `src/main.cpp` → 覆蓋
   - `src/mod/Config.h` → 覆蓋
   - `src/mod/Config.cpp` → 覆蓋
   - `src/mod/FastReconnectMod.h` → 新增
   - `src/mod/FastReconnectMod.cpp` → 新增
   - `src/mod/ReconnectManager.h` → 新增
   - `src/mod/ReconnectManager.cpp` → 新增
   - `src/mod/ServerInfo.h` → 新增
   - `.github/workflows/build.yml` → 覆蓋 (artifact 名改咗做 fastreconnect-android)
3. **唔好刪**原本 Template 嘅檔案：
   - `scripts/package.ps1` — 留返，Build 要用佢
   - `src/config_generator.cpp` — 留返，生成 Config 用
   - `manifest.json.in` — 留返
   - `src/mod/MyMod.h` / `MyMod.cpp` — 可以刪，唔刪都得，但 CMake 已經唔再編佢哋
4. Commit message 寫：`Starter v1: FastReconnect Android skeleton`

### 2. 等 GitHub Actions Build

1. 入 Repo → 上面 `Actions` Tab
2. 撳最新嗰個 `Build` run，等佢變綠色 tick (第一次要幾分鐘，下載 SDK + NDK)
3. 撳入去 → 最底 `Artifacts` → 下載 `fastreconnect-android`
4. 解壓會得到 `fastreconnect-0.1.0-arm64-v8a.levipack`

如果 Build 紅色失敗，撳入去睇 `Build packages` 嗰步嘅 Log，Copy 俾我睇。

### 3. 匯入 LeviLauncher

1. 將 `.levipack` 放落電話 `Download`
2. 開 LeviLauncher → Mods → `Add Mod` → 揀個 `.levipack`
3. 見到 `FastReconnect Android 0.1.0`，Enabled 打勾
4. 經 LeviLauncher 開 Minecraft，入單人世界試下唔閃退
5. 睇 Log (如果識用 adb)：`adb logcat | Select-String "FastReconnect"`，應該見到 `Loaded FastReconnect Android` 同 `Config message`

### 4. 測試斷線 (v1 預期結果)

- v1 係唔會自動重連，因為 Hook 位仲係 TODO。
- 預期：入 Game 唔閃退，Mod 有出現，Config 可以喺 LeviLauncher 改 `delaySeconds` / `maxAttempts`。
- 如果做到呢步，Starter 已經成功，下一步先係補 Hook。

## Config 預設值

```json
{
  "version": 2,
  "enabled": true,
  "delaySeconds": 5.0,
  "maxAttempts": 20,
  "reconnectOnKick": true
}
```

`delaySeconds 5.0` + `maxAttempts 20` = 最多等 100 秒，啱伺服器重開。
如果伺服器重開要 2 分鐘以上，喺 LeviLauncher 改 `maxAttempts` 做 30。

## 檔案一覽

```
.
├── CMakeLists.txt
├── README.md (呢個檔案)
├── .github/workflows/build.yml
└── src/
    ├── main.cpp
    └── mod/
        ├── Config.h
        ├── Config.cpp
        ├── FastReconnectMod.h
        ├── FastReconnectMod.cpp
        ├── ReconnectManager.h
        ├── ReconnectManager.cpp
        └── ServerInfo.h
```

## 下一步 (v2)

1. 搵 BedrockTools `Signatures.hpp` 入面 `ClientInstanceUpdate`、`connectToThirdPartyServer`、`getScreenName` 喺 1.26.70 嘅 Pattern
2. 用 `pl::memory::Hook` + Signature Scan 接駁 `ReconnectManager::onDisconnect()` / `onClientUpdate()`
3. 喺單人世界 + 自己伺服器試斷線 → 自動重連

## 安全提醒

- 只連第三方伺服器，唔連本地世界。
- 有啲伺服器唔准用改過嘅客戶端，自動重連有機會被當自動化，用之前睇服規。
- 唔好將 Windows 版 FastReconnect 嘅 `.dll` / `.zip` 改名當 `.so` 用，Android 用唔到。
