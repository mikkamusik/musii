// MUSII Maschinenraum – Grundlagen (ohne Framework, nur Standard-C++)
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#if defined (_MSC_VER) && ! defined (__clang__)
 #include <xmmintrin.h>
#endif

namespace mr
{
inline constexpr double kPi    = 3.14159265358979323846;
inline constexpr double kTwoPi = 2.0 * kPi;

template <class T> inline T clamp (T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }
template <class T> inline T mix (T a, T b, T t)     { return a + (b - a) * t; }

inline double dbToGain (double db)                          { return db <= -144.0 ? 0.0 : std::pow (10.0, db * 0.05); }
inline double gainToDb (double g, double floorDb = -144.0)  { return g <= 1.0e-12 ? floorDb : std::max (floorDb, 20.0 * std::log10 (g)); }
inline double noteToHz (double note, double a4 = 440.0)     { return a4 * std::exp2 ((note - 69.0) / 12.0); }
inline double hzToNote (double hz, double a4 = 440.0)       { return 69.0 + 12.0 * std::log2 (hz / a4); }

/** Stereopaar – hält linken und rechten Kanal zusammen, damit der Compiler beide zugleich rechnet. */
struct D2
{
    double l = 0.0, r = 0.0;
    constexpr D2() = default;
    constexpr D2 (double v) : l (v), r (v) {}
    constexpr D2 (double a, double b) : l (a), r (b) {}
    D2& operator+= (D2 o) { l += o.l; r += o.r; return *this; }
    D2& operator-= (D2 o) { l -= o.l; r -= o.r; return *this; }
    D2& operator*= (D2 o) { l *= o.l; r *= o.r; return *this; }
};
inline D2 operator+ (D2 a, D2 b) { return { a.l + b.l, a.r + b.r }; }
inline D2 operator- (D2 a, D2 b) { return { a.l - b.l, a.r - b.r }; }
inline D2 operator* (D2 a, D2 b) { return { a.l * b.l, a.r * b.r }; }
inline D2 operator- (D2 a)       { return { -a.l, -a.r }; }
inline double maxAbs (D2 a)      { return std::max (std::abs (a.l), std::abs (a.r)); }

/** Vier float-Werte in einem Register: GCC/Clang über Vektortypen (SSE und NEON), MSVC über SSE. */
#if defined (_MSC_VER) && ! defined (__clang__)
struct F4 { __m128 v; };
inline F4 operator+ (F4 a, F4 b) { return { _mm_add_ps (a.v, b.v) }; }
inline F4 operator- (F4 a, F4 b) { return { _mm_sub_ps (a.v, b.v) }; }
inline F4 operator* (F4 a, F4 b) { return { _mm_mul_ps (a.v, b.v) }; }
inline F4 load4 (const float* p)   { return { _mm_loadu_ps (p) }; }
inline void store4 (float* p, F4 a) { _mm_storeu_ps (p, a.v); }
#else
typedef float F4 __attribute__ ((vector_size (16)));
inline F4 load4 (const float* p)   { F4 a; std::memcpy (&a, p, sizeof a); return a; }
inline void store4 (float* p, F4 a) { std::memcpy (p, &a, sizeof a); }
#endif
inline float sum4 (F4 a) { float t[4]; store4 (t, a); return (t[0] + t[1]) + (t[2] + t[3]); }

/** Kleiner, reproduzierbarer Zufallsgenerator (splitmix64). Gleicher Seed = gleiches Ergebnis. */
struct Rng
{
    uint64_t state = 0x9E3779B97F4A7C15ull;
    explicit Rng (uint64_t seed = 1) { reseed (seed); }
    void reseed (uint64_t seed) { state = seed * 0x2545F4914F6CDD1Dull + 0x9E3779B97F4A7C15ull; next(); }
    uint64_t next()
    {
        uint64_t z = (state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    double uni()          { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); }
    double bi()           { return uni() * 2.0 - 1.0; }
    int below (int n)     { return n <= 1 ? 0 : (int) (next() % (uint64_t) n); }
    bool chance (double p){ return uni() < p; }
};

/** Parameterglättung mit fester Zeitkonstante. */
struct Smoother
{
    double value = 0.0, target = 0.0, coef = 0.0;
    void prepare (double sampleRate, double ms) { coef = 1.0 - std::exp (-1000.0 / (std::max (0.01, ms) * sampleRate)); }
    void snap (double v) { value = target = v; }
    void set (double v)  { target = v; }
    double tick()
    {
        value += (target - value) * coef;
        if (std::abs (target - value) < 1.0e-9) value = target;
        return value;
    }
    bool settled() const { return value == target; }
};

struct DcBlocker
{
    double x1 = 0.0, y1 = 0.0, r = 0.9995;
    void prepare (double sampleRate, double hz = 5.0) { r = std::exp (-kTwoPi * hz / sampleRate); }
    void reset() { x1 = y1 = 0.0; }
    double tick (double x) { const double y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};

/** Ringpuffer für einen Schreiber (Audio) und einen Leser (Oberfläche), ohne Sperren. */
template <class T, int SizePow2>
class ScopeRing
{
public:
    static constexpr int size = 1 << SizePow2;
    void push (T v) { data[(size_t) (writePos.load (std::memory_order_relaxed) & mask)] = v; writePos.fetch_add (1, std::memory_order_release); }
    /** Kopiert die letzten n Werte (ältester zuerst). */
    void latest (T* dst, int n) const
    {
        const int64_t w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i)
            dst[i] = data[(size_t) ((w - n + i) & mask)];
    }
    int64_t written() const { return writePos.load (std::memory_order_acquire); }
private:
    static constexpr int64_t mask = size - 1;
    std::array<T, (size_t) size> data {};
    std::atomic<int64_t> writePos { 0 };
};
} // namespace mr
