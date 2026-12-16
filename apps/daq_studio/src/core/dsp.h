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


#pragma once

#include <QString>

#include <complex>
#include <memory>
#include <vector>

namespace daq_studio
{

// ---------------------------------------------------------------- expressions

// Formula such as "a * 2 + sqrt(b)" with variables a..h (bound by position), constants pi and e,
// operators + - * / ^ and functions sin cos tan asin acos atan abs sqrt exp ln log10 floor ceil sign min max pow.
class Expression
{
public:
    // Returns an empty string on success, otherwise a readable error.
    QString parse(const QString& text, int variableCount);
    bool valid() const { return !nodes_.empty(); }
    // vars must hold at least variableCount values.
    double evaluate(const double* vars) const;

    struct Node
    {
        enum Type { Number, Variable, Unary, Binary, Function } type = Number;
        double number = 0.0;
        int index = 0;  // variable index or function id
        char op = 0;
        int left = -1;
        int right = -1;
    };

private:
    double eval(int node, const double* vars) const;
    std::vector<Node> nodes_;
    int root_ = -1;
    friend class ExpressionParser;
};

// ---------------------------------------------------------------- filters

enum class FilterType { None, LowPass, HighPass, BandPass, MovingAverage, Integral, Derivative };

FilterType filterTypeFromString(const QString& name);

// Sample-by-sample filter. Butterworth filters are cascades of biquads (order rounded up to an even number, 2..8).
class Filter
{
public:
    Filter(FilterType type, double sampleRate, double cutoff, double cutoff2, int order, int window);
    double process(double x);
    void process(const double* in, double* out, size_t n);

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double z1 = 0, z2 = 0;
        double step(double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };
    static void design(std::vector<Biquad>& out, bool highPass, double sampleRate, double cutoff, int order);

    FilterType type_;
    double rate_;
    std::vector<Biquad> sections_;
    std::vector<double> ring_;  // moving average
    size_t ringPos_ = 0;
    double ringSum_ = 0.0;
    size_t ringCount_ = 0;
    double acc_ = 0.0;   // integral
    double prev_ = 0.0;  // derivative
    bool havePrev_ = false;
};

// ---------------------------------------------------------------- spectrum

enum class FftWindow { Rectangular, Hann, Hamming, Blackman, FlatTop };

FftWindow fftWindowFromString(const QString& name);

// In-place radix-2 FFT. data.size() must be a power of two.
void fft(std::vector<std::complex<double>>& data);
size_t largestPowerOfTwoAtMost(size_t n);

// Single-sided amplitude spectrum (peak amplitude of a sine wave at a bin = its amplitude) of n samples,
// n must be a power of two. Returns n/2 + 1 values; bin k is at k * sampleRate / n Hz.
std::vector<double> amplitudeSpectrum(const double* x, size_t n, FftWindow window, bool removeMean = true);

}  // namespace daq_studio
