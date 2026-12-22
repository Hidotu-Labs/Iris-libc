#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

_Noreturn void __assert_fail(const char *expression, const char *file, int line,
    const char *function)
{
    fprintf(stderr, "Assertion failed: %s (%s: %s: %d)\n",
        expression != NULL ? expression : "",
        file != NULL ? file : "",
        function != NULL ? function : "",
        line);
    fflush(stderr);
    abort();
}
