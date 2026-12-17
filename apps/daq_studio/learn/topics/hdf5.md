title: HDF5 錄製檔與 MATLAB
order: 66
source: src/core/hdf5_io.cpp | 寫入與讀取的程式
related: recording, playback
---
HDF5（`.h5`）是科學資料常用的格式。一個檔案可以放很多通道，單位、取樣率等資訊一併存在裡面，MATLAB、Python、HDFView 都能直接開。

## 檔案結構

- `/channels/<通道名稱>/time`：時間，單位秒。
- `/channels/<通道名稱>/value`：數值；缺漏處是 NaN。
- 通道屬性：`name`、`unit`、`sample_rate`。
- 檔案屬性：`format`、`start_unix_time`，以及寫入測量資訊時的 `info_json`。

## MATLAB

```matlab
t = h5read('recording.h5', '/channels/CH3/time');
v = h5read('recording.h5', '/channels/CH3/value');
plot(t, v)
```

## Python

```python
import h5py
with h5py.File("recording.h5") as f:
    g = f["channels"]["CH3"]
    t, v = g["time"][:], g["value"][:]
```

HDF5 檔案比 CSV 大一些，因為每個通道都另外存一份時間。
