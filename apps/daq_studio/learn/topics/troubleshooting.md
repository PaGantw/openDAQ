title: 訊息紀錄與連線除錯
order: 120
example: connect_device
param: connection | 連線字串 | daqref://device0
source: src/core/daq_session.cpp#add-device | 連線錯誤的處理
related: add-device, data-gaps, develop-module
---
連線有問題時，依序檢查：

1. **模組有沒有載入？** 訊息紀錄開頭會列出模組和支援的連線字串。
2. **網路通不通？** 先用 `ping` 測試裝置的 IP。
3. **port 對不對？** BMX60 用 80，不是 7414。
4. **有沒有其他程式連著？** BMX60 同時只接受一個串流連線。
5. **有連上但沒有訊號？** 關掉其他 openDAQ Studio 視窗再試一次。

## 除錯模式

`daq_studio --diagnose <連線字串>` 會列出模組、搜尋裝置、連線並讀取 4 秒資料，還會檢查缺漏。詳細紀錄寫在暫存資料夾的 `daq_studio_diagnose.log`。
