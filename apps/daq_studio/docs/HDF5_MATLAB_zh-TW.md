# HDF5 錄製檔與 MATLAB／Python 讀取

在「錄製」面板勾選 **HDF5**，錄製完會產生 `.h5` 檔。openDAQ Studio 的「檔案 → 開啟錄製檔」也能直接打開。

## 檔案結構

| 位置 | 內容 |
| --- | --- |
| `/channels/<通道名稱>/time` | 時間（秒，從錄製開始算） |
| `/channels/<通道名稱>/value` | 數值；資料缺漏的地方是 NaN |
| 通道屬性 | `name`、`unit`、`sample_rate` |
| 檔案屬性 | `format`、`start_unix_time` |

## MATLAB

```matlab
f = 'recording_20261217_101500.h5';
info = h5info(f, '/channels');
for i = 1:numel(info.Groups)
    g = info.Groups(i).Name;
    t = h5read(f, [g '/time']);
    v = h5read(f, [g '/value']);
    unit = h5readatt(f, g, 'unit');
    plot(t, v); hold on; ylabel(unit);
end
```

## Python

```python
import h5py
with h5py.File("recording.h5") as f:
    for name, g in f["channels"].items():
        t, v = g["time"][:], g["value"][:]
        print(name, g.attrs["unit"], g.attrs["sample_rate"], len(v))
```

## 建置

- 系統已安裝 HDF5（Linux: `libhdf5-dev`，或 vcpkg `hdf5`）時會直接使用。
- 找不到時，CMake 會自動下載並以靜態方式編譯 HDF5（約多 2～4 分鐘，不需額外安裝任何東西）。
- 不想要 HDF5：加上 `-DDAQ_STUDIO_ENABLE_HDF5=OFF`，錄製面板的 HDF5 選項會變成灰色。
