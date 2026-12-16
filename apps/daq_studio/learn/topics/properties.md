title: 裝置與通道的設定（Property）
order: 40
example: device_properties
param: connection | 連線字串 | daqref://device0
param: propertyName | 設定名稱 | Amplitude
param: newValue | 新的值 | 3.5
source: src/core/daq_session.cpp#set-property | 修改設定
related: device-tree, channel-table, develop-module
---
openDAQ 用 **property** 表示設定。每個裝置、通道和功能方塊都可以有自己的 property，名稱和內容由裝置廠商決定。

- `getVisibleProperties()`：列出目前可以使用的設定。
- `getPropertyValue("名稱")`：讀取。
- `setPropertyValue("名稱", 值)`：修改，會立即生效。

每個 property 還有單位、上下限、說明和選項清單，所以程式可以自動產生設定畫面。左邊的「屬性」面板就是這樣做的，可以直接在上面改值。

範例會修改**第一個通道**的設定，結束前再改回原本的值。

## 感測器類型、量程和校正

openDAQ **沒有規定**這些設定的標準名稱，要看裝置提供哪些 property。`daq.lt://` 串流只傳資料，不提供設定，所以 BMX60 的量測設定要在它的網頁上改。

## 選單型的設定

如果 `getSelectionValues()` 有內容，property 的值是**選項的編號**（從 0 開始），不是文字。
