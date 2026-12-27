#include <stdint.h>
#include <string.h>

#if defined(__x86_64__)
#include <immintrin.h>
#if defined(__GNUC__) || defined(__clang__)
#include <stdatomic.h>
#define IRIS_HAVE_AVX2 1
#if defined(__linux__) && defined(__GNUC__) && !defined(__clang__) && !defined(IRIS_DISABLE_IFUNC)
#define IRIS_HAVE_IFUNC 1
#endif
#endif
#endif

/* Big-endian integer order puts the earliest mismatch in the high bits.
   The first and last loads overlap for non-power-of-two lengths, keeping
   both loads inside the input even at a page boundary. */
static inline uint64_t load_ordered_word(const unsigned char *p)
{
    uint64_t word;
    __builtin_memcpy(&word, p, sizeof word);
    return __builtin_bswap64(word);
}

/* 4..15 bytes */
static inline int compare_short_words(const unsigned char *a, const unsigned char *b,
    size_t count)
{
    if (count >= 8) {
        uint64_t x = load_ordered_word(a), y = load_ordered_word(b);
        if (x == y) {
            x = load_ordered_word(a + (count - 8));
            y = load_ordered_word(b + (count - 8));
        }
        return (x > y) - (x < y);
    }
    uint32_t x, y;
    __builtin_memcpy(&x, a, 4);
    __builtin_memcpy(&y, b, 4);
    if (x == y) {
        __builtin_memcpy(&x, a + (count - 4), 4);
        __builtin_memcpy(&y, b + (count - 4), 4);
    }
    x = __builtin_bswap32(x);
    y = __builtin_bswap32(y);
    return (x > y) - (x < y);
}

/* Called only for the final 0..15 bytes. */
static inline int compare_bytes(const unsigned char *left, const unsigned char *right, size_t count)
{
    if (count >= 4) return compare_short_words(left, right, count);
    for (size_t index = 0; index < count; index++) {
        if (left[index] != right[index]) {
            return (int)left[index] - (int)right[index];
        }
    }
    return 0;
}

#if defined(__x86_64__)
static void *copy_sse2(unsigned char *output, const unsigned char *input, size_t count)
{
    size_t index = 0;

    for (; count - index >= 64; index += 64) {
        __m128i first = _mm_loadu_si128((const __m128i *)(input + index));
        __m128i second = _mm_loadu_si128((const __m128i *)(input + index + 16));
        __m128i third = _mm_loadu_si128((const __m128i *)(input + index + 32));
        __m128i fourth = _mm_loadu_si128((const __m128i *)(input + index + 48));
        _mm_storeu_si128((__m128i *)(output + index), first);
        _mm_storeu_si128((__m128i *)(output + index + 16), second);
        _mm_storeu_si128((__m128i *)(output + index + 32), third);
        _mm_storeu_si128((__m128i *)(output + index + 48), fourth);
    }
    for (; count - index >= 16; index += 16) {
        __m128i value = _mm_loadu_si128((const __m128i *)(input + index));
        _mm_storeu_si128((__m128i *)(output + index), value);
    }
    for (; index < count; index++) {
        output[index] = input[index];
    }

    return output;
}

static void *move_sse2(unsigned char *output, const unsigned char *input, size_t count)
{
    if ((uintptr_t)output < (uintptr_t)input) {
        size_t index = 0;

        for (; count - index >= 64; index += 64) {
            __m128i first = _mm_loadu_si128((const __m128i *)(input + index));
            __m128i second = _mm_loadu_si128((const __m128i *)(input + index + 16));
            __m128i third = _mm_loadu_si128((const __m128i *)(input + index + 32));
            __m128i fourth = _mm_loadu_si128((const __m128i *)(input + index + 48));
            _mm_storeu_si128((__m128i *)(output + index), first);
            _mm_storeu_si128((__m128i *)(output + index + 16), second);
            _mm_storeu_si128((__m128i *)(output + index + 32), third);
            _mm_storeu_si128((__m128i *)(output + index + 48), fourth);
        }
        for (; count - index >= 16; index += 16) {
            __m128i value = _mm_loadu_si128((const __m128i *)(input + index));
            _mm_storeu_si128((__m128i *)(output + index), value);
        }
        for (; index < count; index++) {
            output[index] = input[index];
        }
        return output;
    }

    while (count >= 64) {
        count -= 64;
        __m128i first = _mm_loadu_si128((const __m128i *)(input + count));
        __m128i second = _mm_loadu_si128((const __m128i *)(input + count + 16));
        __m128i third = _mm_loadu_si128((const __m128i *)(input + count + 32));
        __m128i fourth = _mm_loadu_si128((const __m128i *)(input + count + 48));
        _mm_storeu_si128((__m128i *)(output + count), first);
        _mm_storeu_si128((__m128i *)(output + count + 16), second);
        _mm_storeu_si128((__m128i *)(output + count + 32), third);
        _mm_storeu_si128((__m128i *)(output + count + 48), fourth);
    }
    while (count >= 16) {
        count -= 16;
        __m128i value = _mm_loadu_si128((const __m128i *)(input + count));
        _mm_storeu_si128((__m128i *)(output + count), value);
    }
    while (count > 0) {
        count--;
        output[count] = input[count];
    }

    return output;
}

static void *set_sse2(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    __m128i pattern = _mm_set1_epi8((char)value);
    size_t index = 0;

    for (; count - index >= 64; index += 64) {
        _mm_storeu_si128((__m128i *)(output + index), pattern);
        _mm_storeu_si128((__m128i *)(output + index + 16), pattern);
        _mm_storeu_si128((__m128i *)(output + index + 32), pattern);
        _mm_storeu_si128((__m128i *)(output + index + 48), pattern);
    }
    for (; count - index >= 16; index += 16) {
        _mm_storeu_si128((__m128i *)(output + index), pattern);
    }
    for (; index < count; index++) {
        output[index] = (unsigned char)value;
    }

    return destination;
}

static inline __attribute__((always_inline))
void copy_tiny(unsigned char *output, const unsigned char *input, size_t count)
{
    if (count == 16) {
        __m128i chunk = _mm_loadu_si128((const __m128i *)input);

        _mm_storeu_si128((__m128i *)output, chunk);
    } else if (count >= 8) {
        uint64_t first;
        uint64_t last;

        __builtin_memcpy(&first, input, 8);
        __builtin_memcpy(&last, input + count - 8, 8);
        __builtin_memcpy(output, &first, 8);
        __builtin_memcpy(output + count - 8, &last, 8);
    } else if (count >= 4) {
        uint32_t first;
        uint32_t last;

        __builtin_memcpy(&first, input, 4);
        __builtin_memcpy(&last, input + count - 4, 4);
        __builtin_memcpy(output, &first, 4);
        __builtin_memcpy(output + count - 4, &last, 4);
    } else if (count > 0) {
        unsigned char first = input[0];
        unsigned char middle = input[count / 2];
        unsigned char last = input[count - 1];

        output[0] = first;
        output[count / 2] = middle;
        output[count - 1] = last;
    }
}

static inline __attribute__((always_inline))
void set_tiny(unsigned char *output, unsigned char value, size_t count)
{
    if (count == 16) {
        __m128i chunk = _mm_set1_epi8((char)value);

        _mm_storeu_si128((__m128i *)output, chunk);
    } else if (count >= 8) {
        uint64_t pattern = 0x0101010101010101ULL * (uint64_t)value;

        __builtin_memcpy(output, &pattern, 8);
        __builtin_memcpy(output + count - 8, &pattern, 8);
    } else if (count >= 4) {
        uint32_t pattern = 0x01010101U * (uint32_t)value;

        __builtin_memcpy(output, &pattern, 4);
        __builtin_memcpy(output + count - 4, &pattern, 4);
    } else if (count > 0) {
        output[0] = value;
        output[count / 2] = value;
        output[count - 1] = value;
    }
}

static inline __attribute__((always_inline))
void copy_small(unsigned char *output, const unsigned char *input, size_t count)
{
    if (count <= 32) {
        __m128i first = _mm_loadu_si128((const __m128i *)input);
        __m128i last = _mm_loadu_si128((const __m128i *)(input + count - 16));

        _mm_storeu_si128((__m128i *)output, first);
        _mm_storeu_si128((__m128i *)(output + count - 16), last);
    } else {
        __m128i first = _mm_loadu_si128((const __m128i *)input);
        __m128i second = _mm_loadu_si128((const __m128i *)(input + 16));
        __m128i penultimate = _mm_loadu_si128((const __m128i *)(input + count - 32));
        __m128i last = _mm_loadu_si128((const __m128i *)(input + count - 16));

        _mm_storeu_si128((__m128i *)output, first);
        _mm_storeu_si128((__m128i *)(output + 16), second);
        _mm_storeu_si128((__m128i *)(output + count - 32), penultimate);
        _mm_storeu_si128((__m128i *)(output + count - 16), last);
    }
}

static inline __attribute__((always_inline))
void set_small(unsigned char *output, unsigned char value, size_t count)
{
    __m128i pattern = _mm_set1_epi8((char)value);

    if (count <= 32) {
        _mm_storeu_si128((__m128i *)output, pattern);
        _mm_storeu_si128((__m128i *)(output + count - 16), pattern);
    } else {
        _mm_storeu_si128((__m128i *)output, pattern);
        _mm_storeu_si128((__m128i *)(output + 16), pattern);
        _mm_storeu_si128((__m128i *)(output + count - 32), pattern);
        _mm_storeu_si128((__m128i *)(output + count - 16), pattern);
    }
}

static int memcmp_sse2(const unsigned char *left, const unsigned char *right, size_t count)
{
    while (count >= 64) {
        __m128i left0 = _mm_loadu_si128((const __m128i *)(left));
        __m128i left1 = _mm_loadu_si128((const __m128i *)(left + 16));
        __m128i left2 = _mm_loadu_si128((const __m128i *)(left + 32));
        __m128i left3 = _mm_loadu_si128((const __m128i *)(left + 48));
        __m128i right0 = _mm_loadu_si128((const __m128i *)(right));
        __m128i right1 = _mm_loadu_si128((const __m128i *)(right + 16));
        __m128i right2 = _mm_loadu_si128((const __m128i *)(right + 32));
        __m128i right3 = _mm_loadu_si128((const __m128i *)(right + 48));
        uint64_t equal_mask = (uint16_t)_mm_movemask_epi8(_mm_cmpeq_epi8(left0, right0));
        equal_mask |= (uint64_t)(uint16_t)_mm_movemask_epi8(_mm_cmpeq_epi8(left1, right1)) << 16;
        equal_mask |= (uint64_t)(uint16_t)_mm_movemask_epi8(_mm_cmpeq_epi8(left2, right2)) << 32;
        equal_mask |= (uint64_t)(uint16_t)_mm_movemask_epi8(_mm_cmpeq_epi8(left3, right3)) << 48;

        if (equal_mask != UINT64_MAX) {
            size_t index = (size_t)__builtin_ctzll(~equal_mask);
            return (int)left[index] - (int)right[index];
        }
        left += 64;
        right += 64;
        count -= 64;
    }
    while (count >= 16) {
        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right);
        unsigned int equal_mask = (unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(left_chunk, right_chunk));

        if (equal_mask != 0xffffU) {
            size_t index = (size_t)__builtin_ctz((~equal_mask) & 0xffffU);
            return (int)left[index] - (int)right[index];
        }
        left += 16;
        right += 16;
        count -= 16;
    }

    return compare_bytes(left, right, count);
}

static size_t strlen_sse2(const unsigned char *string)
{
    const unsigned char *cursor = string;
    const __m128i zero = _mm_setzero_si128();

    for (;;) {
        size_t page_offset = (uintptr_t)cursor & 4095U;
        size_t page_room = 4096U - page_offset;
        if (page_room >= 64) {
            __m128i chunk0 = _mm_loadu_si128((const __m128i *)cursor);
            __m128i chunk1 = _mm_loadu_si128((const __m128i *)(cursor + 16));
            __m128i chunk2 = _mm_loadu_si128((const __m128i *)(cursor + 32));
            __m128i chunk3 = _mm_loadu_si128((const __m128i *)(cursor + 48));
            uint64_t zero_mask = (uint16_t)_mm_movemask_epi8(_mm_cmpeq_epi8(chunk0, zero));
            zero_mask |= (uint64_t)(uint16_t)_mm_movemask_epi8(_mm_cmpeq_epi8(chunk1, zero)) << 16;
            zero_mask |= (uint64_t)(uint16_t)_mm_movemask_epi8(_mm_cmpeq_epi8(chunk2, zero)) << 32;
            zero_mask |= (uint64_t)(uint16_t)_mm_movemask_epi8(_mm_cmpeq_epi8(chunk3, zero)) << 48;
            if (zero_mask != 0) {
                return (size_t)(cursor - string) + (size_t)__builtin_ctzll(zero_mask);
            }
            cursor += 64;
        } else if (page_room >= 16) {
            __m128i chunk = _mm_loadu_si128((const __m128i *)cursor);
            unsigned int zero_mask = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(chunk, zero));
            if (zero_mask != 0) {
                return (size_t)(cursor - string) + (size_t)__builtin_ctz(zero_mask);
            }
            cursor += 16;
        } else {
            if (*cursor == '\0') {
                return (size_t)(cursor - string);
            }
            cursor++;
        }
    }
}

static inline __attribute__((always_inline))
unsigned int string_chunk_stop_mask(__m128i left, __m128i right)
{
    const __m128i zero = _mm_setzero_si128();
    __m128i equal = _mm_cmpeq_epi8(left, right);
    __m128i is_zero = _mm_cmpeq_epi8(left, zero);
    unsigned int ok_mask = (unsigned int)_mm_movemask_epi8(
        _mm_andnot_si128(is_zero, equal));

    return ok_mask ^ 0xffffU;
}

static int compare_strings_sse2(const unsigned char *left, const unsigned char *right,
    size_t count, int bounded)
{
    while (!bounded || count > 0) {
        size_t left_room = 4096U - ((uintptr_t)left & 4095U);
        size_t right_room = 4096U - ((uintptr_t)right & 4095U);

        if ((!bounded || count >= 64) && left_room >= 64 && right_room >= 64) {
            __m128i left0 = _mm_loadu_si128((const __m128i *)left);
            __m128i left1 = _mm_loadu_si128((const __m128i *)(left + 16));
            __m128i left2 = _mm_loadu_si128((const __m128i *)(left + 32));
            __m128i left3 = _mm_loadu_si128((const __m128i *)(left + 48));
            __m128i right0 = _mm_loadu_si128((const __m128i *)right);
            __m128i right1 = _mm_loadu_si128((const __m128i *)(right + 16));
            __m128i right2 = _mm_loadu_si128((const __m128i *)(right + 32));
            __m128i right3 = _mm_loadu_si128((const __m128i *)(right + 48));
            uint64_t stop_mask = string_chunk_stop_mask(left0, right0);
            stop_mask |= (uint64_t)string_chunk_stop_mask(left1, right1) << 16;
            stop_mask |= (uint64_t)string_chunk_stop_mask(left2, right2) << 32;
            stop_mask |= (uint64_t)string_chunk_stop_mask(left3, right3) << 48;

            if (stop_mask != 0) {
                size_t index = (size_t)__builtin_ctzll(stop_mask);
                return (int)left[index] - (int)right[index];
            }
            left += 64;
            right += 64;
            if (bounded) {
                count -= 64;
            }
            continue;
        }

        if ((bounded && count < 16) || left_room < 16 || right_room < 16) {
            if (*left != *right) {
                return (int)*left - (int)*right;
            }
            if (*left == '\0') {
                return 0;
            }
            left++;
            right++;
            if (bounded) {
                count--;
            }
            continue;
        }

        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right);
        unsigned int stop_mask = string_chunk_stop_mask(left_chunk, right_chunk);

        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)left[index] - (int)right[index];
        }
        left += 16;
        right += 16;
        if (bounded) {
            count -= 16;
        }
    }

    return 0;
}

#if defined(IRIS_HAVE_AVX2)
static void cpuid(unsigned int leaf, unsigned int subleaf, unsigned int *eax_out,
    unsigned int *ebx_out, unsigned int *ecx_out, unsigned int *edx_out)
{
    unsigned int eax = leaf;
    unsigned int ebx;
    unsigned int ecx = subleaf;
    unsigned int edx;

    __asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "+c"(ecx), "=d"(edx));
    *eax_out = eax;
    *ebx_out = ebx;
    *ecx_out = ecx;
    *edx_out = edx;
}

__attribute__((noinline, cold))
static int detect_avx2(void)
{
    unsigned int eax;
    unsigned int ebx;
    unsigned int ecx;
    unsigned int edx;
    unsigned int xcr0_low;
    unsigned int xcr0_high;

    cpuid(0, 0, &eax, &ebx, &ecx, &edx);
    if (eax < 7) {
        return 0;
    }
    cpuid(1, 0, &eax, &ebx, &ecx, &edx);
    if ((ecx & ((1U << 27) | (1U << 28))) != ((1U << 27) | (1U << 28))) {
        return 0;
    }
    __asm__ volatile("xgetbv" : "=a"(xcr0_low), "=d"(xcr0_high) : "c"(0));
    if ((xcr0_low & 0x6U) != 0x6U) {
        return 0;
    }
    cpuid(7, 0, &eax, &ebx, &ecx, &edx);
    return (ebx & (1U << 5)) != 0;
}

static inline int cpu_has_avx2(void)
{
    static atomic_int cached_support = ATOMIC_VAR_INIT(-1);
    int supported = atomic_load_explicit(&cached_support, memory_order_relaxed);

    if (__builtin_expect(supported < 0, 0)) {
        supported = detect_avx2();
        atomic_store_explicit(&cached_support, supported, memory_order_relaxed);
    }

    return supported;
}

__attribute__((noinline, cold))
static int detect_avx512(void)
{
    unsigned int eax;
    unsigned int ebx;
    unsigned int ecx;
    unsigned int edx;
    unsigned int xcr0_low;
    unsigned int xcr0_high;

    cpuid(0, 0, &eax, &ebx, &ecx, &edx);
    if (eax < 7) {
        return 0;
    }
    cpuid(1, 0, &eax, &ebx, &ecx, &edx);
    if ((ecx & ((1U << 27) | (1U << 28))) != ((1U << 27) | (1U << 28))) {
        return 0;
    }
    __asm__ volatile("xgetbv" : "=a"(xcr0_low), "=d"(xcr0_high) : "c"(0));
    if ((xcr0_low & 0xe6U) != 0xe6U) {
        return 0;
    }
    cpuid(7, 0, &eax, &ebx, &ecx, &edx);
    return (ebx & ((1U << 16) | (1U << 30) | (1U << 31))) ==
        ((1U << 16) | (1U << 30) | (1U << 31));
}

#if defined(IRIS_HAVE_IFUNC)
/* Hidden so IFUNC resolvers in other translation units can call it before
   the dynamic loader has relocated the PLT. */
__attribute__((visibility("hidden")))
int __iris_detect_avx512(void)
{
    return detect_avx512();
}
#endif

static atomic_int cached_avx512_support = ATOMIC_VAR_INIT(-1);

static inline int cpu_has_avx512(void)
{
    int supported = atomic_load_explicit(&cached_avx512_support, memory_order_relaxed);

    if (__builtin_expect(supported < 0, 0)) {
        supported = detect_avx512();
        atomic_store_explicit(&cached_avx512_support, supported, memory_order_relaxed);
    }

    return supported;
}

/* Hot-path check: false until cpu_has_avx512() has run once. */
static inline int cpu_avx512_known(void)
{
    return atomic_load_explicit(&cached_avx512_support, memory_order_relaxed) > 0;
}


__attribute__((target("avx2")))
static void *copy_avx2(unsigned char *output, const unsigned char *input, size_t count)
{
    size_t index = 0;

    for (; count - index >= 64; index += 64) {
        __m256i first = _mm256_loadu_si256((const __m256i *)(input + index));
        __m256i second = _mm256_loadu_si256((const __m256i *)(input + index + 32));
        _mm256_storeu_si256((__m256i *)(output + index), first);
        _mm256_storeu_si256((__m256i *)(output + index + 32), second);
    }
    for (; count - index >= 32; index += 32) {
        __m256i value = _mm256_loadu_si256((const __m256i *)(input + index));
        _mm256_storeu_si256((__m256i *)(output + index), value);
    }
    _mm256_zeroupper();
    if (index < count) {
        copy_sse2(output + index, input + index, count - index);
    }

    return output;
}

/* 129..256 bytes: overlapping 32-byte loads, then stores; the source is read before writing. */
__attribute__((target("avx2")))
static void *copy_medium_avx2(unsigned char *output, const unsigned char *input, size_t count)
{
    __m256i first = _mm256_loadu_si256((const __m256i *)input);
    __m256i second = _mm256_loadu_si256((const __m256i *)(input + 32));
    __m256i third = _mm256_loadu_si256((const __m256i *)(input + 64));
    __m256i fourth = _mm256_loadu_si256((const __m256i *)(input + 96));
    __m256i fifth = _mm256_loadu_si256((const __m256i *)(input + count - 128));
    __m256i sixth = _mm256_loadu_si256((const __m256i *)(input + count - 96));
    __m256i seventh = _mm256_loadu_si256((const __m256i *)(input + count - 64));
    __m256i eighth = _mm256_loadu_si256((const __m256i *)(input + count - 32));

    _mm256_storeu_si256((__m256i *)output, first);
    _mm256_storeu_si256((__m256i *)(output + 32), second);
    _mm256_storeu_si256((__m256i *)(output + 64), third);
    _mm256_storeu_si256((__m256i *)(output + 96), fourth);
    _mm256_storeu_si256((__m256i *)(output + count - 128), fifth);
    _mm256_storeu_si256((__m256i *)(output + count - 96), sixth);
    _mm256_storeu_si256((__m256i *)(output + count - 64), seventh);
    _mm256_storeu_si256((__m256i *)(output + count - 32), eighth);
    return output;
}

/* 129..256 bytes: overlapping 64-byte loads, then stores. */
#if defined(IRIS_HAVE_IFUNC)
__attribute__((always_inline))
#endif
__attribute__((target("avx512f,avx512bw,avx512vl")))
static inline void *copy_medium_avx512(unsigned char *output, const unsigned char *input, size_t count)
{
    __m512i first = _mm512_loadu_si512((const void *)input);
    __m512i second = _mm512_loadu_si512((const void *)(input + 64));
    __m512i penultimate = _mm512_loadu_si512((const void *)(input + count - 128));
    __m512i last = _mm512_loadu_si512((const void *)(input + count - 64));

    _mm512_storeu_si512((void *)output, first);
    _mm512_storeu_si512((void *)(output + 64), second);
    _mm512_storeu_si512((void *)(output + count - 128), penultimate);
    _mm512_storeu_si512((void *)(output + count - 64), last);
    return output;
}

__attribute__((target("avx512f,avx512bw,avx512vl")))
static void *copy_avx512(unsigned char *output, const unsigned char *input, size_t count)
{
    if (count <= 128) {
        if (count <= 64) {
            if (count <= 32) {
                __m128i first = _mm_loadu_si128((const __m128i *)input);
                __m128i last = _mm_loadu_si128((const __m128i *)(input + count - 16));

                _mm_storeu_si128((__m128i *)output, first);
                _mm_storeu_si128((__m128i *)(output + count - 16), last);
            } else {
                __m256i first = _mm256_loadu_si256((const __m256i *)input);
                __m256i last = _mm256_loadu_si256((const __m256i *)(input + count - 32));

                _mm256_storeu_si256((__m256i *)output, first);
                _mm256_storeu_si256((__m256i *)(output + count - 32), last);
            }
            return output;
        }
        {
            __m512i first = _mm512_loadu_si512((const void *)input);
            __m512i last = _mm512_loadu_si512((const void *)(input + count - 64));

            _mm512_storeu_si512((void *)output, first);
            _mm512_storeu_si512((void *)(output + count - 64), last);
            return output;
        }
    }
    if (count <= 256)
        return copy_medium_avx512(output, input, count);

    /*
     * The final 256 bytes are loaded before anything is stored and written
     * last, overlapping the loop's output. Loading them first keeps forward
     * overlapping moves (memmove with output < input) correct.
     */
    __m512i tail0 = _mm512_loadu_si512((const void *)(input + count - 256));
    __m512i tail1 = _mm512_loadu_si512((const void *)(input + count - 192));
    __m512i tail2 = _mm512_loadu_si512((const void *)(input + count - 128));
    __m512i tail3 = _mm512_loadu_si512((const void *)(input + count - 64));
    size_t index = 0;

    for (; count - index > 256; index += 256) {
        __m512i first = _mm512_loadu_si512((const void *)(input + index));
        __m512i second = _mm512_loadu_si512((const void *)(input + index + 64));
        __m512i third = _mm512_loadu_si512((const void *)(input + index + 128));
        __m512i fourth = _mm512_loadu_si512((const void *)(input + index + 192));
        _mm512_storeu_si512((void *)(output + index), first);
        _mm512_storeu_si512((void *)(output + index + 64), second);
        _mm512_storeu_si512((void *)(output + index + 128), third);
        _mm512_storeu_si512((void *)(output + index + 192), fourth);
    }
    _mm512_storeu_si512((void *)(output + count - 256), tail0);
    _mm512_storeu_si512((void *)(output + count - 192), tail1);
    _mm512_storeu_si512((void *)(output + count - 128), tail2);
    _mm512_storeu_si512((void *)(output + count - 64), tail3);

    return output;
}

__attribute__((target("avx2")))
static void *move_avx2(unsigned char *output, const unsigned char *input, size_t count)
{
    if ((uintptr_t)output < (uintptr_t)input) {
        size_t index = 0;

        for (; count - index >= 64; index += 64) {
            __m256i first = _mm256_loadu_si256((const __m256i *)(input + index));
            __m256i second = _mm256_loadu_si256((const __m256i *)(input + index + 32));
            _mm256_storeu_si256((__m256i *)(output + index), first);
            _mm256_storeu_si256((__m256i *)(output + index + 32), second);
        }
        for (; count - index >= 32; index += 32) {
            __m256i value = _mm256_loadu_si256((const __m256i *)(input + index));
            _mm256_storeu_si256((__m256i *)(output + index), value);
        }
        _mm256_zeroupper();
        if (index < count) {
            move_sse2(output + index, input + index, count - index);
        }
        return output;
    }

    while (count >= 64) {
        count -= 64;
        __m256i first = _mm256_loadu_si256((const __m256i *)(input + count));
        __m256i second = _mm256_loadu_si256((const __m256i *)(input + count + 32));
        _mm256_storeu_si256((__m256i *)(output + count), first);
        _mm256_storeu_si256((__m256i *)(output + count + 32), second);
    }
    while (count >= 32) {
        count -= 32;
        __m256i value = _mm256_loadu_si256((const __m256i *)(input + count));
        _mm256_storeu_si256((__m256i *)(output + count), value);
    }
    _mm256_zeroupper();
    if (count > 0) {
        move_sse2(output, input, count);
    }

    return output;
}

__attribute__((target("avx512f,avx512bw,avx512vl")))
static void *move_avx512(unsigned char *output, const unsigned char *input, size_t count)
{
    if ((uintptr_t)output < (uintptr_t)input) {
        return copy_avx512(output, input, count);
    }
    if (count <= 32) {
        __m128i first = _mm_loadu_si128((const __m128i *)input);
        __m128i last = _mm_loadu_si128((const __m128i *)(input + count - 16));

        _mm_storeu_si128((__m128i *)(output + count - 16), last);
        _mm_storeu_si128((__m128i *)output, first);
        return output;
    }
    if (count <= 64) {
        __m256i first = _mm256_loadu_si256((const __m256i *)input);
        __m256i last = _mm256_loadu_si256((const __m256i *)(input + count - 32));

        _mm256_storeu_si256((__m256i *)(output + count - 32), last);
        _mm256_storeu_si256((__m256i *)output, first);
        return output;
    }
    if (count <= 128) {
        __m512i first = _mm512_loadu_si512((const void *)input);
        __m512i last = _mm512_loadu_si512((const void *)(input + count - 64));

        _mm512_storeu_si512((void *)(output + count - 64), last);
        _mm512_storeu_si512((void *)output, first);
        return output;
    }
    if (count <= 256) {
        __m512i first = _mm512_loadu_si512((const void *)input);
        __m512i second = _mm512_loadu_si512((const void *)(input + 64));
        __m512i penultimate = _mm512_loadu_si512((const void *)(input + count - 128));
        __m512i last = _mm512_loadu_si512((const void *)(input + count - 64));

        _mm512_storeu_si512((void *)(output + count - 128), penultimate);
        _mm512_storeu_si512((void *)(output + count - 64), last);
        _mm512_storeu_si512((void *)output, first);
        _mm512_storeu_si512((void *)(output + 64), second);
        return output;
    }

    /* Save both edges before overlapping stores can overwrite their source. */
    size_t length = count;
    __m512i head = _mm512_loadu_si512(input);
    __m512i end = _mm512_loadu_si512(input + length - 64);
    count -= (uintptr_t)(output + count) & 63U;
#pragma GCC unroll 2
    while (count >= 256) {
        count -= 256;
        __m512i first = _mm512_loadu_si512((const void *)(input + count));
        __m512i second = _mm512_loadu_si512((const void *)(input + count + 64));
        __m512i third = _mm512_loadu_si512((const void *)(input + count + 128));
        __m512i fourth = _mm512_loadu_si512((const void *)(input + count + 192));
        _mm512_store_si512((void *)(output + count), first);
        _mm512_store_si512((void *)(output + count + 64), second);
        _mm512_store_si512((void *)(output + count + 128), third);
        _mm512_store_si512((void *)(output + count + 192), fourth);
    }
    while (count >= 64) {
        count -= 64;
        __m512i value = _mm512_loadu_si512((const void *)(input + count));
        _mm512_store_si512((void *)(output + count), value);
    }
    _mm512_storeu_si512(output, head);
    _mm512_storeu_si512(output + length - 64, end);
    return output;
}

/* 65..256 bytes as straight-line code; kept separate so memset reaches it with few branches. */
/* 65..256 bytes: overlapping 32-byte stores from both ends. */
__attribute__((target("avx2")))
static void *set_medium_avx2(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    __m256i pattern = _mm256_set1_epi8((char)value);

    _mm256_storeu_si256((__m256i *)output, pattern);
    _mm256_storeu_si256((__m256i *)(output + 32), pattern);
    _mm256_storeu_si256((__m256i *)(output + count - 64), pattern);
    _mm256_storeu_si256((__m256i *)(output + count - 32), pattern);
    if (count > 128) {
        _mm256_storeu_si256((__m256i *)(output + 64), pattern);
        _mm256_storeu_si256((__m256i *)(output + 96), pattern);
        _mm256_storeu_si256((__m256i *)(output + count - 128), pattern);
        _mm256_storeu_si256((__m256i *)(output + count - 96), pattern);
    }
    _mm256_zeroupper();
    return destination;
}

__attribute__((target("avx512f,avx512bw,avx512vl")))
static void *set_medium_avx512(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    __m512i pattern = _mm512_set1_epi8((char)value);

    _mm512_storeu_si512((void *)output, pattern);
    _mm512_storeu_si512((void *)(output + count - 64), pattern);
    if (count > 128) {
        _mm512_storeu_si512((void *)(output + 64), pattern);
        _mm512_storeu_si512((void *)(output + count - 128), pattern);
    }
    return destination;
}

__attribute__((target("avx512f,avx512bw,avx512vl")))
static void *set_avx512(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    __m512i pattern = _mm512_set1_epi8((char)value);

    if (count <= 128) {
        if (count <= 64) {
            if (count <= 32) {
                __m128i small = _mm_set1_epi8((char)value);

                _mm_storeu_si128((__m128i *)output, small);
                _mm_storeu_si128((__m128i *)(output + count - 16), small);
            } else {
                __m256i small = _mm256_set1_epi8((char)value);

                _mm256_storeu_si256((__m256i *)output, small);
                _mm256_storeu_si256((__m256i *)(output + count - 32), small);
            }
            return destination;
        }
        _mm512_storeu_si512((void *)output, pattern);
        _mm512_storeu_si512((void *)(output + count - 64), pattern);
        return destination;
    }
    if (count <= 256) {
        _mm512_storeu_si512((void *)output, pattern);
        _mm512_storeu_si512((void *)(output + 64), pattern);
        _mm512_storeu_si512((void *)(output + count - 128), pattern);
        _mm512_storeu_si512((void *)(output + count - 64), pattern);
        return destination;
    }

    if (count >= 262144) {
        __asm__ volatile(
            "rep stosb"
            : "+D"(output), "+c"(count)
            : "a"((unsigned char)value)
            : "memory");
        return destination;
    }

    unsigned char *end = output + count;

    for (; (size_t)(end - output) > 256; output += 256) {
        _mm512_storeu_si512((void *)output, pattern);
        _mm512_storeu_si512((void *)(output + 64), pattern);
        _mm512_storeu_si512((void *)(output + 128), pattern);
        _mm512_storeu_si512((void *)(output + 192), pattern);
    }
    /* The final 256 bytes overlap what the loop wrote; count > 256 keeps them in bounds. */
    _mm512_storeu_si512((void *)(end - 256), pattern);
    _mm512_storeu_si512((void *)(end - 192), pattern);
    _mm512_storeu_si512((void *)(end - 128), pattern);
    _mm512_storeu_si512((void *)(end - 64), pattern);

    return destination;
}

__attribute__((target("avx2")))
static void *set_avx2(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    __m256i pattern = _mm256_set1_epi8((char)value);
    size_t index = 0;

    for (; count - index >= 64; index += 64) {
        _mm256_storeu_si256((__m256i *)(output + index), pattern);
        _mm256_storeu_si256((__m256i *)(output + index + 32), pattern);
    }
    for (; count - index >= 32; index += 32) {
        _mm256_storeu_si256((__m256i *)(output + index), pattern);
    }
    _mm256_zeroupper();
    if (index < count) {
        set_sse2(output + index, value, count - index);
    }

    return destination;
}

__attribute__((target("avx2")))
static int memcmp_avx2(const unsigned char *left, const unsigned char *right, size_t count)
{
    while (count >= 64) {
        __m256i left0 = _mm256_loadu_si256((const __m256i *)left);
        __m256i left1 = _mm256_loadu_si256((const __m256i *)(left + 32));
        __m256i right0 = _mm256_loadu_si256((const __m256i *)right);
        __m256i right1 = _mm256_loadu_si256((const __m256i *)(right + 32));
        uint64_t equal_mask = (uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(left0, right0));
        equal_mask |= (uint64_t)(uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(left1, right1)) << 32;

        if (equal_mask != UINT64_MAX) {
            size_t index = (size_t)__builtin_ctzll(~equal_mask);
            return (int)left[index] - (int)right[index];
        }
        left += 64;
        right += 64;
        count -= 64;
    }
    while (count >= 32) {
        __m256i left_chunk = _mm256_loadu_si256((const __m256i *)left);
        __m256i right_chunk = _mm256_loadu_si256((const __m256i *)right);
        uint32_t equal_mask = (uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(left_chunk, right_chunk));

        if (equal_mask != UINT32_MAX) {
            size_t index = (size_t)__builtin_ctz(~equal_mask);
            return (int)left[index] - (int)right[index];
        }
        left += 32;
        right += 32;
        count -= 32;
    }
    _mm256_zeroupper();
    return memcmp_sse2(left, right, count);
}

__attribute__((target("avx2")))
static size_t strlen_avx2(const unsigned char *string)
{
    const unsigned char *cursor = string;
    const __m256i zero = _mm256_setzero_si256();

    for (;;) {
        size_t page_room = 4096U - ((uintptr_t)cursor & 4095U);
        while (page_room >= 64) {
            __m256i first = _mm256_loadu_si256((const __m256i *)cursor);
            __m256i second = _mm256_loadu_si256((const __m256i *)(cursor + 32));
            uint64_t zero_mask = (uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(first, zero));
            zero_mask |= (uint64_t)(uint32_t)_mm256_movemask_epi8(_mm256_cmpeq_epi8(second, zero)) << 32;
            if (zero_mask != 0) {
                size_t length = (size_t)(cursor - string) + (size_t)__builtin_ctzll(zero_mask);
                _mm256_zeroupper();
                return length;
            }
            cursor += 64;
            page_room -= 64;
        }
        if (page_room >= 32) {
            __m256i chunk = _mm256_loadu_si256((const __m256i *)cursor);
            unsigned int zero_mask = (unsigned int)_mm256_movemask_epi8(_mm256_cmpeq_epi8(chunk, zero));
            if (zero_mask != 0) {
                size_t length = (size_t)(cursor - string) + (size_t)__builtin_ctz(zero_mask);
                _mm256_zeroupper();
                return length;
            }
            cursor += 32;
        } else {
            if (*cursor == '\0') {
                size_t length = (size_t)(cursor - string);
                _mm256_zeroupper();
                return length;
            }
            cursor++;
        }
    }
}

__attribute__((target("avx2")))
static unsigned int string_chunk_stop_mask_avx2(__m256i left, __m256i right, __m256i zero)
{
    unsigned int equal_mask = (unsigned int)_mm256_movemask_epi8(_mm256_cmpeq_epi8(left, right));
    unsigned int zero_mask = (unsigned int)_mm256_movemask_epi8(_mm256_cmpeq_epi8(left, zero));

    return ~equal_mask | zero_mask;
}

__attribute__((target("avx2")))
static int compare_strings_avx2(const unsigned char *left, const unsigned char *right,
    size_t count, int bounded)
{
    const __m256i zero = _mm256_setzero_si256();

    for (;;) {
        if (bounded && count == 0) {
            _mm256_zeroupper();
            return 0;
        }
        size_t left_room = 4096U - ((uintptr_t)left & 4095U);
        size_t right_room = 4096U - ((uintptr_t)right & 4095U);
        size_t safe_room = left_room < right_room ? left_room : right_room;

        while ((!bounded || count >= 64) && safe_room >= 64) {
            __m256i left0 = _mm256_loadu_si256((const __m256i *)left);
            __m256i left1 = _mm256_loadu_si256((const __m256i *)(left + 32));
            __m256i right0 = _mm256_loadu_si256((const __m256i *)right);
            __m256i right1 = _mm256_loadu_si256((const __m256i *)(right + 32));
            uint64_t stop_mask = string_chunk_stop_mask_avx2(left0, right0, zero);
            stop_mask |= (uint64_t)string_chunk_stop_mask_avx2(left1, right1, zero) << 32;

            if (stop_mask != 0) {
                size_t index = (size_t)__builtin_ctzll(stop_mask);
                int result = (int)left[index] - (int)right[index];
                _mm256_zeroupper();
                return result;
            }
            left += 64;
            right += 64;
            if (bounded) {
                count -= 64;
            }
            safe_room -= 64;
        }
        if (bounded && count == 0) {
            _mm256_zeroupper();
            return 0;
        }
        if ((!bounded || count >= 32) && safe_room >= 32) {
            __m256i left_chunk = _mm256_loadu_si256((const __m256i *)left);
            __m256i right_chunk = _mm256_loadu_si256((const __m256i *)right);
            unsigned int stop_mask = string_chunk_stop_mask_avx2(left_chunk, right_chunk, zero);

            if (stop_mask != 0) {
                size_t index = (size_t)__builtin_ctz(stop_mask);
                int result = (int)left[index] - (int)right[index];
                _mm256_zeroupper();
                return result;
            }
            left += 32;
            right += 32;
            if (bounded) {
                count -= 32;
            }
            continue;
        }

        _mm256_zeroupper();
        return compare_strings_sse2(left, right, count, bounded);
    }
}

#if defined(IRIS_HAVE_IFUNC)
__attribute__((always_inline))
#endif
__attribute__((target("avx512f,avx512bw,avx512vl")))
static inline int memcmp_short_avx512(const unsigned char *left,
    const unsigned char *right, size_t count)
{
    /* The first and last vectors cover 64..128 bytes. For longer
       ranges fold in two inner vectors, preserving address order on
       the cold mismatch path. */
    __m512i first = _mm512_xor_si512(_mm512_loadu_si512(left), _mm512_loadu_si512(right));
    __m512i last = _mm512_xor_si512(_mm512_loadu_si512(left + count - 64),
        _mm512_loadu_si512(right + count - 64));
    if (__builtin_expect(count > 128, 1)) {
        first = _mm512_ternarylogic_epi32(_mm512_loadu_si512(left + 64),
            _mm512_loadu_si512(right + 64), first, 0xbe);
        last = _mm512_ternarylogic_epi32(_mm512_loadu_si512(left + count - 128),
            _mm512_loadu_si512(right + count - 128), last, 0xbe);
    }
    __m512i diff = _mm512_or_si512(first, last);
    if (__builtin_expect(!_mm512_test_epi8_mask(diff, diff), 1))
        return 0;
    size_t offset = 0;
    if (count > 128 && !_mm512_test_epi8_mask(first, first))
        offset = count - 128;
    uint64_t mask = _mm512_cmpneq_epi8_mask(_mm512_loadu_si512(left + offset),
        _mm512_loadu_si512(right + offset));
    if (!mask) {
        offset += count > 128 ? 64 : count - 64;
        mask = _mm512_cmpneq_epi8_mask(_mm512_loadu_si512(left + offset),
            _mm512_loadu_si512(right + offset));
    }
    size_t i = offset + __builtin_ctzll(mask);
    return (int)left[i] - (int)right[i];
}

/* count > 256 */
__attribute__((target("avx512f,avx512bw,avx512vl")))
static inline int memcmp_avx512(const unsigned char *left, const unsigned char *right, size_t count)
{
    /* Test four independent lanes at a time. Unaligned addresses can
       otherwise split every load across cache lines. */
    while (count >= 128) {
        __m256i x0 = _mm256_xor_si256(_mm256_loadu_si256((const __m256i *)left),
            _mm256_loadu_si256((const __m256i *)right));
        __m256i x1 = _mm256_xor_si256(_mm256_loadu_si256((const __m256i *)(left + 32)),
            _mm256_loadu_si256((const __m256i *)(right + 32)));
        __m256i x2 = _mm256_xor_si256(_mm256_loadu_si256((const __m256i *)(left + 64)),
            _mm256_loadu_si256((const __m256i *)(right + 64)));
        __m256i x3 = _mm256_xor_si256(_mm256_loadu_si256((const __m256i *)(left + 96)),
            _mm256_loadu_si256((const __m256i *)(right + 96)));
        __m256i combined = _mm256_or_si256(_mm256_ternarylogic_epi32(x0, x1, x2, 0xfe), x3);
        if (__builtin_expect(_mm256_test_epi8_mask(combined, combined) != 0, 0))
            return memcmp_short_avx512(left, right, 128);
        left += 128;
        right += 128;
        count -= 128;
    }
    if (!count)
        return 0;
    return memcmp_short_avx512(left - (128 - count), right - (128 - count), 128);
}

/* Return the index of the first NUL, or the full block size. The caller
   guarantees that all four vectors are readable within the current page. */
__attribute__((target("avx512f,avx512bw,avx512vl"), always_inline))
static inline size_t first_zero_block(const unsigned char *p)
{
    __m512i a = _mm512_loadu_si512(p);
    __m512i b = _mm512_loadu_si512(p + 64);
    __m512i c = _mm512_loadu_si512(p + 128);
    __m512i d = _mm512_loadu_si512(p + 192);
    __m512i minimum = _mm512_min_epu8(_mm512_min_epu8(a, b), _mm512_min_epu8(c, d));
    if (!_mm512_testn_epi8_mask(minimum, minimum)) return 256;
    uint64_t zeros = _mm512_testn_epi8_mask(a, a);
    if (zeros) return (size_t)__builtin_ctzll(zeros);
    zeros = _mm512_testn_epi8_mask(b, b);
    if (zeros) return 64 + (size_t)__builtin_ctzll(zeros);
    zeros = _mm512_testn_epi8_mask(c, c);
    if (zeros) return 128 + (size_t)__builtin_ctzll(zeros);
    return 192 + (size_t)__builtin_ctzll(_mm512_testn_epi8_mask(d, d));
}

__attribute__((target("avx512f,avx512bw,avx512vl")))
static size_t strlen_avx512(const unsigned char *string)
{
    /*
     * Aligned loads never cross a page, so reading the bytes before `string`
     * in its first chunk is safe; their bits are shifted out.
     */
    const unsigned char *cursor = (const unsigned char *)((uintptr_t)string & ~(uintptr_t)63);
    __m512i chunk = _mm512_load_si512((const void *)cursor);
    uint64_t zero_mask = (uint64_t)_mm512_testn_epi8_mask(chunk, chunk) >>
        ((uintptr_t)string & 63U);

    if (zero_mask != 0) {
        return (size_t)__builtin_ctzll(zero_mask);
    }
    for (cursor += 64; ((uintptr_t)cursor & 255U) != 0; cursor += 64) {
        chunk = _mm512_load_si512((const void *)cursor);
        zero_mask = (uint64_t)_mm512_testn_epi8_mask(chunk, chunk);
        if (zero_mask != 0) {
            return (size_t)(cursor - string) + (size_t)__builtin_ctzll(zero_mask);
        }
    }
    /* 256-byte aligned blocks stay inside one page. */
    for (;; cursor += 256) {
        size_t index = first_zero_block(cursor);
        if (index != 256) return (size_t)(cursor - string) + index;
    }
}

__attribute__((target("avx512f,avx512bw,avx512vl"), always_inline))
static inline uint64_t string_chunk_stop_mask_avx512_64(__m512i left, __m512i right)
{
    return (uint64_t)(~_mm512_cmpeq_epi8_mask(left, right)) |
        (uint64_t)_mm512_testn_epi8_mask(left, left);
}

__attribute__((target("avx512f,avx512bw,avx512vl"), always_inline))
static inline int compare_block_avx512(const unsigned char *left,
    const unsigned char *right, size_t *stop_index)
{
    __m256i a = _mm256_loadu_si256((const __m256i *)left);
    __m256i b = _mm256_loadu_si256((const __m256i *)(left + 32));
    __m256i c = _mm256_loadu_si256((const __m256i *)(left + 64));
    __m256i d = _mm256_loadu_si256((const __m256i *)(left + 96));
    /* Reduce four lanes together. A zero in the minimum or a nonzero
       XOR requires an ordered search for the first stopping byte. */
    __m256i min = _mm256_min_epu8(_mm256_min_epu8(a, b), _mm256_min_epu8(c, d));
    __m256i x = _mm256_xor_si256(a, _mm256_loadu_si256((const __m256i *)right));
    __m256i y = _mm256_xor_si256(c, _mm256_loadu_si256((const __m256i *)(right + 64)));
    /* x | (b ^ right) lets VPTERNLOG fold the last load into the instruction. */
    x = _mm256_ternarylogic_epi32(x, b, _mm256_loadu_si256((const __m256i *)(right + 32)), 0xf6);
    y = _mm256_ternarylogic_epi32(y, d, _mm256_loadu_si256((const __m256i *)(right + 96)), 0xf6);
    __m256i diff = _mm256_or_si256(x, y);
    if (_mm256_mask_testn_epi8_mask(_mm256_test_epi8_mask(min, min), diff, diff) == UINT32_MAX)
        return 0;
    uint64_t stop = string_chunk_stop_mask_avx512_64(_mm512_loadu_si512(left),
        _mm512_loadu_si512(right));
    if (stop)
        *stop_index = __builtin_ctzll(stop);
    else
        *stop_index = 64 + __builtin_ctzll(string_chunk_stop_mask_avx512_64(
            _mm512_loadu_si512(left + 64), _mm512_loadu_si512(right + 64)));
    return 1;
}

__attribute__((target("avx512f,avx512bw,avx512vl"), always_inline))
static inline uint64_t string_stop_mask_at_avx512(const unsigned char *left,
    const unsigned char *right)
{
    return string_chunk_stop_mask_avx512_64(_mm512_loadu_si512((const void *)left),
        _mm512_loadu_si512((const void *)right));
}

static inline uint64_t low_bits_mask(size_t count)
{
    return count >= 64 ? UINT64_MAX : ((uint64_t)1 << count) - 1U;
}

/*
 * The initial comparison verified at least 64 bytes. The last window in
 * each page may overlap that prefix or earlier matches, so it can end
 * exactly at the boundary without a masked load. SIZE_MAX is unbounded.
 */
__attribute__((target("avx512f,avx512bw,avx512vl"), always_inline))
static inline int compare_strings_loop_avx512(const unsigned char *left,
    const unsigned char *right, size_t count, size_t step)
{
    left += step;
    right += step;
    if (count != SIZE_MAX) count -= step;
    for (;;) {
        size_t room = 4096U - ((uintptr_t)left & 4095U);
        size_t other = 4096U - ((uintptr_t)right & 4095U);
        if (other < room) room = other;
        if (count < room) room = count;
        if (count != SIZE_MAX) count -= room;

        if (room >= 256) {
            size_t bytes = room & ~(size_t)255;
            const unsigned char *end = left + bytes;
            do {
                size_t i;
                if (__builtin_expect(compare_block_avx512(left, right, &i), 0))
                    return (int)left[i] - (int)right[i];
                if (__builtin_expect(compare_block_avx512(left + 128, right + 128, &i), 0))
                    return (int)left[128 + i] - (int)right[128 + i];
                left += 256;
                right += 256;
            } while (left < end);
            room -= bytes;
        }
        if (room >= 128) {
            size_t i;
            if (compare_block_avx512(left, right, &i))
                return (int)left[i] - (int)right[i];
            left += 128;
            right += 128;
            room -= 128;
        }
        if (room) {
            if (room > 64) {
                uint64_t stop = string_stop_mask_at_avx512(left, right);
                if (stop) {
                    size_t i = __builtin_ctzll(stop);
                    return (int)left[i] - (int)right[i];
                }
            }
            left += room;
            right += room;
            uint64_t stop = string_stop_mask_at_avx512(left - 64, right - 64);
            if (stop) {
                size_t i = __builtin_ctzll(stop);
                return (int)(left - 64)[i] - (int)(right - 64)[i];
            }
        }
        if (!count) return 0;
    }
}

/*
 * A string starts close to a page end: compare with masked loads
 * (which never fault on masked-off bytes) until 64 bytes are readable in
 * both, then check one plain chunk and continue in the main loop.
 */
__attribute__((target("avx512f,avx512bw,avx512vl"), noinline))
static int compare_strings_page_start_avx512(const unsigned char *left,
    const unsigned char *right, size_t count)
{
    uint64_t stop_mask;

    for (;;) {
        size_t left_room = 4096U - ((uintptr_t)left & 4095U);
        size_t right_room = 4096U - ((uintptr_t)right & 4095U);
        size_t room = left_room < right_room ? left_room : right_room;

        if (count == 0) {
            return 0;
        }
        if (room >= 64) {
            break;
        }

        size_t limit = count < room ? count : room;
        __mmask64 valid = (__mmask64)low_bits_mask(limit);

        stop_mask = string_chunk_stop_mask_avx512_64(_mm512_maskz_loadu_epi8(valid, left),
            _mm512_maskz_loadu_epi8(valid, right)) & (uint64_t)valid;
        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctzll(stop_mask);
            return (int)left[index] - (int)right[index];
        }
        left += limit;
        right += limit;
        count -= limit;
    }
    stop_mask = string_stop_mask_at_avx512(left, right) & low_bits_mask(count);
    if (stop_mask != 0) {
        size_t index = (size_t)__builtin_ctzll(stop_mask);
        return (int)left[index] - (int)right[index];
    }
    if (count <= 64) {
        return 0;
    }
    return compare_strings_loop_avx512(left, right, count, 32U - ((uintptr_t)left & 31U));
}

__attribute__((target("avx512f,avx512bw,avx512vl"), always_inline))
static inline int compare_strings_avx512_core(const unsigned char *left,
    const unsigned char *right, size_t count)
{
    /* strcmp starts with a cheap short-string check. Both paths then
       compare two full blocks before entering the page loop. */
    const size_t prefix = count == SIZE_MAX ? 32 : 0;
    const size_t head = prefix + 256;
    if (__builtin_expect(((uintptr_t)left & 4095U) > 4096U - head ||
                         ((uintptr_t)right & 4095U) > 4096U - head, 0)) {
        return compare_strings_page_start_avx512(left, right, count);
    }
    if (prefix) {
        __m256i a = _mm256_loadu_si256((const __m256i *)left);
        __m256i b = _mm256_loadu_si256((const __m256i *)right);
        unsigned diff = _mm256_cmpneq_epi8_mask(a, b);
        unsigned zero = _mm256_testn_epi8_mask(a, a);
        if (__builtin_expect(diff != 0, 0)) {
            size_t i = __builtin_ctz(diff | zero);
            return (int)left[i] - (int)right[i];
        }
        if (__builtin_expect(zero != 0, 1)) return 0;
    }
#pragma GCC unroll 2
    for (size_t offset = prefix; offset < head; offset += 128) {
        size_t index;
        if (__builtin_expect(compare_block_avx512(left + offset, right + offset, &index), 0)) {
            size_t i = offset + index;
            return i < count ? (int)left[i] - (int)right[i] : 0;
        }
        if (count <= offset + 128) return 0;
    }
    /* Recheck up to 31 bytes to align the first stream for the loop. */
    return compare_strings_loop_avx512(left, right, count,
        head - ((uintptr_t)left & 31U));
}

__attribute__((target("avx512f,avx512bw,avx512vl")))
static int compare_strings_avx512(const unsigned char *left, const unsigned char *right)
{
    return compare_strings_avx512_core(left, right, SIZE_MAX);
}

__attribute__((target("avx512f,avx512bw,avx512vl")))
static int compare_n_strings_avx512(const unsigned char *left, const unsigned char *right,
    size_t count)
{
    return compare_strings_avx512_core(left, right, count);
}

#endif
#endif

#if defined(__x86_64__)
#if defined(IRIS_HAVE_AVX2)
#if !defined(IRIS_HAVE_IFUNC)
static atomic_int cached_avx512_fast = ATOMIC_VAR_INIT(-1);

__attribute__((noinline))
static void *memcpy_fallback(unsigned char *output, const unsigned char *input, size_t count)
{
    int supported = atomic_load_explicit(&cached_avx512_fast, memory_order_relaxed);
    if (supported < 0) {
        supported = detect_avx512();
        atomic_store_explicit(&cached_avx512_fast, supported, memory_order_relaxed);
    }
    if (supported > 0) {
        return copy_avx512(output, input, count);
    }
    if (cpu_has_avx2()) {
        return copy_avx2(output, input, count);
    }
    return copy_sse2(output, input, count);
}
#endif
#endif

#if defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2)
__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static void *memcpy_ifunc_avx512(void *restrict destination, const void *restrict source, size_t count)
{
    unsigned char *output = destination;
    const unsigned char *input = source;

    if (count <= 32) {
        if (count < 16) {
            copy_tiny(output, input, count);
            return destination;
        }
        __m128i first = _mm_loadu_si128((const __m128i *)input);
        __m128i last = _mm_loadu_si128((const __m128i *)(input + count - 16));
        _mm_storeu_si128((__m128i *)output, first);
        _mm_storeu_si128((__m128i *)(output + count - 16), last);
        return destination;
    }
    if (count > 128 && count <= 256)
        return copy_medium_avx512(output, input, count);
    return copy_avx512(output, input, count);
}

__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static void *memmove_ifunc_avx512(void *destination, const void *source, size_t count)
{
    unsigned char *output = destination;
    const unsigned char *input = source;

    if (count == 0 || output == input) {
        return destination;
    }
    if (count == 16) {
        __m128i value = _mm_loadu_si128((const __m128i *)input);
        _mm_storeu_si128((__m128i *)output, value);
        return destination;
    }
    if (count < 16) {
        copy_tiny(output, input, count);
        return destination;
    }
    if (count <= 64) {
        copy_small(output, input, count);
        return destination;
    }
    return move_avx512(output, input, count);
}

__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static void *memset_ifunc_avx512(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    unsigned char byte = (unsigned char)value;

    if (count <= 64) {
        if (count == 16) {
            __m128i chunk = _mm_set1_epi8((char)byte);
            _mm_storeu_si128((__m128i *)output, chunk);
            return destination;
        }
        if (count < 16) {
            set_tiny(output, byte, count);
            return destination;
        }
        set_small(output, byte, count);
        return destination;
    }
    if (__builtin_expect(count <= 256, 1)) {
        return set_medium_avx512(destination, value, count);
    }
    return set_avx512(destination, value, count);
}

__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static int memcmp_ifunc_avx512(const void *left, const void *right, size_t count)
{
    if (__builtin_expect(count < 64, 1)) {
        __mmask64 lanes = low_bits_mask(count);
        __m512i a = _mm512_maskz_loadu_epi8(lanes, left);
        __m512i b = _mm512_maskz_loadu_epi8(lanes, right);
        uint64_t diff = _mm512_cmpneq_epi8_mask(a, b);
        if (__builtin_expect(!diff, 1))
            return 0;
        /* Sort keys often differ in the first word. Comparing it directly
           avoids waiting for the mask to select two byte addresses. */
        if (count >= 8) {
            uint64_t x = load_ordered_word(left), y = load_ordered_word(right);
            if (x != y) return x > y ? 1 : -1;
        } else if (count >= 4) {
            return compare_short_words(left, right, count);
        }
        size_t i = __builtin_ctzll(diff);
        return (int)((const unsigned char *)left)[i] - (int)((const unsigned char *)right)[i];
    }
    if (__builtin_expect(count <= 256, 1))
        return memcmp_short_avx512(left, right, count);
    return memcmp_avx512(left, right, count);
}
#endif

#if !(defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2))
__attribute__((aligned(64)))
void *memcpy(void *restrict destination, const void *restrict source, size_t count)
{
    unsigned char *output = destination;
    const unsigned char *input = source;

    if (count <= 64) {
        if (count == 16) {
            __m128i value = _mm_loadu_si128((const __m128i *)input);
            _mm_storeu_si128((__m128i *)output, value);
            return destination;
        }
        if (count < 16) {
            copy_tiny(output, input, count);
            return destination;
        }
        copy_small(output, input, count);
        return destination;
    }
#if defined(IRIS_HAVE_AVX2)
    if (__builtin_expect(atomic_load_explicit(&cached_avx512_fast, memory_order_relaxed) > 0, 1)) {
        if (count <= 256 && count > 128) {
            return copy_medium_avx512(output, input, count);
        }
        return copy_avx512(output, input, count);
    }
    if (count > 128 && count <= 256 && cpu_has_avx2() && !cpu_has_avx512()) {
        return copy_medium_avx2(output, input, count);
    }
    return memcpy_fallback(output, input, count);
#else
    return copy_sse2(output, input, count);
#endif
}

void *memmove(void *destination, const void *source, size_t count)
{
    unsigned char *output = destination;
    const unsigned char *input = source;

    if (count == 0 || output == input) {
        return destination;
    }
    if (count == 16) {
        __m128i value = _mm_loadu_si128((const __m128i *)input);
        _mm_storeu_si128((__m128i *)output, value);
        return destination;
    }
    if (count < 16) {
        copy_tiny(output, input, count);
        return destination;
    }
    if (count <= 64) {
        copy_small(output, input, count);
        return destination;
    }
#if defined(IRIS_HAVE_AVX2)
    if (cpu_has_avx512()) {
        return move_avx512(output, input, count);
    }
    if (cpu_has_avx2()) {
        return move_avx2(output, input, count);
    }
#endif
    return move_sse2(output, input, count);
}

__attribute__((aligned(64)))
void *memset(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    unsigned char byte = (unsigned char)value;

    if (count <= 64) {
        if (count == 16) {
            __m128i chunk = _mm_set1_epi8((char)byte);
            _mm_storeu_si128((__m128i *)output, chunk);
            return destination;
        }
        if (count < 16) {
            set_tiny(output, byte, count);
            return destination;
        }
        set_small(output, byte, count);
        return destination;
    }
#if defined(IRIS_HAVE_AVX2)
    if (__builtin_expect(count <= 256, 1) && __builtin_expect(cpu_avx512_known(), 1)) {
        return set_medium_avx512(destination, value, count);
    }
    if (count <= 256 && cpu_has_avx2()) {
        return set_medium_avx2(destination, value, count);
    }
    if (cpu_has_avx512()) {
        return set_avx512(destination, value, count);
    }
    if (cpu_has_avx2()) {
        return set_avx2(destination, value, count);
    }
#endif
    return set_sse2(destination, value, count);
}

__attribute__((aligned(64)))
int memcmp(const void *left, const void *right, size_t count)
{
    if (count == 16) {
        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right);
        unsigned int equal_mask = (unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(left_chunk, right_chunk));

        if (__builtin_expect(equal_mask == 0xffffU, 1)) {
            return 0;
        }
        size_t index = (size_t)__builtin_ctz((~equal_mask) & 0xffffU);
        return (int)((const unsigned char *)left)[index] -
            (int)((const unsigned char *)right)[index];
    }
#if defined(IRIS_HAVE_AVX2)
    if (count >= 64) {
        if (__builtin_expect(cpu_avx512_known(), 1) || cpu_has_avx512()) {
            if (count <= 256) {
                return memcmp_short_avx512((const unsigned char *)left,
                    (const unsigned char *)right, count);
            }
            return memcmp_avx512((const unsigned char *)left,
                (const unsigned char *)right, count);
        }
        if (cpu_has_avx2()) {
            return memcmp_avx2((const unsigned char *)left,
                (const unsigned char *)right, count);
        }
    }
#endif
    if (count > 16) {
        return memcmp_sse2(left, right, count);
    }
    return compare_bytes(left, right, count);
}
#endif

#if defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2)
__attribute__((aligned(64), target("avx2")))
static void *memcpy_ifunc_avx2(void *restrict destination, const void *restrict source, size_t count)
{
    unsigned char *output = destination;
    const unsigned char *input = source;

    if (count <= 64) {
        if (count == 16) {
            __m128i value = _mm_loadu_si128((const __m128i *)input);
            _mm_storeu_si128((__m128i *)output, value);
            return destination;
        }
        if (count < 16) {
            copy_tiny(output, input, count);
            return destination;
        }
        copy_small(output, input, count);
        return destination;
    }
    if (count <= 256 && count > 128) {
        return copy_medium_avx2(output, input, count);
    }
    return copy_avx2(output, input, count);
}

__attribute__((aligned(64)))
static void *memcpy_ifunc_sse2(void *restrict destination, const void *restrict source, size_t count)
{
    unsigned char *output = destination;
    const unsigned char *input = source;

    if (count <= 64) {
        if (count == 16) {
            __m128i value = _mm_loadu_si128((const __m128i *)input);
            _mm_storeu_si128((__m128i *)output, value);
            return destination;
        }
        if (count < 16) {
            copy_tiny(output, input, count);
            return destination;
        }
        copy_small(output, input, count);
        return destination;
    }
    return copy_sse2(output, input, count);
}

__attribute__((aligned(64), target("avx2")))
static void *memmove_ifunc_avx2(void *destination, const void *source, size_t count)
{
    unsigned char *output = destination;
    const unsigned char *input = source;

    if (count == 0 || output == input) {
        return destination;
    }
    if (count == 16) {
        __m128i value = _mm_loadu_si128((const __m128i *)input);
        _mm_storeu_si128((__m128i *)output, value);
        return destination;
    }
    if (count < 16) {
        copy_tiny(output, input, count);
        return destination;
    }
    if (count <= 64) {
        copy_small(output, input, count);
        return destination;
    }
    return move_avx2(output, input, count);
}

__attribute__((aligned(64)))
static void *memmove_ifunc_sse2(void *destination, const void *source, size_t count)
{
    unsigned char *output = destination;
    const unsigned char *input = source;

    if (count == 0 || output == input) {
        return destination;
    }
    if (count == 16) {
        __m128i value = _mm_loadu_si128((const __m128i *)input);
        _mm_storeu_si128((__m128i *)output, value);
        return destination;
    }
    if (count < 16) {
        copy_tiny(output, input, count);
        return destination;
    }
    if (count <= 64) {
        copy_small(output, input, count);
        return destination;
    }
    return move_sse2(output, input, count);
}

__attribute__((aligned(64), target("avx2")))
static void *memset_ifunc_avx2(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    unsigned char byte = (unsigned char)value;

    if (count <= 64) {
        if (count == 16) {
            __m128i chunk = _mm_set1_epi8((char)byte);
            _mm_storeu_si128((__m128i *)output, chunk);
            return destination;
        }
        if (count < 16) {
            set_tiny(output, byte, count);
            return destination;
        }
        set_small(output, byte, count);
        return destination;
    }
    if (__builtin_expect(count <= 256, 1)) {
        return set_medium_avx2(destination, value, count);
    }
    return set_avx2(destination, value, count);
}

__attribute__((aligned(64)))
static void *memset_ifunc_sse2(void *destination, int value, size_t count)
{
    unsigned char *output = destination;
    unsigned char byte = (unsigned char)value;

    if (count <= 64) {
        if (count == 16) {
            __m128i chunk = _mm_set1_epi8((char)byte);
            _mm_storeu_si128((__m128i *)output, chunk);
            return destination;
        }
        if (count < 16) {
            set_tiny(output, byte, count);
            return destination;
        }
        set_small(output, byte, count);
        return destination;
    }
    return set_sse2(destination, value, count);
}

__attribute__((aligned(64), target("avx2")))
static int memcmp_ifunc_avx2(const void *left, const void *right, size_t count)
{
    if (count == 16) {
        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right);
        unsigned int equal_mask = (unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(left_chunk, right_chunk));

        if (__builtin_expect(equal_mask == 0xffffU, 1)) {
            return 0;
        }
        size_t index = (size_t)__builtin_ctz((~equal_mask) & 0xffffU);
        return (int)((const unsigned char *)left)[index] -
            (int)((const unsigned char *)right)[index];
    }
    if (count >= 64) {
        return memcmp_avx2((const unsigned char *)left,
            (const unsigned char *)right, count);
    }
    if (count > 16) {
        return memcmp_sse2(left, right, count);
    }
    return compare_bytes(left, right, count);
}

__attribute__((aligned(64)))
static int memcmp_ifunc_sse2(const void *left, const void *right, size_t count)
{
    if (count == 16) {
        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right);
        unsigned int equal_mask = (unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(left_chunk, right_chunk));

        if (__builtin_expect(equal_mask == 0xffffU, 1)) {
            return 0;
        }
        size_t index = (size_t)__builtin_ctz((~equal_mask) & 0xffffU);
        return (int)((const unsigned char *)left)[index] -
            (int)((const unsigned char *)right)[index];
    }
    if (count > 16) {
        return memcmp_sse2(left, right, count);
    }
    return compare_bytes(left, right, count);
}

static void *(*resolve_memcpy(void))(void *restrict, const void *restrict, size_t)
{
    if (detect_avx512()) {
        return memcpy_ifunc_avx512;
    }
    return detect_avx2() ? memcpy_ifunc_avx2 : memcpy_ifunc_sse2;
}
static void *(*resolve_memmove(void))(void *, const void *, size_t)
{
    if (detect_avx512()) {
        return memmove_ifunc_avx512;
    }
    return detect_avx2() ? memmove_ifunc_avx2 : memmove_ifunc_sse2;
}
static void *(*resolve_memset(void))(void *, int, size_t)
{
    if (detect_avx512()) {
        return memset_ifunc_avx512;
    }
    return detect_avx2() ? memset_ifunc_avx2 : memset_ifunc_sse2;
}
static int (*resolve_memcmp(void))(const void *, const void *, size_t)
{
    if (detect_avx512()) {
        return memcmp_ifunc_avx512;
    }
    return detect_avx2() ? memcmp_ifunc_avx2 : memcmp_ifunc_sse2;
}

void *memcpy(void *restrict destination, const void *restrict source, size_t count)
    __attribute__((ifunc("resolve_memcpy")));
void *memmove(void *destination, const void *source, size_t count)
    __attribute__((ifunc("resolve_memmove")));
void *memset(void *destination, int value, size_t count)
    __attribute__((ifunc("resolve_memset")));
int memcmp(const void *left, const void *right, size_t count)
    __attribute__((ifunc("resolve_memcmp")));
#endif

static void *memchr_sse2(const unsigned char *bytes, unsigned char target, size_t count)
{
    const __m128i target_vector = _mm_set1_epi8((char)target);

    /* Test 64 bytes per step; locate the exact byte only on a hit. */
    while (count >= 64) {
        __m128i first = _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)bytes), target_vector);
        __m128i second = _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)(bytes + 16)),
            target_vector);
        __m128i third = _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)(bytes + 32)),
            target_vector);
        __m128i fourth = _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)(bytes + 48)),
            target_vector);
        __m128i any = _mm_or_si128(_mm_or_si128(first, second), _mm_or_si128(third, fourth));

        if (_mm_movemask_epi8(any) != 0) {
            uint64_t mask = (uint64_t)(unsigned int)_mm_movemask_epi8(first) |
                ((uint64_t)(unsigned int)_mm_movemask_epi8(second) << 16) |
                ((uint64_t)(unsigned int)_mm_movemask_epi8(third) << 32) |
                ((uint64_t)(unsigned int)_mm_movemask_epi8(fourth) << 48);

            return (void *)(bytes + __builtin_ctzll(mask));
        }
        bytes += 64;
        count -= 64;
    }
    while (count >= 16) {
        __m128i chunk = _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)bytes), target_vector);
        unsigned int mask = (unsigned int)_mm_movemask_epi8(chunk);

        if (mask != 0) {
            return (void *)(bytes + __builtin_ctz(mask));
        }
        bytes += 16;
        count -= 16;
    }
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] == target) {
            return (void *)(bytes + index);
        }
    }
    return NULL;
}

#if defined(IRIS_HAVE_AVX2)
__attribute__((target("avx512f,avx512bw,avx512vl")))
static void *memchr_avx512(const unsigned char *bytes, unsigned char target, size_t count)
{
    const __m512i target_vector = _mm512_set1_epi8((char)target);

    if (count <= 64) {
        __mmask64 valid = (__mmask64)low_bits_mask(count);
        uint64_t mask = (uint64_t)_mm512_mask_cmpeq_epi8_mask(valid,
            _mm512_maskz_loadu_epi8(valid, bytes), target_vector);
        return mask != 0 ? (void *)(bytes + __builtin_ctzll(mask)) : NULL;
    }
    if (count <= 128) {
        uint64_t mask = (uint64_t)_mm512_cmpeq_epi8_mask(
            _mm512_loadu_si512((const void *)bytes), target_vector);
        if (mask != 0) {
            return (void *)(bytes + __builtin_ctzll(mask));
        }
        mask = (uint64_t)_mm512_cmpeq_epi8_mask(
            _mm512_loadu_si512((const void *)(bytes + count - 64)), target_vector);
        return mask != 0 ? (void *)(bytes + count - 64 + __builtin_ctzll(mask)) : NULL;
    }
    while (count >= 256) {
        __m512i diff0 = _mm512_xor_si512(_mm512_loadu_si512((const void *)bytes), target_vector);
        __m512i diff1 = _mm512_xor_si512(_mm512_loadu_si512((const void *)(bytes + 64)), target_vector);
        __m512i diff2 = _mm512_xor_si512(_mm512_loadu_si512((const void *)(bytes + 128)), target_vector);
        __m512i diff3 = _mm512_xor_si512(_mm512_loadu_si512((const void *)(bytes + 192)), target_vector);
        __m512i minimum = _mm512_min_epu8(_mm512_min_epu8(diff0, diff1),
            _mm512_min_epu8(diff2, diff3));

        if (__builtin_expect((uint64_t)_mm512_testn_epi8_mask(minimum, minimum) != 0, 0)) {
            uint64_t mask = (uint64_t)_mm512_testn_epi8_mask(diff0, diff0);
            if (mask != 0) {
                return (void *)(bytes + __builtin_ctzll(mask));
            }
            mask = (uint64_t)_mm512_testn_epi8_mask(diff1, diff1);
            if (mask != 0) {
                return (void *)(bytes + 64 + __builtin_ctzll(mask));
            }
            mask = (uint64_t)_mm512_testn_epi8_mask(diff2, diff2);
            if (mask != 0) {
                return (void *)(bytes + 128 + __builtin_ctzll(mask));
            }
            mask = (uint64_t)_mm512_testn_epi8_mask(diff3, diff3);
            return (void *)(bytes + 192 + __builtin_ctzll(mask));
        }
        bytes += 256;
        count -= 256;
    }
    while (count >= 64) {
        uint64_t mask = (uint64_t)_mm512_cmpeq_epi8_mask(
            _mm512_loadu_si512((const void *)bytes), target_vector);
        if (mask != 0) {
            return (void *)(bytes + __builtin_ctzll(mask));
        }
        bytes += 64;
        count -= 64;
    }
    if (count > 0) {
        __mmask64 valid = (__mmask64)low_bits_mask(count);
        uint64_t mask = (uint64_t)_mm512_mask_cmpeq_epi8_mask(valid,
            _mm512_maskz_loadu_epi8(valid, bytes), target_vector);
        if (mask != 0) {
            return (void *)(bytes + __builtin_ctzll(mask));
        }
    }
    return NULL;
}

__attribute__((target("avx2")))
static void *memchr_avx2(const unsigned char *bytes, unsigned char target, size_t count)
{
    const __m256i target_vector = _mm256_set1_epi8((char)target);

    while (count >= 128) {
        __m256i first = _mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i *)bytes),
            target_vector);
        __m256i second = _mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i *)(bytes + 32)),
            target_vector);
        __m256i third = _mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i *)(bytes + 64)),
            target_vector);
        __m256i fourth = _mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i *)(bytes + 96)),
            target_vector);
        __m256i any = _mm256_or_si256(_mm256_or_si256(first, second),
            _mm256_or_si256(third, fourth));

        if (!_mm256_testz_si256(any, any)) {
            unsigned int mask = (unsigned int)_mm256_movemask_epi8(first);
            if (mask != 0) {
                return (void *)(bytes + __builtin_ctz(mask));
            }
            mask = (unsigned int)_mm256_movemask_epi8(second);
            if (mask != 0) {
                return (void *)(bytes + 32 + __builtin_ctz(mask));
            }
            mask = (unsigned int)_mm256_movemask_epi8(third);
            if (mask != 0) {
                return (void *)(bytes + 64 + __builtin_ctz(mask));
            }
            return (void *)(bytes + 96 + __builtin_ctz(
                (unsigned int)_mm256_movemask_epi8(fourth)));
        }
        bytes += 128;
        count -= 128;
    }
    while (count >= 32) {
        __m256i chunk = _mm256_cmpeq_epi8(_mm256_loadu_si256((const __m256i *)bytes),
            target_vector);
        unsigned int mask = (unsigned int)_mm256_movemask_epi8(chunk);

        if (mask != 0) {
            return (void *)(bytes + __builtin_ctz(mask));
        }
        bytes += 32;
        count -= 32;
    }
    return memchr_sse2(bytes, target, count);
}
#endif

__attribute__((aligned(64)))
/* Aligned-block search; used when the string's own blocks would cross a page. */
static char *strrchr_aligned(const char *string, unsigned char target)
{
    const __m128i target_vector = _mm_set1_epi8((char)target);
    const __m128i zero_vector = _mm_setzero_si128();
    const char *first = (const char *)((uintptr_t)string & ~(uintptr_t)15U);
    /* Bytes before the start of the string share the first aligned chunk. */
    unsigned int first_valid = 0xffffU << ((uintptr_t)string & 15U);
    const char *chunk = first;
    unsigned int valid = first_valid;
    unsigned int terminators;

    /* Find the terminator first; the last match is then searched backwards from it. */
    for (;;) {
        terminators = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_load_si128((const __m128i *)chunk), zero_vector)) & valid;
        if (terminators != 0) {
            break;
        }
        chunk += 16;
        valid = 0xffffU;
    }

    /* Matches after the terminator belong to the next string. */
    unsigned int limit = (unsigned int)__builtin_ctz(terminators);

    for (;;) {
        unsigned int matches = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_load_si128((const __m128i *)chunk), target_vector)) & valid & ((2U << limit) - 1U);

        if (matches != 0) {
            return (char *)(chunk + (31 - __builtin_clz(matches)));
        }
        if (chunk == first) {
            return NULL;
        }
        chunk -= 16;
        valid = chunk == first ? first_valid : 0xffffU;
        limit = 15U;
    }
}

#if defined(IRIS_HAVE_AVX2)
/* Strings ending within the first 64 bytes: two unaligned vectors each for the terminator and the target. */
__attribute__((aligned(64), target("avx2")))
static char *strrchr_avx2_window(const char *string, unsigned char target)
{
    if (((uintptr_t)string & 4095U) > 4096U - 64U) {
        return strrchr_aligned(string, target);
    }
    const __m256i zero_vector = _mm256_setzero_si256();
    const __m256i target_vector = _mm256_set1_epi8((char)target);
    __m256i low = _mm256_loadu_si256((const __m256i *)string);
    __m256i high = _mm256_loadu_si256((const __m256i *)(string + 32));
    uint64_t terminators = ((uint64_t)(unsigned int)_mm256_movemask_epi8(
        _mm256_cmpeq_epi8(low, zero_vector))) |
        ((uint64_t)(unsigned int)_mm256_movemask_epi8(
        _mm256_cmpeq_epi8(high, zero_vector))) << 32;

    if (terminators == 0) {
        return strrchr_aligned(string, target);
    }
    /* Matches after the terminator belong to the next string. */
    uint64_t keep = (2ULL << __builtin_ctzll(terminators)) - 1U;
    uint64_t matches = (((uint64_t)(unsigned int)_mm256_movemask_epi8(
        _mm256_cmpeq_epi8(low, target_vector))) |
        ((uint64_t)(unsigned int)_mm256_movemask_epi8(
        _mm256_cmpeq_epi8(high, target_vector))) << 32) & keep;

    return matches != 0 ? (char *)(string + 63 - __builtin_clzll(matches)) : NULL;
}
#endif

#if defined(IRIS_HAVE_AVX2) && !defined(IRIS_HAVE_IFUNC)
__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static char *strrchr_avx512_window(const char *string, unsigned char target)
{
    if (__builtin_expect(((uintptr_t)string & 4095U) > 4096U - 64U, 0)) {
        return strrchr_aligned(string, target);
    }
    __m512i chunk = _mm512_loadu_si512((const void *)string);
    uint64_t terminators = (uint64_t)_mm512_testn_epi8_mask(chunk, chunk);

    if (__builtin_expect(terminators == 0, 0)) {
        return strrchr_aligned(string, target);
    }
    uint64_t keep = (2ULL << __builtin_ctzll(terminators)) - 1U;
    uint64_t matches = (uint64_t)_mm512_cmpeq_epi8_mask(chunk,
        _mm512_set1_epi8((char)target)) & keep;

    return matches != 0 ? (char *)(string + 63 - __builtin_clzll(matches)) : NULL;
}
#endif

#if defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2)
__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static char *strrchr_ifunc_avx512(const char *string, int character)
{
    unsigned char target = (unsigned char)character;
    if (__builtin_expect(((uintptr_t)string & 4095U) > 4096U - 64U, 0)) {
        return strrchr_aligned(string, target);
    }
    __m512i chunk = _mm512_loadu_si512((const void *)string);
    uint64_t terminators = (uint64_t)_mm512_testn_epi8_mask(chunk, chunk);

    if (__builtin_expect(terminators == 0, 0)) {
        return strrchr_aligned(string, target);
    }
    uint64_t keep = (2ULL << __builtin_ctzll(terminators)) - 1U;
    uint64_t matches = (uint64_t)_mm512_cmpeq_epi8_mask(chunk,
        _mm512_set1_epi8((char)target)) & keep;

    return matches != 0 ? (char *)(string + 63 - __builtin_clzll(matches)) : NULL;
}

__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static void *memchr_ifunc_avx512(const void *memory, int character, size_t count)
{
    if (__builtin_expect(count == 16, 1)) {
        __m128i v = _mm_loadu_si128((const __m128i *)memory);
        unsigned mask = _mm_movemask_epi8(_mm_cmpeq_epi8(v, _mm_set1_epi8(character)));
        if (__builtin_expect(!mask, 0))
            return NULL;
        return (void *)((const unsigned char *)memory + __builtin_ctz(mask));
    }
    return memchr_avx512(memory, (unsigned char)character, count);
}
#endif

#if !(defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2))
__attribute__((aligned(64)))
char *strrchr(const char *string, int character)
{
    unsigned char target = (unsigned char)character;

#if defined(IRIS_HAVE_AVX2)
    if (__builtin_expect(cpu_avx512_known(), 1) || cpu_has_avx512()) {
        return strrchr_avx512_window(string, target);
    }
    if (cpu_has_avx2()) {
        return strrchr_avx2_window(string, target);
    }
#endif
    return strrchr_aligned(string, target);
}

__attribute__((aligned(64)))
void *memchr(const void *memory, int character, size_t count)
{
    const unsigned char *bytes = (const unsigned char *)memory;
    unsigned char target = (unsigned char)character;

    /* Two overlapping vectors cover any count from 16 to 32 without a loop. */
    if (count >= 16 && count <= 32) {
        const __m128i target_vector = _mm_set1_epi8((char)target);
        unsigned int head = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_loadu_si128((const __m128i *)bytes), target_vector));
        unsigned int tail = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_loadu_si128((const __m128i *)(bytes + count - 16)), target_vector));
        unsigned int mask = head | (tail << (count - 16));

        return mask != 0 ? (void *)(bytes + __builtin_ctz(mask)) : NULL;
    }
#if defined(IRIS_HAVE_AVX2)
    if (count >= 64) {
        if (__builtin_expect(cpu_avx512_known(), 1) || cpu_has_avx512()) {
            return memchr_avx512(bytes, target, count);
        }
        if (cpu_has_avx2()) {
            return memchr_avx2(bytes, target, count);
        }
    }
#endif
    return memchr_sse2(bytes, target, count);
}
#endif

#if defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2)
__attribute__((aligned(64), target("avx2")))
static char *strrchr_ifunc_avx2(const char *string, int character)
{
    return strrchr_avx2_window(string, (unsigned char)character);
}

__attribute__((aligned(64)))
static char *strrchr_ifunc_sse2(const char *string, int character)
{
    return strrchr_aligned(string, (unsigned char)character);
}

__attribute__((aligned(64), target("avx2")))
static void *memchr_ifunc_avx2(const void *memory, int character, size_t count)
{
    const unsigned char *bytes = (const unsigned char *)memory;
    unsigned char target = (unsigned char)character;

    if (count >= 16 && count <= 32) {
        const __m128i target_vector = _mm_set1_epi8((char)target);
        unsigned int head = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_loadu_si128((const __m128i *)bytes), target_vector));
        unsigned int tail = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_loadu_si128((const __m128i *)(bytes + count - 16)), target_vector));
        unsigned int mask = head | (tail << (count - 16));

        return mask != 0 ? (void *)(bytes + __builtin_ctz(mask)) : NULL;
    }
    if (count >= 64) {
        return memchr_avx2(bytes, target, count);
    }
    return memchr_sse2(bytes, target, count);
}

__attribute__((aligned(64)))
static void *memchr_ifunc_sse2(const void *memory, int character, size_t count)
{
    const unsigned char *bytes = (const unsigned char *)memory;
    unsigned char target = (unsigned char)character;

    if (count >= 16 && count <= 32) {
        const __m128i target_vector = _mm_set1_epi8((char)target);
        unsigned int head = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_loadu_si128((const __m128i *)bytes), target_vector));
        unsigned int tail = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(
            _mm_loadu_si128((const __m128i *)(bytes + count - 16)), target_vector));
        unsigned int mask = head | (tail << (count - 16));

        return mask != 0 ? (void *)(bytes + __builtin_ctz(mask)) : NULL;
    }
    return memchr_sse2(bytes, target, count);
}

static char *(*resolve_strrchr(void))(const char *, int)
{
    if (detect_avx512()) {
        return strrchr_ifunc_avx512;
    }
    return detect_avx2() ? strrchr_ifunc_avx2 : strrchr_ifunc_sse2;
}
static void *(*resolve_memchr(void))(const void *, int, size_t)
{
    if (detect_avx512()) {
        return memchr_ifunc_avx512;
    }
    return detect_avx2() ? memchr_ifunc_avx2 : memchr_ifunc_sse2;
}

char *strrchr(const char *string, int character)
    __attribute__((ifunc("resolve_strrchr")));
void *memchr(const void *memory, int character, size_t count)
    __attribute__((ifunc("resolve_memchr")));

__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static size_t strlen_ifunc_avx512(const char *string)
{
    const unsigned char *bytes = (const unsigned char *)string;
    if (__builtin_expect(((uintptr_t)bytes & 4095U) <= 4096U - 64U, 1)) {
        __m512i first = _mm512_loadu_si512(bytes);
        uint64_t zeros = _mm512_testn_epi8_mask(first, first);
        if (zeros) return (size_t)__builtin_ctzll(zeros);
        if (((uintptr_t)bytes & 4095U) <= 4096U - 320U) {
            size_t index = first_zero_block(bytes + 64);
            if (index != 256) return 64 + index;
            return 320 + strlen_avx512(bytes + 320);
        }
        return 64 + strlen_avx512(bytes + 64);
    }
    return strlen_avx512(bytes);
}

__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static int strcmp_ifunc_avx512(const char *left, const char *right)
{
    return compare_strings_avx512((const unsigned char *)left, (const unsigned char *)right);
}

__attribute__((aligned(64), target("avx512f,avx512bw,avx512vl")))
static int strncmp_ifunc_avx512(const char *left, const char *right, size_t count)
{
    if (__builtin_expect(count <= 32, 1)) {
        if (!count)
            return 0;
        if (__builtin_expect((((uintptr_t)left | (uintptr_t)right) & 4095U) > 4096U - 32U, 0))
            return compare_strings_page_start_avx512((const unsigned char *)left,
                (const unsigned char *)right, count);
        __m256i a = _mm256_loadu_si256((const __m256i *)left);
        __m256i b = _mm256_loadu_si256((const __m256i *)right);
        unsigned diff = _mm256_cmpneq_epi8_mask(a, b);
        if (__builtin_expect(!diff, 1))
            return 0;
        size_t i = __builtin_ctz(diff | _mm256_testn_epi8_mask(a, a));
        return i < count ? (int)(unsigned char)left[i] - (int)(unsigned char)right[i] : 0;
    }
    return compare_n_strings_avx512((const unsigned char *)left, (const unsigned char *)right, count);
}

__attribute__((aligned(64), target("avx2")))
static size_t strlen_ifunc_avx2(const char *string)
{
    const unsigned char *bytes = (const unsigned char *)string;
    if (__builtin_expect(((uintptr_t)bytes & 4095U) <= 4096U - 32U, 1)) {
        const __m128i zero = _mm_setzero_si128();
        unsigned int zero_mask = (unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)bytes), zero)) |
            ((unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)(bytes + 16)), zero)) << 16);

        if (zero_mask != 0) {
            return (size_t)__builtin_ctz(zero_mask);
        }
    }
    return strlen_avx2(bytes);
}

__attribute__((aligned(64)))
static size_t strlen_ifunc_sse2(const char *string)
{
    const unsigned char *bytes = (const unsigned char *)string;
    if (__builtin_expect(((uintptr_t)bytes & 4095U) <= 4096U - 32U, 1)) {
        const __m128i zero = _mm_setzero_si128();
        unsigned int zero_mask = (unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)bytes), zero)) |
            ((unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)(bytes + 16)), zero)) << 16);

        if (zero_mask != 0) {
            return (size_t)__builtin_ctz(zero_mask);
        }
    }
    return strlen_sse2(bytes);
}

__attribute__((aligned(64), target("avx2")))
static int strcmp_ifunc_avx2(const char *left, const char *right)
{
    const unsigned char *left_bytes = (const unsigned char *)left;
    const unsigned char *right_bytes = (const unsigned char *)right;

    if ((((uintptr_t)left_bytes & 4095U) <= 4096U - 32U) &
            (((uintptr_t)right_bytes & 4095U) <= 4096U - 32U)) {
        unsigned int stop_mask = string_chunk_stop_mask(
            _mm_loadu_si128((const __m128i *)left_bytes),
            _mm_loadu_si128((const __m128i *)right_bytes)) |
            (string_chunk_stop_mask(_mm_loadu_si128((const __m128i *)(left_bytes + 16)),
            _mm_loadu_si128((const __m128i *)(right_bytes + 16))) << 16);

        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)left_bytes[index] - (int)right_bytes[index];
        }
    }
    return compare_strings_avx2(left_bytes, right_bytes, SIZE_MAX, 0);
}

__attribute__((aligned(64)))
static int strcmp_ifunc_sse2(const char *left, const char *right)
{
    const unsigned char *left_bytes = (const unsigned char *)left;
    const unsigned char *right_bytes = (const unsigned char *)right;

    if ((((uintptr_t)left_bytes & 4095U) <= 4096U - 32U) &
            (((uintptr_t)right_bytes & 4095U) <= 4096U - 32U)) {
        unsigned int stop_mask = string_chunk_stop_mask(
            _mm_loadu_si128((const __m128i *)left_bytes),
            _mm_loadu_si128((const __m128i *)right_bytes)) |
            (string_chunk_stop_mask(_mm_loadu_si128((const __m128i *)(left_bytes + 16)),
            _mm_loadu_si128((const __m128i *)(right_bytes + 16))) << 16);

        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)left_bytes[index] - (int)right_bytes[index];
        }
    }
    return compare_strings_sse2(left_bytes, right_bytes, SIZE_MAX, 0);
}

__attribute__((aligned(64), target("avx2")))
static int strncmp_ifunc_avx2(const char *left, const char *right, size_t count)
{
    const unsigned char *left_bytes = (const unsigned char *)left;
    const unsigned char *right_bytes = (const unsigned char *)right;

    if (count == 0) {
        return 0;
    }
    uintptr_t page_offsets = ((uintptr_t)left_bytes | (uintptr_t)right_bytes) & 4095U;
    if (count <= 16 && page_offsets <= 4096U - 16U) {
        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left_bytes);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right_bytes);
        unsigned int stop_mask = string_chunk_stop_mask(left_chunk, right_chunk);
        if (stop_mask == 0) {
            return 0;
        }
        size_t index = (size_t)__builtin_ctz(stop_mask);
        return index < count ? (int)left_bytes[index] - (int)right_bytes[index] : 0;
    }
    if (count <= 32 && page_offsets <= 4096U - 32U) {
        unsigned int stop_mask = string_chunk_stop_mask(
            _mm_loadu_si128((const __m128i *)left_bytes),
            _mm_loadu_si128((const __m128i *)right_bytes)) |
            (string_chunk_stop_mask(_mm_loadu_si128((const __m128i *)(left_bytes + 16)),
            _mm_loadu_si128((const __m128i *)(right_bytes + 16))) << 16);

        if (count < 32) {
            stop_mask &= (1U << count) - 1U;
        }
        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)left_bytes[index] - (int)right_bytes[index];
        }
        return 0;
    }
    return compare_strings_avx2(left_bytes, right_bytes, count, 1);
}

__attribute__((aligned(64)))
static int strncmp_ifunc_sse2(const char *left, const char *right, size_t count)
{
    const unsigned char *left_bytes = (const unsigned char *)left;
    const unsigned char *right_bytes = (const unsigned char *)right;

    if (count == 0) {
        return 0;
    }
    uintptr_t page_offsets = ((uintptr_t)left_bytes | (uintptr_t)right_bytes) & 4095U;
    if (count <= 16 && page_offsets <= 4096U - 16U) {
        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left_bytes);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right_bytes);
        unsigned int stop_mask = string_chunk_stop_mask(left_chunk, right_chunk);
        if (stop_mask == 0) {
            return 0;
        }
        size_t index = (size_t)__builtin_ctz(stop_mask);
        return index < count ? (int)left_bytes[index] - (int)right_bytes[index] : 0;
    }
    if (count <= 32 && page_offsets <= 4096U - 32U) {
        unsigned int stop_mask = string_chunk_stop_mask(
            _mm_loadu_si128((const __m128i *)left_bytes),
            _mm_loadu_si128((const __m128i *)right_bytes)) |
            (string_chunk_stop_mask(_mm_loadu_si128((const __m128i *)(left_bytes + 16)),
            _mm_loadu_si128((const __m128i *)(right_bytes + 16))) << 16);

        if (count < 32) {
            stop_mask &= (1U << count) - 1U;
        }
        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)left_bytes[index] - (int)right_bytes[index];
        }
        return 0;
    }
    return compare_strings_sse2(left_bytes, right_bytes, count, 1);
}

static size_t (*resolve_strlen(void))(const char *)
{
    if (detect_avx512()) {
        return strlen_ifunc_avx512;
    }
    return detect_avx2() ? strlen_ifunc_avx2 : strlen_ifunc_sse2;
}
static int (*resolve_strcmp(void))(const char *, const char *)
{
    if (detect_avx512()) {
        return strcmp_ifunc_avx512;
    }
    return detect_avx2() ? strcmp_ifunc_avx2 : strcmp_ifunc_sse2;
}
static int (*resolve_strncmp(void))(const char *, const char *, size_t)
{
    if (detect_avx512()) {
        return strncmp_ifunc_avx512;
    }
    return detect_avx2() ? strncmp_ifunc_avx2 : strncmp_ifunc_sse2;
}

size_t strlen(const char *string) __attribute__((ifunc("resolve_strlen")));
int strcmp(const char *left, const char *right) __attribute__((ifunc("resolve_strcmp")));
int strcoll(const char *left, const char *right) __attribute__((ifunc("resolve_strcmp")));
int strncmp(const char *left, const char *right, size_t count) __attribute__((ifunc("resolve_strncmp")));
#endif

#if !(defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2))
__attribute__((noinline))
static size_t strlen_generic(const unsigned char *bytes)
{
#if defined(IRIS_HAVE_AVX2)
    if (cpu_has_avx512()) {
        return strlen_avx512(bytes);
    }
#endif
    if (__builtin_expect(((uintptr_t)bytes & 4095U) <= 4096U - 32U, 1)) {
        const __m128i zero = _mm_setzero_si128();
        __m128i first = _mm_loadu_si128((const __m128i *)bytes);
        unsigned int zero_mask = (unsigned int)_mm_movemask_epi8(_mm_cmpeq_epi8(first, zero));

        if (__builtin_expect(zero_mask != 0, 1)) {
            return (size_t)__builtin_ctz(zero_mask);
        }
        __m128i second = _mm_loadu_si128((const __m128i *)(bytes + 16));
        unsigned int second_zero_mask = (unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(second, zero));
        if (__builtin_expect(second_zero_mask != 0, 1)) {
            return 16 + (size_t)__builtin_ctz(second_zero_mask);
        }
    }
#if defined(IRIS_HAVE_AVX2)
    if (cpu_has_avx2()) {
        return strlen_avx2(bytes);
    }
#endif
    return strlen_sse2(bytes);
}

#if !(defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2))
size_t strlen(const char *string)
{
    const unsigned char *bytes = (const unsigned char *)string;

    /* Short strings: two SSE2 compares beat entering the wider vector path. */
    if (__builtin_expect(((uintptr_t)bytes & 4095U) <= 4096U - 32U, 1)) {
        const __m128i zero = _mm_setzero_si128();
        unsigned int zero_mask = (unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)bytes), zero)) |
            ((unsigned int)_mm_movemask_epi8(
            _mm_cmpeq_epi8(_mm_loadu_si128((const __m128i *)(bytes + 16)), zero)) << 16);

        if (zero_mask != 0) {
            return (size_t)__builtin_ctz(zero_mask);
        }
    }
#if defined(IRIS_HAVE_AVX2)
    if (__builtin_expect(cpu_avx512_known(), 1)) {
        return strlen_avx512(bytes);
    }
#endif
    return strlen_generic(bytes);
}
#endif

__attribute__((noinline))
static int strcmp_generic(const unsigned char *left_bytes, const unsigned char *right_bytes)
{
    size_t left_off = (uintptr_t)left_bytes & 4095U;
    size_t right_off = (uintptr_t)right_bytes & 4095U;

#if defined(IRIS_HAVE_AVX2)
    if (cpu_has_avx512()) {
        return compare_strings_avx512(left_bytes, right_bytes);
    }
#endif
    if (__builtin_expect((left_off <= 4096U - 32U) & (right_off <= 4096U - 32U), 1)) {
        __m128i left0 = _mm_loadu_si128((const __m128i *)left_bytes);
        __m128i right0 = _mm_loadu_si128((const __m128i *)right_bytes);
        unsigned int stop_mask = string_chunk_stop_mask(left0, right0);
        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)left_bytes[index] - (int)right_bytes[index];
        }
        __m128i left1 = _mm_loadu_si128((const __m128i *)(left_bytes + 16));
        __m128i right1 = _mm_loadu_si128((const __m128i *)(right_bytes + 16));
        stop_mask = string_chunk_stop_mask(left1, right1);
        if (__builtin_expect(stop_mask != 0, 1)) {
            size_t index = 16 + (size_t)__builtin_ctz(stop_mask);
            return (int)left_bytes[index] - (int)right_bytes[index];
        }
        left_bytes += 32;
        right_bytes += 32;
    }
#if defined(IRIS_HAVE_AVX2)
    if (cpu_has_avx2()) {
        return compare_strings_avx2(left_bytes, right_bytes, SIZE_MAX, 0);
    }
#endif
    return compare_strings_sse2(left_bytes, right_bytes, SIZE_MAX, 0);
}

#if !(defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2))
__attribute__((aligned(64)))
int strcmp(const char *left, const char *right)
{
    const unsigned char *left_bytes = (const unsigned char *)left;
    const unsigned char *right_bytes = (const unsigned char *)right;

    /* Short strings: two SSE2 compares settle them before the wider path. */
    if ((((uintptr_t)left_bytes & 4095U) <= 4096U - 32U) &
            (((uintptr_t)right_bytes & 4095U) <= 4096U - 32U)) {
        unsigned int stop_mask = string_chunk_stop_mask(
            _mm_loadu_si128((const __m128i *)left_bytes),
            _mm_loadu_si128((const __m128i *)right_bytes)) |
            (string_chunk_stop_mask(_mm_loadu_si128((const __m128i *)(left_bytes + 16)),
            _mm_loadu_si128((const __m128i *)(right_bytes + 16))) << 16);

        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)left_bytes[index] - (int)right_bytes[index];
        }
    }
#if defined(IRIS_HAVE_AVX2)
    if (__builtin_expect(cpu_avx512_known(), 1)) {
        return compare_strings_avx512((const unsigned char *)left,
            (const unsigned char *)right);
    }
#endif
    return strcmp_generic((const unsigned char *)left, (const unsigned char *)right);
}

/* Iris uses bytewise collation. Expand the symbol name for prefixed builds. */
#define STRINGIFY_SYMBOL(name) #name
#define STRINGIFY_EXPANDED_SYMBOL(name) STRINGIFY_SYMBOL(name)
int strcoll(const char *left, const char *right)
    __attribute__((alias(STRINGIFY_EXPANDED_SYMBOL(strcmp))));
#undef STRINGIFY_EXPANDED_SYMBOL
#undef STRINGIFY_SYMBOL
#endif

__attribute__((noinline))
static int strncmp_generic(const char *left, const char *right, size_t count)
{
#if defined(IRIS_HAVE_AVX2)
    if (cpu_has_avx512()) {
        return compare_n_strings_avx512((const unsigned char *)left,
            (const unsigned char *)right, count);
    }
#endif
    if (count == 16 && (((uintptr_t)left & 4095U) <= 4096U - 16U) &
            (((uintptr_t)right & 4095U) <= 4096U - 16U)) {
        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right);
        unsigned int stop_mask = string_chunk_stop_mask(left_chunk, right_chunk);
        if (__builtin_expect(stop_mask != 0, 1)) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)(unsigned char)left[index] - (int)(unsigned char)right[index];
        }
        return 0;
    }
    if (count <= 16) {
        for (size_t index = 0; index < count; index++) {
            unsigned char left_char = (unsigned char)left[index];
            unsigned char right_char = (unsigned char)right[index];
            if (left_char != right_char) {
                return (int)left_char - (int)right_char;
            }
            if (left_char == '\0') {
                return 0;
            }
        }
        return 0;
    }
#if defined(IRIS_HAVE_AVX2)
    if (count >= 32 && cpu_has_avx2()) {
        return compare_strings_avx2((const unsigned char *)left, (const unsigned char *)right,
            count, 1);
    }
#endif
    return compare_strings_sse2((const unsigned char *)left, (const unsigned char *)right,
        count, 1);
}

#if !(defined(IRIS_HAVE_IFUNC) && defined(IRIS_HAVE_AVX2))
__attribute__((aligned(64)))
int strncmp(const char *left, const char *right, size_t count)
{
    const unsigned char *left_bytes = (const unsigned char *)left;
    const unsigned char *right_bytes = (const unsigned char *)right;

    if (count == 0) {
        return 0;
    }
    uintptr_t page_offsets = ((uintptr_t)left_bytes | (uintptr_t)right_bytes) & 4095U;
    /* One compare covers counts up to 16 without touching the second vector. */
    if (count <= 16 && page_offsets <= 4096U - 16U) {
        __m128i left_chunk = _mm_loadu_si128((const __m128i *)left_bytes);
        __m128i right_chunk = _mm_loadu_si128((const __m128i *)right_bytes);
        unsigned int stop_mask = string_chunk_stop_mask(left_chunk, right_chunk);
        if (stop_mask == 0) {
            return 0;
        }
        size_t index = (size_t)__builtin_ctz(stop_mask);
        return index < count ? (int)left_bytes[index] - (int)right_bytes[index] : 0;
    }
    /* Small bounds: two SSE2 compares beat entering the wider vector path. */
    if (count <= 32 && page_offsets <= 4096U - 32U) {
        unsigned int stop_mask = string_chunk_stop_mask(
            _mm_loadu_si128((const __m128i *)left_bytes),
            _mm_loadu_si128((const __m128i *)right_bytes)) |
            (string_chunk_stop_mask(_mm_loadu_si128((const __m128i *)(left_bytes + 16)),
            _mm_loadu_si128((const __m128i *)(right_bytes + 16))) << 16);

        if (count < 32) {
            stop_mask &= (1U << count) - 1U;
        }
        if (stop_mask != 0) {
            size_t index = (size_t)__builtin_ctz(stop_mask);
            return (int)left_bytes[index] - (int)right_bytes[index];
        }
        return 0;
    }
#if defined(IRIS_HAVE_AVX2)
    if (__builtin_expect(cpu_avx512_known(), 1)) {
        return compare_n_strings_avx512((const unsigned char *)left,
            (const unsigned char *)right, count);
    }
#endif
    return strncmp_generic(left, right, count);
}
#endif
#endif
#endif
