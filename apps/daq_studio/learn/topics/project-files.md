title: 專案檔
order: 160
source: src/ui/main_window.cpp#MainWindow::saveProjectFile | 把連線、通道設定、儀表板存成 JSON
source: src/ui/main_window.cpp#MainWindow::loadProjectFile | 讀回並重新連線
related: add-device, channel-table, plot
---
專案檔（`.daqproj`）是一個 JSON 文字檔，記住：

- 連線過的裝置位址，開啟專案時會重新連線。
- 每個通道的名稱、單位、縮放、警報上下限。
- 數學通道的公式。
- 儀表板分頁與每個面板的種類、位置。

## 提醒

- 專案檔不存資料，資料請用錄製功能。
- 裝置不在線上時，開啟專案會顯示連線失敗，其他設定仍會套用。
- 因為是文字檔，可以用版本控制軟體追蹤變更。
