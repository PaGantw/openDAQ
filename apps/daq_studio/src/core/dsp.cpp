#include "core/dsp.h"

#include <QStringList>

#include <algorithm>
#include <cmath>
#include <map>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

namespace daq_studio
{

// ================================================================= expression parser

namespace
{

enum Fn { Sin, Cos, Tan, Asin, Acos, Atan, Abs, Sqrt, Exp, Ln, Log10, Floor, Ceil, Sign, Min, Max, Pow };

struct FnInfo
{
    const char* name;
    Fn id;
    int args;
};

const FnInfo kFunctions[] = {{"sin", Sin, 1},     {"cos", Cos, 1},   {"tan", Tan, 1},   {"asin", Asin, 1}, {"acos", Acos, 1},
                             {"atan", Atan, 1},   {"abs", Abs, 1},   {"sqrt", Sqrt, 1}, {"exp", Exp, 1},   {"ln", Ln, 1},
                             {"log10", Log10, 1}, {"floor", Floor, 1}, {"ceil", Ceil, 1}, {"sign", Sign, 1}, {"min", Min, 2},
                             {"max", Max, 2},     {"pow", Pow, 2}};

}  // namespace

class ExpressionParser
{
public:
    ExpressionParser(Expression& e, const QString& text, int variableCount) : e_(e), s_(text), vars_(variableCount) {}

    QString run()
    {
        e_.nodes_.clear();
        e_.root_ = -1;
        try
        {
            skip();
            if (pos_ >= s_.size())
                return QStringLiteral("公式是空的");
            e_.root_ = sum();
            skip();
            if (pos_ < s_.size())
                return QStringLiteral("公式第 %1 個字元無法解讀：%2").arg(pos_ + 1).arg(s_.mid(pos_, 8));
        }
        catch (const QString& message)
        {
            e_.nodes_.clear();
            e_.root_ = -1;
            return message;
        }
        return {};
    }

private:
    void skip()
    {
        while (pos_ < s_.size() && s_[pos_].isSpace())
            ++pos_;
    }
    bool eat(QChar c)
    {
        skip();
        if (pos_ < s_.size() && s_[pos_] == c)
        {
            ++pos_;
            return true;
        }
        return false;
    }
    int add(Expression::Node n)
    {
        e_.nodes_.push_back(n);
        return static_cast<int>(e_.nodes_.size()) - 1;
    }
    int binary(char op, int l, int r)
    {
        Expression::Node n;
        n.type = Expression::Node::Binary;
        n.op = op;
        n.left = l;
        n.right = r;
        return add(n);
    }
    int sum()
    {
        int l = product();
        for (;;)
        {
            if (eat(QLatin1Char('+')))
                l = binary('+', l, product());
            else if (eat(QLatin1Char('-')))
                l = binary('-', l, product());
            else
                return l;
        }
    }
    int product()
    {
        int l = unary();
        for (;;)
        {
            if (eat(QLatin1Char('*')))
                l = binary('*', l, unary());
            else if (eat(QLatin1Char('/')))
                l = binary('/', l, unary());
            else
                return l;
        }
    }
    int unary()
    {
        if (eat(QLatin1Char('-')))
        {
            Expression::Node n;
            n.type = Expression::Node::Unary;
            n.left = unary();
            return add(n);
        }
        if (eat(QLatin1Char('+')))
            return unary();
        return power();
    }
    int power()
    {
        const int base = atom();
        if (eat(QLatin1Char('^')))
            return binary('^', base, unary());  // right associative, allows 2^-1
        return base;
    }
    int atom()
    {
        skip();
        if (pos_ >= s_.size())
            throw QStringLiteral("公式不完整");
        const QChar c = s_[pos_];
        if (c == QLatin1Char('('))
        {
            ++pos_;
            const int inner = sum();
            if (!eat(QLatin1Char(')')))
                throw QStringLiteral("缺少右括號 )");
            return inner;
        }
        if (c.isDigit() || c == QLatin1Char('.'))
        {
            const int start = pos_;
            while (pos_ < s_.size() && (s_[pos_].isDigit() || s_[pos_] == QLatin1Char('.')))
                ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == QLatin1Char('e') || s_[pos_] == QLatin1Char('E')) && pos_ + 1 < s_.size() &&
                (s_[pos_ + 1].isDigit() || ((s_[pos_ + 1] == QLatin1Char('-') || s_[pos_ + 1] == QLatin1Char('+')) && pos_ + 2 < s_.size() && s_[pos_ + 2].isDigit())))
            {
                pos_ += 2;
                while (pos_ < s_.size() && s_[pos_].isDigit())
                    ++pos_;
            }
            bool ok = false;
            const double value = s_.mid(start, pos_ - start).toDouble(&ok);
            if (!ok)
                throw QStringLiteral("數字格式錯誤：%1").arg(s_.mid(start, pos_ - start));
            Expression::Node n;
            n.number = value;
            return add(n);
        }
        if (c.isLetter())
        {
            const int start = pos_;
            while (pos_ < s_.size() && (s_[pos_].isLetterOrNumber() || s_[pos_] == QLatin1Char('_')))
                ++pos_;
            const QString name = s_.mid(start, pos_ - start).toLower();
            skip();
            if (pos_ < s_.size() && s_[pos_] == QLatin1Char('('))
            {
                ++pos_;
                for (const auto& f : kFunctions)
                {
                    if (name != QLatin1String(f.name))
                        continue;
                    Expression::Node n;
                    n.type = Expression::Node::Function;
                    n.index = f.id;
                    n.left = sum();
                    if (f.args == 2)
                    {
                        if (!eat(QLatin1Char(',')))
                            throw QStringLiteral("函數 %1 需要兩個參數").arg(name);
                        n.right = sum();
                    }
                    if (!eat(QLatin1Char(')')))
                        throw QStringLiteral("函數 %1 缺少右括號").arg(name);
                    return add(n);
                }
                throw QStringLiteral("不認識的函數：%1").arg(name);
            }
            if (name == QLatin1String("pi") || name == QLatin1String("e"))
            {
                Expression::Node n;
                n.number = name == QLatin1String("pi") ? M_PI : M_E;
                return add(n);
            }
            if (name.size() == 1 && name[0] >= QLatin1Char('a') && name[0] <= QLatin1Char('h'))
            {
                const int index = name[0].unicode() - 'a';
                if (index >= vars_)
                    throw QStringLiteral("變數 %1 沒有指定輸入通道").arg(name);
                Expression::Node n;
                n.type = Expression::Node::Variable;
                n.index = index;
                return add(n);
            }
            throw QStringLiteral("不認識的名稱：%1（變數請用 a、b、c…）").arg(name);
        }
        throw QStringLiteral("公式第 %1 個字元無法解讀：%2").arg(pos_ + 1).arg(c);
    }

    Expression& e_;
    QString s_;
    int vars_;
    int pos_ = 0;
};

QString Expression::parse(const QString& text, int variableCount)
{
    ExpressionParser parser(*this, text, variableCount);
    return parser.run();
}

double Expression::evaluate(const double* vars) const
{
    return root_ < 0 ? 0.0 : eval(root_, vars);
}

double Expression::eval(int idx, const double* vars) const
{
    const Node& n = nodes_[static_cast<size_t>(idx)];
    switch (n.type)
    {
        case Node::Number: return n.number;
        case Node::Variable: return vars[n.index];
        case Node::Unary: return -eval(n.left, vars);
        case Node::Binary:
        {
            const double l = eval(n.left, vars);
            const double r = eval(n.right, vars);
            switch (n.op)
            {
                case '+': return l + r;
                case '-': return l - r;
                case '*': return l * r;
                case '/': return l / r;
                default: return std::pow(l, r);
            }
        }
        case Node::Function:
        {
            const double x = eval(n.left, vars);
            const double y = n.right >= 0 ? eval(n.right, vars) : 0.0;
            switch (static_cast<Fn>(n.index))
            {
                case Sin: return std::sin(x);
                case Cos: return std::cos(x);
                case Tan: return std::tan(x);
                case Asin: return std::asin(x);
                case Acos: return std::acos(x);
                case Atan: return std::atan(x);
                case Abs: return std::fabs(x);
                case Sqrt: return std::sqrt(x);
                case Exp: return std::exp(x);
                case Ln: return std::log(x);
                case Log10: return std::log10(x);
                case Floor: return std::floor(x);
                case Ceil: return std::ceil(x);
                case Sign: return x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0);
                case Min: return std::min(x, y);
                case Max: return std::max(x, y);
                case Pow: return std::pow(x, y);
            }
        }
    }
    return 0.0;
}

// ================================================================= filters

FilterType filterTypeFromString(const QString& name)
{
    if (name == QLatin1String("lowpass"))
        return FilterType::LowPass;
    if (name == QLatin1String("highpass"))
        return FilterType::HighPass;
    if (name == QLatin1String("bandpass"))
        return FilterType::BandPass;
    if (name == QLatin1String("movavg"))
        return FilterType::MovingAverage;
    if (name == QLatin1String("integral"))
        return FilterType::Integral;
    if (name == QLatin1String("derivative"))
        return FilterType::Derivative;
    return FilterType::None;
}

void Filter::design(std::vector<Biquad>& out, bool highPass, double fs, double fc, int order)
{
    order = std::clamp(order, 2, 8);
    if (order % 2)
        ++order;
    fc = std::clamp(fc, fs * 1e-5, fs * 0.49);
    const double w0 = 2.0 * M_PI * fc / fs;
    const double cosw = std::cos(w0);
    const double sinw = std::sin(w0);
    for (int i = 0; i < order / 2; ++i)
    {
        const double q = 1.0 / (2.0 * std::cos(M_PI * (2 * i + 1) / (2.0 * order)));
        const double alpha = sinw / (2.0 * q);
        const double a0 = 1.0 + alpha;
        Biquad b;
        if (highPass)
        {
            b.b0 = (1.0 + cosw) / 2.0 / a0;
            b.b1 = -(1.0 + cosw) / a0;
            b.b2 = (1.0 + cosw) / 2.0 / a0;
        }
        else
        {
            b.b0 = (1.0 - cosw) / 2.0 / a0;
            b.b1 = (1.0 - cosw) / a0;
            b.b2 = (1.0 - cosw) / 2.0 / a0;
        }
        b.a1 = -2.0 * cosw / a0;
        b.a2 = (1.0 - alpha) / a0;
        out.push_back(b);
    }
}

Filter::Filter(FilterType type, double sampleRate, double cutoff, double cutoff2, int order, int window)
    : type_(type)
    , rate_(sampleRate > 0.0 ? sampleRate : 1.0)
{
    switch (type_)
    {
        case FilterType::LowPass: design(sections_, false, rate_, cutoff, order); break;
        case FilterType::HighPass: design(sections_, true, rate_, cutoff, order); break;
        case FilterType::BandPass:
            design(sections_, true, rate_, std::min(cutoff, cutoff2), order);
            design(sections_, false, rate_, std::max(cutoff, cutoff2), order);
            break;
        case FilterType::MovingAverage: ring_.assign(static_cast<size_t>(std::clamp(window, 1, 1000000)), 0.0); break;
        default: break;
    }
}

double Filter::process(double x)
{
    switch (type_)
    {
        case FilterType::LowPass:
        case FilterType::HighPass:
        case FilterType::BandPass:
            for (auto& s : sections_)
                x = s.step(x);
            return x;
        case FilterType::MovingAverage:
        {
            ringSum_ += x - ring_[ringPos_];
            ring_[ringPos_] = x;
            ringPos_ = (ringPos_ + 1) % ring_.size();
            ringCount_ = std::min(ringCount_ + 1, ring_.size());
            return ringSum_ / static_cast<double>(ringCount_);
        }
        case FilterType::Integral:
            if (havePrev_)
                acc_ += 0.5 * (x + prev_) / rate_;
            prev_ = x;
            havePrev_ = true;
            return acc_;
        case FilterType::Derivative:
        {
            const double y = havePrev_ ? (x - prev_) * rate_ : 0.0;
            prev_ = x;
            havePrev_ = true;
            return y;
        }
        default: return x;
    }
}

void Filter::process(const double* in, double* out, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        out[i] = process(in[i]);
}

// ================================================================= FFT

FftWindow fftWindowFromString(const QString& name)
{
    if (name == QLatin1String("rect"))
        return FftWindow::Rectangular;
    if (name == QLatin1String("hamming"))
        return FftWindow::Hamming;
    if (name == QLatin1String("blackman"))
        return FftWindow::Blackman;
    if (name == QLatin1String("flattop"))
        return FftWindow::FlatTop;
    return FftWindow::Hann;
}

size_t largestPowerOfTwoAtMost(size_t n)
{
    size_t p = 1;
    while (p * 2 <= n)
        p *= 2;
    return p;
}

void fft(std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    if (n < 2)
        return;
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double angle = -2.0 * M_PI / static_cast<double>(len);
        const std::complex<double> wlen(std::cos(angle), std::sin(angle));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}

std::vector<double> amplitudeSpectrum(const double* x, size_t n, FftWindow window, bool removeMean)
{
    std::vector<double> result;
    if (n < 2 || (n & (n - 1)) != 0)
        return result;
    double mean = 0.0;
    if (removeMean)
    {
        for (size_t i = 0; i < n; ++i)
            mean += x[i];
        mean /= static_cast<double>(n);
    }
    std::vector<std::complex<double>> data(n);
    double windowSum = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double p = 2.0 * M_PI * static_cast<double>(i) / static_cast<double>(n);
        double w = 1.0;
        switch (window)
        {
            case FftWindow::Hann: w = 0.5 - 0.5 * std::cos(p); break;
            case FftWindow::Hamming: w = 0.54 - 0.46 * std::cos(p); break;
            case FftWindow::Blackman: w = 0.42 - 0.5 * std::cos(p) + 0.08 * std::cos(2 * p); break;
            case FftWindow::FlatTop:
                w = 0.21557895 - 0.41663158 * std::cos(p) + 0.277263158 * std::cos(2 * p) - 0.083578947 * std::cos(3 * p) +
                    0.006947368 * std::cos(4 * p);
                break;
            default: break;
        }
        windowSum += w;
        data[i] = (x[i] - mean) * w;
    }
    fft(data);
    result.resize(n / 2 + 1);
    for (size_t k = 0; k <= n / 2; ++k)
    {
        double amp = std::abs(data[k]) / windowSum;
        if (k != 0 && k != n / 2)
            amp *= 2.0;
        result[k] = amp;
    }
    return result;
}

}  // namespace daq_studio
