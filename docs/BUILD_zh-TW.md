# openDAQ Studio Windows 建置教學（從零開始）

這份教學帶你在一台全新的 Windows 10/11（64 位元）電腦上，把 **openDAQ SDK** 與 **openDAQ Studio** 桌面程式一起編譯出來並執行。
全部照順序做即可，每一步都有「怎麼確認成功」。

> 預計時間：安裝工具約 1 小時（大多是下載），第一次編譯約 20–60 分鐘（視電腦而定），之後修改程式再編譯只要幾十秒。
> 硬碟空間：建議預留 **40 GB**（Visual Studio 約 10 GB、Qt 約 3 GB、openDAQ 建置目錄約 5–10 GB）。

---

## 目錄

1. [安裝 Visual Studio 2022（C++ 編譯器）](#1-安裝-visual-studio-2022c-編譯器)
2. [安裝 Git](#2-安裝-git)
3. [安裝 CMake](#3-安裝-cmake)
4. [安裝 Qt 6（免費開源版）](#4-安裝-qt-6免費開源版)
5. [讓 CMake 找到 Qt（設定 CMAKE_PREFIX_PATH）](#5-讓-cmake-找到-qt設定-cmake_prefix_path)
6. [下載（clone）原始碼](#6-下載clone原始碼)
7. [設定（Configure）專案](#7-設定configure專案)
8. [編譯（Build）](#8-編譯build)
9. [執行 openDAQ Studio 並用模擬裝置測試](#9-執行-daq-studio-並用模擬裝置測試)
10. [（選用）用 Visual Studio 開發與除錯](#10-選用用-visual-studio-開發與除錯)
11. [之後如何更新程式碼並重新編譯](#11-之後如何更新程式碼並重新編譯)
12. [常見錯誤與解法](#12-常見錯誤與解法)

---

## 1. 安裝 Visual Studio 2022（C++ 編譯器）

openDAQ 與 openDAQ Studio 都是 C++ 程式，需要微軟的 C++ 編譯器（MSVC）。免費的 Community 版即可。

1. 開啟 <https://visualstudio.microsoft.com/zh-hant/vs/older-downloads/>（或搜尋「Visual Studio 2022 Community 下載」），下載 **Visual Studio 2022 Community**。
2. 執行安裝程式，在「**工作負載**」頁面勾選：
   - ✅ **使用 C++ 的桌面開發**（Desktop development with C++）
3. 右側「安裝詳細資料」中確認以下項目有被勾選（預設通常已勾）：
   - ✅ MSVC v143 - VS 2022 C++ x64/x86 建置工具（最新版）
   - ✅ Windows 11 SDK（或 Windows 10 SDK，任一最新版即可）
   - ✅ 適用於 Windows 的 C++ CMake 工具
4. 建議切到「**語言套件**」分頁，額外勾選 **英文**。（編譯錯誤訊息用英文比較好上網查。可同時保留中文。）
5. 按「安裝」，完成後**重新開機**。

**確認成功：** 開始功能表搜尋「**x64 Native Tools Command Prompt for VS 2022**」（中文可能叫「VS 2022 的 x64 原生工具命令提示字元」），能找到並開啟，輸入 `cl` 後看到 `Microsoft (R) C/C++ Optimizing Compiler ...` 字樣。

> 若你已經安裝了 Visual Studio 2026，也可以使用，後面步驟的 preset 名稱把 `msvc-22` 改成 `msvc-26` 即可。

---

## 2. 安裝 Git

1. 到 <https://git-scm.com/download/win> 下載 **64-bit Git for Windows Setup**。
2. 安裝時大部分選項用預設值即可，注意以下兩頁：
   - 「Adjusting your PATH environment」：選 **Git from the command line and also from 3rd-party software**（預設值）。
   - 「Configuring the line ending conversions」：選 **Checkout Windows-style, commit Unix-style line endings**（預設值）。
3. 安裝完成後，開一個**新的**「命令提示字元」（cmd），執行下面指令，讓 Git 支援很長的檔案路徑（openDAQ 的路徑很深）：

```bat
git config --global core.longpaths true
```

**確認成功：**

```bat
git --version
```

看到 `git version 2.xx.x.windows.x` 即可。

---

## 3. 安裝 CMake

openDAQ 需要 **CMake 3.24 以上**，實測建議使用 **3.28～3.30**（例如 [3.30.8](https://github.com/Kitware/CMake/releases/tag/v3.30.8)）。CMake 3.31 會在解壓 Boost 時失敗，CMake 4.x 與 openDAQ 內建的 Boost 1.82 不相容。Visual Studio 內建的 CMake 只在 VS 裡能用，我們另外裝一個給命令列使用。

1. 到 <https://cmake.org/download/>，在「Latest Release」下載 **Windows x64 Installer**（檔名類似 `cmake-3.31.x-windows-x86_64.msi`，版本號比這新也可以）。
2. 安裝時在「Install Options」選 **Add CMake to the system PATH for all users**（或 current user）。
3. 安裝完成後**關掉所有已開啟的命令提示字元視窗**，重新開一個。

**確認成功：**

```bat
cmake --version
```

看到 `cmake version 3.24` 或更新的版本即可。

---

## 4. 安裝 Qt 6（免費開源版）

openDAQ Studio 的視窗介面使用 Qt 6。開源版（LGPL）免費。

### 4-1. 註冊 Qt 帳號

Qt 線上安裝程式**必須登入 Qt 帳號**才能使用。

1. 到 <https://login.qt.io/register> 用 Email 註冊一個免費帳號，並到信箱點確認信。

### 4-2. 下載並執行 Qt 線上安裝程式

1. 到 <https://www.qt.io/download-qt-installer-oss>（Qt 開源版下載頁），下載 **Qt Online Installer for Windows**（檔名類似 `qt-online-installer-windows-x64-4.x.x.exe`）。
   - 若下載頁要你選「Commercial / Open Source」，選 **Open Source**。
2. 執行安裝程式，用剛剛的 Qt 帳號登入。
3. 「Open Source Obligations」頁面：勾選 **I have read and agree to the terms and conditions of using Open Source Qt**，並勾選 **I'm an individual and do not use Qt for any company**（若你是以公司名義使用，請依實際情況勾選公司名稱欄位）。
4. 「Installation Folder」頁面：
   - 安裝位置改為 **`D:\Qt`**（後面教學都以此路徑為例；若裝在別處，把後面所有 `D:\Qt` 換成你的路徑）。
   - 選 **Custom installation**（自訂安裝），按下一步。

### 4-3. 選擇元件（最重要的一步）

在元件清單中：

1. 展開 **Qt** → 展開最新的 **Qt 6.x.y**（例如 `Qt 6.12.1`，選清單裡最新、不是 Preview/Beta 的版本即可）。
2. 只需要勾選：
   - ✅ **MSVC 2022 64-bit**　← 一定要勾這個，**不要**只勾 MinGW 或 ARM64
3. 其他子項目（Sources、Qt Debug Information Files、Android、WebAssembly、Qt Charts 等）**都不需要勾**，可以省下大量空間與下載時間。
   - openDAQ Studio 的繪圖會使用 Qwt 函式庫（由我們的專案自動處理），不需要 Qt Charts。
4. 展開 **Developer and Designer Tools**：
   - Qt Creator 會被自動勾選，可以保留（選用）。
   - 其他項目（例如 MinGW、CMake、Ninja）**不需要**，我們用前面安裝的 Visual Studio 和 CMake。
5. 按下一步、同意授權、開始安裝。

**確認成功：** 安裝完成後，檔案總管中應該存在類似以下的資料夾（版本號以你實際安裝的為準）：

```
D:\Qt\6.12.1\msvc2022_64\bin\windeployqt.exe
D:\Qt\6.12.1\msvc2022_64\lib\cmake\Qt6\Qt6Config.cmake
```

> 若 `lib\cmake\Qt6\Qt6Config.cmake` 不存在，代表只裝到附加模組、沒有裝到 Qt 本體：在安裝程式中請勾選 Qt 版本底下的 **MSVC 2022 64-bit** 主項目（先展開版本、取消整個版本的勾選，再只勾這一項，約 3～6 GB）。

請記下 **`D:\Qt\6.12.1\msvc2022_64`** 這個路徑（版本號換成你的），下一步會用到。

---

## 5. 讓 CMake 找到 Qt（設定 CMAKE_PREFIX_PATH）

CMake 透過環境變數 `CMAKE_PREFIX_PATH` 找到 Qt。設定一次之後就永久有效。

### 方法 A：用指令設定（推薦）

開一個命令提示字元，執行（**路徑換成你的 Qt 版本**）：

```bat
setx CMAKE_PREFIX_PATH "D:\Qt\6.12.1\msvc2022_64"
```

看到「成功: 已儲存指定的值。」即可。

### 方法 B：用圖形介面設定

1. 開始功能表搜尋「**編輯您帳戶的環境變數**」並開啟。
2. 在上半部「使用者變數」按「新增」：
   - 變數名稱：`CMAKE_PREFIX_PATH`
   - 變數值：`D:\Qt\6.12.1\msvc2022_64`
3. 按確定關閉。

**確認成功：** 關掉所有命令提示字元，**重新開一個**，執行：

```bat
echo %CMAKE_PREFIX_PATH%
```

> 若你用的是 **PowerShell**（提示字元開頭是 `PS C:\...>`），請改用：
>
> ```powershell
> echo $env:CMAKE_PREFIX_PATH
> ```
>
> 本教學的指令都以「命令提示字元」(cmd) 為主；`setx`、`git`、`cmake` 在 PowerShell 也能直接用，但 `cd /d` 在 PowerShell 要改成 `cd`。

應該印出 `D:\Qt\6.12.1\msvc2022_64`。

> ⚠️ 環境變數只對「設定之後才開啟」的視窗有效。如果 Visual Studio 已經開著，也要關掉重開。

---

## 6. 下載（clone）原始碼

建議把原始碼放在**很短的路徑**，本教學使用 `D:\openDAQ`，避免 Windows 路徑長度上限（260 字元）造成的錯誤。

```bat
cd /d D:\
git clone https://github.com/PaGantw/openDAQ.git
cd openDAQ
```

（PowerShell 請把 `cd /d D:\` 改成 `cd D:\`。執行完會產生 `D:\openDAQ` 資料夾。）

> 如果 openDAQ Studio 的程式還在 Pull Request 分支、尚未合併到 `main`，請先切換到該分支，例如：
>
> ```bat
> git checkout claude/project-thread-uc2gf8
> ```
>
> 合併到 `main` 之後就不需要這一步。

**確認成功：** `D:\openDAQ` 資料夾裡有 `CMakeLists.txt`、`CMakeDaqStudioPresets.json`、`apps\daq_studio` 等檔案。

---

## 7. 設定（Configure）專案

我們已經準備好 CMake preset（預設組態）**`x64/msvc-22/daq-studio`**，會自動：

- 只編譯 openDAQ Studio 需要的 openDAQ 部分（核心、模擬裝置模組、參考功能區塊模組、原生串流用戶端模組）
- 關閉單元測試與各語言綁定（Python / C# 等），大幅縮短編譯時間
- 使用 Release 組態

在 `D:\openDAQ` 下執行：

```bat
cmake --preset "x64/msvc-22/daq-studio" "-DCMAKE_PREFIX_PATH=D:/Qt/6.12.1/msvc2022_64"
```

（`-DCMAKE_PREFIX_PATH=` 把 Qt 路徑直接交給 CMake，可不依賴環境變數；版本號換成你實際安裝的。設定一次後會記在 build 資料夾，之後重跑不用再加。）

- 第一次執行會從網路下載 openDAQ 需要的第三方函式庫（Boost、fmt、spdlog 等），需要幾分鐘，**請保持網路連線**。
- 若想看看還有哪些 preset：`cmake --list-presets`

**確認成功：** 輸出中出現

```
-- [openDAQ] openDAQ Studio 1.0.0: using Qt 6.12.1 from D:/Qt/6.12.1/msvc2022_64/lib/cmake/Qt6
...
-- Configuring done
-- Generating done
-- Build files have been written to: D:/openDAQ/build/x64/msvc-22/daq-studio
```

---

## 8. 編譯（Build）

```bat
cmake --build --preset "x64/msvc-22/daq-studio" --parallel
```

- 這會編譯 openDAQ 核心與 openDAQ Studio，第一次較久（20–60 分鐘），期間 CPU 滿載是正常的。
- 編譯最後會自動執行 Qt 的 `windeployqt`，把 Qt 的 DLL 複製到程式旁邊。

**確認成功：** 最後沒有 `error` 字樣，並且存在以下檔案：

```
D:\openDAQ\build\x64\msvc-22\daq-studio\bin\Release\opendaq_studio.exe
D:\openDAQ\build\x64\msvc-22\daq-studio\bin\Release\Qt6Widgets.dll
D:\openDAQ\build\x64\msvc-22\daq-studio\bin\Release\ref_device_module-64-3.module.dll
```

（模組檔名中的 `-64-3` 代表 64 位元、openDAQ 主版本 3，版本不同時數字可能略有差異。）

---

## 9. 執行 openDAQ Studio 並用模擬裝置測試

### 9-1. 命令列自我測試（不開視窗）

```bat
cd /d D:\openDAQ\build\x64\msvc-22\daq-studio\bin\Release
opendaq_studio.exe --self-test
```

應該看到類似：

```
openDAQ Studio 1.0.0 self-test
openDAQ SDK 3.41.0
Module path: D:/openDAQ/build/x64/msvc-22/daq-studio/bin/Release
Device: RefDev0 [daqref://device0]
  Channel: RefCh0
    Signal: AI0 (Float64, V)
    Signal: AI0Time (Int64, s, domain)
  Channel: RefCh1
    Signal: AI1 (Float64, V)
    Signal: AI1Time (Int64, s, domain)
Channels found: 2
SELF-TEST PASSED
```

看到 **`SELF-TEST PASSED`** 代表 openDAQ SDK、模擬裝置模組都正常。

（也可以在建置目錄用 CTest 跑同一個測試：`ctest --test-dir build\x64\msvc-22\daq-studio\apps\daq_studio -C Release --output-on-failure`）

### 9-2. 開啟視窗

直接雙擊 `opendaq_studio.exe`，或在命令列輸入 `opendaq_studio.exe`。
（也可以用 `opendaq_studio.exe --connect daqref://device0` 讓程式一開啟就連線模擬裝置。）

![openDAQ Studio 畫面](../apps/daq_studio/docs/screenshot_live.png)

1. 按工具列的「**模擬裝置**」→ 左側「裝置與通道」會出現 `RefDev0`，展開可看到通道 `RefCh0`、`RefCh1` 與其訊號 `AI0`、`AI1`（以及時間軸訊號）。
2. 點選任一裝置/通道/訊號，中間會顯示它的屬性（型號、序號、單位、資料型別等）。
3. 按「**新增裝置…**」會掃描可用裝置（模擬裝置＋區域網路上的 openDAQ 裝置），也可以手動輸入連線字串，例如 `daq.nd://192.168.1.10`。
4. 下方「訊息紀錄」會顯示每一步的結果與錯誤訊息。

> 第一次開啟「新增裝置」時，Windows 防火牆可能詢問是否允許 `opendaq_studio.exe` 存取網路。若要搜尋區域網路上的實體裝置，請允許「私人網路」。

---

## 10. （選用）用 Visual Studio 開發與除錯

設定完成（第 7 步）後，會產生 Visual Studio 方案檔：

1. 雙擊 `D:\openDAQ\build\x64\msvc-22\daq-studio\openDAQ.sln`。
2. 上方組態選 **Release**、平台 **x64**。
3. 在「方案總管」找到 `apps` → `daq_studio`，按右鍵 →「**設定為起始專案**」。
4. 按 **F5** 即可編譯並以除錯模式執行。

> 也可以用 VS 的「開啟資料夾」直接開 `D:\openDAQ`，在上方的組態下拉選單選 `[MSVC 22] openDAQ Studio - x64`。

---

## 11. 之後如何更新程式碼並重新編譯

```bat
cd /d D:\openDAQ
git pull
cmake --build --preset "x64/msvc-22/daq-studio" --parallel
```

只修改 openDAQ Studio 時，重新編譯通常只要幾十秒。若新增了 CMake 設定或 preset，先再執行一次第 7 步的 `cmake --preset ...`。

---

## 12. 常見錯誤與解法

| 錯誤訊息 / 症狀 | 原因 | 解法 |
|---|---|---|
| `'cmake' 不是內部或外部命令` | CMake 沒加入 PATH，或視窗在安裝前就開著 | 重開命令提示字元；仍不行就重裝 CMake 並勾選「Add CMake to the system PATH」 |
| `'git' 不是內部或外部命令` | 同上 | 重開命令提示字元，或重裝 Git |
| `openDAQ Studio needs Qt 6 (Widgets), but CMake could not find it.` | CMake 找不到 Qt | 確認第 5 步的 `CMAKE_PREFIX_PATH` 指向 `...\msvc2022_64`（不是 `D:\Qt` 或 `D:\Qt\6.12.1`）；重開視窗；然後**刪除** `build\x64\msvc-22\daq-studio` 資料夾再重跑第 7 步 |
| `Could not find a configuration file for package "Qt6"` 且提到 `mingw` 或 `arm64` | 安裝 Qt 時沒勾 **MSVC 2022 64-bit** | 開「Qt Maintenance Tool」（`D:\Qt\MaintenanceTool.exe`）→ Add or remove components → 補勾 MSVC 2022 64-bit |
| `Generator Visual Studio 17 2022 could not find any instance of Visual Studio` | 沒安裝 VS 2022 或沒勾「使用 C++ 的桌面開發」 | 開「Visual Studio Installer」→ 修改 → 勾選該工作負載 |
| `No such preset in ...: "x64/msvc-22/daq-studio"` | 不在 `D:\openDAQ` 執行，或還沒切到含 openDAQ Studio 的分支 | `cd /d D:\openDAQ`；執行第 6 步的 `git checkout` |
| `CMake 3.24 or higher is required` | CMake 太舊（可能用到了舊版） | 安裝最新 CMake，並用 `where cmake` 確認第一個出現的是新安裝的那個 |
| 下載第三方函式庫失敗（`Failed to clone` / `download ... failed`） | 網路、公司防火牆或 Proxy 阻擋 GitHub | 確認可開啟 github.com；公司網路需設定 `HTTPS_PROXY`；刪除 `build` 資料夾後重試 |
| `Problem with archive_write_header(): Invalid empty pathname` / `Extract of ... boost-1.82.0.tar.xz failed` | 部分 CMake 3.31.x 內建的解壓功能無法處理 Boost 壓縮檔 | 改裝最新版 CMake 4.x，刪除 `build` 資料夾後重跑第 7 步；或用 Git 的 tar 手動解壓後指定來源：在 `D:\` 執行 `& (Join-Path (Split-Path (Split-Path (Get-Command git).Source)) "usr\bin\tar.exe") -xJf openDAQ/build/x64/msvc-22/daq-studio/__external/src/boost-1.82.0.tar.xz`，再執行 `cmake --preset "x64/msvc-22/daq-studio" -DFETCHCONTENT_SOURCE_DIR_BOOST=D:/boost-1.82.0` |
| `fatal error C1083: Cannot open include file` 且路徑很長，或 `Filename too long` | 路徑超過 Windows 260 字元上限 | 把原始碼放在 `D:\openDAQ` 這種短路徑；執行 `git config --global core.longpaths true`；必要時以系統管理員身分在 PowerShell 執行 `New-ItemProperty -Path "HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem" -Name LongPathsEnabled -Value 1 -PropertyType DWORD -Force` 後重開機 |
| `fatal error C1060: compiler is out of heap space` 或編譯中電腦極慢 | 平行編譯太多、記憶體不足 | 把 `--parallel` 改成 `--parallel 2` |
| 執行 `opendaq_studio.exe` 時說找不到 `Qt6Core.dll` / `Qt6Widgets.dll` | windeployqt 沒執行成功 | 在命令列執行 `D:\Qt\6.12.1\msvc2022_64\bin\windeployqt.exe opendaq_studio.exe`（在 `bin\Release` 內） |
| 執行時說找不到 `qwindows.dll` 或「This application failed to start because no Qt platform plugin could be initialized」 | 同上（缺 `platforms\qwindows.dll`） | 同上，執行 windeployqt |
| `SELF-TEST FAILED` 且訊息提到 `daqref` / `not found` / `NotFound` | 模擬裝置模組沒有編譯出來，或不在 exe 旁邊 | 確認 `bin\Release\` 內有 `ref_device_module-64-3.module.dll`；重跑第 8 步 |
| 「新增裝置」掃描很久或看不到網路上的實體裝置 | 防火牆擋住 mDNS（UDP 5353），或裝置不在同一網段 | 允許 `opendaq_studio.exe` 通過防火牆（私人網路）；或直接手動輸入裝置 IP，例如 `daq.nd://192.168.1.10` |
| 編譯時出現 `無法開啟包含檔案: 'nlohmann/json.hpp'` | 舊的 build 資料夾第一次啟用 WebSocket 串流時，產生的專案檔不完整 | 再執行一次 `cmake --preset "x64/msvc-22/daq-studio"`（參數同前），然後重新編譯 |
| 連線 `daq.lt://…`（例如 BMX60）出現 `No loaded openDAQ module supports` 或 `Failed to create device` | 缺少 `ws_stream_cl_module-*.module.dll`，或 port 不對（BMX60 使用 port 80） | 更新原始碼後重新 configure 與編譯；連線字串寫成 `daq.lt://<裝置 IP>:80/stream`；仍失敗時執行 `opendaq_studio.exe --diagnose <連線字串>` |
| `--self-test` 在命令列沒有印出任何文字 | 在 PowerShell ISE 或某些終端中，GUI 程式無法附加主控台 | 改用一般的「命令提示字元」(cmd) 或 Windows Terminal；或用第 9-1 步的 `ctest` 指令 |

若遇到表格以外的錯誤，請把**第一個** `error` 出現處前後約 30 行的訊息複製下來回報，會比較容易判斷。
