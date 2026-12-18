title: 縮放、歸零與上下限
order: 90
example: channel_scaling
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: scaleA | 縮放 a | 2
param: scaleB | 偏移 b | 0
param: lowLimit | 下限 | -8
param: highLimit | 上限 | 8
source: src/core/channel.h#scaling | 換算公式
source: src/ui/channel_table_widget.cpp#tare | 歸零
related: properties, numeric, acquisition
---
通道表的設定只在 openDAQ Studio 裡計算，**不會改變裝置本身**：

`顯示值 = a × 原始值 + b − 歸零值`

## 由兩點求出 a 和 b

已知原始值 x1、x2 對應的實際值是 y1、y2：

- `a = (y2 − y1) ÷ (x2 − x1)`
- `b = y1 − a × x1`

例如 0 V 是 0 Nm、10 V 是 500 Nm，則 a = 50、b = 0。

## 歸零

取最近 0.5 秒的平均值當作零點，這樣比只拿一筆資料穩定。

## 儲存

名稱、單位、縮放和上下限會自動保存，下次連同一台裝置時會套用。歸零值不會保存，因為每次量測的零點都不同。
