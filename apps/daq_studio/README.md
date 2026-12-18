# openDAQ Studio

以 [openDAQ](https://opendaq.com) SDK 與 Qt 6 開發的桌面量測軟體（目標：類似 Catman 的資料擷取、顯示、記錄與分析），同時也是學習 openDAQ 程式的工具：在畫面上按右鍵，就能看到那個部分怎麼寫。

![即時畫面](docs/screenshot_live.png)

## 功能

- **連線**：模擬裝置（`daqref://device0`、`daqref://device1`）或網路上的 openDAQ 裝置，例如 `daq.nd://192.168.1.10`。HBK BMX60 等 LT 串流裝置用 `daq.lt://<IP>:80/stream`，省略 port 時會自動判斷 7414 或 80。
- **即時顯示**：波形圖（游標 A/B、縮放、暫停、平移）、數值面板（自動調整字體大小，超出上下限會變紅）。
- **通道表**：名稱、單位、顏色、縮放、歸零、上下限。除了歸零以外都會自動保存，下次連同一台裝置時套用。
- **資料缺漏偵測**：狀態列、通道表和波形圖會標出缺漏的次數、筆數與位置。
- **屬性面板**：直接修改裝置提供的 openDAQ 設定。
- **淺色、深色主題**，視窗版面會記住。

記錄到檔案、數學通道和分析功能還沒有實作。

## 互動式程式說明

![程式說明](docs/screenshot_explain.png)

開啟方式：

- 在畫面任何地方按**右鍵 → 說明**。
- 按工具列的**說明模式**（Shift+F1），再點想了解的地方，Esc 離開。
- 按 **F1**，說明滑鼠所在的部分。

每個主題有三頁：

| 頁面 | 內容 |
|---|---|
| 說明 | 觀念、API 和常見問題 |
| 範例 | C++ 與 Python 完整程式。可以改參數、直接執行、複製，或匯出成可以自己編譯的專案 |
| openDAQ Studio 的寫法 | 這個功能在 openDAQ Studio 裡的原始碼，編譯時直接從原始檔取出，所以一定和程式一致 |

執行 Python 範例需要先安裝 Python 與 `pip install opendaq`。C++ 範例會和程式一起編譯，不需要另外準備。

### 新增或修改說明

1. 在 `learn/topics/` 新增一個 `.md`。`---` 上方是設定，下方是內文：

   ```
   title: 主題名稱
   order: 50
   example: read_samples
   param: seconds | 讀取秒數 | 2
   source: src/core/acquisition_engine.cpp#read-loop | 讀取迴圈
   related: data-gaps, plot
   ---
   內文（Markdown）
   ```

2. 範例放在 `learn/examples/cpp/<名稱>.cpp` 和 `learn/examples/python/<名稱>.py`。可以調整的值，在那一行結尾加上 `// @param 名稱`（Python 用 `# @param 名稱`）。
3. 要顯示的原始碼用 `// [learn:名稱]` 和 `// [/learn:名稱]` 包起來。
4. 要讓某個元件按右鍵時開啟這個主題，在 `MainWindow::registerHelp()` 用 `LearnController::attach()` 登記。

自動測試會檢查每個主題的範例、原始碼片段和相關主題都存在。

## 建置

- Windows 從零開始：[docs/BUILD_zh-TW.md](../../docs/BUILD_zh-TW.md)
- 快速版（已安裝 VS 2022、CMake、Qt 6 並設定 `CMAKE_PREFIX_PATH`）：

```bat
cmake --preset "x64/msvc-22/daq-studio"
cmake --build --preset "x64/msvc-22/daq-studio" --parallel
build\x64\msvc-22\daq-studio\bin\Release\opendaq_studio.exe --self-test
```

- Linux（Ubuntu 24.04）：

```sh
sudo apt-get install ninja-build mono-runtime qt6-base-dev libgl-dev libssl-dev
cmake --preset "x64/gcc/daq-studio/release"
cmake --build --preset "x64/gcc/daq-studio/release"
```

## 測試

```bat
ctest --test-dir build/x64/msvc-22/daq-studio/apps/daq_studio -C Release --output-on-failure
```

Linux 把資料夾換成 `build/x64/gcc/daq-studio/release/apps/daq_studio`。

測試只用模擬裝置，不會更動你的設定。內容包含：緩衝區與統計、通道設定保存、缺漏偵測、重複開始與停止、屬性修改、說明內容、右鍵選單與說明模式，以及執行每一個 C++ 範例。

## 命令列參數

| 參數 | 說明 |
|---|---|
| `--connect <連線字串>` | 開啟視窗後自動連線（可重複） |
| `--start` | 連線後立即開始擷取 |
| `--explain <主題>` | 開啟說明主題，例如 `overview`、`add-device` |
| `--self-test` | 加入模擬裝置、列出通道後結束（成功回傳 0） |
| `--device <連線字串>` | `--self-test` 使用的裝置，預設 `daqref://device0` |
| `--diagnose <連線字串>` | 連線除錯：列出已載入模組與支援的連線字串、搜尋裝置、連線並讀取每個訊號數秒 |
| `--log-file <檔案>` | `--diagnose` 的 openDAQ debug 日誌，預設為暫存資料夾的 `daq_studio_diagnose.log` |
| `--module-path <資料夾>` | openDAQ 模組所在資料夾，預設為執行檔所在資料夾 |

## 程式結構

```
apps/daq_studio/
├── CMakeLists.txt
├── learn/                       # 說明主題、C++ / Python 範例、匯出專案的範本
├── tests/                       # 自動測試（Qt Test）
└── src/
    ├── main.cpp                 # 進入點與命令列參數
    ├── core/                    # openDAQ 連線、擷取、緩衝區、通道設定（不含畫面）
    ├── learn/learn_library.*    # 讀取說明主題、範例與原始碼片段
    └── ui/
        ├── main_window.*        # 主視窗
        ├── theme.*              # 顏色、樣式與圖示
        ├── learn_controller.*   # 右鍵「說明」與說明模式
        ├── learn_panel.*        # 程式說明面板
        ├── yt_plot_widget.*     # 波形圖
        └── ...                  # 數值面板、通道表、屬性面板、新增裝置
```

openDAQ SDK 核心沒有修改；根目錄 `CMakeLists.txt` 只新增 `OPENDAQ_BUILD_DAQ_STUDIO` 選項與 `add_subdirectory(apps)`，preset 定義在 `CMakeDaqStudioPresets.json`。

## Language, packaging and options

- **Language**: the interface is Traditional Chinese by default. *View → Language / 語言* switches to English (applies at the next start), or start with `daq_studio --language en`. The English texts are in `translations/daq_studio_en.ts` (compiled to `translations/daq_studio_en.qm` next to the program). After changing texts run `lupdate -no-obsolete -source-language zh_TW -target-language en src -ts translations/daq_studio_en.ts`. The help topics are still Traditional Chinese.
- **Customer package**: `packaging/windows/package.ps1 -BuildDir build\x64\msvc-22\daq-studio -QtBin <Qt>\bin` creates a folder and a zip that run without installing anything, and a `Setup.exe` when Inno Setup 6 is installed.
- **Options**: *View → Display options* (gap marking, drawing every sample, gap statistics). Recording options (splitting, minimum free space, measurement info) are in the *Record* tab.
- **HDF5**: see `docs/HDF5_MATLAB_zh-TW.md`.
