# FastReconnect Android — Starter v2.1

Android auto-reconnect mod for Minecraft Bedrock on LeviLauncher.
Target: Minecraft 1.26.70.3, LeviLauncher Android 1.7.8, ARM64.

> ## v2.1 改咗咩（淨係呢樣）
> v2 實測失敗：`ClientInstanceGetLocalPlayer signature not found, hooks disabled`。
> 原因唔係遊戲版本，係 v2 抄 pattern 嗰陣**漏咗一個 `?`**——BedrockTools 原檔
> 喺 `52` 後面有 8 個 `?` 先到 `E0`，v2 得 7 個，成條 pattern 得 127 個 token，
> 之後所有固定 byte 錯位一個 byte，永遠 match 唔到。
> v2.1 補返嗰個 `?`，用程式逐個 token 對返 BedrockTools 1.5.18
> （commit `590e49e`）原檔，兩條 pattern 而家同原檔逐字相同（128 / 24 個 token）。
> 除咗呢個修正同版本號 0.2.0 → 0.2.1，v2.1 同 v2 嘅 Code 完全一樣。
>
> 老實講先：v2.1 同 v2 一樣，係一條完整、可測試嘅 pipeline，但係**未做到真正自動重連**。
> 佢做到：Hook `ClientInstance::update`、每 tick 檢查係咪喺世界入面、
> 偵測到由「喺世界」變「唔喺世界」嗰陣排程重試、等 `delaySeconds`、
> 然後 log 返「本來會連去邊」。
> 佢做唔到：最後嗰下 `connectToThirdPartyServer(host, port)`——
> 因為呢個函數喺 Android 1.26.70 搵唔到已驗證嘅 signature / vtable slot，
> 我哋唔會估一個假地址上去。見下面「TODO-CONNECT」。

## v2 做到咩（相對 v1 新加）

- [x] `ReconnectHooks`：用 `pl::memory::resolveSignature` +
      `pl::memory::HookHandle` Hook `ClientInstance::update`
      （BedrockTools 1.5.18 嘅 pattern，adjustment -36，見 `src/mod/Signatures.h`）。
      搵唔到 / 對唔齊 / 裝唔到，個 Mod 照樣載入，唔會閃退。
- [x] 每個 update 用 `ClientInstance::getLocalPlayer` 判斷係咪喺世界入面
      （BedrockTools 1.5.18 嘅 pattern，adjustment 0）。
      由「喺世界」變「唔喺世界」就當斷線，排程重試；
      返入世界嗰陣 Attempts 歸零。
- [x] Config 加咗 `lastServerHost` / `lastServerPort`：
      喺 LeviLauncher 嘅 Mod 設定填你成日玩嗰個伺服器，
      因為 Android 冇已驗證嘅方法自動記低最後伺服器。
- [x] 成條 pipeline 嘅 log 接駁咗去 NativeMod logger，
      用 `adb logcat` 睇到每一步。
- [ ] TODO-CONNECT：真正連線嗰一步（見下）。

## TODO-CONNECT（點解 v2 連唔到，v3 要搵咩）

Windows 版 FastReconnect 係咁做（seetch/FastReconnect，commit 787dd0c）：
1. Hook `ClientInstance::setGameConnectionInfo` 記低
   `Social::GameConnectionInfo`（host / port / connection type）。
2. Hook `ClientNetworkHandler::onDisconnect`、
   `ClientInstance::flagDisconnectionAndNotify`（有 reason）去偵測斷線。
3. 每次 `ClientInstance::update` 檢查：畫面名有冇 "disconnect" →
   有就 `DisconnectScreenController::_processLeaveScreen()` 熄咗佢；
   再檢查 `isLeaveGameDone() && isReadyToReconnect()`；
   未 ready 就每 500ms 試一次，最多 40 次；
   ready 先叫 `connectToThirdPartyServer(host, port)`。

Android 呢邊，上面第 1、2、3 步用到嘅函數，喺 BedrockTools 1.5.18
成個 repo 用 code search 查過，**全部 0 結果**：
`connectToThirdPartyServer`、`getScreenName`、`isLeaveGameDone`、
`isReadyToReconnect`、`setGameConnectionInfo`、`GameConnectionInfo`、
`ClientNetworkHandler::onDisconnect`、`flagDisconnectionAndNotify`、
`DisconnectScreenController`。
`connectToThirdPartyServer` 喺 LeviLamina Windows API 有
（`$connectToThirdPartyServer(std::string const&, int)`），
但係 Android 嗰邊嘅 vtable slot 係幾多，未驗證，唔可以估。
`libminecraftpe.so` 係 stripped，`dlsym` 搵唔到佢。

所以 v3 嘅功課係：用 disassembler（Ghidra / IDA）對返 1.26.70.3 嘅
`libminecraftpe.so`，搵 `connectToThirdPartyServer` 嘅 pattern 或者
`ClientInstance` vtable 入面佢嘅 slot，再加埋分辨「自己離開」同
「本地世界」嘅方法（v2 而家分唔到，見下「已知限制」）。
搵到之前，唔好將 `kConnectFunctionAvailable` 改做 true。

## 已知限制（v2 一定要知）

- **分唔到自己離開 vs 被 kick**：冇 `DisconnectFailReason` 來源，
  斷線原因永遠係 Unknown。`reconnectOnKick` 喺 v2 未能完全做到。
- **分唔到伺服器世界 vs 本地世界**：`localPlayer` 喺本地世界都有。
  v2 唔會誤連（因為根本冇連線 call），但係 v3 補返連線之前，
  一定要先解決呢點，否則玩完本地世界退出都會自動連去伺服器。
- **目標伺服器要手動填**：`lastServerHost` 留空，斷線嗰陣唔會試，
  只會 log 一句提你去設定。
- **兩條 pattern 喺 1.26.70.3 係咪唯一匹配，未驗證**：
  我哋冇 .so 檔喺手，驗證唔到。Hook 裝唔到嗰陣 log 會講明，
  個 Mod 照載入，唔會閃退。

## Config 預設值

```json
{
  "version": 2,
  "enabled": true,
  "delaySeconds": 5.0,
  "maxAttempts": 20,
  "reconnectOnKick": true,
  "lastServerHost": "",
  "lastServerPort": 19132
}
```

## 點樣用（手機做到）

### 1. Upload 呢啲檔案去你個 Repo

你個 Repo 已經係：https://github.com/hoyin666/fastreconnect-android

Upload 呢個 v2 入面嘅檔案，**覆蓋**原本同名檔案：
- `CMakeLists.txt` → 覆蓋（版本改做 0.2.1）
- `src/main.cpp` → 覆蓋（同 v1 一樣）
- `src/mod/Config.h` → 覆蓋（加咗 lastServerHost / lastServerPort）
- `src/mod/Config.cpp` → 覆蓋（同 v1 一樣）
- `src/mod/FastReconnectMod.h` → 覆蓋（同 v1 一樣）
- `src/mod/FastReconnectMod.cpp` → 覆蓋（裝 Hook + 接駁 log）
- `src/mod/ReconnectManager.h` → 覆蓋（v2 狀態機）
- `src/mod/ReconnectManager.cpp` → 覆蓋（v2 狀態機）
- `src/mod/ServerInfo.h` → 覆蓋（同 v1 一樣）
- `src/mod/Signatures.h` → **新增**（已驗證嘅 pattern）
- `src/mod/ReconnectHooks.h` → **新增**
- `src/mod/ReconnectHooks.cpp` → **新增**
- `.github/workflows/build.yml` → 覆蓋（已經係 v4，唔好倒退返 v3）

**唔好刪**原本 Template 嘅檔案：
- `scripts/package.ps1`、`src/config_generator.cpp`、`manifest.json.in`
- `src/mod/MyMod.h` / `MyMod.cpp` — 可以刪，唔刪都得，CMake 已經唔再編佢哋

### 2. 設定目標伺服器

Build 綠色、匯入之後，喺 LeviLauncher 嘅 Mod 設定入面：
1. 搵 `FastReconnect Android` → 設定
2. `Server host` 填你成日玩嗰個伺服器，例：`play.example.com`
3. `Server port` 填 `19132`（唔係就改返啱）
4. 唔填 = 斷線嗰陣唔會試

### 3. 等 GitHub Actions Build

同 v1 一樣：入 Repo → `Actions` Tab → 撳最新嗰個 `Build` run，
等佢變綠色 → 最底 `Artifacts` 下載 `fastreconnect-android` →
解壓攞 `.levipack` → LeviLauncher → Mods → `Add Mod` 匯入。

如果 Build 紅色，撳入去睇 `Build packages` 嗰步嘅 Log，Copy 俾我睇。

## 點樣測試（v2.1 預期結果）

用 LeviLauncher 內置 Logcat（或者 `adb logcat | grep -i fastreconnect`）：

```
adb logcat | grep -i fastreconnect
```

1. **入單人世界，唔閃退**：應該見到
   `FastReconnect: ClientInstanceUpdate hook installed`
   （v2 嗰陣呢度出 `ClientInstanceGetLocalPlayer signature not found`，
   係因為抄漏一個 `?`；v2.1 已經補返。
   如果 v2.1 仲係見到同一句，即係條 pattern 真係唔啱 1.26.70.3，
   要停低，將成句 log 抄返俾我，唔好估住改。）
2. **入你設定咗嗰個伺服器，玩一陣，之後等伺服器重開 / 斷線**：
   預期大約 `delaySeconds`（預設 5 秒）之後見到：
   `FastReconnect: disconnected (reason: unknown on Android), reconnecting in 5.0s ...`
   再之後見到：
   `FastReconnect: would reconnect to <host>:<port> (...) but connectToThirdPartyServer
   is not resolved on Android yet (TODO-CONNECT). Auto-reconnect stops here.`
   呢句就係 v2 嘅終點——證明成條 pipeline 行到去最後一步，
   只係差個連線函數。
3. **自己撳離開伺服器**：都會見到上面同一句（因為 v2 分唔到原因）。
   呢個係已知限制，唔係 bug，v3 先處理。

## 檔案一覽

```
.
├── CMakeLists.txt            # 0.2.1（v2.1 淨係改版本號 + Signatures.h 一個 "?"）
├── README.md                 # 呢個檔案
├── RESEARCH.md               # 研究筆記：每個來源、每個未解決位
├── .github/workflows/build.yml  # setup-android@v4（唔好倒退返 v3）
└── src/
    ├── main.cpp              # 同 v1 一樣
    └── mod/
        ├── Config.h          # 加咗 lastServerHost / lastServerPort
        ├── Config.cpp        # 同 v1 一樣
        ├── FastReconnectMod.h    # 同 v1 一樣
        ├── FastReconnectMod.cpp  # 裝 Hook、接駁 log、讀 Config 目標伺服器
        ├── ReconnectManager.h    # v2 狀態機
        ├── ReconnectManager.cpp  # v2 狀態機 + TODO-CONNECT
        ├── ReconnectHooks.h      # 新增：Hook 裝拆
        ├── ReconnectHooks.cpp    # 新增：resolve + HookHandle + detour
        ├── Signatures.h          # 新增：已驗證 pattern（附來源）
        └── ServerInfo.h          # 同 v1 一樣
```

## 安全提醒

- 只連第三方伺服器，唔連本地世界（v2 根本未連）。
- 有啲伺服器唔准用改過嘅客戶端，自動重連有機會被當自動化，用之前睇服規。
- 唔好將 Windows 版 FastReconnect 嘅 `.dll` / `.zip` 改名當 `.so` 用，Android 用唔到。
