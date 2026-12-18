# openDAQ Studio 1.0.0 原始碼套件 / Source package

這個資料夾是 openDAQ Studio 的完整原始碼，可以用 Visual Studio 開啟、建置、單步偵錯，看每個功能是怎麼用 openDAQ 寫出來的。
This folder holds the complete source code of openDAQ Studio. Open it in Visual Studio to build it, debug it step by step and see how each feature is written with openDAQ.

## 快速開始 / Quick start

1. 安裝 Visual Studio 2022 或 2026（勾選「使用 C++ 的桌面開發」）。
   Install Visual Studio 2022 or 2026 with the workload "Desktop development with C++".
2. 安裝 Qt 6.5 以上，元件選「MSVC 2022 64-bit」（例如裝到 `C:\Qt\6.8.3\msvc2022_64`）。
   Install Qt 6.5 or newer with the component "MSVC 2022 64-bit" (e.g. `C:\Qt\6.8.3\msvc2022_64`).
3. 雙擊 `generate_vs_solution.bat`。它會產生 `build\openDAQStudio.sln`（VS 2026 為 `.slnx`）並用 Visual Studio 開啟。
   Double-click `generate_vs_solution.bat`. It creates `build\openDAQStudio.sln` (`.slnx` with VS 2026) and opens it in Visual Studio.
4. 按 ▶「本機 Windows 偵錯工具」(F5)。第一次建置約 3 到 5 分鐘。
   Press ▶ "Local Windows Debugger" (F5). The first build takes 3 to 5 minutes.

Qt 不在 `C:\Qt` 時 / If Qt is not under `C:\Qt`:

```
generate_vs_solution.bat D:\Qt\6.8.3\msvc2022_64
```

詳細步驟請看 `docs\openDAQ_Studio_Setup_Guide_zh-TW.pdf`，程式架構請看 `docs\openDAQ_Studio_Code_Tour_zh-TW.pdf`。
Step-by-step instructions: `docs\openDAQ_Studio_Setup_Guide_en.pdf`. Code structure: `docs\openDAQ_Studio_Code_Tour_en.pdf`.

## 資料夾 / Folders

| 資料夾 Folder | 內容 Contents |
|---|---|
| `app\src\core` | 量測核心：連線、擷取、緩衝、錄製、警報、運算（不含畫面）/ measurement core, no UI |
| `app\src\ui` | 視窗、面板、圖表（Qt Widgets）/ windows, panels, plots |
| `app\learn\examples` | 10 個獨立的 C++ 與 Python 範例程式 / 10 stand-alone C++ and Python examples |
| `app\tests` | 自動測試（模擬裝置）/ automated tests with simulated devices |
| `sdk\opendaq` | 預先編好的 openDAQ SDK 3.41（標頭檔、程式庫、DLL、模組）/ prebuilt openDAQ SDK |
| `sdk\hdf5` | 預先編好的 HDF5（.h5 錄製格式）/ prebuilt HDF5 |
| `tools` | 產生 Visual Studio 方案的腳本 / script that generates the solution |
| `docs` | 安裝與操作教學、程式架構導覽（繁中、英文 PDF）/ setup guide and code tour (PDF) |

## 授權 / Licenses

openDAQ SDK：Apache License 2.0（`LICENSE-openDAQ.txt`）。Qt 以 LGPL v3 使用，其他第三方程式庫授權在 `app\packaging\licenses`。
openDAQ SDK: Apache License 2.0. Qt is used under LGPL v3; other third-party licenses are in `app\packaging\licenses`.
