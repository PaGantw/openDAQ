title: PDF 報表
order: 140
source: src/core/report_writer.cpp | 報表的排版與繪製
related: recording, alarms, test-sequence
---
「檔案 → 產生 PDF 報表」會把目前分頁的畫面、錄製檔的統計表、警報紀錄和最近一次測試程序的結果整理成一份 A4 的 PDF。

## 內容

- 標題、日期、操作人員、備註。
- 目前分頁的畫面（回放分頁是波形圖）。
- 回放分頁的統計表：最小、最大、平均、RMS、峰對峰、點數，以及缺漏次數與時間（可在「檢視 → 顯示選項」關閉）。
- 警報事件與測試程序的每一步結果。

## 寫自己的程式時

Qt 的 `QPdfWriter` 加 `QPainter` 就能畫 PDF，和畫面上的繪圖程式碼一樣。要換頁時呼叫 `newPage()`。
