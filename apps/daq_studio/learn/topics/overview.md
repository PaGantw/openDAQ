title: openDAQ 程式的基本架構
order: 10
example: read_samples
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: seconds | 讀取秒數 | 2
source: src/core/acquisition_engine.cpp#create-reader | 建立讀取器
related: add-device, device-tree, acquisition, develop-module
---
幾乎每個 openDAQ 程式都是這四步：

1. **建立 Instance**：載入模組，也就是各種裝置的驅動。
2. **加入裝置**：用連線字串指定，例如 `daqref://device0` 或 `daq.lt://192.168.1.10/stream`。
3. **找到訊號**：裝置底下有通道，通道底下有訊號；有些串流裝置沒有通道，訊號直接在裝置底下。
4. **用 Reader 讀資料**：Reader 負責接收封包，並轉成你要的資料型別。

## 重要名詞

| 名詞 | 意思 |
|---|---|
| Instance | openDAQ 的起點，管理所有裝置和功能方塊 |
| Device | 一台量測設備，可以是模擬的或網路上的 |
| Channel | 裝置上的一個量測通道，有自己的設定 |
| Signal | 一串數值，以及它的資料型別與單位 |
| Domain signal | 數值對應的時間軸 |
| Reader | 從訊號讀出數值和時間的工具 |

## 在 openDAQ Studio 裡怎麼學

- 在任何地方按**右鍵 → 說明**，會看到那個功能的寫法與範例。
- 按工具列的**說明模式**，再點一下想了解的地方。
- 「範例」頁的參數可以改，程式碼會跟著變，按**執行**就能看到結果。
