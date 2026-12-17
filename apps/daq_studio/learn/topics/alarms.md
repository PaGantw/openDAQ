title: 上下限警報
order: 66
source: src/core/alarm_monitor.cpp#AlarmMonitor::onSamples | 逐筆檢查上下限
source: src/core/acquisition_engine.cpp#AcquisitionEngine::publish | 把資料送給警報檢查
related: channel-table, acquisition, test-sequence
---
openDAQ 只負責把資料送到程式，上下限由應用程式自己檢查。

## 怎麼使用

1. 在「通道表」填入下限和上限。
2. 勾選「檢查上下限」。
3. 超過範圍時，警報面板會多一筆紀錄，狀態列會顯示是哪個通道；回到範圍內時再記一筆「已恢復正常」。

上限必須大於下限才會檢查。

## 寫程式時要注意

- **檢查每一筆資料**，不要只看畫面上的最新值。40 kS/s 的通道，畫面每次更新之間就有上千筆資料。
- **只在狀態改變時記錄**，否則超限期間每一筆都會變成一個警報。
- **不要在擷取執行緒更新畫面。** 檢查可以在背景做，畫面每秒更新幾次就夠了。

比較的是**縮放和歸零之後**的數值，和畫面上看到的一樣。
