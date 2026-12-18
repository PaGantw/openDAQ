title: 頻譜（FFT）面板
order: 71
source: src/core/dsp.cpp#Expression::parse | 公式與濾波都在同一個檔案
related: plot, math-channels, acquisition
---
頻譜面板把通道最近的一段資料用 FFT 換成頻率圖，橫軸是頻率，縱軸是各頻率的振幅。

## 設定

- **視窗大小**（點數）：越大頻率解析度越好，但更新較慢。openDAQ Studio 會取不超過可用資料量的最大 2 的次方。
- **視窗函數**：矩形、Hann、Hamming、Blackman、Flat-top。想看清楚尖峰的大小用 Flat-top，想分開相近的頻率用 Hann。
- **去除平均值**：避免 0 Hz 的直流成分蓋過其他頻率。

## 觀察重點

- 最高只能看到取樣率的一半（奈奎斯特頻率）。
- 頻率解析度 = 取樣率 ÷ 點數。
- 40 kS/s、4096 點時，每格約 9.8 Hz。
