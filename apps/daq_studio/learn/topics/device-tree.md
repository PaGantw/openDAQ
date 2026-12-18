title: 裝置、通道與訊號
order: 30
example: list_signals
param: connection | 連線字串 | daqref://device0
source: src/core/daq_session.cpp#list-signals | 讀取裝置底下的所有訊號
related: add-device, properties, acquisition
---
openDAQ 把所有東西排成一棵樹，每個節點都有唯一的 **Global ID**：

```
/openDAQDevice/Dev/RefDev0/IO/AI/RefCh0/Sig/AI0
                   裝置         通道       訊號
```

知道 Global ID 就能直接取得元件：`instance.findComponent(id)`。

## 取得訊號的兩種方式

- `device.getChannels()` 再 `channel.getSignals()`：適合有通道的裝置。
- `device.getSignalsRecursive()`：取得所有訊號。串流裝置可能沒有通道，用這個比較保險。

## 怎麼分辨量測訊號和時間軸

有 `getDomainSignal()` 的是量測訊號；沒有的通常就是時間軸本身。

## 取樣率

訊號沒有直接的「取樣率」欄位，要由時間軸算出來：

`取樣率 = 1 ÷ (tick 的秒數 × delta)`

例如 BMX60 的 tick 是 1/80000 秒，delta 是 2，所以是 40000 S/s。
