#ifndef IRIS_INTTYPES_H
#define IRIS_INTTYPES_H

#include <stdint.h>

typedef struct {
    intmax_t quot;
    intmax_t rem;
} imaxdiv_t;

intmax_t imaxabs(intmax_t value);
imaxdiv_t imaxdiv(intmax_t numerator, intmax_t denominator);
intmax_t strtoimax(const char *restrict string, char **restrict end_pointer,
    int base);
uintmax_t strtoumax(const char *restrict string, char **restrict end_pointer,
    int base);

#if defined(__LP64__) || defined(_LP64)
#define __IRIS_PRI64_PREFIX "l"
#define __IRIS_PRIPTR_PREFIX "l"
#else
#define __IRIS_PRI64_PREFIX "ll"
#define __IRIS_PRIPTR_PREFIX ""
#endif

#define PRId8 "d"
#define PRId16 "d"
#define PRId32 "d"
#define PRId64 __IRIS_PRI64_PREFIX "d"
#define PRIdLEAST8 "d"
#define PRIdLEAST16 "d"
#define PRIdLEAST32 "d"
#define PRIdLEAST64 __IRIS_PRI64_PREFIX "d"
#define PRIdFAST8 "d"
#define PRIdFAST16 __IRIS_PRIPTR_PREFIX "d"
#define PRIdFAST32 __IRIS_PRIPTR_PREFIX "d"
#define PRIdFAST64 __IRIS_PRI64_PREFIX "d"
#define PRIdMAX __IRIS_PRI64_PREFIX "d"
#define PRIdPTR __IRIS_PRIPTR_PREFIX "d"

#define PRIi8 "i"
#define PRIi16 "i"
#define PRIi32 "i"
#define PRIi64 __IRIS_PRI64_PREFIX "i"
#define PRIiLEAST8 "i"
#define PRIiLEAST16 "i"
#define PRIiLEAST32 "i"
#define PRIiLEAST64 __IRIS_PRI64_PREFIX "i"
#define PRIiFAST8 "i"
#define PRIiFAST16 __IRIS_PRIPTR_PREFIX "i"
#define PRIiFAST32 __IRIS_PRIPTR_PREFIX "i"
#define PRIiFAST64 __IRIS_PRI64_PREFIX "i"
#define PRIiMAX __IRIS_PRI64_PREFIX "i"
#define PRIiPTR __IRIS_PRIPTR_PREFIX "i"

#define PRIo8 "o"
#define PRIo16 "o"
#define PRIo32 "o"
#define PRIo64 __IRIS_PRI64_PREFIX "o"
#define PRIoLEAST8 "o"
#define PRIoLEAST16 "o"
#define PRIoLEAST32 "o"
#define PRIoLEAST64 __IRIS_PRI64_PREFIX "o"
#define PRIoFAST8 "o"
#define PRIoFAST16 __IRIS_PRIPTR_PREFIX "o"
#define PRIoFAST32 __IRIS_PRIPTR_PREFIX "o"
#define PRIoFAST64 __IRIS_PRI64_PREFIX "o"
#define PRIoMAX __IRIS_PRI64_PREFIX "o"
#define PRIoPTR __IRIS_PRIPTR_PREFIX "o"

#define PRIu8 "u"
#define PRIu16 "u"
#define PRIu32 "u"
#define PRIu64 __IRIS_PRI64_PREFIX "u"
#define PRIuLEAST8 "u"
#define PRIuLEAST16 "u"
#define PRIuLEAST32 "u"
#define PRIuLEAST64 __IRIS_PRI64_PREFIX "u"
#define PRIuFAST8 "u"
#define PRIuFAST16 __IRIS_PRIPTR_PREFIX "u"
#define PRIuFAST32 __IRIS_PRIPTR_PREFIX "u"
#define PRIuFAST64 __IRIS_PRI64_PREFIX "u"
#define PRIuMAX __IRIS_PRI64_PREFIX "u"
#define PRIuPTR __IRIS_PRIPTR_PREFIX "u"

#define PRIx8 "x"
#define PRIx16 "x"
#define PRIx32 "x"
#define PRIx64 __IRIS_PRI64_PREFIX "x"
#define PRIxLEAST8 "x"
#define PRIxLEAST16 "x"
#define PRIxLEAST32 "x"
#define PRIxLEAST64 __IRIS_PRI64_PREFIX "x"
#define PRIxFAST8 "x"
#define PRIxFAST16 __IRIS_PRIPTR_PREFIX "x"
#define PRIxFAST32 __IRIS_PRIPTR_PREFIX "x"
#define PRIxFAST64 __IRIS_PRI64_PREFIX "x"
#define PRIxMAX __IRIS_PRI64_PREFIX "x"
#define PRIxPTR __IRIS_PRIPTR_PREFIX "x"

#define PRIX8 "X"
#define PRIX16 "X"
#define PRIX32 "X"
#define PRIX64 __IRIS_PRI64_PREFIX "X"
#define PRIXLEAST8 "X"
#define PRIXLEAST16 "X"
#define PRIXLEAST32 "X"
#define PRIXLEAST64 __IRIS_PRI64_PREFIX "X"
#define PRIXFAST8 "X"
#define PRIXFAST16 __IRIS_PRIPTR_PREFIX "X"
#define PRIXFAST32 __IRIS_PRIPTR_PREFIX "X"
#define PRIXFAST64 __IRIS_PRI64_PREFIX "X"
#define PRIXMAX __IRIS_PRI64_PREFIX "X"
#define PRIXPTR __IRIS_PRIPTR_PREFIX "X"

#define SCNd8 "hhd"
#define SCNd16 "hd"
#define SCNd32 "d"
#define SCNd64 __IRIS_PRI64_PREFIX "d"
#define SCNdMAX __IRIS_PRI64_PREFIX "d"
#define SCNdPTR __IRIS_PRIPTR_PREFIX "d"

#define SCNi8 "hhi"
#define SCNi16 "hi"
#define SCNi32 "i"
#define SCNi64 __IRIS_PRI64_PREFIX "i"
#define SCNiMAX __IRIS_PRI64_PREFIX "i"
#define SCNiPTR __IRIS_PRIPTR_PREFIX "i"

#define SCNo8 "hho"
#define SCNo16 "ho"
#define SCNo32 "o"
#define SCNo64 __IRIS_PRI64_PREFIX "o"
#define SCNoMAX __IRIS_PRI64_PREFIX "o"
#define SCNoPTR __IRIS_PRIPTR_PREFIX "o"

#define SCNu8 "hhu"
#define SCNu16 "hu"
#define SCNu32 "u"
#define SCNu64 __IRIS_PRI64_PREFIX "u"
#define SCNuMAX __IRIS_PRI64_PREFIX "u"
#define SCNuPTR __IRIS_PRIPTR_PREFIX "u"

#define SCNx8 "hhx"
#define SCNx16 "hx"
#define SCNx32 "x"
#define SCNx64 __IRIS_PRI64_PREFIX "x"
#define SCNxMAX __IRIS_PRI64_PREFIX "x"
#define SCNxPTR __IRIS_PRIPTR_PREFIX "x"

#endif
