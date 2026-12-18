title: 新增裝置與連線
order: 20
example: connect_device
param: connection | 連線字串 | daqref://device0
source: src/core/daq_session.cpp#discover | 搜尋裝置
source: src/core/daq_session.cpp#add-device | 連線並等待訊號
related: device-tree, troubleshooting, acquisition
---
`instance.addDevice("連線字串")` 會依照字串開頭（`://` 前面）選擇要用哪個模組連線。

| 開頭 | 用途 |
|---|---|
| `daqref://` | 模擬裝置，沒有硬體也能測試 |
| `daq.nd://` | openDAQ 原生協定，可以讀取資料也可以修改設定 |
| `daq.lt://` | WebSocket 串流，只有資料，例如 HBK BMX60 |

`instance.getAvailableDevices()` 會搜尋區域網路上的裝置，需要幾秒鐘。

## 注意事項

- `daq.lt://` 沒有寫 port 時，openDAQ 預設用 7414。BMX60 用的是 80，所以要寫成 `daq.lt://<IP>:80/stream`。openDAQ Studio 會自動判斷。
- 串流裝置連線成功後，**訊號可能要過一下才會出現**，不要馬上讀取訊號清單。
- BMX60 同時只接受一個串流連線。openDAQ Studio 連著時，其他程式會讀不到訊號。
- 連線失敗時 C++ 會丟出 `daq::DaqException`，記得用 `try` / `catch` 處理。
