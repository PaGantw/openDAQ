title: 警報上下限
order: 120
example: channel_scaling
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: scaleA | 縮放 a | 1
param: scaleB | 偏移 b | 0
param: lowLimit | 下限 | -8
param: highLimit | 上限 | 8
source: src/core/alarm_monitor.cpp#AlarmMonitor::onSamples | 逐點比對上下限，產生事件
source: src/core/alarm_monitor.cpp#AlarmMonitor::activeCount | 目前超出範圍的通道數
related: channel-table, acquisition
---
警報就是持續比對每一筆資料有沒有超出上下限。超出時記一筆事件，回到範圍內時再記一筆「恢復正常」。

## 在 openDAQ Studio 裡

1. 在通道表勾選通道的警報，填下限與上限。
2. 超出範圍時，狀態列會出現紅色的警報訊息，警報分頁會多一列紀錄。
3. 事件裡的數值是超出期間的**最大偏離值**，不是剛超出那一筆。

## 寫自己的程式時

- 判斷要用**縮放之後**的數值，才和畫面一致。
- 只在狀態改變時記錄，否則一秒鐘會有幾萬筆事件。
- 比對放在讀取迴圈之外的執行緒做，以免拖慢讀取。
