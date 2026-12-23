// FFT (Radix-2, in-place) mit vorberechneten Drehfaktoren
#pragma once
#include "basics.h"

namespace mr
{
template <class T>
class Fft
{
public:
    explicit Fft (int order = 10) { setOrder (order); }

    void setOrder (int order)
    {
        n = 1 << order;
        twiddle.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
            twiddle[(size_t) i] = std::complex<T> ((T) std::cos (kTwoPi * i / n), (T) -std::sin (kTwoPi * i / n));
        reversed.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < order; ++b)
                if (i & (1 << b)) r |= 1 << (order - 1 - b);
            reversed[(size_t) i] = r;
        }
    }

    int size() const { return n; }

    void forward (std::complex<T>* d) const { transform (d, false); }

    /** Rücktransformation inklusive Division durch n. */
    void inverse (std::complex<T>* d) const
    {
        transform (d, true);
        const T s = T (1) / (T) n;
        for (int i = 0; i < n; ++i) d[i] *= s;
    }

private:
    void transform (std::complex<T>* d, bool inv) const
    {
        for (int i = 0; i < n; ++i)
            if (const int j = reversed[(size_t) i]; j > i) std::swap (d[i], d[j]);

        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const auto w = twiddle[(size_t) (k * step)];
                    const T wr = w.real(), wi = inv ? -w.imag() : w.imag();
                    auto& a = d[i + k];
                    auto& b = d[i + k + half];
                    const T tr = b.real() * wr - b.imag() * wi;
                    const T ti = b.real() * wi + b.imag() * wr;
                    b = { a.real() - tr, a.imag() - ti };
                    a = { a.real() + tr, a.imag() + ti };
                }
        }
    }

    int n = 0;
    std::vector<std::complex<T>> twiddle;
    std::vector<int> reversed;
};

inline std::vector<float> hannWindow (int n)
{
    std::vector<float> w ((size_t) n);
    for (int i = 0; i < n; ++i) w[(size_t) i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * i / n));
    return w;
}
} // namespace mr
