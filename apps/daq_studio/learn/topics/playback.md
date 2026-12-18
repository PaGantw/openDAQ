title: 回放與游標統計
order: 150
source: src/ui/playback_page.cpp#PlaybackPage::rows | 算出游標之間的統計值
source: src/core/file_reader.cpp | 依副檔名讀 CSV、TDMS 或 HDF5
related: recording, plot, data-gaps
---
「檔案 → 開啟錄製檔」可以重看 openDAQ Studio 錄下來的 `.csv`、`.tdms`、`.h5` 檔。

## 操作

- 滑鼠滾輪縮放、拖曳平移。
- 左鍵點一下放游標 A，Shift＋左鍵放游標 B。
- 下方表格顯示兩個游標之間（沒放游標時是目前畫面）的最小、最大、平均、RMS、峰對峰，以及缺漏次數與時間。
- 「匯出區段 CSV」只存游標之間的資料。

## 缺漏

錄製檔裡缺漏的位置是空的（CSV 空白、TDMS 與 HDF5 是 NaN）。回放時這些位置會標成橘色，統計時會自動略過。
