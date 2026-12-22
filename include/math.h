#ifndef IRIS_MATH_H
#define IRIS_MATH_H

#include <stdint.h>

#define HUGE_VAL (__builtin_huge_val())
#define HUGE_VALF (__builtin_huge_valf())
#define INFINITY (__builtin_inff())
#define NAN (__builtin_nanf(""))

#define M_E 2.71828182845904523536
#define M_LOG2E 1.44269504088896340736
#define M_LOG10E 0.43429448190325182765
#define M_LN2 0.69314718055994530942
#define M_LN10 2.30258509299404568402
#define M_PI 3.14159265358979323846
#define M_PI_2 1.57079632679489661923
#define M_PI_4 0.78539816339744830962
#define M_1_PI 0.31830988618379067154
#define M_2_PI 0.63661977236758134308
#define M_SQRT2 1.41421356237309504880
#define M_SQRT1_2 0.70710678118654752440

#define FP_NAN 0
#define FP_INFINITE 1
#define FP_ZERO 2
#define FP_SUBNORMAL 3
#define FP_NORMAL 4

static inline uint64_t __iris_double_bits(double value)
{
    uint64_t bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static inline uint32_t __iris_float_bits(float value)
{
    uint32_t bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static inline int __iris_fpclassify_f(float value)
{
    uint32_t bits = __iris_float_bits(value) & 0x7fffffffU;
    if (bits == 0) {
        return FP_ZERO;
    }
    if (bits < 0x00800000U) {
        return FP_SUBNORMAL;
    }
    if (bits < 0x7f800000U) {
        return FP_NORMAL;
    }
    return bits == 0x7f800000U ? FP_INFINITE : FP_NAN;
}

static inline int __iris_fpclassify_d(double value)
{
    uint64_t bits = __iris_double_bits(value) & 0x7fffffffffffffffULL;
    if (bits == 0) {
        return FP_ZERO;
    }
    if (bits < 0x0010000000000000ULL) {
        return FP_SUBNORMAL;
    }
    if (bits < 0x7ff0000000000000ULL) {
        return FP_NORMAL;
    }
    return bits == 0x7ff0000000000000ULL ? FP_INFINITE : FP_NAN;
}

static inline int __iris_signbit_f(float value)
{
    return (int)(__iris_float_bits(value) >> 31);
}

static inline int __iris_signbit_d(double value)
{
    return (int)(__iris_double_bits(value) >> 63);
}

#define fpclassify(x) \
    (sizeof(x) == sizeof(float) ? __iris_fpclassify_f((float)(x)) : __iris_fpclassify_d((double)(x)))

#define isnan(x) (fpclassify(x) == FP_NAN)
#define isinf(x) (fpclassify(x) == FP_INFINITE)
#define isfinite(x) (fpclassify(x) > FP_INFINITE)
#define isnormal(x) (fpclassify(x) == FP_NORMAL)
#define signbit(x) \
    (sizeof(x) == sizeof(float) ? __iris_signbit_f((float)(x)) : __iris_signbit_d((double)(x)))

double fabs(double x);
float fabsf(float x);
double copysign(double x, double y);
float copysignf(float x, float y);

double floor(double x);
float floorf(float x);
double ceil(double x);
float ceilf(float x);
double trunc(double x);
float truncf(float x);
double round(double x);
float roundf(float x);

double fmod(double x, double y);
float fmodf(float x, float y);
double modf(double x, double *integer_part);
double frexp(double x, int *exponent);
double ldexp(double x, int exponent);

double sqrt(double x);
float sqrtf(float x);
double hypot(double x, double y);

double exp(double x);
double log(double x);
double log2(double x);
double log10(double x);
double pow(double x, double y);

double sin(double x);
double cos(double x);
double tan(double x);
double asin(double x);
double acos(double x);
double atan(double x);
double atan2(double y, double x);

double sinh(double x);
double cosh(double x);
double tanh(double x);

#endif
