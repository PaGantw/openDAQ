title: 自動化測試程序
order: 130
source: src/core/test_sequence.cpp#SequenceRunner::tick | 每 50 毫秒檢查目前的步驟
source: src/core/test_sequence.cpp#SequenceStep::fromJson | 步驟存成 JSON 檔
related: recording, alarms, channel-table
---
測試程序是一串依序執行的步驟，用來做重複的檢測，例如「等 5 秒、檢查壓力在範圍內、錄 10 秒」。

## 步驟種類

| 步驟 | 作用 |
| --- | --- |
| 等待 | 等指定秒數 |
| 檢查範圍 | 指定秒數內，通道的每一筆資料都要在上下限之內 |
| 檢查平均值 | 指定秒數內，平均值要在上下限之內 |
| 錄製 | 錄製指定秒數，用錄製面板目前的設定 |

## 在 openDAQ Studio 裡

「測試程序」分頁可以新增、刪除、上移步驟，也能存成 `.daqseq` 檔再載入。按「執行」後，每一步會顯示通過或失敗與量到的數值。結果會一併寫進 PDF 報表。

檢查步驟需要先開始擷取。
