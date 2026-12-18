/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */


#include "core/hdf5_io.h"
#include <QObject>

#include <QFileInfo>

#ifdef DAQ_STUDIO_HAS_HDF5
#include <hdf5.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>
#endif

namespace daq_studio
{

#ifdef DAQ_STUDIO_HAS_HDF5

namespace
{
constexpr hsize_t kChunk = 16384;

bool setStringAttr(hid_t obj, const char* name, const QString& text)
{
    const QByteArray utf8 = text.toUtf8();
    const hid_t type = H5Tcopy(H5T_C_S1);
    H5Tset_size(type, std::max<size_t>(1, static_cast<size_t>(utf8.size())));
    H5Tset_cset(type, H5T_CSET_UTF8);
    H5Tset_strpad(type, H5T_STR_NULLPAD);
    const hid_t space = H5Screate(H5S_SCALAR);
    const hid_t attr = H5Acreate2(obj, name, type, space, H5P_DEFAULT, H5P_DEFAULT);
    bool ok = attr >= 0 && H5Awrite(attr, type, utf8.isEmpty() ? " " : utf8.constData()) >= 0;
    if (attr >= 0)
        H5Aclose(attr);
    H5Sclose(space);
    H5Tclose(type);
    return ok;
}

bool setDoubleAttr(hid_t obj, const char* name, double value)
{
    const hid_t space = H5Screate(H5S_SCALAR);
    const hid_t attr = H5Acreate2(obj, name, H5T_NATIVE_DOUBLE, space, H5P_DEFAULT, H5P_DEFAULT);
    bool ok = attr >= 0 && H5Awrite(attr, H5T_NATIVE_DOUBLE, &value) >= 0;
    if (attr >= 0)
        H5Aclose(attr);
    H5Sclose(space);
    return ok;
}

QString getStringAttr(hid_t obj, const char* name)
{
    if (H5Aexists(obj, name) <= 0)
        return {};
    const hid_t attr = H5Aopen(obj, name, H5P_DEFAULT);
    if (attr < 0)
        return {};
    const hid_t type = H5Aget_type(attr);
    QString result;
    if (H5Tis_variable_str(type) > 0)
    {
        char* s = nullptr;
        const hid_t mem = H5Tcopy(H5T_C_S1);
        H5Tset_size(mem, H5T_VARIABLE);
        H5Tset_cset(mem, H5Tget_cset(type));
        if (H5Aread(attr, mem, &s) >= 0 && s)
        {
            result = QString::fromUtf8(s);
            H5free_memory(s);
        }
        H5Tclose(mem);
    }
    else
    {
        const size_t size = H5Tget_size(type);
        QByteArray buf(static_cast<int>(size), '\0');
        const hid_t mem = H5Tcopy(H5T_C_S1);
        H5Tset_size(mem, size);
        H5Tset_cset(mem, H5Tget_cset(type));
        H5Tset_strpad(mem, H5T_STR_NULLPAD);
        if (H5Aread(attr, mem, buf.data()) >= 0)
            result = QString::fromUtf8(buf.constData(), static_cast<int>(strnlen(buf.constData(), size))).trimmed();
        H5Tclose(mem);
    }
    H5Tclose(type);
    H5Aclose(attr);
    return result;
}

double getDoubleAttr(hid_t obj, const char* name, double fallback)
{
    if (H5Aexists(obj, name) <= 0)
        return fallback;
    const hid_t attr = H5Aopen(obj, name, H5P_DEFAULT);
    if (attr < 0)
        return fallback;
    double v = fallback;
    if (H5Aread(attr, H5T_NATIVE_DOUBLE, &v) < 0)
        v = fallback;
    H5Aclose(attr);
    return v;
}

hid_t createExtendable(hid_t group, const char* name)
{
    const hsize_t dims = 0, maxDims = H5S_UNLIMITED, chunk = kChunk;
    const hid_t space = H5Screate_simple(1, &dims, &maxDims);
    const hid_t props = H5Pcreate(H5P_DATASET_CREATE);
    H5Pset_chunk(props, 1, &chunk);
    const hid_t ds = H5Dcreate2(group, name, H5T_IEEE_F64LE, space, H5P_DEFAULT, props, H5P_DEFAULT);
    H5Pclose(props);
    H5Sclose(space);
    return ds;
}

bool appendTo(hid_t ds, hsize_t& count, const double* data, size_t n)
{
    if (n == 0)
        return true;
    const hsize_t newSize = count + n;
    if (H5Dset_extent(ds, &newSize) < 0)
        return false;
    const hid_t fileSpace = H5Dget_space(ds);
    const hsize_t start = count, len = n;
    H5Sselect_hyperslab(fileSpace, H5S_SELECT_SET, &start, nullptr, &len, nullptr);
    const hid_t memSpace = H5Screate_simple(1, &len, nullptr);
    const bool ok = H5Dwrite(ds, H5T_NATIVE_DOUBLE, memSpace, fileSpace, H5P_DEFAULT, data) >= 0;
    H5Sclose(memSpace);
    H5Sclose(fileSpace);
    if (ok)
        count = newSize;
    return ok;
}

class Hdf5Writer : public RecordWriter
{
public:
    ~Hdf5Writer() override { close(); }

    QString open(const QString& path, const std::vector<RecordChannelInfo>& channels, double startUnixTime) override
    {
        H5Eset_auto2(H5E_DEFAULT, nullptr, nullptr);  // errors are reported through return values
        const QString full = path + QStringLiteral(".h5");
        file_ = H5Fcreate(full.toUtf8().constData(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT);
        if (file_ < 0)
            return QObject::tr("無法建立 HDF5 檔案：%1").arg(full);
        files_ << full;
        bool ok = setStringAttr(file_, "format", QStringLiteral("daq-studio-recording")) && setDoubleAttr(file_, "start_unix_time", startUnixTime);
        if (!info_.isEmpty())
            ok = setStringAttr(file_, "info_json", info_) && ok;
        // remember the order of creation so channels come back in the order they were recorded
        const hid_t gcpl = H5Pcreate(H5P_GROUP_CREATE);
        H5Pset_link_creation_order(gcpl, H5P_CRT_ORDER_TRACKED | H5P_CRT_ORDER_INDEXED);
        const hid_t root = H5Gcreate2(file_, "/channels", H5P_DEFAULT, gcpl, H5P_DEFAULT);
        H5Pclose(gcpl);
        std::set<QString> used;
        for (const auto& c : channels)
        {
            QString name = c.name.isEmpty() ? QStringLiteral("channel") : c.name;
            name.replace(QLatin1Char('/'), QLatin1Char('_'));
            QString unique = name;
            for (int i = 2; used.count(unique); ++i)
                unique = QStringLiteral("%1_%2").arg(name).arg(i);
            used.insert(unique);
            const hid_t g = H5Gcreate2(root, unique.toUtf8().constData(), H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
            if (g < 0)
            {
                ok = false;
                break;
            }
            ok = setStringAttr(g, "name", c.name) && setStringAttr(g, "unit", c.unit) && setDoubleAttr(g, "sample_rate", c.sampleRate) && ok;
            time_.push_back(createExtendable(g, "time"));
            value_.push_back(createExtendable(g, "value"));
            counts_.push_back(0);
            H5Gclose(g);
        }
        H5Gclose(root);
        if (!ok || std::any_of(time_.begin(), time_.end(), [](hid_t h) { return h < 0; }))
        {
            close();
            return QObject::tr("無法寫入 HDF5 檔案：%1").arg(full);
        }
        return {};
    }

    void append(int channel, const double* t, const double* v, size_t n) override
    {
        if (file_ < 0 || channel < 0 || static_cast<size_t>(channel) >= time_.size() || failed_)
            return;
        hsize_t c = counts_[static_cast<size_t>(channel)];
        const hsize_t before = c;
        hsize_t c2 = c;
        if (!appendTo(time_[static_cast<size_t>(channel)], c, t, n) || !appendTo(value_[static_cast<size_t>(channel)], c2, v, n))
            failed_ = true;
        counts_[static_cast<size_t>(channel)] = c;
        bytes_ += static_cast<qint64>((c - before) * 16);
    }

    void close() override
    {
        for (auto h : time_)
            if (h >= 0)
                H5Dclose(h);
        for (auto h : value_)
            if (h >= 0)
                H5Dclose(h);
        time_.clear();
        value_.clear();
        if (file_ >= 0)
        {
            if (H5Fclose(file_) < 0)
                failed_ = true;
            file_ = -1;
        }
    }

    void setInfo(const QString& json) override { info_ = json; }
    QStringList files() const override { return files_; }
    qint64 bytesWritten() const override { return bytes_; }
    bool failed() const override { return failed_; }

private:
    QString info_;
    hid_t file_ = -1;
    std::vector<hid_t> time_, value_;
    std::vector<hsize_t> counts_;
    QStringList files_;
    qint64 bytes_ = 0;
    bool failed_ = false;
};

bool readDataset(hid_t group, const char* name, std::vector<double>& out)
{
    const hid_t ds = H5Dopen2(group, name, H5P_DEFAULT);
    if (ds < 0)
        return false;
    const hid_t space = H5Dget_space(ds);
    hsize_t n = 0;
    H5Sget_simple_extent_dims(space, &n, nullptr);
    out.resize(n);
    const bool ok = n == 0 || H5Dread(ds, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT, out.data()) >= 0;
    H5Sclose(space);
    H5Dclose(ds);
    return ok;
}
}  // namespace

bool hdf5Supported()
{
    return true;
}

std::unique_ptr<RecordWriter> makeHdf5Writer()
{
    return std::make_unique<Hdf5Writer>();
}

QString readHdf5Recording(const QString& path, std::vector<LoadedChannel>& channels)
{
    channels.clear();
    H5Eset_auto2(H5E_DEFAULT, nullptr, nullptr);
    const hid_t file = H5Fopen(path.toUtf8().constData(), H5F_ACC_RDONLY, H5P_DEFAULT);
    if (file < 0)
        return QObject::tr("無法開啟 HDF5 檔案：%1").arg(path);
    const hid_t root = H5Gopen2(file, "/channels", H5P_DEFAULT);
    if (root < 0)
    {
        H5Fclose(file);
        return QObject::tr("不是 openDAQ Studio 的 HDF5 錄製檔（找不到 /channels）");
    }
    H5G_info_t info;
    H5Gget_info(root, &info);
    for (hsize_t i = 0; i < info.nlinks; ++i)
    {
        char name[512];
        if (H5Lget_name_by_idx(root, ".", H5_INDEX_CRT_ORDER, H5_ITER_INC, i, name, sizeof(name), H5P_DEFAULT) < 0 &&
            H5Lget_name_by_idx(root, ".", H5_INDEX_NAME, H5_ITER_INC, i, name, sizeof(name), H5P_DEFAULT) < 0)
            continue;
        const hid_t g = H5Gopen2(root, name, H5P_DEFAULT);
        if (g < 0)
            continue;
        LoadedChannel c;
        c.name = getStringAttr(g, "name");
        if (c.name.isEmpty())
            c.name = QString::fromUtf8(name);
        c.unit = getStringAttr(g, "unit");
        c.sampleRate = getDoubleAttr(g, "sample_rate", 0.0);
        const bool ok = readDataset(g, "time", c.t) && readDataset(g, "value", c.v) && c.t.size() == c.v.size();
        H5Gclose(g);
        if (!ok)
            continue;
        // NaN marks a missing sample
        size_t kept = 0;
        for (size_t k = 0; k < c.v.size(); ++k)
        {
            if (!std::isfinite(c.v[k]))
                continue;
            c.t[kept] = c.t[k];
            c.v[kept] = c.v[k];
            ++kept;
        }
        c.t.resize(kept);
        c.v.resize(kept);
        channels.push_back(std::move(c));
    }
    H5Gclose(root);
    H5Fclose(file);
    if (channels.empty())
        return QObject::tr("HDF5 檔案裡沒有通道資料");
    return {};
}

#else  // no HDF5 in this build

bool hdf5Supported()
{
    return false;
}

std::unique_ptr<RecordWriter> makeHdf5Writer()
{
    return nullptr;
}

QString readHdf5Recording(const QString&, std::vector<LoadedChannel>&)
{
    return QObject::tr("這個版本不支援 HDF5（建置時未啟用 DAQ_STUDIO_ENABLE_HDF5）");
}

#endif

}  // namespace daq_studio
