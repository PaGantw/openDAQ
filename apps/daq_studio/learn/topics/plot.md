title: 波形圖
order: 70
example: plot_envelope
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: columns | 畫面寬度（欄） | 24
param: samplesPerColumn | 每欄幾筆資料 | 10
source: src/core/sample_buffer.cpp#envelope | 每欄取最小值和最大值
source: src/ui/yt_plot_widget.cpp#draw-signal | 畫出波形
related: acquisition, numeric, data-gaps
---
40 kS/s 的訊號看 10 秒就有 40 萬筆，但畫面只有約 1000 個畫素寬，全部畫出來又慢又沒有意義。

## 縮減資料的方法

把時間範圍切成和畫素一樣多的欄，每欄只留**最小值和最大值**，再畫一條垂直線。這樣速度快，尖峰也不會消失。

直接每隔幾筆取一筆雖然更簡單，但很短的突波會看不到。

## 操作方式

- 左鍵：放游標 A；Shift＋左鍵：放游標 B。
- 滾輪：即時模式改時間範圍，暫停後縮放。
- 暫停後按住左鍵拖曳：平移。
