#include "core/file_reader.h"
#include "core/hdf5_io.h"

#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>

namespace daq_studio
{

namespace
{

// Splits one CSV line (RFC 4180 quotes, comma separated).
QStringList splitCsv(const QString& line)
{
    QStringList fields;
    QString current;
    bool quoted = false;
    for (int i = 0; i < line.size(); ++i)
    {
        const QChar c = line[i];
        if (quoted)
        {
            if (c == QLatin1Char('"'))
            {
                if (i + 1 < line.size() && line[i + 1] == QLatin1Char('"'))
                {
                    current += QLatin1Char('"');
                    ++i;
                }
                else
                    quoted = false;
            }
            else
                current += c;
        }
        else if (c == QLatin1Char('"'))
            quoted = true;
        else if (c == QLatin1Char(','))
        {
            fields << current;
            current.clear();
        }
        else
            current += c;
    }
    fields << current;
    return fields;
}

}  // namespace

QString readRecording(const QString& path, std::vector<LoadedChannel>& channels)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == QLatin1String("csv"))
        return readCsvRecording(path, channels);
    if (suffix == QLatin1String("tdms"))
        return readTdmsRecording(path, channels);
    if (suffix == QLatin1String("h5") || suffix == QLatin1String("hdf5"))
        return readHdf5Recording(path, channels);
    return QStringLiteral("不支援的檔案格式：%1（支援 .csv、.tdms、.h5）").arg(suffix);
}

QString readCsvRecording(const QString& path, std::vector<LoadedChannel>& channels)
{
    channels.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QStringLiteral("無法開啟檔案：%1").arg(path);

    double rate = 0.0;
    bool haveHeader = false;
    int columns = 0;
    while (!file.atEnd())
    {
        const QByteArray raw = file.readLine();
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.isEmpty())
            continue;
        if (line.startsWith(QLatin1Char('#')))
        {
            const auto parts = line.mid(1).split(QLatin1Char(','));
            if (parts.size() >= 2 && parts[0].trimmed().startsWith(QLatin1String("sample rate")))
                rate = parts[1].trimmed().toDouble();
            continue;
        }
        const QStringList fields = splitCsv(line);
        if (!haveHeader)
        {
            // header: first column is time, the others are "name [unit]"
            haveHeader = true;
            columns = static_cast<int>(fields.size());
            if (columns < 2)
                return QStringLiteral("CSV 檔至少需要時間欄與一個資料欄");
            for (int c = 1; c < columns; ++c)
            {
                LoadedChannel ch;
                QString name = fields[c].trimmed();
                if (name.endsWith(QLatin1Char(']')))
                {
                    const int open = name.lastIndexOf(QLatin1String(" ["));
                    if (open > 0)
                    {
                        ch.unit = name.mid(open + 2, name.size() - open - 3);
                        name = name.left(open);
                    }
                }
                ch.name = name;
                ch.sampleRate = rate;
                channels.push_back(std::move(ch));
            }
            continue;
        }
        if (fields.size() < columns)
            continue;
        bool ok = false;
        const double t = fields[0].toDouble(&ok);
        if (!ok)
            continue;
        for (int c = 1; c < columns; ++c)
        {
            auto& ch = channels[static_cast<size_t>(c - 1)];
            const double v = fields[c].toDouble(&ok);
            if (!ok || !std::isfinite(v))
                continue;  // empty field: this sample is missing
            ch.t.push_back(t);
            ch.v.push_back(v);
        }
    }
    if (!haveHeader || std::all_of(channels.begin(), channels.end(), [](const LoadedChannel& ch) { return ch.t.empty(); }))
        return QStringLiteral("檔案內沒有資料");
    if (rate <= 0.0 && channels[0].t.size() > 1)
    {
        const double dt = (channels[0].t.back() - channels[0].t.front()) / static_cast<double>(channels[0].t.size() - 1);
        for (auto& ch : channels)
            ch.sampleRate = dt > 0.0 ? 1.0 / dt : 0.0;
    }
    return {};
}

// ------------------------------------------------------------------ TDMS

namespace
{

struct Cursor
{
    const uint8_t* p;
    const uint8_t* end;
    bool ok = true;
    template <typename T>
    T get()
    {
        T v{};
        if (static_cast<size_t>(end - p) < sizeof(T))
        {
            ok = false;
            return v;
        }
        std::memcpy(&v, p, sizeof(T));
        p += sizeof(T);
        return v;
    }
    QString str()
    {
        const uint32_t n = get<uint32_t>();
        if (!ok || static_cast<size_t>(end - p) < n)
        {
            ok = false;
            return {};
        }
        const QString s = QString::fromUtf8(reinterpret_cast<const char*>(p), static_cast<int>(n));
        p += n;
        return s;
    }
};

size_t typeSize(uint32_t type)
{
    switch (type)
    {
        case 1: case 5: case 0x21: return 1;   // i8, u8, bool
        case 2: case 6: return 2;              // i16, u16
        case 3: case 7: case 9: return 4;      // i32, u32, f32
        case 4: case 8: case 10: return 8;     // i64, u64, f64
        default: return 0;
    }
}

double convert(const uint8_t* p, uint32_t type)
{
    switch (type)
    {
        case 1: { int8_t v; std::memcpy(&v, p, 1); return v; }
        case 5: case 0x21: return *p;
        case 2: { int16_t v; std::memcpy(&v, p, 2); return v; }
        case 6: { uint16_t v; std::memcpy(&v, p, 2); return v; }
        case 3: { int32_t v; std::memcpy(&v, p, 4); return v; }
        case 7: { uint32_t v; std::memcpy(&v, p, 4); return v; }
        case 9: { float v; std::memcpy(&v, p, 4); return v; }
        case 4: { int64_t v; std::memcpy(&v, p, 8); return static_cast<double>(v); }
        case 8: { uint64_t v; std::memcpy(&v, p, 8); return static_cast<double>(v); }
        default: { double v; std::memcpy(&v, p, 8); return v; }
    }
}

struct ObjectInfo
{
    QString path;
    uint32_t type = 10;
    uint64_t count = 0;  // values per chunk, 0 = no data
    QString unit;
    double increment = 0.0;
    double offset = 0.0;
    std::vector<double> values;
};

// Reads a property value of the given TDMS type; returns it as a double (strings are returned through text).
void readProperty(Cursor& c, uint32_t type, double& number, QString& text, bool& isNumber)
{
    isNumber = true;
    switch (type)
    {
        case 0x20: text = c.str(); isNumber = false; break;
        case 0x44: c.get<uint64_t>(); c.get<int64_t>(); break;  // timestamp: not needed
        case 0x21: number = c.get<uint8_t>(); break;
        case 1: number = c.get<int8_t>(); break;
        case 5: number = c.get<uint8_t>(); break;
        case 2: number = c.get<int16_t>(); break;
        case 6: number = c.get<uint16_t>(); break;
        case 3: number = c.get<int32_t>(); break;
        case 7: number = c.get<uint32_t>(); break;
        case 4: number = static_cast<double>(c.get<int64_t>()); break;
        case 8: number = static_cast<double>(c.get<uint64_t>()); break;
        case 9: number = c.get<float>(); break;
        case 10: number = c.get<double>(); break;
        default: c.ok = false; break;
    }
}

}  // namespace

QString readTdmsRecording(const QString& path, std::vector<LoadedChannel>& channels)
{
    channels.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QStringLiteral("無法開啟檔案：%1").arg(path);
    const QByteArray data = file.readAll();
    const auto* base = reinterpret_cast<const uint8_t*>(data.constData());
    const size_t size = static_cast<size_t>(data.size());

    std::map<QString, ObjectInfo> objects;
    std::vector<QString> active;  // objects with raw data in the current segment, in order
    std::vector<QString> order;   // channel creation order

    size_t pos = 0;
    while (pos + 28 <= size)
    {
        if (std::memcmp(base + pos, "TDSm", 4) != 0)
            return QStringLiteral("不是有效的 TDMS 檔（位置 %1）").arg(pos);
        uint32_t toc, version;
        uint64_t next, rawOffset;
        std::memcpy(&toc, base + pos + 4, 4);
        std::memcpy(&version, base + pos + 8, 4);
        std::memcpy(&next, base + pos + 12, 8);
        std::memcpy(&rawOffset, base + pos + 20, 8);
        (void)version;
        const size_t leadEnd = pos + 28;
        size_t segmentEnd = next == 0xFFFFFFFFFFFFFFFFull ? size : leadEnd + static_cast<size_t>(next);
        if (segmentEnd > size)
            segmentEnd = size;  // truncated last segment
        if (toc & (1u << 5) || toc & (1u << 6) || toc & (1u << 7))
            return QStringLiteral("不支援交錯、大端或 DAQmx 格式的 TDMS 檔");

        if (toc & (1u << 1))  // meta data
        {
            Cursor c{base + leadEnd, base + segmentEnd};
            const uint32_t count = c.get<uint32_t>();
            if (toc & (1u << 2))
                active.clear();
            for (uint32_t i = 0; i < count && c.ok; ++i)
            {
                const QString objPath = c.str();
                const uint32_t index = c.get<uint32_t>();
                auto& obj = objects[objPath];
                if (obj.path.isEmpty())
                {
                    obj.path = objPath;
                    order.push_back(objPath);
                }
                bool hasData = true;
                if (index == 0xFFFFFFFF)
                {
                    obj.count = 0;
                    hasData = false;
                }
                else if (index == 0)
                {
                    // same raw data index as the previous segment
                }
                else
                {
                    obj.type = c.get<uint32_t>();
                    const uint32_t dimension = c.get<uint32_t>();
                    obj.count = c.get<uint64_t>();
                    (void)dimension;
                    if (obj.type == 0x20)
                        return QStringLiteral("不支援字串資料通道");
                    if (index > 20)
                        c.get<uint64_t>();  // total size in bytes of variable length data
                }
                if (hasData && std::find(active.begin(), active.end(), objPath) == active.end())
                    active.push_back(objPath);
                if (!hasData)
                    active.erase(std::remove(active.begin(), active.end(), objPath), active.end());

                const uint32_t props = c.get<uint32_t>();
                for (uint32_t k = 0; k < props && c.ok; ++k)
                {
                    const QString name = c.str();
                    const uint32_t type = c.get<uint32_t>();
                    double number = 0;
                    QString text;
                    bool isNumber = true;
                    readProperty(c, type, number, text, isNumber);
                    if (name == QLatin1String("unit_string") && !isNumber)
                        obj.unit = text;
                    else if (name == QLatin1String("wf_increment") && isNumber)
                        obj.increment = number;
                    else if (name == QLatin1String("wf_start_offset") && isNumber)
                        obj.offset = number;
                }
            }
            if (!c.ok)
                return QStringLiteral("TDMS 檔的結構資訊損毀");
        }

        if (toc & (1u << 3))  // raw data
        {
            const size_t rawStart = leadEnd + static_cast<size_t>(rawOffset);
            size_t chunkBytes = 0;
            for (const auto& name : active)
            {
                const auto& obj = objects[name];
                chunkBytes += static_cast<size_t>(obj.count) * typeSize(obj.type);
            }
            if (chunkBytes > 0 && rawStart < segmentEnd)
            {
                const size_t chunks = std::max<size_t>(1, (segmentEnd - rawStart) / chunkBytes);
                const uint8_t* p = base + rawStart;
                for (size_t chunk = 0; chunk < chunks; ++chunk)
                {
                    for (const auto& name : active)
                    {
                        auto& obj = objects[name];
                        const size_t ts = typeSize(obj.type);
                        const size_t bytes = static_cast<size_t>(obj.count) * ts;
                        if (p + bytes > base + segmentEnd)
                            break;
                        obj.values.reserve(obj.values.size() + static_cast<size_t>(obj.count));
                        for (uint64_t k = 0; k < obj.count; ++k)
                            obj.values.push_back(convert(p + k * ts, obj.type));
                        p += bytes;
                    }
                }
            }
        }
        if (segmentEnd <= pos)
            break;
        pos = segmentEnd;
    }

    for (const auto& name : order)
    {
        const auto& obj = objects[name];
        if (obj.values.empty())
            continue;
        LoadedChannel ch;
        // path looks like /'group'/'channel'; the channel name is the last quoted part
        const int open = name.lastIndexOf(QLatin1String("/'"));
        ch.name = open >= 0 ? name.mid(open + 2, name.size() - open - 3).replace(QLatin1String("''"), QLatin1String("'")) : name;
        ch.unit = obj.unit;
        const double dt = obj.increment > 0.0 ? obj.increment : 1.0;
        ch.sampleRate = obj.increment > 0.0 ? 1.0 / obj.increment : 0.0;
        ch.t.reserve(obj.values.size());
        ch.v.reserve(obj.values.size());
        for (size_t i = 0; i < obj.values.size(); ++i)
        {
            if (!std::isfinite(obj.values[i]))
                continue;  // missing sample
            ch.t.push_back(obj.offset + static_cast<double>(i) * dt);
            ch.v.push_back(obj.values[i]);
        }
        channels.push_back(std::move(ch));
    }
    if (channels.empty())
        return QStringLiteral("檔案內沒有資料通道");
    return {};
}

}  // namespace daq_studio
