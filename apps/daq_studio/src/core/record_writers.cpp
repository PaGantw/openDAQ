#include "core/record_writers.h"
#include <QObject>

#include <QDateTime>
#include <QFileInfo>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <map>

namespace daq_studio
{

namespace
{

// Opens a file for binary writing; on Windows the path is passed as UTF-16 so folder names with Chinese characters work.
void openBinary(std::ofstream& file, const QString& path)
{
#ifdef _WIN32
    file.open(path.toStdWString(), std::ios::binary);
#else
    file.open(path.toStdString(), std::ios::binary);
#endif
}

// NaN (missing sample) becomes an empty field.
void appendNumber(std::string& out, double v, int digits = 9)
{
    if (std::isnan(v))
        return;
    char buf[40];
    const auto result = std::to_chars(buf, buf + sizeof(buf), v, std::chars_format::general, digits);
    out.append(buf, result.ptr);
}

QString csvField(QString s)
{
    if (s.contains(QLatin1Char(',')) || s.contains(QLatin1Char('"')))
        s = QLatin1Char('"') + s.replace(QLatin1Char('"'), QStringLiteral("\"\"")) + QLatin1Char('"');
    return s;
}

// --- little-endian byte buffer for TDMS ---
struct Bytes
{
    std::vector<uint8_t> data;
    void u32(uint32_t v) { raw(&v, 4); }
    void u64(uint64_t v) { raw(&v, 8); }
    void i64(int64_t v) { raw(&v, 8); }
    void f64(double v) { raw(&v, 8); }
    void raw(const void* p, size_t n)
    {
        const auto* b = static_cast<const uint8_t*>(p);
        data.insert(data.end(), b, b + n);
    }
    void str(const QString& s)
    {
        const QByteArray utf8 = s.toUtf8();
        u32(static_cast<uint32_t>(utf8.size()));
        raw(utf8.constData(), static_cast<size_t>(utf8.size()));
    }
};

QString tdmsPath(const QString& a, const QString& b = {})
{
    const auto quote = [](QString s) { return QLatin1Char('\'') + s.replace(QLatin1Char('\''), QStringLiteral("''")) + QLatin1Char('\''); };
    QString p = QStringLiteral("/") + quote(a);
    if (!b.isEmpty())
        p += QStringLiteral("/") + quote(b);
    return p;
}

constexpr uint32_t TdsFloat64 = 0x0A;
constexpr uint32_t TdsString = 0x20;
constexpr uint32_t TdsTimestamp = 0x44;

void writeStringProperty(Bytes& b, const QString& name, const QString& value)
{
    b.str(name);
    b.u32(TdsString);
    b.str(value);
}

void writeDoubleProperty(Bytes& b, const QString& name, double value)
{
    b.str(name);
    b.u32(TdsFloat64);
    b.f64(value);
}

void writeTimestampProperty(Bytes& b, const QString& name, double unixTime)
{
    const double secondsSince1904 = unixTime + 2082844800.0;
    const double whole = std::floor(secondsSince1904);
    b.str(name);
    b.u32(TdsTimestamp);
    b.u64(static_cast<uint64_t>(std::min((secondsSince1904 - whole) * 18446744073709551616.0, 1.8e19)));  // fractions of 2^-64 s
    b.i64(static_cast<int64_t>(whole));
}

}  // namespace

// ------------------------------------------------------------------ CSV

QString CsvWriter::open(const QString& path, const std::vector<RecordChannelInfo>& channels, double startUnixTime)
{
    close();
    files_.clear();
    bytes_ = 0;
    failed_ = false;
    groupOfChannel_.assign(channels.size(), -1);
    slotOfChannel_.assign(channels.size(), 0);

    // Group channels by sample rate (rounded) - each group shares a time column.
    std::map<long long, int> groupByRate;
    for (size_t i = 0; i < channels.size(); ++i)
    {
        const long long key = std::llround(channels[i].sampleRate * 1000.0);
        auto it = groupByRate.find(key);
        if (it == groupByRate.end())
        {
            it = groupByRate.emplace(key, static_cast<int>(groups_.size())).first;
            groups_.push_back(std::make_unique<Group>());
        }
        auto& g = *groups_[static_cast<size_t>(it->second)];
        groupOfChannel_[i] = it->second;
        slotOfChannel_[i] = static_cast<int>(g.channels.size());
        g.channels.push_back(static_cast<int>(i));
        g.values.emplace_back();
    }

    const QString startText = QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(startUnixTime * 1000.0)).toString(Qt::ISODateWithMs);
    for (size_t gi = 0; gi < groups_.size(); ++gi)
    {
        auto& g = *groups_[gi];
        QString file = path;
        file += groups_.size() > 1 ? QStringLiteral("_%1.csv").arg(gi + 1) : QStringLiteral(".csv");
        openBinary(g.file, file);
        if (!g.file)
        {
            close();
            return QObject::tr("無法建立檔案：%1").arg(file);
        }
        files_ << file;
        std::string head = "# openDAQ Studio recording\n# start," + startText.toStdString() + "\n";
        const double rate = channels[static_cast<size_t>(g.channels[0])].sampleRate;
        head += "# sample rate [Hz]," + std::to_string(rate) + "\n";
        head += "time [s]";
        for (int c : g.channels)
        {
            const auto& info = channels[static_cast<size_t>(c)];
            QString name = info.name;
            if (!info.unit.isEmpty())
                name += QStringLiteral(" [%1]").arg(info.unit);
            head += "," + csvField(name).toStdString();
        }
        head += "\n";
        g.file.write(head.data(), static_cast<std::streamsize>(head.size()));
        bytes_ += static_cast<qint64>(head.size());
    }
    return {};
}

void CsvWriter::append(int channel, const double* t, const double* v, size_t n)
{
    if (channel < 0 || static_cast<size_t>(channel) >= groupOfChannel_.size() || n == 0)
        return;
    auto& g = *groups_[static_cast<size_t>(groupOfChannel_[static_cast<size_t>(channel)])];
    const int slot = slotOfChannel_[static_cast<size_t>(channel)];
    if (slot == 0)
        g.times.insert(g.times.end(), t, t + n);
    g.values[static_cast<size_t>(slot)].insert(g.values[static_cast<size_t>(slot)].end(), v, v + n);
    flush(g, false);
}

void CsvWriter::flush(Group& g, bool all)
{
    size_t rows = g.times.size();
    for (const auto& col : g.values)
        rows = std::min(rows, col.size());
    if (rows == 0 || (!all && rows < 4096))
        return;
    std::string out;
    out.reserve(rows * (12 + 12 * g.values.size()));
    for (size_t r = 0; r < rows; ++r)
    {
        appendNumber(out, g.times[r], 12);  // 9 digits are not enough for 40 kS/s after 1000 s
        for (const auto& col : g.values)
        {
            out.push_back(',');
            appendNumber(out, col[r]);
        }
        out.push_back('\n');
    }
    g.file.write(out.data(), static_cast<std::streamsize>(out.size()));
    failed_ = failed_ || !g.file;
    bytes_ += static_cast<qint64>(out.size());
    g.written += rows;
    g.times.erase(g.times.begin(), g.times.begin() + static_cast<std::ptrdiff_t>(rows));
    for (auto& col : g.values)
        col.erase(col.begin(), col.begin() + static_cast<std::ptrdiff_t>(rows));
}

void CsvWriter::close()
{
    for (auto& g : groups_)
    {
        flush(*g, true);
        if (g->file.is_open())
        {
            g->file.close();
            failed_ = failed_ || !g->file;
        }
    }
    groups_.clear();
}

// ------------------------------------------------------------------ TDMS

QString TdmsWriter::open(const QString& path, const std::vector<RecordChannelInfo>& channels, double startUnixTime)
{
    close();
    files_.clear();
    bytes_ = 0;
    failed_ = false;
    channels_ = channels;
    pending_.assign(channels.size(), {});
    firstSegment_ = true;
    startTime_ = startUnixTime;

    const QString file = path + QStringLiteral(".tdms");
    openBinary(file_, file);
    if (!file_)
        return QObject::tr("無法建立檔案：%1").arg(file);
    files_ << file;
    return {};
}

void TdmsWriter::append(int channel, const double* /*t*/, const double* v, size_t n)
{
    if (channel < 0 || static_cast<size_t>(channel) >= pending_.size() || n == 0)
        return;
    auto& p = pending_[static_cast<size_t>(channel)];
    p.insert(p.end(), v, v + n);
    size_t total = 0;
    for (const auto& c : pending_)
        total += c.size();
    if (total >= 65536)
        flushSegment();
}

void TdmsWriter::flushSegment()
{
    if (!file_.is_open())
        return;
    std::vector<size_t> used;
    for (size_t i = 0; i < pending_.size(); ++i)
        if (!pending_[i].empty() || firstSegment_)
            used.push_back(i);
    bool anyData = false;
    for (const auto& p : pending_)
        anyData = anyData || !p.empty();
    if (!anyData)
        return;

    const QString group = QStringLiteral("Recording");
    Bytes meta;
    const bool first = firstSegment_;
    // objects: file, group (first segment only) and channels with data
    meta.u32(static_cast<uint32_t>(used.size() + (first ? 2 : 0)));
    if (first)
    {
        meta.str(QStringLiteral("/"));
        meta.u32(0xFFFFFFFF);
        meta.u32(2);
        writeStringProperty(meta, QStringLiteral("name"), QStringLiteral("openDAQ Studio recording"));
        writeStringProperty(meta, QStringLiteral("author"), QStringLiteral("openDAQ Studio"));
        meta.str(tdmsPath(group));
        meta.u32(0xFFFFFFFF);
        meta.u32(1);
        writeStringProperty(meta, QStringLiteral("name"), group);
    }
    for (size_t idx : used)
    {
        const auto& info = channels_[idx];
        meta.str(tdmsPath(group, info.name));
        if (pending_[idx].empty())
        {
            meta.u32(0xFFFFFFFF);  // no data in this segment
        }
        else
        {
            meta.u32(20);  // raw data index: fixed-size type
            meta.u32(TdsFloat64);
            meta.u32(1);
            meta.u64(pending_[idx].size());
        }
        if (first)
        {
            const bool hasRate = info.sampleRate > 0.0;
            meta.u32(hasRate ? 6 : 3);
            writeStringProperty(meta, QStringLiteral("NI_ChannelName"), info.name);
            writeStringProperty(meta, QStringLiteral("unit_string"), info.unit);
            writeStringProperty(meta, QStringLiteral("NI_UnitDescription"), info.unit);
            if (hasRate)
            {
                writeTimestampProperty(meta, QStringLiteral("wf_start_time"), startTime_);
                writeDoubleProperty(meta, QStringLiteral("wf_start_offset"), info.startOffset);
                writeDoubleProperty(meta, QStringLiteral("wf_increment"), 1.0 / info.sampleRate);
            }
        }
        else
        {
            meta.u32(0);
        }
    }

    size_t rawBytes = 0;
    for (size_t idx : used)
        rawBytes += pending_[idx].size() * sizeof(double);

    // ToC: meta data (1<<1) | new object list (1<<2) | raw data (1<<3)
    const uint32_t toc = (1u << 1) | (1u << 2) | (1u << 3);
    Bytes lead;
    lead.raw("TDSm", 4);
    lead.u32(toc);
    lead.u32(4713);
    lead.u64(meta.data.size() + rawBytes);
    lead.u64(meta.data.size());

    file_.write(reinterpret_cast<const char*>(lead.data.data()), static_cast<std::streamsize>(lead.data.size()));
    file_.write(reinterpret_cast<const char*>(meta.data.data()), static_cast<std::streamsize>(meta.data.size()));
    for (size_t idx : used)
    {
        if (pending_[idx].empty())
            continue;
        file_.write(reinterpret_cast<const char*>(pending_[idx].data()), static_cast<std::streamsize>(pending_[idx].size() * sizeof(double)));
        pending_[idx].clear();
    }
    failed_ = failed_ || !file_;
    bytes_ += static_cast<qint64>(lead.data.size() + meta.data.size() + rawBytes);
    firstSegment_ = false;
}

void TdmsWriter::close()
{
    if (file_.is_open())
    {
        flushSegment();
        file_.close();
        failed_ = failed_ || !file_;
    }
}

}  // namespace daq_studio
