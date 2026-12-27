#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int approx_equal(double a, double b, double tol)
{
    return fabs(a - b) <= tol;
}

static int compare_ints(const void *left, const void *right)
{
    int a = *(const int *)left;
    int b = *(const int *)right;
    return (a > b) - (a < b);
}

static jmp_buf jump_env;
static volatile int jump_count;

static void trigger_longjmp(int code)
{
    longjmp(jump_env, code);
}

int main(void)
{
    /* setjmp / longjmp */
    jump_count = 0;
    int jmp_val = setjmp(jump_env);
    if (jmp_val == 0) {
        jump_count = 1;
        trigger_longjmp(42);
        return 1;
    }
    if (jmp_val != 42 || jump_count != 1) {
        return 2;
    }
    /* longjmp(..., 0) must return 1 */
    jmp_val = setjmp(jump_env);
    if (jmp_val == 0) {
        trigger_longjmp(0);
        return 3;
    }
    if (jmp_val != 1) {
        return 4;
    }

    /* assert.h */
    assert(1 + 1 == 2);
    static_assert(sizeof(int) == 4, "int must be 32-bit");

    /* inttypes.h */
    if (imaxabs(-1234567890123LL) != 1234567890123LL) {
        return 5;
    }
    imaxdiv_t div_res = imaxdiv(29, 5);
    if (div_res.quot != 5 || div_res.rem != 4) {
        return 6;
    }
    char *end = NULL;
    if (strtoimax("-9223372036854775807", &end, 10) != -9223372036854775807LL ||
        *end != '\0') {
        return 7;
    }
    if (strtoumax("18446744073709551615", &end, 10) != UINT64_MAX || *end != '\0') {
        return 8;
    }
    char pri_buf[64];
    snprintf(pri_buf, sizeof(pri_buf), "%" PRId64 ":%" PRIx64,
        (int64_t)-42, (uint64_t)0xdeadbeefULL);
    if (strcmp(pri_buf, "-42:deadbeef") != 0) {
        return 9;
    }

    /* math.h */
    if (!isnan(NAN) || isnan(1.0) || !isinf(INFINITY) || !isinf(-INFINITY) ||
        !isfinite(1.5) || isfinite(INFINITY) || !signbit(-0.0) || signbit(0.0)) {
        return 10;
    }
    if (fabs(-3.5) != 3.5 || fabsf(-2.25f) != 2.25f ||
        copysign(5.0, -1.0) != -5.0 || copysign(-5.0, 1.0) != 5.0) {
        return 11;
    }
    if (floor(2.9) != 2.0 || floor(-2.1) != -3.0 ||
        ceil(2.1) != 3.0 || ceil(-2.9) != -2.0 ||
        trunc(-2.9) != -2.0 || round(2.5) != 3.0 || round(-2.5) != -3.0) {
        return 12;
    }
    double ipart = 0.0;
    double frac = modf(-3.25, &ipart);
    if (ipart != -3.0 || !approx_equal(frac, -0.25, 1e-12)) {
        return 13;
    }
    int exp_out = 0;
    double mant = frexp(12.0, &exp_out);
    if (mant != 0.75 || exp_out != 4 || ldexp(0.75, 4) != 12.0) {
        return 14;
    }
    if (!approx_equal(fmod(5.3, 2.0), 1.3, 1e-12) ||
        fmod(-1.25, 1.5) != -1.25 || fmod(1.5, -1.25) != 0.25 ||
        fmod(0x1p100, 3.0) != 1.0 ||
        fmod(0x1p-1022, 0x0.0000000000003p-1022) != 0x1p-1074 ||
        !signbit(fmod(-4.0, 2.0)) ||
        !approx_equal(sqrt(2.0), M_SQRT2, 1e-14) ||
        !approx_equal(hypot(3.0, 4.0), 5.0, 1e-14)) {
        return 15;
    }
    if (!approx_equal(exp(1.0), M_E, 1e-12) ||
        exp(-745.0) != 0x1p-1074 ||
        log(1.0) != 0.0 ||
        !approx_equal(log(0x1p-1074), -1074.0 * M_LN2, 1e-12) ||
        !approx_equal(log(1.0 + 0x1p-52), 0x1p-52, 0x1p-103) ||
        !approx_equal(log(M_E), 1.0, 1e-12) ||
        !approx_equal(log2(1024.0), 10.0, 1e-12) ||
        !approx_equal(log10(1000.0), 3.0, 1e-12) ||
        !approx_equal(pow(2.0, 10.0), 1024.0, 1e-10) ||
        !approx_equal(pow(-2.0, 3.0), -8.0, 1e-12)) {
        return 16;
    }
    if (!approx_equal(sin(M_PI / 6.0), 0.5, 1e-12) ||
        !approx_equal(cos(M_PI / 3.0), 0.5, 1e-12) ||
        !approx_equal(tan(M_PI / 4.0), 1.0, 1e-12) ||
        !approx_equal(atan(1.0), M_PI_4, 1e-12) ||
        !approx_equal(atan2(1.0, -1.0), 3.0 * M_PI_4, 1e-12) ||
        !approx_equal(asin(0.5), M_PI / 6.0, 1e-12) ||
        !approx_equal(acos(0.5), M_PI / 3.0, 1e-12)) {
        return 17;
    }
    if (!approx_equal(sinh(0.0), 0.0, 1e-12) ||
        !approx_equal(cosh(0.0), 1.0, 1e-12) ||
        !approx_equal(tanh(0.0), 0.0, 1e-12)) {
        return 18;
    }

    /* string.h helpers: strdup, strndup, strtok, strtok_r */
    char *dup1 = strdup("iris-libc");
    char *dup2 = strndup("iris-libc", 4);
    if (dup1 == NULL || dup2 == NULL ||
        strcmp(dup1, "iris-libc") != 0 || strcmp(dup2, "iris") != 0) {
        return 19;
    }
    free(dup1);
    free(dup2);

    char tok_buf[] = ",,alpha:beta::gamma,";
    char *save = NULL;
    char *t1 = strtok_r(tok_buf, ",:", &save);
    char *t2 = strtok_r(NULL, ",:", &save);
    char *t3 = strtok_r(NULL, ",:", &save);
    char *t4 = strtok_r(NULL, ",:", &save);
    if (t1 == NULL || strcmp(t1, "alpha") != 0 ||
        t2 == NULL || strcmp(t2, "beta") != 0 ||
        t3 == NULL || strcmp(t3, "gamma") != 0 ||
        t4 != NULL) {
        return 20;
    }
    char tok_buf2[] = "one two";
    if (strcmp(strtok(tok_buf2, " "), "one") != 0 ||
        strcmp(strtok(NULL, " "), "two") != 0 ||
        strtok(NULL, " ") != NULL) {
        return 21;
    }

    /* stdlib.h helpers: llabs, strtoll, strtoull, rand, srand, bsearch, setenv, unsetenv */
    if (llabs(-999999999999LL) != 999999999999LL) {
        return 22;
    }
    if (strtoll("  -0x1f", &end, 0) != -31 || *end != '\0') {
        return 23;
    }
    errno = 0;
    if (strtoll("-9223372036854775808!", &end, 10) != LLONG_MIN ||
        *end != '!' || errno != 0 ||
        strtoll("9223372036854775808!", &end, 10) != LLONG_MAX ||
        *end != '!' || errno != ERANGE) {
        return 23;
    }
    if (strtoull("18446744073709551615", &end, 10) != ULLONG_MAX || *end != '\0') {
        return 24;
    }
    srand(12345U);
    int r1 = rand();
    int r2 = rand();
    srand(12345U);
    if (rand() != r1 || rand() != r2 || r1 < 0 || r1 > RAND_MAX) {
        return 25;
    }

    int sorted[] = { 2, 5, 8, 12, 16, 23, 38 };
    int key_found = 16;
    int key_missing = 15;
    int *found = (int *)bsearch(&key_found, sorted, 7, sizeof(int), compare_ints);
    int *missing = (int *)bsearch(&key_missing, sorted, 7, sizeof(int), compare_ints);
    if (found != &sorted[4] || missing != NULL) {
        return 26;
    }

    if (setenv("IRIS_TEST_VAR", "hello", 1) != 0 ||
        getenv("IRIS_TEST_VAR") == NULL ||
        strcmp(getenv("IRIS_TEST_VAR"), "hello") != 0) {
        return 27;
    }
    if (setenv("IRIS_TEST_VAR", "ignored", 0) != 0 ||
        strcmp(getenv("IRIS_TEST_VAR"), "hello") != 0) {
        return 28;
    }
    if (setenv("IRIS_TEST_VAR", "updated", 1) != 0 ||
        strcmp(getenv("IRIS_TEST_VAR"), "updated") != 0) {
        return 29;
    }
    if (unsetenv("IRIS_TEST_VAR") != 0 || getenv("IRIS_TEST_VAR") != NULL) {
        return 30;
    }
    if (setenv("Q_", "longer name", 1) != 0 || setenv("Q", "q", 1) != 0 ||
        getenv("Q") == NULL || strcmp(getenv("Q"), "q") != 0 ||
        unsetenv("Q") != 0 || getenv("Q") != NULL || unsetenv("Q_") != 0) {
        return 30;
    }

    /* stdio.h helpers: fdopen, fileno */
    if (fileno(stdout) != STDOUT_FILENO || fileno(stdin) != STDIN_FILENO) {
        return 31;
    }
    char tmp_path[] = "/tmp/iris_c11_XXXXXX";
    int tmp_fd = mkstemp(tmp_path);
    if (tmp_fd < 0) {
        return 32;
    }
    FILE *fp = fdopen(tmp_fd, "w+");
    if (fp == NULL || fileno(fp) != tmp_fd) {
        close(tmp_fd);
        unlink(tmp_path);
        return 33;
    }
    fputs("c11-ok", fp);
    rewind(fp);
    char read_buf[16] = { 0 };
    if (fgets(read_buf, sizeof(read_buf), fp) == NULL ||
        strcmp(read_buf, "c11-ok") != 0) {
        fclose(fp);
        unlink(tmp_path);
        return 34;
    }
    fclose(fp);
    unlink(tmp_path);

    return 0;
}
