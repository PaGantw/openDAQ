# DAQ Studio

以 [openDAQ](https://opendaq.com) SDK 與 Qt 6 開發的桌面量測軟體（目標：類似 Catman 的資料擷取、顯示、記錄與分析）。

目前狀態：**M0 專案骨架**

- Qt 6 主視窗：裝置與通道樹、屬性檢視、訊息紀錄
- 建立 openDAQ instance，連線模擬裝置（`daqref://device0`、`daqref://device1`）或網路上的 openDAQ 裝置（例如 `daq.nd://192.168.1.10`；HBK BMX60 等 LT 串流裝置用 `daq.lt://<IP>:80/stream`，省略 port 時會自動判斷 7414 或 80）
- 列出裝置、通道、訊號（資料型別、單位、時間軸訊號）
- `daq_studio --self-test`：不開視窗，自動加入模擬裝置並列出通道，成功回傳 0（CI 使用）

![M0 畫面](docs/screenshot_m0.png)

## 建置

- Windows 從零開始：[docs/BUILD_zh-TW.md](../../docs/BUILD_zh-TW.md)
- 快速版（已安裝 VS 2022、CMake、Qt 6 並設定 `CMAKE_PREFIX_PATH`）：

```bat
cmake --preset "x64/msvc-22/daq-studio"
cmake --build --preset "x64/msvc-22/daq-studio" --parallel
build\x64\msvc-22\daq-studio\bin\Release\daq_studio.exe --self-test
```

- Linux（Ubuntu 24.04）：

```sh
sudo apt-get install ninja-build mono-runtime qt6-base-dev libgl-dev libssl-dev
cmake --preset "x64/gcc/daq-studio/release"
cmake --build --preset "x64/gcc/daq-studio/release"
ctest --test-dir build/x64/gcc/daq-studio/release/apps/daq_studio --output-on-failure
```

## 命令列參數

| 參數 | 說明 |
|---|---|
| `--self-test` | 加入模擬裝置、列出通道後結束（成功回傳 0） |
| `--device <連線字串>` | `--self-test` 使用的裝置，預設 `daqref://device0` |
| `--connect <連線字串>` | 開啟視窗後自動連線（可重複） |
| `--diagnose <連線字串>` | 連線除錯：列出已載入模組與支援的連線字串、搜尋裝置、連線並讀取每個訊號數秒 |
| `--log-file <檔案>` | `--diagnose` 的 openDAQ debug 日誌，預設為暫存資料夾的 `daq_studio_diagnose.log` |
| `--module-path <資料夾>` | openDAQ 模組所在資料夾，預設為執行檔所在資料夾 |

## 程式結構

```
apps/daq_studio/
├── CMakeLists.txt
└── src/
    ├── main.cpp                 # 進入點、命令列參數、--self-test
    ├── core/daq_session.*       # openDAQ instance 包裝（不含 UI，可供測試使用）
    ├── core/diagnostics.*       # --diagnose 連線除錯
    └── ui/
        ├── main_window.*        # 主視窗
        └── add_device_dialog.*  # 裝置探索 / 連線對話框
```

openDAQ SDK 核心沒有修改；根目錄 `CMakeLists.txt` 只新增 `OPENDAQ_BUILD_DAQ_STUDIO` 選項與 `add_subdirectory(apps)`，preset 定義在 `CMakeDaqStudioPresets.json`。
