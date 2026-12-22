#define _POSIX_C_SOURCE 200809L

#include "bench_common.h"

#include <inttypes.h>
#include <math.h>
#include <setjmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define C11_ITERATIONS 20000U
#define MATH_ITERATIONS 40000U

typedef uint64_t iris_jmp_buf[8];
__attribute__((returns_twice)) extern int iris_setjmp(iris_jmp_buf env);
_Noreturn extern void iris_longjmp(iris_jmp_buf env, int val);

extern double iris_sqrt(double x);
extern double iris_floor(double x);
extern double iris_ceil(double x);
extern double iris_fmod(double x, double y);
extern double iris_exp(double x);
extern double iris_log(double x);
extern double iris_pow(double x, double y);
extern double iris_sin(double x);
extern double iris_cos(double x);
extern double iris_atan2(double y, double x);

extern char *iris_strdup(const char *string);
extern char *iris_strtok_r(char *restrict string,
    const char *restrict delimiters, char **restrict save_pointer);
extern void iris_free(void *pointer);

extern long long iris_strtoll(const char *restrict string,
    char **restrict end_pointer, int base);
extern unsigned long long iris_strtoull(const char *restrict string,
    char **restrict end_pointer, int base);
extern int iris_rand(void);
extern void iris_srand(unsigned int seed);
extern void *iris_bsearch(const void *key, const void *base, size_t count,
    size_t size, int (*compare)(const void *, const void *));
extern int iris_setenv(const char *name, const char *value, int overwrite);
extern int iris_unsetenv(const char *name);
extern char *iris_getenv(const char *name);

static volatile double math_sink;
static volatile size_t c11_sink;

typedef double (*math_unary_fn)(double);
typedef double (*math_binary_fn)(double, double);
typedef double (*bench_fn)(size_t iterations);

static double time_math_unary(size_t iterations, math_unary_fn fn, double base)
{
    struct timespec start;
    struct timespec end;
    double acc = 0.0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        acc += fn(base + (double)(i & 255U) * 0.005);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    math_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_math_binary(size_t iterations, math_binary_fn fn,
    double a, double b)
{
    struct timespec start;
    struct timespec end;
    double acc = 0.0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        acc += fn(a + (double)(i & 63U) * 0.01, b + (double)(i & 15U) * 0.05);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    math_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_host_sqrt(size_t iterations) { return time_math_unary(iterations, sqrt, 1.5); }
static double time_iris_sqrt(size_t iterations) { return time_math_unary(iterations, iris_sqrt, 1.5); }
static double time_host_floor(size_t iterations) { return time_math_unary(iterations, floor, -12.3); }
static double time_iris_floor(size_t iterations) { return time_math_unary(iterations, iris_floor, -12.3); }
static double time_host_ceil(size_t iterations) { return time_math_unary(iterations, ceil, -12.3); }
static double time_iris_ceil(size_t iterations) { return time_math_unary(iterations, iris_ceil, -12.3); }
static double time_host_exp(size_t iterations) { return time_math_unary(iterations, exp, 0.25); }
static double time_iris_exp(size_t iterations) { return time_math_unary(iterations, iris_exp, 0.25); }
static double time_host_log(size_t iterations) { return time_math_unary(iterations, log, 1.5); }
static double time_iris_log(size_t iterations) { return time_math_unary(iterations, iris_log, 1.5); }
static double time_host_sin(size_t iterations) { return time_math_unary(iterations, sin, 0.2); }
static double time_iris_sin(size_t iterations) { return time_math_unary(iterations, iris_sin, 0.2); }
static double time_host_cos(size_t iterations) { return time_math_unary(iterations, cos, 0.2); }
static double time_iris_cos(size_t iterations) { return time_math_unary(iterations, iris_cos, 0.2); }
static double time_host_fmod(size_t iterations) { return time_math_binary(iterations, fmod, 17.5, 3.1); }
static double time_iris_fmod(size_t iterations) { return time_math_binary(iterations, iris_fmod, 17.5, 3.1); }
static double time_host_pow(size_t iterations) { return time_math_binary(iterations, pow, 1.5, 2.2); }
static double time_iris_pow(size_t iterations) { return time_math_binary(iterations, iris_pow, 1.5, 2.2); }
static double time_host_atan2(size_t iterations) { return time_math_binary(iterations, atan2, 1.1, 2.3); }
static double time_iris_atan2(size_t iterations) { return time_math_binary(iterations, iris_atan2, 1.1, 2.3); }

static double time_host_setjmp(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    jmp_buf env;
    volatile size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    while (acc < iterations) {
        if (setjmp(env) == 0) {
            longjmp(env, 1);
        } else {
            acc++;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_iris_setjmp(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    iris_jmp_buf env;
    volatile size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    while (acc < iterations) {
        if (iris_setjmp(env) == 0) {
            iris_longjmp(env, 1);
        } else {
            acc++;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_host_strdup(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        char *copy = strdup("iris-libc-c11-benchmark-string");
        acc += (size_t)(unsigned char)copy[0];
        free(copy);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_iris_strdup(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        char *copy = iris_strdup("iris-libc-c11-benchmark-string");
        acc += (size_t)(unsigned char)copy[0];
        iris_free(copy);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_host_strtok_r(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        char buf[] = "alpha,beta:gamma;delta";
        char *save = NULL;
        for (char *tok = strtok_r(buf, ",:;", &save); tok != NULL;
            tok = strtok_r(NULL, ",:;", &save)) {
            acc += (size_t)(unsigned char)tok[0];
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_iris_strtok_r(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        char buf[] = "alpha,beta:gamma;delta";
        char *save = NULL;
        for (char *tok = iris_strtok_r(buf, ",:;", &save); tok != NULL;
            tok = iris_strtok_r(NULL, ",:;", &save)) {
            acc += (size_t)(unsigned char)tok[0];
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_host_strtoll(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        char *endptr = NULL;
        acc += (size_t)strtoll("  -922337203685477580", &endptr, 10);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_iris_strtoll(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        char *endptr = NULL;
        acc += (size_t)iris_strtoll("  -922337203685477580", &endptr, 10);
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static int compare_ints(const void *left, const void *right)
{
    int a = *(const int *)left;
    int b = *(const int *)right;
    return (a > b) - (a < b);
}

typedef void *(*bsearch_fn)(const void *, const void *, size_t, size_t,
    int (*)(const void *, const void *));

static double time_bsearch(size_t iterations, bsearch_fn search)
{
    static const int table[64] = {
        0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30,
        32, 34, 36, 38, 40, 42, 44, 46, 48, 50, 52, 54, 56, 58, 60, 62,
        64, 66, 68, 70, 72, 74, 76, 78, 80, 82, 84, 86, 88, 90, 92, 94,
        96, 98, 100, 102, 104, 106, 108, 110, 112, 114, 116, 118, 120, 122, 124, 126
    };
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        int key = (int)((i & 63U) * 2U);
        const int *res = search(&key, table, 64, sizeof(int), compare_ints);
        acc += res != NULL ? (size_t)*res : 0U;
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_host_bsearch(size_t iterations)
{
    /* Benchmark the exported symbol even when the host header defines an inline. */
    static bsearch_fn volatile search = bsearch;
    return time_bsearch(iterations, search);
}

static double time_iris_bsearch(size_t iterations)
{
    static bsearch_fn volatile search = iris_bsearch;
    return time_bsearch(iterations, search);
}

static double time_host_rand(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    srand(1U);
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        acc += (size_t)rand();
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static double time_iris_rand(size_t iterations)
{
    struct timespec start;
    struct timespec end;
    size_t acc = 0;

    iris_srand(1U);
    clock_gettime(CLOCK_MONOTONIC, &start);
    for (size_t i = 0; i < iterations; i++) {
        acc += (size_t)iris_rand();
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    c11_sink += acc;
    return elapsed_nanoseconds(start, end) / (double)iterations;
}

static void report(const char *name, size_t iterations, bench_fn host_fn,
    bench_fn iris_fn)
{
    double host_samples[TRIALS];
    double iris_samples[TRIALS];

    for (size_t trial = 0; trial < TRIALS; trial++) {
        if ((trial & 1U) == 0) {
            host_samples[trial] = host_fn(iterations);
            iris_samples[trial] = iris_fn(iterations);
        } else {
            iris_samples[trial] = iris_fn(iterations);
            host_samples[trial] = host_fn(iterations);
        }
    }
    double host_median = median(host_samples);
    double iris_median = median(iris_samples);
    printf("| %-10s | %16.2f | %16.2f | %15.2fx |\n",
        name, host_median, iris_median,
        iris_median > 0.0 ? host_median / iris_median : 0.0);
}

int main(void)
{
    printf("Iris-libc C11 & math benchmark vs %s (median of %d trials)\n",
        BENCH_LIBC_NAME, TRIALS);
    puts("+------------+------------------+------------------+------------------+");
    printf("| Function   | %11s ns/op |      Iris ns/op |     Iris speedup |\n",
        BENCH_LIBC_NAME);
    puts("+------------+------------------+------------------+------------------+");

    report("sqrt", MATH_ITERATIONS, time_host_sqrt, time_iris_sqrt);
    report("floor", MATH_ITERATIONS, time_host_floor, time_iris_floor);
    report("ceil", MATH_ITERATIONS, time_host_ceil, time_iris_ceil);
    report("fmod", MATH_ITERATIONS, time_host_fmod, time_iris_fmod);
    report("exp", MATH_ITERATIONS, time_host_exp, time_iris_exp);
    report("log", MATH_ITERATIONS, time_host_log, time_iris_log);
    report("pow", MATH_ITERATIONS, time_host_pow, time_iris_pow);
    report("sin", MATH_ITERATIONS, time_host_sin, time_iris_sin);
    report("cos", MATH_ITERATIONS, time_host_cos, time_iris_cos);
    report("atan2", MATH_ITERATIONS, time_host_atan2, time_iris_atan2);
    report("setjmp", C11_ITERATIONS, time_host_setjmp, time_iris_setjmp);
    report("strdup", C11_ITERATIONS, time_host_strdup, time_iris_strdup);
    report("strtok_r", C11_ITERATIONS, time_host_strtok_r, time_iris_strtok_r);
    report("strtoll", C11_ITERATIONS, time_host_strtoll, time_iris_strtoll);
    report("bsearch", C11_ITERATIONS, time_host_bsearch, time_iris_bsearch);
    report("rand", C11_ITERATIONS, time_host_rand, time_iris_rand);

    puts("+------------+------------------+------------------+------------------+");
    fprintf(stderr, "c11 benchmark checksum: %.2f / %zu\n", math_sink, c11_sink);
    return 0;
}
