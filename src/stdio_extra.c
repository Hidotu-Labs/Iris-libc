#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern ssize_t __iris_getdelim_impl(char **restrict line,
    size_t *restrict capacity, unsigned char delimiter, FILE *restrict stream,
    void *(*allocate)(size_t), void *(*resize)(void *, size_t));

ssize_t getline(char **restrict line, size_t *restrict capacity,
    FILE *restrict stream)
{
    return __iris_getdelim_impl(line, capacity, '\n', stream, malloc, realloc);
}

ssize_t getdelim(char **restrict line, size_t *restrict capacity, int delimiter,
    FILE *restrict stream)
{
    return __iris_getdelim_impl(line, capacity, delimiter, stream, malloc, realloc);
}

int vsscanf(const char *restrict input, const char *restrict format,
    va_list arguments)
{
    const char *start = input;
    int assignments = 0;

    while (*format != '\0') {
        if (isspace((unsigned char)*format)) {
            while (isspace((unsigned char)*format)) format++;
            while (isspace((unsigned char)*input)) input++;
            continue;
        }
        if (*format != '%') {
            if (*input == '\0') {
                return assignments == 0 ? EOF : assignments;
            }
            if (*input != *format) {
                return assignments;
            }
            input++;
            format++;
            continue;
        }

        format++;
        if (*format == '%') {
            if (*input != '%') {
                return assignments;
            }
            input++;
            format++;
            continue;
        }
        int skip = *format == '*';
        if (skip) ++format;
        if (*format == 'n') {
            if (!skip) *va_arg(arguments, int *) = (int)(input-start);
            ++format;
            continue;
        }
        if (*format != 'd' && *format != 'u') {
            errno = EINVAL;
            return assignments;
        }

        while (isspace((unsigned char)*input)) input++;
        if (*input == '\0') {
            return assignments == 0 ? EOF : assignments;
        }
        char *end = NULL;
        long value = strtol(input, &end, 10);
        if (end == input) {
            return assignments;
        }
        if (!skip) {
            if (*format == 'u') *va_arg(arguments, unsigned *) = (unsigned)value;
            else *va_arg(arguments, int *) = (int)value;
            assignments++;
        }
        input = end;
        format++;
    }
    return assignments;
}

int sscanf(const char *restrict input, const char *restrict format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    int result = vsscanf(input, format, arguments);
    va_end(arguments);
    return result;
}

void perror(const char *message)
{
    int saved_errno = errno;
    if (message != NULL && message[0] != '\0') {
        fprintf(stderr, "%s: %s\n", message, strerror(saved_errno));
    } else {
        fprintf(stderr, "%s\n", strerror(saved_errno));
    }
    errno = saved_errno;
}
#ifdef IRIS_SHARED
extern __typeof__(getdelim) __getdelim __attribute__((alias("getdelim")));
#endif
