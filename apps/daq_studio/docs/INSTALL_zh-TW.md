# openDAQ Studio 安裝教學

openDAQ Studio 是以 openDAQ 為基礎的量測軟體。客戶只需要執行安裝檔，不必另外安裝 Qt、openDAQ 或 Visual C++。

## 系統需求

- Windows 10（1809 版以後）或 Windows 11，64 位元
- 約 150 MB 的磁碟空間
- 連接裝置：電腦與裝置在同一個網路（或直接用網路線連接）

## 安裝步驟

1. 到 [Releases](../../../releases) 下載 `openDAQ-Studio-<版本>-setup.exe`。
2. 雙擊執行。Windows 若顯示藍色的「Windows 已保護您的電腦」：
   因為安裝檔沒有數位簽章，請按 **其他資訊** → **仍要執行**。
3. 依畫面指示按「下一步」。可選擇是否建立桌面捷徑。
   預設安裝給目前使用者，不需要系統管理員權限；若要安裝給所有使用者，請在詢問時選擇。
4. 安裝完成後，從開始功能表或桌面捷徑啟動 **openDAQ Studio**。

## 第一次使用

1. Windows 防火牆第一次可能詢問是否允許網路存取，請按 **允許**（搜尋區網裝置需要）。
2. 按工具列的 **新增裝置**：
   - 區網上的裝置會自動列出，雙擊即可連接。
   - 找不到時直接輸入位址，例如 `daq.lt://169.254.61.22/stream`（BMX60）、`daq.nd://192.168.1.10`。
   - 沒有硬體時，按 **模擬裝置** 先體驗全部功能。
3. 按 **開始擷取**。
4. 說明：選單 **說明 → 使用手冊**（中文／English），內含圖文與影片教學。

## 免安裝版

下載 `openDAQ-Studio-<版本>-win64.zip`，解壓縮到任意資料夾，執行 `opendaq_studio.exe` 即可。

## 切換語言

選單 **檢視 → Language / 語言**，重新啟動後生效（繁體中文或 English）。

## 解除安裝

Windows **設定 → 應用程式 → 已安裝的應用程式 → openDAQ Studio → 解除安裝**。
您的錄製檔不會被刪除。設定存在登錄檔 `HKCU\Software\openDAQ Studio`，使用者帳號檔在 `%APPDATA%\openDAQ Studio\openDAQ Studio\users.json`，解除安裝不會移除這些。

## 常見問題

| 狀況 | 處理方式 |
|---|---|
| 搜尋不到裝置 | 確認電腦與裝置在同一網段；若清單沒有列出，請直接輸入位址（例如 link-local 的 169.254.x.x 裝置） |
| 裝置網頁顯示 Streaming not possible | BMX60 一次只允許一個 openDAQ 串流，請關閉其他連線 |
| 防火牆擋住 | 允許 openDAQ Studio 的網路存取（私人網路） |
| 忘記登入密碼 | 關閉程式，刪除 `%APPDATA%\openDAQ Studio\openDAQ Studio\users.json`（會刪除所有使用者） |
| 資料有缺漏 | 使用有線網路與品質良好的網卡，錄製時避免大量操作畫面 |
