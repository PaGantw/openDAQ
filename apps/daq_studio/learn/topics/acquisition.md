title: 擷取資料
order: 50
example: read_samples
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: seconds | 讀取秒數 | 2
source: src/core/acquisition_engine.cpp#create-reader | 建立 StreamReader
source: src/core/acquisition_engine.cpp#read-loop | 讀取迴圈
related: data-gaps, plot, numeric, channel-table
---
`StreamReader` 會把收到的封包接成連續的資料。每次讀取時，`count` 有兩個用途：

- 呼叫前：最多要讀幾筆。
- 呼叫後：實際讀到幾筆，可能是 0。

## 時間怎麼算

時間軸的單位是 **tick**，不是秒。乘上 `getTickResolution()` 才是秒：

`秒 = tick × 分子 ÷ 分母`

## openDAQ Studio 的作法

1. 每個通道建立一個 Reader，統一轉成 `double` 和 `int64`。
2. 用**另一條執行緒**讀取，畫面才不會卡住。
3. 資料放進環形緩衝區，波形圖和數值面板再從裡面拿。

## 容易踩到的問題

- **不要用「第幾個」來指定訊號。** 串流裝置通知訊號的順序不固定，BMX60 每次連線都可能不同。用名稱找才不會讀錯通道。
- **不要只看 `getAvailableCount()` 決定要不要讀。** 如果佇列最前面是「時間間斷」的通知，它會一直回傳 0，程式就卡住了。直接呼叫 `read` 才會把通知拿掉。
- 停止後再重新訂閱，有些串流裝置的時間會算錯。openDAQ Studio 在連線期間會保持訂閱來避免。
