#include <errno.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

static inline double bits_to_double(uint64_t bits)
{
    double value;
    __builtin_memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline uint64_t double_to_bits(double value)
{
    uint64_t bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static inline float bits_to_float(uint32_t bits)
{
    float value;
    __builtin_memcpy(&value, &bits, sizeof(value));
    return value;
}

static inline uint32_t float_to_bits(float value)
{
    uint32_t bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

double fabs(double x)
{
    return bits_to_double(double_to_bits(x) & 0x7fffffffffffffffULL);
}

float fabsf(float x)
{
    return bits_to_float(float_to_bits(x) & 0x7fffffffU);
}

double copysign(double x, double y)
{
    uint64_t x_bits = double_to_bits(x) & 0x7fffffffffffffffULL;
    uint64_t y_sign = double_to_bits(y) & 0x8000000000000000ULL;
    return bits_to_double(x_bits | y_sign);
}

float copysignf(float x, float y)
{
    uint32_t x_bits = float_to_bits(x) & 0x7fffffffU;
    uint32_t y_sign = float_to_bits(y) & 0x80000000U;
    return bits_to_float(x_bits | y_sign);
}

double trunc(double x)
{
    uint64_t bits = double_to_bits(x);
    int exponent = (int)((bits >> 52) & 0x7ffU) - 1023;

    if (exponent < 0) {
        return bits_to_double(bits & 0x8000000000000000ULL);
    }
    if (exponent >= 52) {
        return x;
    }
    uint64_t mask = (1ULL << (52 - exponent)) - 1ULL;
    return bits_to_double(bits & ~mask);
}

float truncf(float x)
{
    uint32_t bits = float_to_bits(x);
    int exponent = (int)((bits >> 23) & 0xffU) - 127;

    if (exponent < 0) {
        return bits_to_float(bits & 0x80000000U);
    }
    if (exponent >= 23) {
        return x;
    }
    uint32_t mask = (1U << (23 - exponent)) - 1U;
    return bits_to_float(bits & ~mask);
}

#if defined(__x86_64__) && defined(__linux__) && defined(__GNUC__) && !defined(__clang__) && !defined(IRIS_DISABLE_IFUNC)
#define IRIS_HAVE_IFUNC 1
#endif

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
static int detect_sse41(void)
{
    unsigned int eax;
    unsigned int ebx;
    unsigned int ecx;
    unsigned int edx;

    __asm__ volatile("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(1U), "c"(0U));
    return (ecx & (1U << 19)) != 0;
}

static int detect_fma(void)
{
    unsigned int eax, ebx, ecx, edx;
    unsigned int xcr0_low, xcr0_high;

    __asm__ volatile("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(1U), "c"(0U));
    if ((ecx & ((1U << 12) | (1U << 27) | (1U << 28))) !=
            ((1U << 12) | (1U << 27) | (1U << 28))) {
        return 0;
    }
    __asm__ volatile("xgetbv" : "=a"(xcr0_low), "=d"(xcr0_high) : "c"(0));
    return (xcr0_low & 0x6U) == 0x6U;
}

__attribute__((target("sse4.1")))
static double floor_sse41(double x)
{
    double result;
    __asm__("roundsd $0x09, %1, %0" : "=x"(result) : "x"(x));
    return result;
}

__attribute__((target("sse4.1")))
static double ceil_sse41(double x)
{
    double result;
    __asm__("roundsd $0x0a, %1, %0" : "=x"(result) : "x"(x));
    return result;
}
#endif

#if !defined(IRIS_HAVE_IFUNC) && defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#include <stdatomic.h>

static inline int cpu_has_sse41(void)
{
    static atomic_int cached = ATOMIC_VAR_INIT(-1);
    int supported = atomic_load_explicit(&cached, memory_order_relaxed);
    if (__builtin_expect(supported < 0, 0)) {
        supported = detect_sse41();
        atomic_store_explicit(&cached, supported, memory_order_relaxed);
    }
    return supported;
}

static inline int cpu_has_fma(void)
{
    static atomic_int cached = ATOMIC_VAR_INIT(-1);
    int supported = atomic_load_explicit(&cached, memory_order_relaxed);
    if (__builtin_expect(supported < 0, 0)) {
        supported = detect_fma();
        atomic_store_explicit(&cached, supported, memory_order_relaxed);
    }
    return supported;
}
#endif

static double floor_generic(double x)
{
    if (isnan(x) || isinf(x)) {
        return x;
    }
    double truncated = trunc(x);
    if (x < 0.0 && truncated != x) {
        return truncated - 1.0;
    }
    return truncated;
}

static double ceil_generic(double x)
{
    if (isnan(x) || isinf(x)) {
        return x;
    }
    double truncated = trunc(x);
    if (x > 0.0 && truncated != x) {
        return truncated + 1.0;
    }
    return truncated;
}

#if defined(IRIS_HAVE_IFUNC)
static double (*resolve_floor(void))(double)
{
    return detect_sse41() ? floor_sse41 : floor_generic;
}

static double (*resolve_ceil(void))(double)
{
    return detect_sse41() ? ceil_sse41 : ceil_generic;
}

double floor(double x) __attribute__((ifunc("resolve_floor")));
double ceil(double x) __attribute__((ifunc("resolve_ceil")));
#else
double floor(double x)
{
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    if (__builtin_expect(cpu_has_sse41(), 1)) {
        return floor_sse41(x);
    }
#endif
    return floor_generic(x);
}

double ceil(double x)
{
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    if (__builtin_expect(cpu_has_sse41(), 1)) {
        return ceil_sse41(x);
    }
#endif
    return ceil_generic(x);
}
#endif

float floorf(float x)
{
    if (isnan(x) || isinf(x)) {
        return x;
    }
    float truncated = truncf(x);
    if (x < 0.0f && truncated != x) {
        return truncated - 1.0f;
    }
    return truncated;
}

float ceilf(float x)
{
    if (isnan(x) || isinf(x)) {
        return x;
    }
    float truncated = truncf(x);
    if (x > 0.0f && truncated != x) {
        return truncated + 1.0f;
    }
    return truncated;
}

double round(double x)
{
    if (isnan(x) || isinf(x)) {
        return x;
    }
    if (x >= 0.0) {
        double truncated = trunc(x);
        return (x - truncated >= 0.5) ? truncated + 1.0 : truncated;
    }
    double truncated = trunc(x);
    return (truncated - x >= 0.5) ? truncated - 1.0 : truncated;
}

float roundf(float x)
{
    if (isnan(x) || isinf(x)) {
        return x;
    }
    if (x >= 0.0f) {
        float truncated = truncf(x);
        return (x - truncated >= 0.5f) ? truncated + 1.0f : truncated;
    }
    float truncated = truncf(x);
    return (truncated - x >= 0.5f) ? truncated - 1.0f : truncated;
}

double modf(double x, double *integer_part)
{
    if (isnan(x)) {
        if (integer_part != NULL) {
            *integer_part = x;
        }
        return x;
    }
    double whole = trunc(x);
    if (integer_part != NULL) {
        *integer_part = whole;
    }
    if (isinf(x)) {
        return copysign(0.0, x);
    }
    return x - whole;
}

double frexp(double x, int *exponent)
{
    uint64_t bits = double_to_bits(x);
    uint64_t abs_bits = bits & 0x7fffffffffffffffULL;

    if (abs_bits == 0 || abs_bits >= 0x7ff0000000000000ULL) {
        if (exponent != NULL) {
            *exponent = 0;
        }
        return x;
    }
    int exp_bits = (int)(abs_bits >> 52);
    if (exp_bits == 0) {
        x *= 18014398509481984.0; /* 2^54 */
        bits = double_to_bits(x);
        exp_bits = (int)((bits >> 52) & 0x7ffU) - 54;
    }
    if (exponent != NULL) {
        *exponent = exp_bits - 1022;
    }
    bits = (bits & 0x800fffffffffffffULL) | 0x3fe0000000000000ULL;
    return bits_to_double(bits);
}

double ldexp(double x, int exponent)
{
    if (!isfinite(x) || x == 0.0 || exponent == 0) {
        return x;
    }
    while (exponent > 1023) {
        x *= 0x1.0p1023;
        exponent -= 1023;
        if (!isfinite(x)) {
            errno = ERANGE;
            return x;
        }
    }
    while (exponent < -1022) {
        x *= 0x1.0p-1022;
        exponent += 1022;
        if (x == 0.0) {
            errno = ERANGE;
            return x;
        }
    }
    uint64_t scale_bits = (uint64_t)(exponent + 1023) << 52;
    double result = x * bits_to_double(scale_bits);
    if (!isfinite(result) || result == 0.0) {
        errno = ERANGE;
    }
    return result;
}

__attribute__((noinline, cold))
static double fmod_slow(double x, uint64_t sign, uint64_t ax, uint64_t ay)
{
    const uint64_t hidden_bit = 1ULL << 52;
    const uint64_t fraction_mask = hidden_bit - 1;
    const uint64_t infinity = 0x7ff0000000000000ULL;

    if (ax >= infinity || ay > infinity || ay == 0) {
        if (ay == 0 || ax == infinity) {
            errno = EDOM;
        }
        return (double)NAN;
    }
    if (ax < ay) {
        return x;
    }
    if (ax == ay) {
        return bits_to_double(sign);
    }

    int ex = (int)(ax >> 52);
    int ey = (int)(ay >> 52);
    uint64_t dividend = (ax & fraction_mask) | (ex ? hidden_bit : 0);
    uint64_t divisor = (ay & fraction_mask) | (ey ? hidden_bit : 0);
    ex = ex ? ex : 1;
    ey = ey ? ey : 1;

    int shift = ex - ey;
    if (shift <= 11 && ey > 0 && divisor >= hidden_bit) {
        uint64_t r = (dividend << shift) % divisor;
        if (r == 0) {
            return bits_to_double(sign);
        }
        int lz = __builtin_clzll(r) - 11;
        int res_exp = ey - lz;
        if (res_exp > 0) {
            uint64_t mant = (r << lz) & fraction_mask;
            return bits_to_double(sign | ((uint64_t)res_exp << 52) | mant);
        }
        return bits_to_double(sign | (r >> (1 - res_exp)));
    }

    while (shift > 11 && dividend != 0) {
        dividend = (dividend << 11) % divisor;
        shift -= 11;
    }
    uint64_t remainder = dividend ? (dividend << shift) % divisor : 0;
    if (ey == 1) {
        return bits_to_double(remainder | sign);
    }
    double result;
    if (ey >= 53) {
        result = (double)remainder * bits_to_double((uint64_t)(ey - 52) << 52);
    } else {
        result = ((double)remainder * 0x1p-52) * bits_to_double((uint64_t)ey << 52);
    }
    return bits_to_double(double_to_bits(result) | sign);
}

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
__attribute__((target("sse4.1,fma")))
static double fmod_fma(double x, double y)
{
    uint64_t x_bits = double_to_bits(x);
    uint64_t sign = x_bits & (1ULL << 63);
    uint64_t ax = x_bits ^ sign;
    uint64_t ay = double_to_bits(y) & ~(1ULL << 63);
    int ex = (int)(ax >> 52);
    int ey = (int)(ay >> 52);

    /* A bounded exponent difference also bounds the quotient. When x
       is smaller with the same exponent, truncation yields zero. */
    if (__builtin_expect(ey != 0 && ex < 0x7ff && (unsigned)(ex - ey) <= 51U, 1)) {
        double ax_d = bits_to_double(ax);
        double ay_d = bits_to_double(ay);
        double q = __builtin_trunc(ax_d / ay_d);
        double r = __builtin_fma(-q, ay_d, ax_d);
        if (__builtin_expect(r < 0.0, 0)) {
            r += ay_d;
        } else if (__builtin_expect(r >= ay_d, 0)) {
            r -= ay_d;
        }
        return copysign(r, x);
    }
    return fmod_slow(x, sign, ax, ay);
}
#endif

static double fmod_generic(double x, double y)
{
    uint64_t x_bits = double_to_bits(x);
    uint64_t sign = x_bits & (1ULL << 63);
    uint64_t ax = x_bits ^ sign;
    uint64_t ay = double_to_bits(y) & ~(1ULL << 63);
    return fmod_slow(x, sign, ax, ay);
}

#if defined(IRIS_HAVE_IFUNC)
static double (*resolve_fmod(void))(double, double)
{
    return detect_fma() ? fmod_fma : fmod_generic;
}

double fmod(double x, double y) __attribute__((ifunc("resolve_fmod")));
#else
double fmod(double x, double y)
{
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    if (__builtin_expect(cpu_has_fma(), 1)) {
        return fmod_fma(x, y);
    }
#endif
    return fmod_generic(x, y);
}
#endif

float fmodf(float x, float y)
{
    return (float)fmod((double)x, (double)y);
}

double sqrt(double x)
{
    if (x < 0.0) {
        errno = EDOM;
        return (double)NAN;
    }
    if (isnan(x) || isinf(x) || x == 0.0) {
        return x;
    }
#if defined(__x86_64__)
    double result;
    __asm__("sqrtsd %1, %0" : "=x"(result) : "x"(x));
    return result;
#elif defined(__aarch64__)
    double result;
    __asm__("fsqrt %d0, %d1" : "=w"(result) : "w"(x));
    return result;
#else
    int e;
    double m = frexp(x, &e);
    if (e & 1) {
        m *= 2.0;
        e -= 1;
    }
    double y = 0.5 * (1.0 + m);
    for (int i = 0; i < 6; i++) {
        y = 0.5 * (y + m / y);
    }
    return ldexp(y, e / 2);
#endif
}

float sqrtf(float x)
{
    if (x < 0.0f) {
        errno = EDOM;
        return NAN;
    }
    if (isnan(x) || isinf(x) || x == 0.0f) {
        return x;
    }
#if defined(__x86_64__)
    float result;
    __asm__("sqrtss %1, %0" : "=x"(result) : "x"(x));
    return result;
#elif defined(__aarch64__)
    float result;
    __asm__("fsqrt %s0, %s1" : "=w"(result) : "w"(x));
    return result;
#else
    return (float)sqrt((double)x);
#endif
}

double hypot(double x, double y)
{
    if (isinf(x) || isinf(y)) {
        return (double)INFINITY;
    }
    if (isnan(x) || isnan(y)) {
        return (double)NAN;
    }
    double ax = fabs(x);
    double ay = fabs(y);
    if (ax < ay) {
        double tmp = ax;
        ax = ay;
        ay = tmp;
    }
    if (ax == 0.0) {
        return 0.0;
    }
    double ratio = ay / ax;
    return ax * sqrt(1.0 + ratio * ratio);
}

/* Rounded values of 2^(i/64) for 0 <= i < 64. */
static const double exp_scale[64] = {
    0x1.0000000000000p+0, 0x1.02c9a3e778061p+0, 0x1.059b0d3158574p+0, 0x1.0874518759bc8p+0,
    0x1.0b5586cf9890fp+0, 0x1.0e3ec32d3d1a2p+0, 0x1.11301d0125b51p+0, 0x1.1429aaea92de0p+0,
    0x1.172b83c7d517bp+0, 0x1.1a35beb6fcb75p+0, 0x1.1d4873168b9aap+0, 0x1.2063b88628cd6p+0,
    0x1.2387a6e756238p+0, 0x1.26b4565e27cddp+0, 0x1.29e9df51fdee1p+0, 0x1.2d285a6e4030bp+0,
    0x1.306fe0a31b715p+0, 0x1.33c08b26416ffp+0, 0x1.371a7373aa9cbp+0, 0x1.3a7db34e59ff7p+0,
    0x1.3dea64c123422p+0, 0x1.4160a21f72e2ap+0, 0x1.44e086061892dp+0, 0x1.486a2b5c13cd0p+0,
    0x1.4bfdad5362a27p+0, 0x1.4f9b2769d2ca7p+0, 0x1.5342b569d4f82p+0, 0x1.56f4736b527dap+0,
    0x1.5ab07dd485429p+0, 0x1.5e76f15ad2148p+0, 0x1.6247eb03a5585p+0, 0x1.6623882552225p+0,
    0x1.6a09e667f3bcdp+0, 0x1.6dfb23c651a2fp+0, 0x1.71f75e8ec5f74p+0, 0x1.75feb564267c9p+0,
    0x1.7a11473eb0187p+0, 0x1.7e2f336cf4e62p+0, 0x1.82589994cce13p+0, 0x1.868d99b4492edp+0,
    0x1.8ace5422aa0dbp+0, 0x1.8f1ae99157736p+0, 0x1.93737b0cdc5e5p+0, 0x1.97d829fde4e50p+0,
    0x1.9c49182a3f090p+0, 0x1.a0c667b5de565p+0, 0x1.a5503b23e255dp+0, 0x1.a9e6b5579fdbfp+0,
    0x1.ae89f995ad3adp+0, 0x1.b33a2b84f15fbp+0, 0x1.b7f76f2fb5e47p+0, 0x1.bcc1e904bc1d2p+0,
    0x1.c199bdd85529cp+0, 0x1.c67f12e57d14bp+0, 0x1.cb720dcef9069p+0, 0x1.d072d4a07897cp+0,
    0x1.d5818dcfba487p+0, 0x1.da9e603db3285p+0, 0x1.dfc97337b9b5fp+0, 0x1.e502ee78b3ff6p+0,
    0x1.ea4afa2a490dap+0, 0x1.efa1bee615a27p+0, 0x1.f50765b6e4540p+0, 0x1.fa7c1819e90d8p+0,
};

__attribute__((noinline, cold))
static double exp_special(double x, uint64_t magnitude)
{
    if (magnitude > 0x7ff0000000000000ULL) {
        return x;
    }
    if (x > 709.782712893384) {
        errno = ERANGE;
        return HUGE_VAL;
    }
    if (x < -745.1332191019412) {
        errno = ERANGE;
        return 0.0;
    }
    static const double inv_step = 1.44269504088896340736 * 64.0;
    static const double step_hi = 0.69314718036912381649 / 64.0;
    static const double step_lo = 1.90821492927058770002e-10 / 64.0;
    static const double magic = 0x1.8p52;

    double z = x * inv_step + magic;
    uint64_t z_bits = double_to_bits(z);
    double kd = z - magic;
    unsigned int index = (unsigned int)z_bits & 63U;
    int exponent = (int)((int64_t)(z_bits - double_to_bits(magic)) >> 6);
    double r = (x - kd * step_hi) - kd * step_lo;
    double r2 = r * r;
    double delta = r + r2 * (0.5 + r * (1.0 / 6.0) + r2 * (1.0 / 24.0 + r * (1.0 / 120.0)));
    double scale = exp_scale[index];

    return ldexp(scale + scale * delta, exponent);
}

static inline double exp_core(double x)
{
    uint64_t magnitude = double_to_bits(x) & 0x7fffffffffffffffULL;
    if (__builtin_expect(magnitude >= 0x4086200000000000ULL, 0)) {
        return exp_special(x, magnitude);
    }
    if (__builtin_expect(magnitude < 0x3c90000000000000ULL, 0)) { /* |x| < 2^-54 */
        return 1.0 + x;
    }
    static const double step_hi = 0.69314718036912381649 / 64.0;
    static const double step_lo = 1.90821492927058770002e-10 / 64.0;
    static const double inv_step = 1.44269504088896340736 * 64.0;
    static const double magic = 0x1.8p52;

    /* Round x * (64/ln2) to nearest integer via IEEE magic bias without int round-trip. */
    double z = x * inv_step + magic;
    uint64_t z_bits = double_to_bits(z);
    double kd = z - magic;
    unsigned int index = (unsigned int)z_bits & 63U;
    uint64_t exp_shift = (z_bits & ~63ULL) << 46;
    double r = (x - kd * step_hi) - kd * step_lo;

    /* Degree-5 Taylor polynomial over half a table step (|r| <= ln(2)/128). */
    double r2 = r * r;
    double low = 0.5 + r * (1.0 / 6.0);
    double high = 1.0 / 24.0 + r * (1.0 / 120.0);
    double delta = r + r2 * (low + r2 * high);
    double scale = bits_to_double(double_to_bits(exp_scale[index]) + exp_shift);

    return scale + scale * delta;
}

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
__attribute__((target("fma")))
static inline double fma_sd(double a, double b, double c)
{
    __asm__("vfmadd213sd %2, %1, %0" : "+x"(a) : "x"(b), "x"(c));
    return a;
}

__attribute__((target("fma")))
static inline double fnma_sd(double a, double b, double c)
{
    double r;
    __asm__("vfnmadd213sd %2, %1, %0" : "=x"(r) : "x"(b), "x"(c), "0"(a));
    return r;
}

__attribute__((target("fma")))
static inline double exp_core_fma(double x)
{
    uint64_t magnitude = double_to_bits(x) & 0x7fffffffffffffffULL;
    if (__builtin_expect(magnitude >= 0x4086200000000000ULL, 0)) {
        return exp_special(x, magnitude);
    }
    static const double step_hi = 0.69314718036912381649 / 64.0;
    static const double step_lo = 1.90821492927058770002e-10 / 64.0;
    static const double inv_step = 1.44269504088896340736 * 64.0;
    static const double magic = 0x1.8p52;

    double z = fma_sd(x, inv_step, magic);
    uint64_t z_bits = double_to_bits(z);
    double kd = z - magic;
    unsigned int index = (unsigned int)z_bits & 63U;
    uint64_t exp_shift = (z_bits & ~63ULL) << 46;
    double r = fnma_sd(kd, step_hi, x);
    r = fnma_sd(kd, step_lo, r);

    double r2 = r * r;
    double low = fma_sd(r, 1.0 / 6.0, 0.5);
    double high = fma_sd(r, 1.0 / 120.0, 1.0 / 24.0);
    double poly = fma_sd(r2, fma_sd(r2, high, low), 1.0 + r);
    double scale = bits_to_double(double_to_bits(exp_scale[index]) + exp_shift);

    return scale * poly;
}
#endif

static double exp_generic(double x)
{
    return exp_core(x);
}

#if defined(IRIS_HAVE_IFUNC)
__attribute__((target("fma")))
static double exp_fma(double x)
{
    return exp_core_fma(x);
}

static double (*resolve_exp(void))(double)
{
    return detect_fma() ? exp_fma : exp_generic;
}

double exp(double x) __attribute__((ifunc("resolve_exp")));
#else
double exp(double x)
{
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    if (__builtin_expect(cpu_has_fma(), 1)) {
        return exp_core_fma(x);
    }
#endif
    return exp_generic(x);
}
#endif

/*
 * 128-entry log table over [sqrt(2)/2, sqrt(2)].
 * The bin containing 1 uses inv_c = 1, log_c = 0 exactly to preserve accuracy near log(1) = 0.
 */
static const struct { double inv_c; double log_c; } log_table[128] = {
    { 0x1.690a9aed41336p+0, -0x1.60111baa659bdp-2 }, { 0x1.67103630e798dp+0, -0x1.5a70e7e2f8ad9p-2 },
    { 0x1.651b563da9bf9p+0, -0x1.54d8929d2d59bp-2 }, { 0x1.632be41b48593p+0, -0x1.4f4805f3fa86bp-2 },
    { 0x1.6141c9504cf0fp+0, -0x1.49bf2c5d395ffp-2 }, { 0x1.5f5cefdea3da8p+0, -0x1.443df0a7b107bp-2 },
    { 0x1.5d7d424051f7dp+0, -0x1.3ec43df92fa99p-2 }, { 0x1.5ba2ab64454d3p+0, -0x1.3951ffccb07ffp-2 },
    { 0x1.59cd16ab3f661p+0, -0x1.33e721f08e632p-2 }, { 0x1.57fc6fe4d8978p+0, -0x1.2e839084c27cbp-2 },
    { 0x1.5630a34c9b387p+0, -0x1.292737f92ebdfp-2 }, { 0x1.54699d8735f00p+0, -0x1.23d2050bf3bacp-2 },
    { 0x1.52a74b9fc443dp+0, -0x1.1e83e4c7d18e5p-2 }, { 0x1.50e99b052c9acp+0, -0x1.193cc4829372ep-2 },
    { 0x1.4f30798792edap+0, -0x1.13fc91db85b7ap-2 }, { 0x1.4d7bd555df6aap+0, -0x1.0ec33ab9f5c36p-2 },
    { 0x1.4bcb9cfb58562p+0, -0x1.0990ad4bbbd6cp-2 }, { 0x1.4a1fbf5d4e7b1p+0, -0x1.0464d803ce407p-2 },
    { 0x1.48782bb8db83bp+0, -0x1.fe7f5331bb79bp-3 }, { 0x1.46d4d1a0b19c6p+0, -0x1.f4422207f5712p-3 },
    { 0x1.4535a0fafbc46p+0, -0x1.ea11fafe8666dp-3 }, { 0x1.439a89ff4e3acp+0, -0x1.dfeebd093202ep-3 },
    { 0x1.42037d34a6793p+0, -0x1.d5d84798c0567p-3 }, { 0x1.40706b6f7a338p+0, -0x1.cbce7a988a5f3p-3 },
    { 0x1.3ee145cfd4da7p+0, -0x1.c1d1366c15d99p-3 }, { 0x1.3d55fdbf83227p+0, -0x1.b7e05becbfedap-3 },
    { 0x1.3bce84f04c163p+0, -0x1.adfbcc6776498p-3 }, { 0x1.3a4acd5a37403p+0, -0x1.a423699a7e3ebp-3 },
    { 0x1.38cac939df7b7p+0, -0x1.9a5715b3497b4p-3 }, { 0x1.374e6b0ed1ff8p+0, -0x1.9096b34c57fadp-3 },
    { 0x1.35d5a599f940cp+0, -0x1.86e2256b26d04p-3 }, { 0x1.34606bdc13400p+0, -0x1.7d394f7e2b69cp-3 },
    { 0x1.32eeb11432eafp+0, -0x1.739c155adaf66p-3 }, { 0x1.318068be4c2fcp+0, -0x1.6a0a5b3bbd953p-3 },
    { 0x1.30158691ca6b9p+0, -0x1.608405be8cfaap-3 }, { 0x1.2eadfe8030ddep+0, -0x1.5708f9e25e396p-3 },
    { 0x1.2d49c4b3c4cebp+0, -0x1.4d991d05d6616p-3 }, { 0x1.2be8cd8e4116ep+0, -0x1.443454e569a76p-3 },
    { 0x1.2a8b0da792bfap+0, -0x1.3ada8799a4cc2p-3 }, { 0x1.293079cc9e6dfp+0, -0x1.318b9b95807abp-3 },
    { 0x1.27d906fe0e535p+0, -0x1.284777a4be599p-3 }, { 0x1.2684aa6f285f8p+0, -0x1.1f0e02ea4f8aep-3 },
    { 0x1.25335984ac702p+0, -0x1.15df24dec45afp-3 }, { 0x1.23e509d3ba3fap+0, -0x1.0cbac54ec4de3p-3 },
    { 0x1.2299b120bed51p+0, -0x1.03a0cc5992417p-3 }, { 0x1.2151455e6939bp+0, -0x1.f52244df2122ep-4 },
    { 0x1.200bbcaca63adp+0, -0x1.e31760a1b180dp-4 }, { 0x1.1ec90d57a3019p+0, -0x1.d120be17a5640p-4 },
    { 0x1.1d892dd6d649cp+0, -0x1.bf3e2ff7ae2fdp-4 }, { 0x1.1c4c14cc10057p+0, -0x1.ad6f898fb1d5fp-4 },
    { 0x1.1b11b9028f3b8p+0, -0x1.9bb49ec22c9c4p-4 }, { 0x1.19da116e1df02p+0, -0x1.8a0d4403a1541p-4 },
    { 0x1.18a5152a32ea2p+0, -0x1.78794e5817a3ep-4 }, { 0x1.1772bb791927cp+0, -0x1.66f89350a806fp-4 },
    { 0x1.1642fbc31cd79p+0, -0x1.558ae90915297p-4 }, { 0x1.1515cd95bdab9p+0, -0x1.443026257249ep-4 },
    { 0x1.13eb28a2e65f2p+0, -0x1.32e821cfd64b4p-4 }, { 0x1.12c304c02946fp+0, -0x1.21b2b3b61b26fp-4 },
    { 0x1.119d59e601c75p+0, -0x1.108fb407a96d9p-4 }, { 0x1.107a202f1a8a5p+0, -0x1.fefdf6e69f159p-5 },
    { 0x1.0f594fd798544p+0, -0x1.dd00c64a49007p-5 }, { 0x1.0e3ae13c69530p+0, -0x1.bb278988eb9e8p-5 },
    { 0x1.0d1eccda98c85p+0, -0x1.9971f4e38095dp-5 }, { 0x1.0c050b4ea6ee7p+0, -0x1.77dfbd896719ep-5 },
    { 0x1.0aed9553e4f84p+0, -0x1.567099947f975p-5 }, { 0x1.09d863c3d50f9p+0, -0x1.352440055b9fap-5 },
    { 0x1.08c56f958e344p+0, -0x1.13fa68bf81967p-5 }, { 0x1.07b4b1dd23e05p+0, -0x1.e5e5990b874cap-6 },
    { 0x1.06a623cb1155cp+0, -0x1.a41a49ed530cdp-6 }, { 0x1.0599beaba87c5p+0, -0x1.62925911d939dp-6 },
    { 0x1.048f7be684357p+0, -0x1.214d3d100c1c4p-6 }, { 0x1.038754fdfe0e1p+0, -0x1.c094dc43392c8p-7 },
    { 0x1.0281438ea7364p+0, -0x1.3f12cc38b6d54p-7 }, { 0x1.017d414ec4a7ap+0, -0x1.7c2681aeef80bp-8 },
    { 0x1.0000000000000p+0, 0x0.0p+0 }, { 0x1.fdee5952551eap-1, 0x1.095cafdf35de6p-8 },
    { 0x1.f9fe734bfba8dp-1, 0x1.82a8e46f2452bp-7 }, { 0x1.f61dff0bf581bp-1, 0x1.3f57af16fa04ap-6 },
    { 0x1.f24ca2626886ap-1, 0x1.bc64b3b2d2378p-6 }, { 0x1.ee8a05d85e704p-1, 0x1.1c3f9d79ce23bp-5 },
    { 0x1.ead5d495abff0p-1, 0x1.59d5751c3ec70p-5 }, { 0x1.e72fbc480224fp-1, 0x1.96f5a8fde70a7p-5 },
    { 0x1.e3976d0b19c73p-1, 0x1.d3a1f738c7af3p-5 }, { 0x1.e00c9951eb9a3p-1, 0x1.07ee0a0803fb5p-4 },
    { 0x1.dc8ef5d0e6739p-1, 0x1.25d2d51cbf364p-4 }, { 0x1.d91e39691734bp-1, 0x1.43802d9247dadp-4 },
    { 0x1.d5ba1d14362fdp-1, 0x1.60f6df9f4069cp-4 }, { 0x1.d2625bd18e988p-1, 0x1.7e37b31a2c697p-4 },
    { 0x1.cf16b293b5373p-1, 0x1.9b436b99363bfp-4 }, { 0x1.cbd6e02f0430cp-1, 0x1.b81ac890d6969p-4 },
    { 0x1.c8a2a548d246fp-1, 0x1.d4be8571699dbp-4 }, { 0x1.c579c4475c7adp-1, 0x1.f12f59c3bd139p-4 },
    { 0x1.c25c0142597eep-1, 0x1.06b6fca2513dap-3 }, { 0x1.bf4921f42eda7p-1, 0x1.14bd89ffc7c51p-3 },
    { 0x1.bc40edabc0124p-1, 0x1.22abab342b632p-3 }, { 0x1.b9432d3ed094fp-1, 0x1.3081b4ba00db4p-3 },
    { 0x1.b64faafcf18b3p-1, 0x1.3e3ff9586acccp-3 }, { 0x1.b36632a2f50aap-1, 0x1.4be6ca2ec596cp-3 },
    { 0x1.b086914ee0822p-1, 0x1.597676bfe0d62p-3 }, { 0x1.adb0957458889p-1, 0x1.66ef4cfcda60fp-3 },
    { 0x1.aae40ed180849p-1, 0x1.7451994f9e727p-3 }, { 0x1.a820ce6448eeep-1, 0x1.819da6a51092dp-3 },
    { 0x1.a566a6602733ep-1, 0x1.8ed3be76e09a6p-3 }, { 0x1.a2b56a24327b8p-1, 0x1.9bf428d50f0a8p-3 },
    { 0x1.a00cee31a0db4p-1, 0x1.a8ff2c6f23d1ap-3 }, { 0x1.9d6d0822a0b15p-1, 0x1.b5f50e9d1a6bdp-3 },
    { 0x1.9ad58ea18a1c0p-1, 0x1.c2d6136806318p-3 }, { 0x1.9846596064b77p-1, 0x1.cfa27d927185ap-3 },
    { 0x1.95bf4110bdf92p-1, 0x1.dc5a8ea07a767p-3 }, { 0x1.93401f5bccb19p-1, 0x1.e8fe86dfaf47dp-3 },
    { 0x1.90c8cedade65ep-1, 0x1.f58ea56ead439p-3 }, { 0x1.8e592b100b5cfp-1, 0x1.0105942242088p-2 },
    { 0x1.8bf1105f2e635p-1, 0x1.073a261befdefp-2 }, { 0x1.89905c071d6c9p-1, 0x1.0d652682fdc57p-2 },
    { 0x1.8736ec1b205c5p-1, 0x1.1386b2acafbbbp-2 }, { 0x1.84e49f7ca3623p-1, 0x1.199ee7683539dp-2 },
    { 0x1.829955d52272ep-1, 0x1.1fade101d585ap-2 }, { 0x1.8054ef904b85dp-1, 0x1.25b3bb4604249p-2 },
    { 0x1.7e174dd6555bfp-1, 0x1.2bb091845e402p-2 }, { 0x1.7be0528688acep-1, 0x1.31a47e9291cacp-2 },
    { 0x1.79afe031f9b30p-1, 0x1.378f9ccf2f2b1p-2 }, { 0x1.7785da167024cp-1, 0x1.3d720624662adp-2 },
    { 0x1.756224197bc28p-1, 0x1.434bd40aaedf2p-2 }, { 0x1.7344a2c3b3b2bp-1, 0x1.491d1f8b5f398p-2 },
    { 0x1.712d3b3c1efdcp-1, 0x1.4ee601432de93p-2 }, { 0x1.6f1bd343c48bep-1, 0x1.54a69164a32d5p-2 },
    { 0x1.6d105131611afp-1, 0x1.5a5ee7ba78344p-2 }, { 0x1.6b0a9bed41b36p-1, 0x1.600f1ba9e59bdp-2 },
};

/* The caller has checked that x is positive, normal, and finite. */
static inline double log_positive_bits(uint64_t bits, int adjustment)
{
    /* Shift the exponent boundary to sqrt(2) to keep m near one. */
    uint64_t offset = bits - 0x3fe6a09e667f3bcdULL;
    int k = (int)(offset >> 52);
    k = ((k ^ 2048) - 2048) + adjustment;
    double kd = (double)k;
    double m = bits_to_double((offset & 0x000fffffffffffffULL) + 0x3fe6a09e667f3bcdULL);
    unsigned int index = (unsigned int)(offset >> 45) & 127U;
    double inv_c = log_table[index].inv_c;
    double log_c = log_table[index].log_c;
    double r = m * inv_c - 1.0;

    /* log(1 + r), with |r| < 0.004; degree-5 Estrin polynomial. */
    double r2 = r * r;
    double c23 = -0.5 + r * (1.0 / 3.0);
    double c45 = -0.25 + r * (1.0 / 5.0);
    double correction = r + r2 * (c23 + r2 * c45);
    static const double ln2_hi = 0.69314718036912381649;
    static const double ln2_lo = 1.90821492927058770002e-10;
    double leading = kd * ln2_hi + log_c;

    return leading + (kd * ln2_lo + correction);
}

static inline double log_positive(double x)
{
    uint64_t bits = double_to_bits(x);
    int adjustment = 0;
    if (__builtin_expect(bits < (1ULL << 52), 0)) {
        bits = double_to_bits(x * 0x1p54);
        adjustment = -54;
    }
    return log_positive_bits(bits, adjustment);
}

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
__attribute__((target("fma")))
static inline double log_positive_bits_fma(uint64_t bits)
{
    uint64_t offset = bits - 0x3fe6a09e667f3bcdULL;
    int k = (int)(offset >> 52);
    k = (k ^ 2048) - 2048;
    double kd = (double)k;
    double m = bits_to_double((offset & 0x000fffffffffffffULL) + 0x3fe6a09e667f3bcdULL);
    unsigned int index = (unsigned int)(offset >> 45) & 127U;
    double inv_c = log_table[index].inv_c;
    double log_c = log_table[index].log_c;
    double r = fma_sd(m, inv_c, -1.0);

    double r2 = r * r;
    double c23 = fma_sd(r, 1.0 / 3.0, -0.5);
    double c45 = fma_sd(r, 1.0 / 5.0, -0.25);
    double correction = fma_sd(r2, fma_sd(r2, c45, c23), r);
    static const double ln2_hi = 0.69314718036912381649;
    static const double ln2_lo = 1.90821492927058770002e-10;
    double leading = fma_sd(kd, ln2_hi, log_c);

    return leading + fma_sd(kd, ln2_lo, correction);
}
#endif

static double log_generic(double x)
{
    uint64_t bits = double_to_bits(x);
    if (__builtin_expect(bits - 0x0010000000000000ULL < 0x7fe0000000000000ULL, 1)) {
        return log_positive_bits(bits, 0);
    }
    if (bits - 1 < 0x000fffffffffffffULL) {
        return log_positive_bits(double_to_bits(x * 0x1p54), -54);
    }
    if (isnan(x) || x == HUGE_VAL) {
        return x;
    }
    if (x == 0.0) {
        errno = ERANGE;
        return -HUGE_VAL;
    }
    errno = EDOM;
    return (double)NAN;
}

#if defined(IRIS_HAVE_IFUNC)
__attribute__((target("fma")))
static double log_fma(double x)
{
    uint64_t bits = double_to_bits(x);
    if (__builtin_expect(bits - 0x0010000000000000ULL < 0x7fe0000000000000ULL, 1)) {
        return log_positive_bits_fma(bits);
    }
    return log_generic(x);
}

static double (*resolve_log(void))(double)
{
    return detect_fma() ? log_fma : log_generic;
}

double log(double x) __attribute__((ifunc("resolve_log")));
#else
double log(double x)
{
    uint64_t bits = double_to_bits(x);
    if (__builtin_expect(bits - 0x0010000000000000ULL < 0x7fe0000000000000ULL, 1)) {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
        if (__builtin_expect(cpu_has_fma(), 1)) {
            return log_positive_bits_fma(bits);
        }
#endif
        return log_positive_bits(bits, 0);
    }
    return log_generic(x);
}
#endif

double log2(double x)
{
    /* Avoid rounding through the natural logarithm for powers of two. */
    int exponent;
    if (frexp(x, &exponent) == 0.5) return exponent - 1;
    return log(x) * M_LOG2E;
}

double log10(double x)
{
    return log(x) * M_LOG10E;
}

__attribute__((noinline, cold))
static double pow_slow(double x, double y)
{
    if (y == 0.0) {
        return 1.0;
    }
    if (x == 1.0) {
        return 1.0;
    }
    if (isnan(x) || isnan(y)) {
        return (double)NAN;
    }
    if (x == 0.0) {
        double dummy;
        int odd_int = (modf(y, &dummy) == 0.0) && (fmod(fabs(y), 2.0) == 1.0);
        if (y < 0.0) {
            errno = ERANGE;
            return odd_int ? copysign(HUGE_VAL, x) : HUGE_VAL;
        }
        return odd_int ? copysign(0.0, x) : 0.0;
    }
    if (isinf(y)) {
        double ax = fabs(x);
        if (ax == 1.0) {
            return 1.0;
        }
        if ((ax > 1.0) == (y > 0.0)) {
            return HUGE_VAL;
        }
        return 0.0;
    }
    if (isinf(x)) {
        double dummy;
        int odd_int = (modf(y, &dummy) == 0.0) && (fmod(fabs(y), 2.0) == 1.0);
        if (y < 0.0) {
            return (x < 0.0 && odd_int) ? -0.0 : 0.0;
        }
        return (x < 0.0 && odd_int) ? -HUGE_VAL : HUGE_VAL;
    }

    int negate = 0;
    if (x < 0.0) {
        double dummy;
        if (modf(y, &dummy) != 0.0) {
            errno = EDOM;
            return (double)NAN;
        }
        if (fmod(fabs(y), 2.0) == 1.0) {
            negate = 1;
        }
        x = -x;
    }

    double result = exp_core(y * log_positive(x));
    return negate ? -result : result;
}

#if defined(IRIS_HAVE_IFUNC)
static double pow_generic(double x, double y)
{
    uint64_t ix = double_to_bits(x);
    uint64_t iy = double_to_bits(y);

    if (__builtin_expect(
            (ix - 0x0010000000000000ULL < 0x7fe0000000000000ULL) &&
            ((iy & 0x7fffffffffffffffULL) - 1ULL < 0x7fefffffffffffffULL), 1)) {
        return exp_core(y * log_positive_bits(ix, 0));
    }
    return pow_slow(x, y);
}

__attribute__((target("fma")))
static double pow_fma(double x, double y)
{
    uint64_t ix = double_to_bits(x);
    uint64_t iy = double_to_bits(y);

    if (__builtin_expect(
            (ix - 0x0010000000000000ULL < 0x7fe0000000000000ULL) &&
            ((iy & 0x7fffffffffffffffULL) - 1ULL < 0x7fefffffffffffffULL), 1)) {
        return exp_core_fma(y * log_positive_bits_fma(ix));
    }
    return pow_slow(x, y);
}

static double (*resolve_pow(void))(double, double)
{
    return detect_fma() ? pow_fma : pow_generic;
}

double pow(double x, double y) __attribute__((ifunc("resolve_pow")));
#else
double pow(double x, double y)
{
    uint64_t ix = double_to_bits(x);
    uint64_t iy = double_to_bits(y);

    if (__builtin_expect(
            (ix - 0x0010000000000000ULL < 0x7fe0000000000000ULL) &&
            ((iy & 0x7fffffffffffffffULL) - 1ULL < 0x7fefffffffffffffULL), 1)) {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
        if (__builtin_expect(cpu_has_fma(), 1)) {
            return exp_core_fma(y * log_positive_bits_fma(ix));
        }
#endif
        return exp_core(y * log_positive_bits(ix, 0));
    }
    return pow_slow(x, y);
}
#endif

/* Reduces x into [-pi/4, pi/4] and returns quadrant mod 4. */
static int reduce_trig(double x, double *reduced)
{
    static const double two_over_pi = 0.63661977236758134308;
    static const double pi_2_hi = 1.57079632679489655800e+00;
    static const double pi_2_mid = 6.12323399573676603587e-17;

    double qf = round(x * two_over_pi);
    long long q = (long long)qf;
    *reduced = (x - qf * pi_2_hi) - qf * pi_2_mid;
    return (int)(q & 3);
}

static double sin_poly(double x)
{
    double x2 = x * x;
    return x * (1.0 + x2 * (-1.0 / 6.0 + x2 * (1.0 / 120.0 +
        x2 * (-1.0 / 5040.0 + x2 * (1.0 / 362880.0 +
        x2 * (-1.0 / 39916800.0 + x2 * (1.0 / 6227020800.0)))))));
}

static double cos_poly(double x)
{
    double x2 = x * x;
    return 1.0 + x2 * (-0.5 + x2 * (1.0 / 24.0 + x2 * (-1.0 / 720.0 +
        x2 * (1.0 / 40320.0 + x2 * (-1.0 / 3628800.0 +
        x2 * (1.0 / 479001600.0))))));
}

double sin(double x)
{
    if (isnan(x) || isinf(x)) {
        if (isinf(x)) {
            errno = EDOM;
        }
        return (double)NAN;
    }
    if (x == 0.0) {
        return x;
    }
    double r;
    int q = reduce_trig(x, &r);
    switch (q) {
    case 0:
        return sin_poly(r);
    case 1:
        return cos_poly(r);
    case 2:
        return -sin_poly(r);
    default:
        return -cos_poly(r);
    }
}

double cos(double x)
{
    if (isnan(x) || isinf(x)) {
        if (isinf(x)) {
            errno = EDOM;
        }
        return (double)NAN;
    }
    double r;
    int q = reduce_trig(x, &r);
    switch (q) {
    case 0:
        return cos_poly(r);
    case 1:
        return -sin_poly(r);
    case 2:
        return -cos_poly(r);
    default:
        return sin_poly(r);
    }
}

double tan(double x)
{
    if (isnan(x) || isinf(x)) {
        if (isinf(x)) {
            errno = EDOM;
        }
        return (double)NAN;
    }
    double r;
    int q = reduce_trig(x, &r);
    double s = sin_poly(r);
    double c = cos_poly(r);
    if ((q & 1) == 0) {
        return s / c;
    }
    return -c / s;
}

double atan(double x)
{
    if (isnan(x)) {
        return x;
    }
    if (isinf(x)) {
        return copysign(M_PI_2, x);
    }
    int negative = 0;
    if (x < 0.0) {
        negative = 1;
        x = -x;
    }

    int inverted = 0;
    if (x > 1.0) {
        x = 1.0 / x;
        inverted = 1;
    }

    int shifted = 0;
    if (x > 0.2679491924311227) { /* tan(pi/12) */
        x = (x * 1.7320508075688772 - 1.0) / (x + 1.7320508075688772);
        shifted = 1;
    }

    double x2 = x * x;
    double result = x * (1.0 + x2 * (-1.0 / 3.0 + x2 * (1.0 / 5.0 +
        x2 * (-1.0 / 7.0 + x2 * (1.0 / 9.0 + x2 * (-1.0 / 11.0 +
        x2 * (1.0 / 13.0 + x2 * (-1.0 / 15.0 + x2 * (1.0 / 17.0)))))))));

    if (shifted) {
        result += M_PI / 6.0;
    }
    if (inverted) {
        result = M_PI_2 - result;
    }
    return negative ? -result : result;
}

double atan2(double y, double x)
{
    if (isnan(x) || isnan(y)) {
        return (double)NAN;
    }
    if (x > 0.0) {
        return atan(y / x);
    }
    if (x < 0.0) {
        return y >= 0.0 ? atan(y / x) + M_PI : atan(y / x) - M_PI;
    }
    if (y > 0.0) {
        return M_PI_2;
    }
    if (y < 0.0) {
        return -M_PI_2;
    }
    return signbit(x) ? copysign(M_PI, y) : copysign(0.0, y);
}

double asin(double x)
{
    if (isnan(x)) {
        return x;
    }
    if (x < -1.0 || x > 1.0) {
        errno = EDOM;
        return (double)NAN;
    }
    if (x == 1.0) {
        return M_PI_2;
    }
    if (x == -1.0) {
        return -M_PI_2;
    }
    return atan2(x, sqrt(1.0 - x * x));
}

double acos(double x)
{
    if (isnan(x)) {
        return x;
    }
    if (x < -1.0 || x > 1.0) {
        errno = EDOM;
        return (double)NAN;
    }
    return atan2(sqrt(1.0 - x * x), x);
}

double sinh(double x)
{
    if (isnan(x) || isinf(x) || x == 0.0) {
        return x;
    }
    if (fabs(x) < 1e-4) {
        double x2 = x * x;
        return x * (1.0 + x2 * (1.0 / 6.0 + x2 / 120.0));
    }
    return 0.5 * (exp(x) - exp(-x));
}

double cosh(double x)
{
    if (isnan(x)) {
        return x;
    }
    if (isinf(x)) {
        return HUGE_VAL;
    }
    return 0.5 * (exp(x) + exp(-x));
}

double tanh(double x)
{
    if (isnan(x) || x == 0.0) {
        return x;
    }
    if (x > 22.0) {
        return 1.0;
    }
    if (x < -22.0) {
        return -1.0;
    }
    if (fabs(x) < 1e-4) {
        double x2 = x * x;
        return x * (1.0 - x2 / 3.0);
    }
    double e2x = exp(2.0 * x);
    return (e2x - 1.0) / (e2x + 1.0);
}
