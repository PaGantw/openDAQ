title: 數值顯示
order: 80
example: block_statistics
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: blockSize | 每段幾筆 | 1000
param: blocks | 要算幾段 | 3
source: src/core/sample_buffer.cpp#statistics | 計算統計值
source: src/ui/panels.cpp#numeric-refresh | 更新畫面
related: plot, channel-table, function-block
---
數值面板顯示最新一筆資料，下方是最近 1 秒的最小、最大和平均值。

- **RMS**（均方根）：把每筆平方、取平均、再開根號，常用來看交流訊號的大小。±5 V 的正弦波，RMS 約是 3.54 V。
- 畫面每秒更新約 10 次就夠，再快人眼也看不清楚，只會浪費 CPU。

也可以用 openDAQ 的 Statistics 功能方塊計算，請看「功能方塊」。
