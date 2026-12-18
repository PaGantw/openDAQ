# openDAQ 範例：%1

由 openDAQ Studio 的「說明」匯出。

## C++

需要 openDAQ SDK、CMake 3.24 以上和支援 C++17 的編譯器。

```
cmake -B build "-DCMAKE_PREFIX_PATH=<openDAQ SDK 的安裝資料夾>"
cmake --build build --config Release
```

執行前，把環境變數 `OPENDAQ_MODULES_PATH` 設成放有 `*.module.dll`（Linux 為 `*.module.so`）的資料夾。

## Python

```
pip install opendaq
python main.py
```
