title: 功能方塊（Function block）
order: 100
example: function_block
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: blockSize | 每幾筆算一個值 | 100
related: numeric, develop-module, device-tree
---
功能方塊是可以重複使用的訊號處理元件：輸入訊號，計算後輸出新的訊號。輸出可以再接到下一個功能方塊。

1. `instance.addFunctionBlock("類型 ID")` 建立。
2. 用 property 設定參數。
3. 把訊號接到 `getInputPorts()[0]`。
4. 從 `getSignals()[0]` 讀取結果。

openDAQ 附的參考功能方塊有 Statistics（平均、RMS）、Scaling（縮放）、FFT、Trigger 等。官方說明這些是示範用途，正式產品建議自己實作。
