title: 檢查資料缺漏
order: 60
example: detect_gaps
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: seconds | 檢查秒數 | 3
source: src/core/acquisition_engine.cpp#find-gaps | 找出缺漏
related: acquisition, plot, troubleshooting
---
等間隔取樣的訊號，相鄰兩筆的 tick 差應該永遠等於 `delta`。如果變大，就表示中間少了資料：

`少了幾筆 = (tick 差 ÷ delta) − 1`

## 在 openDAQ Studio 裡看到的

- 狀態列顯示缺漏次數和筆數。
- 通道表的「缺漏」欄顯示各通道的情況。
- 波形圖在缺漏的位置留空並畫上標記，不會把前後兩點連起來。

## 缺漏從哪裡來

- 裝置本身來不及送出，並在時間軸上回報跳過的部分。
- 電腦端讀得太慢，裝置的緩衝區滿了。

要分辨是哪一種，可以同時看電腦的負載，或換另一台電腦測試。
