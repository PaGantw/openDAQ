title: 數學通道與濾波器
order: 110
example: block_statistics
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: blockSize | 每幾筆算一個值 | 100
source: src/core/dsp.cpp#Expression::parse | 把公式文字轉成可計算的運算式
source: src/core/dsp.cpp#Filter::process | 濾波器逐點計算
source: src/core/math_engine.cpp#MathEngine::onSamples | 把輸入通道的資料算成新通道
related: acquisition, plot, channel-table
---
數學通道是用其他通道算出來的新通道，例如 `a*2+b`，或對訊號做低通、高通、帶通、移動平均、積分、微分。算出來的通道和一般通道一樣：可以畫圖、錄製、設警報。

## 在 openDAQ Studio 裡

「分析 → 新增數學通道」，選輸入通道（依序對應變數 a、b、c…），輸入公式，再選要不要加濾波器。

- 公式支援加減乘除、次方、`sin`、`cos`、`sqrt`、`abs`、`log`、`exp` 等。
- 濾波器是 Butterworth，截止頻率必須低於取樣率的一半。
- 輸入通道的取樣率不同時，會以較慢的那個為準。

## 在自己的程式裡

openDAQ 有現成的函式區塊（Function Block）可以做統計、濾波等運算，把輸入訊號接上去就會得到新的輸出訊號。範例展示了怎麼讀區塊的輸出。openDAQ Studio 自己的數學通道是在讀到資料之後才計算，所以不需要裝置支援。
