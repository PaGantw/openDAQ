title: 錄製到檔案
order: 65
example: record_csv
param: connection | 連線字串 | daqref://device0
param: signal | 訊號名稱 | AI0
param: seconds | 錄製秒數 | 2
param: file | 檔案名稱 | opendaq_recording.csv
source: src/core/recorder.cpp#Recorder::onSamples | 接收擷取到的資料
source: src/core/recorder.cpp#Recorder::writeSamples | 缺漏的位置留空
source: src/core/acquisition_engine.cpp#AcquisitionEngine::publish | 把資料同時送給畫面與錄製
related: acquisition, data-gaps, plot
---
錄製就是把 Reader 讀到的每一段資料依序寫進檔案。基本步驟：

1. 開檔，先寫欄位名稱。
2. 每次讀到資料，就把時間和數值寫進去。
3. 結束時關檔，並檢查寫入有沒有成功。

## 注意事項

- **時間要從 tick 換算**，不要用「第幾筆 × 取樣週期」。資料有缺漏時，後者算出的時間會全部往前移。
- **邊收邊寫**，不要全部留在記憶體。40 kS/s 的通道一分鐘就有 240 萬筆。
- **選對格式。** CSV 用什麼軟體都能開，但檔案大、寫得慢；長時間或高取樣率請用 TDMS 這類二進位格式。

## openDAQ Studio 的作法

擷取執行緒每讀到一段資料，就同時送給波形圖的緩衝區和錄製器。錄製的是**縮放和歸零之後**的數值，和畫面上看到的一樣。

資料有缺漏時，檔案裡對應的位置會**留空**（CSV 是空白欄位，TDMS 是 NaN），時間和其他通道都不會移位。錄製面板會顯示缺漏筆數。

錄好的檔案可以用「檔案 → 開啟錄製檔」重看。

## 錄製選項

- **格式**：CSV、TDMS、HDF5 可以同時勾選。
- **分段**：依時間或依大小，每到設定值就換一個新檔案（`_part001`、`_part002`…）。各通道在同一個時間點切開，不會掉資料。
- **剩餘空間下限**：硬碟剩餘空間低於設定值就自動停止，避免寫滿。
- **寫入測量資訊**：另存 `_info.json`，記錄設備、通道、縮放與歸零值；HDF5 檔案內也會附上。

## 範例執行後

檔案會存在範例的工作資料夾。在 openDAQ Studio 裡執行時，是系統的暫存資料夾；輸出會顯示完整路徑。
