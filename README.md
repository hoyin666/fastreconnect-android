# FastReconnect Android — v3.0

Android auto-reconnect mod for Minecraft Bedrock on LeviLauncher.
Target: Minecraft 1.26.60.4, LeviLauncher Android 1.7.8, ARM64.
（2026-12-19 轉咗：原本係 1.26.70.3，但係 BeDD 喺 1.26.70.3
解唔到 anchors，喺 1.26.60.4 先解到——見下面。）

> ## v3 改咗咩
> v2.1 係一條完整 pipeline，但係最後嗰下 `connectToThirdPartyServer(host, port)`
> 係 stub——因為嗰陣搵唔到呢個函數喺 Android 1.26.70.3 嘅已驗證呼叫方法。
> v3 搵到喇，用嘅唔係估出嚟嘅 pattern / slot，而係 LiteLDev 官方測試工具
> **BeDD**（`LiteLDev/BeDD`，`android/GameAnchors.cpp`）嘅結構分析方法：
> 由 RTTI、`.rodata` 字串 xref、call-graph 結構，由 1.26.60.4 嘅
> `libminecraftpe.so` 入面解出 `connectToThirdPartyServer`、
> `requestLeaveGame`、`isLeaveGameDone`、`getTopScreenName`、`isInGame`
> 嘅 vtable slot 同 RVA。
>
> v3 嘅連線地址**唔會寫死喺 Code 入面**：佢哋由 BeDD 輸出嘅 JSON
> （`anchors.json`）讀入，經版本、對齊、可執行映射、cross-check 四重驗證
> 先會用。未有有效嘅 `anchors.json` 之前，v3 會行返 v2.1 嘅行為
> （只偵測、只 log，唔會真連）——所以 v3 喺未有 anchors 嗰陣係安全嘅，
> 唔會估地址。
>
> 同時 v3 解決咗 v2 最大嘅分辨問題：斷線之後先用**畫面名**去分
> 「伺服器斷連」（`disconnect_screen`）同「自己離開 / 玩完本地世界」
> （`start_screen` / `play_screen` 等）。自己離開嗰陣唔會自動連返去，
> 呢個係 v3 最要避免嘅誤連。
>
> **anchors 已經攞到（2026-12-19）**：用 BeDD Android 0.1.0
> （BeDD v0.5.0 release 嗰個 `bedd_android-0.1.0-arm64-v8a.levipack`），
> 喺 1.26.60.4 實例上面跑，Logcat 出
> `BeDD GameOps hooked ClientInstance::update (… join=true … errors=0)`，
> 再經 WebSocket `{"id":1,"op":"symbols"}` 攞返成份 `toJson()`，
> 加咗頂層 `"mcVersion": "1.26.60.4"`，存做 `starter-v3/anchors.json`。
> 關鍵數字：`connectToThirdPartyServer_rva 0x9b81ef8`（slot 328）、
> `ciUpdate_rva 0x9b7b278`（slot 24）、`getLocalPlayer_rva 0x9b7f610`、
> `getTopScreenName_rva 0x9b8f3d4`、`isLeaveGameDone_rva 0x9b7adbc`、
> `requestLeaveGame_rva 0x9b78bf0`、`isInGame_rva 0x9b8b820`。
> 點解唔係 1.26.70.3：BeDD 喺 1.26.70.3 嗰個實例上面係
> `GameOps unavailable: ClientInstance::update anchor unresolved
> (errors=9)`，解唔到；喺 1.26.60.4 先解到。
> 所以 v3 而家係 **1.26.60.4 專用**，要用 1.26.60.4 實例玩先有真重連。
>
> **未做嘅嘢（誠實講先）**：v3 嘅 Code 係寫好咗、邏輯係完整嘅，
> 但係**未經編譯驗證（未 Push、未 Build）、未經實測**。
> 攞到 anchors、實測成功之前，唔好當 v3 已經做到自動重連。

## v3 做到咩（相對 v2.1 新加）

- [x] `Anchors`（`src/mod/Anchors.h` / `Anchors.cpp`）：讀入 BeDD
      `GameAnchors::toJson()` 格式嘅 `anchors.json`，驗證：
      `mcVersion` 係 `1.26.60.4`、`canJoin` 係 true、每個必要 RVA
      非零、計出嚟嘅地址 4-byte 對齊而且落喺 `libminecraftpe.so`
      嘅可執行映射入面。任何一項唔過都唔用（fail closed）。
- [x] Cross-check：BeDD 嘅 `ciUpdate_rva` / `getLocalPlayer_rva`
      計出嚟嘅地址，要同我哋 pattern 解出嚟嘅 update / getLocalPlayer
      入口一模一樣；唔一樣就證明份 JSON 唔係呢個二進制嘅，成份唔用。
      兩條 pattern 已經轉做 **1.26.60 嗰陣 BedrockTools v1.5.13
      驗證過嘅版本**（Update 48 個 token 長版、GetLocalPlayer
      116 個 token，adjustment 全部 0）——唔好用返 v1.5.18 嗰兩條
      （佢哋係 26.70 / 26.71 嗰陣嘅，喺 1.26.60.4 未驗證過）。
      詳情見 `Signatures.h` 頭上面嘅註解同 RESEARCH.md 新加嗰節。
- [x] `McString.h`：24-byte libc++ `std::string` 佈局（SSO ≤ 22 字元），
      對返 BeDD `BeddGameOps.cpp` 嘅 `McLibcxxString` /
      `buildConstMcString` / `callGetTopScreenName`。
- [x] `ReconnectManager` 狀態機升級：
      `Idle → Deciding（讀畫面名，最多等 1 秒）→ WaitingDelay
      （等 delaySeconds）→ Readiness（每 500ms 檢查 isLeaveGameDone，
      最多 40 次）→ Connecting（叫咗 connect，等入返世界，最多等 10 秒）
      → 入到世界就成功，超時就下一次嘗試，最多 maxAttempts 次。`
- [x] 真正連線：`tryConnect()` 經 anchors 叫
      `ClientInstance::connectToThirdPartyServer(ci, &mcHost, port)`，
      簽名對返 BeDD `BeddGameOps.cpp` 嘅 join op
      （`void (*)(void*, McLibcxxString const*, int)`，host 傳指標）。
      呢個 call 喺 `ClientInstance::update` 嘅 detour 入面發生，
      即係 game thread——BeDD 嘅 join op 都係用 `runOnGameThread`
      將同一個 call 排去 game thread 做。
- [x] `ReconnectHooks` 加咗 `getTopScreenName()` 同一個 log-only 嘅
      `requestLeaveGame` hook（淨係 log，唔用嚟做決定，見下面）。
- [x] 冇有效 anchors 嗰陣，行返 v2.1 行為：log「would reconnect ...
      but connectToThirdPartyServer is not resolved yet (anchors.json
      missing or invalid)」然後停，唔會估地址。

## 點樣攞 anchors.json（已經攞到，2026-12-19）

方法 A（用過，成功）：喺電話上面跑 BeDD Android 模組。

1. 去 BeDD 嘅 GitHub Releases 下載 Android 模組
   `bedd_android-0.1.0-arm64-v8a.levipack`
   （BeDD v0.5.0 release，`https://github.com/LiteLDev/BeDD/releases`）。
2. 喺 LeviLauncher 匯入呢個 `.levipack`（同 BedrockTools 一樣做法），
   開 Minecraft **1.26.60.4** 實例，入一個世界。
   注意：同一個步驟喺 **1.26.70.3** 實例上面係唔得嘅——BeDD
   官方話支援 1.26.10–1.26.60，1.26.70.3 係未經官方測試嘅範圍，
   實測結果係 `GameOps unavailable: ClientInstance::update anchor
   unresolved (resolveMs=79.7 errors=9)`，解唔到。
3. 睇 Logcat 搵 `BeDD GameOps hooked` 嗰行。1.26.60.4 嗰次係：
   `BeDD GameOps hooked ClientInstance::update (resolveMs=1265.0
   world=true slot=true look=true timescale=true join=true
   settings=true input=true action=true button=true ui=true
   send=true tap=true stack=true ciusHook=true errors=0)`。
   `join=true` + `errors=0` 先代表 BeDD 成功解出 join 嗰組 anchors。
4. 攞詳細數字：BeDD 嘅 WebSocket RPC，op `symbols` 會回傳成份 anchors
   JSON（`BeddRpc.cpp`：`resp["anchors"] =
   state->callbacks.getAnchorsDetail()`，即係 `BeddGameOps::getAnchorsJson()`
   → `toJson()`）。做法：電話上面用 Pydroid 3 跑一個細 script
   （`get-bedd-anchors-stdlib.py`，純標準庫，唔使裝 `websockets`），
   連去 BeDD 模組開嘅本地 port（`ws://127.0.0.1:29132/v1`，token
   用 Logcat `BEDD_ENDPOINT` 嗰行嗰個，每次開 Game 都會變），
   送 `{"id": 1, "op": "symbols"}`，將回覆入面嘅 `anchors`
   存做 `bedd_anchors_1.26.60.4.json`。攞到之後，喺頂層加返
   `"mcVersion": "1.26.60.4"`，就係而家 `starter-v3/anchors.json`
   呢份。個 script 喺 `~/workspace/minecraft-fastreconnect-android/
   get-bedd-anchors-stdlib.py`。
5. 將 `starter-v3/anchors.json` 放喺 FastReconnect 嘅 config 目錄
   （同 `config.json` 一齊；log 會印出佢嘗試讀取嘅完整路徑）。
   **唔好將 `anchors.json` Push 上 GitHub**——佢只係屬於呢個
   遊戲版本嘅數字，而且每次大更新都要換過。`.gitignore` 已經
   寫咗 `anchors.json`，Push 嗰陣亦都要喺檔案清單度剔走佢。

方法 B（離線，唔使喺電話跑 BeDD，留返做後備）：BeDD 嘅 `GameAnchors.h`
有 `resolveGameAnchorsFromFile(path)`（要定義
`BEDD_OFFLINE_ELF_LOADER` 先編譯到），可以喺電腦上面直接分析
`libminecraftpe.so`。但係要先由電話抽出嗰個 `.so`
（幾百 MB，喺 Minecraft APK 入面 `lib/arm64-v8a/` 下面），
再喺電腦上面編譯 BeDD 嘅解析器。步驟多，留返做後備。

**唔好喺未有真正 anchors 之前，憑任何途徑估一組數字填入去。**

## 點樣測試（v3 預期結果）

前置：用 **1.26.60.4 實例**（v3 而家只支援呢個版本），Mod 設定入面
`Server host` 已經填咗 `mc.lincubby.com`、`Server port` 係 `19132`，
`anchors.json` 已經放好（同 `config.json` 一齊）。

用 LeviLauncher 內置 Logcat（或者 `adb logcat | grep -i fastreconnect`）：

1. **開 Game，入單人世界，唔閃退**：應該見到
   `FastReconnect: ClientInstanceUpdate hook installed`
   同埋（有 anchors 嗰陣）
   `FastReconnect: anchors cross-check passed ...`
   同埋
   `FastReconnect: anchors loaded for 1.26.60.4 (connectToThirdPartyServer slot 328 ...)`.
   如果見到 `anchors.json not found` / `mcVersion must be "1.26.60.4"` /
   `anchor cross-check FAILED`，即係 anchors 嗰邊未搞掂，個 Mod
   會行返 v2.1 模式，唔會連線——將成句 log 抄返俾我，唔好估住改。
   分辨邊樣出事：
   - `ClientInstanceUpdate signature not found` / `ClientInstanceGetLocalPlayer
     signature not found` = pattern 問題（條 pattern 喺 1.26.60.4
     match 唔到），hooks 會停用，cross-check 根本唔會行。
     呢個情況下一步係換 pattern（見 RESEARCH.md 新加嗰節講
     1.26.60 版 pattern 嘅來源），唔係換 anchors。
   - `anchor cross-check FAILED: BeDD ciUpdate_rva resolves to 0x...
     but the pattern-resolved ClientInstance::update entry is 0x...`
     = pattern 解到，但係同 BeDD 嗰個地址唔一樣，即係 pattern
     match 錯咗位，或者份 anchors 唔係呢個二進制嘅。
     呢個情況下一步係對返兩個地址，唔好硬連。
   - 兩個情況都係 fail closed，安全，但係唔會連線。
2. **入 mc.lincubby.com，之後等伺服器重開 / 斷線**：
   預期見到：
   `FastReconnect: left world, checking screen to decide whether to reconnect...`
   `FastReconnect: top screen after leaving world: "disconnect_screen"`
   `FastReconnect: disconnected (reason: unknown on Android), reconnecting in 5.0s (attempt 1/20)`
   `FastReconnect: calling connectToThirdPartyServer(mc.lincubby.com:19132) (attempt 1/20)`
   之後入返世界：
   `FastReconnect: reconnected to mc.lincubby.com:19132 (attempt 1)`
   如果 10 秒都未入到，會再排下一次，最多 20 次。
3. **自己撳離開伺服器（Pause → Save & Quit）**：預期見到
   `FastReconnect: top screen after leaving world: "start_screen"`（或者
   `play_screen`，以實測為準）
   `FastReconnect: left to "start_screen" (not a disconnect screen), not reconnecting`
   之後**乜都唔會再發生**——唔會連返去。呢個係 v3 最重要嘅測試。
4. **玩完本地世界退出**：同第 3 步一樣，應該係唔重連。
   （v3 嘅畫面名分辨順便處理埋本地世界呢個情況，雖然佢唔係今次
   收窄咗嘅範圍——因為退出本地世界唔會出 disconnect 畫面。）
5. **對比 requestLeaveGame 嘅 log**：第 2 步（伺服器斷線）同第 3 步
   （自己離開）嗰陣，留意有冇
   `FastReconnect: requestLeaveGame called (switchScreen=..., second=...)`
   呢句。如果只係喺第 3 步出現，證明呢個訊號可以喺 v3.1 做第二重分辨；
   如果第 2 步都有，即係伺服器斷線都會行經呢個函數，唔可以用佢嚟分。

## 已知限制（v3 一定要知）

- **未實測**：上面第 2–5 步全部未做過。v3 嘅 Code 係寫好咗，
  但係未經編譯驗證（未 Push、未 Build）、未經實測。
  第一次 Build 綠色唔等於實測成功。
- **1.26.60.4 專用**：v3 而家只支援 1.26.60.4。1.26.70.3
  嗰邊 BeDD 解唔到 anchors，v3 喺嗰個版本行返 v2.1 模式
  （只偵測、只 log，唔會真連）。另外要留意：`mc.lincubby.com`
  嗰個伺服器接唔接受 1.26.60.4 客戶端，呢點未驗證——
  實測第 2 步入伺服器嗰陣就會知，如果話版本唔啱入唔到，
  v3 就用唔到喺呢個伺服器上面。
- **pattern 仲有殘留風險**：兩條 pattern 已經轉做 1.26.60 嗰陣
  BedrockTools v1.5.13 驗證過嘅版本（詳見 RESEARCH.md 新加嗰節），
  但係「喺 1.26.60.4 呢個 patch 版上面 match 到、而且解出嚟
  嘅地址同 BeDD 嘅 ciUpdate / getLocalPlayer 一致」呢點，
  仲要實測先知。如果 cross-check fail，睇上面「點樣測試」
  第 1 步嘅分辨方法。
- **anchors.json 係手動步驟**：每次 Minecraft 大更新（例如 1.26.71），
  啲 RVA 會變，一定要重新跑 BeDD 攞過，唔可以直接沿用舊嗰份。
  `mcVersion` 守門就係為咗防止呢個錯。
- **分唔到被 kick 嘅細類**：仍然攞唔到 `DisconnectFailReason`，
  所以「被 kick」同「timeout」喺 v3 都係當 Unknown 處理——
  兩者都會重連（`reconnectOnKick=true` 嗰陣）。`reconnectOnKick=false`
  喺 v3 仍然做唔到，因為分唔到 kick 同 timeout。
  呢個係今次收窄咗範圍之後接受咗嘅限制：只分「自己離開」同
  「伺服器斷連」，唔分斷連嘅細類。
- **唔用 isReadyToReconnect**：BeDD 冇呢個 anchor，v3 只用
  `isLeaveGameDone` 做 readiness 門檻。BeDD 嘅 join op 都係咁做
  （直接叫 connect，唔 check isReadyToReconnect），所以應該得，
  但係如果實測發現連得太早會失敗，就要再諗。
- **目標伺服器要手動填**：`lastServerHost` 留空，斷線嗰陣唔會試。
- **requestLeaveGame hook 只係 log**：v3.0 唔用佢嚟做決定，
  等第 5 步實測結果先再決定。

## 誤連風險（一定要睇）

v3 最危險嘅情況係**自己離開之後自動連返去伺服器**。
v3 用兩重保護去防：

1. **畫面名分辨**：得 `disconnect_screen` 先會重連，其他畫面一律唔連。
   如果某個版本嘅 disconnect 畫面唔叫呢個名（例如改咗名），
   嗰次斷線就唔會重連——寧願漏連，都唔好誤連。
2. **Fail closed**：畫面名讀唔到、anchors 無效、版本唔啱、地址對唔齊，
   全部都係「唔連線」，唔會估住連。

相反嘅風險係**漏連**（應該連嗰陣冇連）：例如 disconnect 畫面
出現得慢過 1 秒（Deciding 超時），或者 `isLeaveGameDone`
一路都唔係 true（40 次 readiness 檢查用晒）。呢啲情況 log
會講明原因，唔會靜靜哋唔連。

## Config 預設值

```json
{
  "version": 3,
  "enabled": true,
  "delaySeconds": 5.0,
  "maxAttempts": 20,
  "reconnectOnKick": true,
  "lastServerHost": "",
  "lastServerPort": 19132
}
```

## 點樣用（手機做到，Push 之前先睇 RESEARCH.md）

**注意：v3 未 Push，唔好直接 Upload。**下面係攞到 anchors、
實測之前嘅準備，唔係叫你而家就 Push。

你個 Repo 已經係：https://github.com/hoyin666/fastreconnect-android

v3 檔案（相對 v2.1 新加 / 改過）：
- `CMakeLists.txt` → 覆蓋（版本改做 0.3.0，加咗 `Anchors.cpp`）
- `src/mod/Config.h` → 覆蓋（version 2 → 3）
- `src/mod/FastReconnectMod.h` → 覆蓋（加咗 `Anchors mAnchors`）
- `src/mod/FastReconnectMod.cpp` → 覆蓋（讀 anchors.json、接駁去 Manager / Hooks）
- `src/mod/ReconnectManager.h` → 覆蓋（v3 狀態機）
- `src/mod/ReconnectManager.cpp` → 覆蓋（Deciding + 真正 connect）
- `src/mod/ReconnectHooks.h` → 覆蓋（加咗 getTopScreenName / leaveGame hook）
- `src/mod/ReconnectHooks.cpp` → 覆蓋（cross-check + leaveGame hook）
- `src/mod/Signatures.h` → 覆蓋（pattern 轉做 1.26.60 版：
  Update 48 個 token 長版、GetLocalPlayer 116 個 token，
  adjustment 全部 0；見上面「v3 做到咩」）
- `src/mod/Anchors.h` → **新增**（`kExpectedMcVersion` 係 `"1.26.60.4"`）
- `src/mod/Anchors.cpp` → **新增**
- `src/mod/McString.h` → **新增**
- `anchors.example.json` → **新增**（樣板，唔可以直接用；
  `mcVersion` 係 `"1.26.60.4"`）
- `.gitignore` → **新增**（寫咗 `anchors.json`，防止誤 Push）
- `anchors.json` → **唔好 Push**（真實地址，淨係放喺電話上面
  嘅 config 目錄；Push 檔案清單唔好包括佢）
- 其他檔案（`src/main.cpp`、`Config.cpp`、`ServerInfo.h`）同 v2.1 一樣
- `.github/workflows/build.yml` → 唔使改（已經係 v4，唔好倒退返 v3）

**唔好刪**原本 Template 嘅檔案：
- `scripts/package.ps1`、`src/config_generator.cpp`、`manifest.json.in`
- `src/mod/MyMod.h` / `MyMod.cpp` — 可以刪，唔刪都得，CMake 已經唔再編佢哋

`anchors.json` 唔應該 Push 上 GitHub（佢只係屬於你部電話上面
嗰個遊戲版本嘅數字，而且每次大更新都要換過）。佢係喺電話上面
放喺 Mod 嘅 config 目錄，唔係放喺 Repo 入面。

## 檔案一覽

```
.
├── CMakeLists.txt            # 0.3.0
├── README.md                 # 呢個檔案
├── RESEARCH.md               # 研究筆記：每個來源、每個未解決位
├── anchors.example.json      # 新增：anchors.json 嘅樣板（null 哋，唔可以直接用）
├── anchors.json              # 真實 anchors（1.26.60.4，2026-12-19 攞到）——唔好 Push
├── .gitignore                # 新增：寫咗 anchors.json
├── .github/workflows/build.yml  # setup-android@v4（唔好倒退返 v3）
└── src/
    ├── main.cpp              # 同 v1 一樣
    └── mod/
        ├── Anchors.h         # 新增：讀 + 驗證 anchors.json
        ├── Anchors.cpp       # 新增：RVA 解析、load bias、可執行映射檢查、cross-check
        ├── McString.h        # 新增：24-byte libc++ std::string（SSO）
        ├── Config.h          # version 3
        ├── Config.cpp        # 同 v1 一樣
        ├── FastReconnectMod.h    # 加咗 Anchors mAnchors
        ├── FastReconnectMod.cpp  # 讀 anchors.json、接駁 Manager / Hooks
        ├── ReconnectManager.h    # v3 狀態機
        ├── ReconnectManager.cpp  # Deciding + 真正 connectToThirdPartyServer
        ├── ReconnectHooks.h      # 加咗 getTopScreenName / leaveGame hook
        ├── ReconnectHooks.cpp    # cross-check + leaveGame hook（log-only）
        ├── Signatures.h          # 更新：邊啲搵到、邊啲仲未搵到
        └── ServerInfo.h          # 同 v1 一樣
```

## 安全提醒

- 只連第三方伺服器，唔連本地世界（畫面名分辨會擋住本地世界退出嗰陣誤連）。
- 有啲伺服器唔准用改過嘅客戶端，自動重連有機會被當自動化，用之前睇服規。
- 唔好將 Windows 版 FastReconnect 嘅 `.dll` / `.zip` 改名當 `.so` 用，Android 用唔到。
- 唔好將人哋嘅 `anchors.json` 攞嚟用：RVA 係跟住遊戲版本嘅，
  唔啱版本嗰份就算 `mcVersion` 呃得過，cross-check 都會擋住佢——
  但係最穩陣都係自己跑 BeDD 攞返自己嗰份。
