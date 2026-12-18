title: 開發自己的模組
order: 110
source: examples/modules/empty_module/modules/empty_module/src/empty_module_impl.cpp | 最小的模組
source: examples/modules/empty_module/modules/empty_module/src/module_dll.cpp | 模組的進入點
source: examples/modules/ref_device_module/src/ref_channel_impl.cpp#RefChannelImpl::collectSamples | 模擬裝置怎麼送出資料
related: overview, function-block, properties
---
想讓自己的硬體支援 openDAQ，就要寫一個**模組**（`*.module.dll` 或 `*.module.so`）。Instance 啟動時會載入模組資料夾裡的所有模組。

## 模組可以提供

- **裝置**：連線到你的硬體，把資料變成 openDAQ 訊號。
- **功能方塊**：自己的演算法。
- **伺服器**：讓別人連到你的裝置。

## 建議的順序

1. 複製 `examples/modules/empty_module`，確定能編譯並被載入。
2. 參考 `examples/modules/ref_device_module`，它就是 `daqref://` 模擬裝置的原始碼。
3. 實作 `onGetAvailableDevices` 和 `onCreateDevice`。
4. 在通道建立訊號和 property，再用 `sendPacket` 送出資料。
5. 把編譯好的模組放到 openDAQ Studio 的資料夾，重新啟動，就能在「新增裝置」看到它。

## 確認模組有沒有載入

訊息紀錄會列出已載入的模組，也可以執行：

`daq_studio --diagnose 你的連線字串`
