CC ?= cc
AR ?= ar
HOST_CC ?= cc
MUSL_CC ?= musl-gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector
BENCH_CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Werror -fno-builtin

LIBRARY = libc.a
CRT0 = build/crt0.o
OBJECTS = build/accounts.o build/fnmatch.o build/filesystem.o build/memory.o build/string.o build/string_x86_64.o build/string_extra.o build/unistd.o build/termios.o build/mman.o build/stdlib.o build/stdio.o build/stdio_extra.o build/ctype.o build/locale.o build/time.o build/setjmp.o build/assert.o build/inttypes.o build/math.o
TEST = build/test_string
BENCH = build/bench_string
MUSL_BENCH = build/bench_string_musl
STDIO_BENCH = build/bench_stdio
STDIO_MUSL_BENCH = build/bench_stdio_musl
UNISTD_BENCH = build/bench_unistd
UNISTD_MUSL_BENCH = build/bench_unistd_musl
STDLIB_BENCH = build/bench_stdlib
STDLIB_MUSL_BENCH = build/bench_stdlib_musl
C11_BENCH = build/bench_c11
C11_MUSL_BENCH = build/bench_c11_musl
HELLO = build/hello
FILE_COPY = build/file_copy
LINE_SORT = build/line_sort
KILO_SOURCE ?= examples/kilo.c
KILO = build/kilo_iris
BENCH_OBJECTS = build/iris_memory_bench.o build/iris_string_bench.o build/iris_string_x86_64_bench.o build/iris_string_extra_bench.o build/iris_unistd_bench.o build/iris_mman_bench.o build/iris_stdlib_bench.o build/iris_stdio_bench.o build/iris_locale_bench.o
MUSL_BENCH_OBJECTS = build/iris_memory_musl_bench.o build/iris_string_musl_bench.o build/iris_string_x86_64_musl_bench.o build/iris_string_extra_musl_bench.o build/iris_unistd_musl_bench.o build/iris_mman_musl_bench.o build/iris_stdlib_musl_bench.o build/iris_stdio_musl_bench.o build/iris_locale_musl_bench.o

SYSCALL_HEADERS = src/linux_x86_64_syscall.h src/syscall_result.h

.PHONY: all test benchmark benchmark-musl hello examples file-copy kilo clean

all: $(LIBRARY) $(CRT0)

$(LIBRARY): $(OBJECTS)
	$(AR) rcs $@ $^

$(CRT0): src/crt0.c include/stdlib.h include/unistd.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/accounts.o: src/accounts.c include/pwd.h include/grp.h include/stdio.h include/stdlib.h include/string.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -c $< -o $@

build/fnmatch.o: src/fnmatch.c include/fnmatch.h include/ctype.h include/string.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -c $< -o $@

build/filesystem.o: src/filesystem.c include/dirent.h include/sys/stat.h include/sys/types.h include/sys/wait.h include/fcntl.h include/unistd.h include/time.h include/signal.h include/errno.h include/stdlib.h include/sys/xattr.h $(SYSCALL_HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/memory.o: src/memory.c include/string.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/string.o: src/string.c include/string.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/string_x86_64.o: src/string_x86_64.c include/string.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/string_extra.o: src/string_extra.c include/string.h include/errno.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/unistd.o: src/unistd.c include/unistd.h include/fcntl.h include/errno.h include/string.h include/signal.h $(SYSCALL_HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/termios.o: src/termios.c include/termios.h include/sys/ioctl.h include/unistd.h include/errno.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/mman.o: src/mman.c include/sys/mman.h include/errno.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/stdlib.o: src/stdlib.c include/stdlib.h include/stdio.h include/string.h include/sys/mman.h include/unistd.h include/errno.h include/locale.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/stdio.o: src/stdio.c include/stdio.h include/unistd.h include/fcntl.h include/string.h include/errno.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/stdio_extra.o: src/stdio_extra.c include/stdio.h include/stdlib.h include/string.h include/ctype.h include/errno.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/ctype.o: src/ctype.c include/ctype.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/locale.o: src/locale.c include/locale.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/time.o: src/time.c include/time.h include/errno.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/setjmp.o: src/setjmp.c include/setjmp.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/assert.o: src/assert.c include/assert.h include/stdio.h include/stdlib.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/inttypes.o: src/inttypes.c include/inttypes.h include/stdlib.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

build/math.o: src/math.c include/math.h include/errno.h
	mkdir -p build
	$(CC) $(CFLAGS) -Iinclude -Isrc -c $< -o $@

$(TEST): tests/test_string.c src/memory.c src/string.c src/string_x86_64.c src/string_extra.c src/unistd.c src/mman.c src/stdlib.c src/stdio.c src/stdio_extra.c include/string.h include/unistd.h include/stdio.h include/fcntl.h include/sys/mman.h include/stdlib.h include/errno.h $(SYSCALL_HEADERS)
	mkdir -p build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -fno-builtin -Iinclude -Isrc tests/test_string.c src/memory.c src/string.c src/string_x86_64.c src/string_extra.c src/unistd.c src/mman.c src/stdlib.c src/stdio.c src/stdio_extra.c -o $@

build/test_stdlib: tests/test_stdlib.c $(CRT0) $(LIBRARY) include/stdlib.h include/stdio.h include/string.h include/ctype.h include/locale.h include/time.h include/errno.h include/signal.h
	mkdir -p build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -nostdlib -static -fno-builtin -Iinclude $< $(CRT0) $(LIBRARY) -o $@

build/test_c11: tests/test_c11.c $(CRT0) $(LIBRARY) include/assert.h include/inttypes.h include/math.h include/setjmp.h include/stdio.h include/stdlib.h include/string.h include/unistd.h
	mkdir -p build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -nostdlib -static -fno-builtin -Iinclude $< $(CRT0) $(LIBRARY) -o $@

test: $(TEST) build/test_stdlib build/test_c11
	./$(TEST)
	./build/test_stdlib
	./build/test_c11

$(HELLO): examples/hello.c $(LIBRARY) include/stdio.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude $< $(LIBRARY) -o $@

$(FILE_COPY): examples/file_copy.c $(LIBRARY) include/stdio.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude $< $(LIBRARY) -o $@

$(LINE_SORT): examples/line_sort.c $(CRT0) $(LIBRARY) include/stdio.h include/stdlib.h include/string.h include/unistd.h include/fcntl.h include/sys/mman.h
	mkdir -p build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -nostdlib -static -fno-builtin -Iinclude $< $(CRT0) $(LIBRARY) -o $@

examples: $(HELLO) $(FILE_COPY) $(LINE_SORT)

$(KILO): $(KILO_SOURCE) $(CRT0) $(LIBRARY) include/termios.h include/stdlib.h include/stdio.h include/errno.h include/string.h include/ctype.h include/time.h include/sys/types.h include/sys/ioctl.h include/sys/time.h include/unistd.h include/signal.h include/fcntl.h
	mkdir -p build
	$(CC) -std=c11 -O2 -Wall -Wextra -Werror -Wno-unterminated-string-initialization -nostdlib -static -fno-builtin -Iinclude $< $(CRT0) $(LIBRARY) -o $@

kilo: $(KILO)

hello: $(HELLO)
	./$(HELLO)

file-copy: $(FILE_COPY)
	@test -n "$(SOURCE)" -a -n "$(DESTINATION)" || { printf 'Usage: make file-copy SOURCE=path DESTINATION=path\n'; exit 2; }
	./$(FILE_COPY) "$(SOURCE)" "$(DESTINATION)"

build/iris_memory_bench.o: src/memory.c include/string.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude \
		-Isrc -Dmemcpy=iris_memcpy -Dmemmove=iris_memmove \
		-Dmemset=iris_memset -Dmemcmp=iris_memcmp -c $< -o $@

build/iris_string_bench.o: src/string.c include/string.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dstrlen=iris_strlen -Dstrcmp=iris_strcmp -Dstrncmp=iris_strncmp -Dstrcoll=iris_strcoll \
		-c $< -o $@

build/iris_string_extra_bench.o: src/string_extra.c include/string.h include/errno.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dmemchr=iris_memchr -Dstrchr=iris_strchr -Dstrrchr=iris_strrchr \
		-Dstrcpy=iris_strcpy -Dstrncpy=iris_strncpy -Dstrcat=iris_strcat \
		-Dstrncat=iris_strncat -Dstrpbrk=iris_strpbrk -Dstrspn=iris_strspn \
		-Dstrcspn=iris_strcspn \
		-Dstrstr=iris_strstr -Dstrerror=iris_strerror \
		-Dstrdup=iris_strdup -Dstrndup=iris_strndup \
		-Dstrtok=iris_strtok -Dstrtok_r=iris_strtok_r \
		-Dmalloc=iris_malloc -Dmemcpy=iris_memcpy \
		-c $< -o $@

build/iris_string_extra_musl_bench.o: src/string_extra.c include/string.h include/errno.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -DIRIS_DISABLE_IFUNC -Iinclude -Isrc \
		-Dmemchr=iris_memchr -Dstrchr=iris_strchr -Dstrrchr=iris_strrchr \
		-Dstrcpy=iris_strcpy -Dstrncpy=iris_strncpy -Dstrcat=iris_strcat \
		-Dstrncat=iris_strncat -Dstrpbrk=iris_strpbrk -Dstrspn=iris_strspn \
		-Dstrcspn=iris_strcspn \
		-Dstrstr=iris_strstr -Dstrerror=iris_strerror \
		-Dstrdup=iris_strdup -Dstrndup=iris_strndup \
		-Dstrtok=iris_strtok -Dstrtok_r=iris_strtok_r \
		-Dmalloc=iris_malloc -Dmemcpy=iris_memcpy \
		-c $< -o $@

build/iris_string_x86_64_bench.o: src/string_x86_64.c include/string.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dmemcpy=iris_memcpy -Dmemmove=iris_memmove \
		-Dmemset=iris_memset -Dmemcmp=iris_memcmp -Dmemchr=iris_memchr -Dstrrchr=iris_strrchr \
		-Dstrlen=iris_strlen -Dstrcmp=iris_strcmp -Dstrncmp=iris_strncmp -Dstrcoll=iris_strcoll \
		-c $< -o $@

build/iris_unistd_bench.o: src/unistd.c include/unistd.h include/fcntl.h include/errno.h $(SYSCALL_HEADERS)
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dread=iris_read -Dwrite=iris_write -Dclose=iris_close \
		-Dunlink=iris_unlink -Drmdir=iris_rmdir -Dmkstemp=iris_mkstemp \
		-Drename=iris_rename \
		-Dopen=iris_open -Dlseek=iris_lseek -Dftruncate=iris_ftruncate \
		-DIRIS_BENCH_UNISTD -Dioctl=iris_ioctl -Dtime=iris_time -Dsignal=iris_signal \
		-Dgetpid=iris_getpid \
		-D_exit=iris__exit \
		-c $< -o $@

build/iris_termios_bench.o: src/termios.c include/termios.h include/sys/ioctl.h include/unistd.h include/errno.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dtcgetattr=iris_tcgetattr -Dtcsetattr=iris_tcsetattr \
		-Disatty=iris_isatty -Dioctl=iris_ioctl -c $< -o $@

build/iris_mman_bench.o: src/mman.c include/sys/mman.h include/errno.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dmmap=iris_mmap -Dmunmap=iris_munmap -Dmprotect=iris_mprotect \
		-c $< -o $@

build/iris_stdlib_bench.o: src/stdlib.c include/stdlib.h include/stdio.h include/string.h include/sys/mman.h include/unistd.h include/errno.h include/locale.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dmalloc=iris_malloc -Dcalloc=iris_calloc -Drealloc=iris_realloc \
		-Dfree=iris_free -Datexit=iris_atexit -Dexit=iris_exit -D_Exit=iris__Exit -Dabort=iris_abort \
		-Dabs=iris_abs -Dlabs=iris_labs -Dllabs=iris_llabs -Datoi=iris_atoi \
		-Dgetenv=iris_getenv -Dsetenv=iris_setenv -Dunsetenv=iris_unsetenv -Dsystem=iris_system -Dstrtod=iris_strtod \
		-Dlocaleconv=iris_localeconv \
		-Dstrtol=iris_strtol -Dstrtoul=iris_strtoul -Dstrtoll=iris_strtoll -Dstrtoull=iris_strtoull \
		-Drand=iris_rand -Dsrand=iris_srand -Dbsearch=iris_bsearch -Dqsort=iris_qsort \
		-Dmmap=iris_mmap -Dmunmap=iris_munmap -D_exit=iris__exit \
		-Dfflush=iris_fflush -Dmemset=iris_memset -Dmemcpy=iris_memcpy \
		-Dstrncmp=iris_strncmp -Dstrchr=iris_strchr -Dstrlen=iris_strlen \
		-c $< -o $@

build/iris_ctype_bench.o: src/ctype.c include/ctype.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Disalnum=iris_isalnum -Disalpha=iris_isalpha -Disblank=iris_isblank \
		-Discntrl=iris_iscntrl -Disdigit=iris_isdigit -Disgraph=iris_isgraph \
		-Dislower=iris_islower -Disprint=iris_isprint -Dispunct=iris_ispunct \
		-Disspace=iris_isspace -Disupper=iris_isupper -Disxdigit=iris_isxdigit \
		-Dtolower=iris_tolower -Dtoupper=iris_toupper -c $< -o $@

build/iris_ctype_musl_bench.o: src/ctype.c include/ctype.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Disalnum=iris_isalnum -Disalpha=iris_isalpha -Disblank=iris_isblank \
		-Discntrl=iris_iscntrl -Disdigit=iris_isdigit -Disgraph=iris_isgraph \
		-Dislower=iris_islower -Disprint=iris_isprint -Dispunct=iris_ispunct \
		-Disspace=iris_isspace -Disupper=iris_isupper -Disxdigit=iris_isxdigit \
		-Dtolower=iris_tolower -Dtoupper=iris_toupper -c $< -o $@

build/iris_locale_bench.o: src/locale.c include/locale.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dsetlocale=iris_setlocale -Dlocaleconv=iris_localeconv \
		-c $< -o $@

build/iris_locale_musl_bench.o: src/locale.c include/locale.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dsetlocale=iris_setlocale -Dlocaleconv=iris_localeconv \
		-c $< -o $@

build/iris_stdio_bench.o: src/stdio.c include/stdio.h include/unistd.h include/fcntl.h include/string.h include/errno.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dprintf=iris_printf -Dvprintf=iris_vprintf \
		-Dfprintf=iris_fprintf -Dvfprintf=iris_vfprintf \
		-Dsnprintf=iris_snprintf -Dvsnprintf=iris_vsnprintf \
		-Dsprintf=iris_sprintf -Dvsprintf=iris_vsprintf \
		-Dfopen=iris_fopen -Dfreopen=iris_freopen -Dtmpfile=iris_tmpfile \
		-Dtmpnam=iris_tmpnam -Dsetvbuf=iris_setvbuf -Dremove=iris_remove \
		-Dmkstemp=iris_mkstemp -Dunlink=iris_unlink -Drmdir=iris_rmdir \
		-Dfclose=iris_fclose -Dfflush=iris_fflush \
		-Dfseek=iris_fseek -Dftell=iris_ftell -Drewind=iris_rewind \
		-Dfgets=iris_fgets -Dfputs=iris_fputs -Dputs=iris_puts \
		-Dfread=iris_fread -Dfwrite=iris_fwrite -Dfgetc=iris_fgetc \
		-Dgetc=iris_getc -Dungetc=iris_ungetc \
		-Dfputc=iris_fputc -Dfeof=iris_feof -Dferror=iris_ferror \
		-Dclearerr=iris_clearerr -Dstdin=iris_stdin -Dstdout=iris_stdout \
		-Dstderr=iris_stderr -Dopen=iris_open -Dclose=iris_close \
		-Dread=iris_read -Dwrite=iris_write -Dlseek=iris_lseek \
		-c $< -o $@

build/iris_stdio_extra_bench.o: src/stdio_extra.c include/stdio.h include/stdlib.h include/string.h include/ctype.h include/errno.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dgetline=iris_getline -Dgetdelim=iris_getdelim -Dvsscanf=iris_vsscanf \
		-Dsscanf=iris_sscanf -Dperror=iris_perror \
		-Disspace=iris_isspace -Dstrtol=iris_strtol -Dstrerror=iris_strerror \
		-Dmalloc=iris_malloc -Drealloc=iris_realloc \
		-Dfgetc=iris_fgetc -Dfeof=iris_feof -Dferror=iris_ferror \
		-Dfprintf=iris_fprintf -Dstderr=iris_stderr -c $< -o $@

build/iris_stdio_extra_musl_bench.o: src/stdio_extra.c include/stdio.h include/stdlib.h include/string.h include/ctype.h include/errno.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dgetline=iris_getline -Dgetdelim=iris_getdelim -Dvsscanf=iris_vsscanf \
		-Dsscanf=iris_sscanf -Dperror=iris_perror \
		-Disspace=iris_isspace -Dstrtol=iris_strtol -Dstrerror=iris_strerror \
		-Dmalloc=iris_malloc -Drealloc=iris_realloc \
		-Dfgetc=iris_fgetc -Dfeof=iris_feof -Dferror=iris_ferror \
		-Dfprintf=iris_fprintf -Dstderr=iris_stderr -c $< -o $@

build/iris_memory_musl_bench.o: src/memory.c include/string.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude \
		-Isrc -Dmemcpy=iris_memcpy -Dmemmove=iris_memmove \
		-Dmemset=iris_memset -Dmemcmp=iris_memcmp -c $< -o $@

build/iris_string_musl_bench.o: src/string.c include/string.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dstrlen=iris_strlen -Dstrcmp=iris_strcmp -Dstrncmp=iris_strncmp -Dstrcoll=iris_strcoll \
		-c $< -o $@

build/iris_string_x86_64_musl_bench.o: src/string_x86_64.c include/string.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -DIRIS_DISABLE_IFUNC -Iinclude -Isrc \
		-Dmemcpy=iris_memcpy -Dmemmove=iris_memmove \
		-Dmemset=iris_memset -Dmemcmp=iris_memcmp -Dmemchr=iris_memchr -Dstrrchr=iris_strrchr \
		-Dstrlen=iris_strlen -Dstrcmp=iris_strcmp -Dstrncmp=iris_strncmp -Dstrcoll=iris_strcoll \
		-c $< -o $@

build/iris_unistd_musl_bench.o: src/unistd.c include/unistd.h include/fcntl.h include/errno.h $(SYSCALL_HEADERS)
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dread=iris_read -Dwrite=iris_write -Dclose=iris_close \
		-Dunlink=iris_unlink -Drmdir=iris_rmdir -Dmkstemp=iris_mkstemp \
		-Drename=iris_rename \
		-Dopen=iris_open -Dlseek=iris_lseek -Dftruncate=iris_ftruncate \
		-DIRIS_BENCH_UNISTD -Dioctl=iris_ioctl -Dtime=iris_time -Dsignal=iris_signal \
		-Dgetpid=iris_getpid \
		-D_exit=iris__exit \
		-c $< -o $@

build/iris_time_bench.o: src/time.c include/time.h include/errno.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dtimegm=iris_timegm -Dtzset=iris_tzset -Dclock=iris_clock -Ddifftime=iris_difftime \
		-Dgmtime=iris_gmtime -Dlocaltime=iris_localtime \
		-Dgmtime_r=iris_gmtime_r -Dlocaltime_r=iris_localtime_r \
		-Dmktime=iris_mktime -Dstrftime=iris_strftime \
		-c $< -o $@

build/iris_time_musl_bench.o: src/time.c include/time.h include/errno.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dtimegm=iris_timegm -Dtzset=iris_tzset -Dclock=iris_clock -Ddifftime=iris_difftime \
		-Dgmtime=iris_gmtime -Dlocaltime=iris_localtime \
		-Dgmtime_r=iris_gmtime_r -Dlocaltime_r=iris_localtime_r \
		-Dmktime=iris_mktime -Dstrftime=iris_strftime \
		-c $< -o $@

build/iris_termios_musl_bench.o: src/termios.c include/termios.h include/sys/ioctl.h include/unistd.h include/errno.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dtcgetattr=iris_tcgetattr -Dtcsetattr=iris_tcsetattr \
		-Disatty=iris_isatty -Dioctl=iris_ioctl -c $< -o $@

build/iris_mman_musl_bench.o: src/mman.c include/sys/mman.h include/errno.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dmmap=iris_mmap -Dmunmap=iris_munmap -Dmprotect=iris_mprotect \
		-c $< -o $@

build/iris_stdlib_musl_bench.o: src/stdlib.c include/stdlib.h include/stdio.h include/string.h include/sys/mman.h include/unistd.h include/errno.h include/locale.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dmalloc=iris_malloc -Dcalloc=iris_calloc -Drealloc=iris_realloc \
		-Dfree=iris_free -Datexit=iris_atexit -Dexit=iris_exit -D_Exit=iris__Exit -Dabort=iris_abort \
		-Dabs=iris_abs -Dlabs=iris_labs -Dllabs=iris_llabs -Datoi=iris_atoi \
		-Dgetenv=iris_getenv -Dsetenv=iris_setenv -Dunsetenv=iris_unsetenv -Dsystem=iris_system -Dstrtod=iris_strtod \
		-Dlocaleconv=iris_localeconv \
		-Dstrtol=iris_strtol -Dstrtoul=iris_strtoul -Dstrtoll=iris_strtoll -Dstrtoull=iris_strtoull \
		-Drand=iris_rand -Dsrand=iris_srand -Dbsearch=iris_bsearch -Dqsort=iris_qsort \
		-Dmmap=iris_mmap -Dmunmap=iris_munmap -D_exit=iris__exit \
		-Dfflush=iris_fflush -Dmemset=iris_memset -Dmemcpy=iris_memcpy \
		-Dstrncmp=iris_strncmp -Dstrchr=iris_strchr -Dstrlen=iris_strlen \
		-c $< -o $@

build/iris_setjmp_bench.o: src/setjmp.c include/setjmp.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dsetjmp=iris_setjmp -Dlongjmp=iris_longjmp -c $< -o $@

build/iris_setjmp_musl_bench.o: src/setjmp.c include/setjmp.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dsetjmp=iris_setjmp -Dlongjmp=iris_longjmp -c $< -o $@

build/iris_math_bench.o: src/math.c include/math.h include/errno.h
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dfabs=iris_fabs -Dfabsf=iris_fabsf -Dcopysign=iris_copysign -Dcopysignf=iris_copysignf \
		-Dfloor=iris_floor -Dfloorf=iris_floorf -Dceil=iris_ceil -Dceilf=iris_ceilf \
		-Dtrunc=iris_trunc -Dtruncf=iris_truncf -Dround=iris_round -Droundf=iris_roundf \
		-Dfmod=iris_fmod -Dfmodf=iris_fmodf -Dmodf=iris_modf -Dfrexp=iris_frexp -Dldexp=iris_ldexp \
		-Dsqrt=iris_sqrt -Dsqrtf=iris_sqrtf -Dhypot=iris_hypot \
		-Dexp=iris_exp -Dlog=iris_log -Dlog2=iris_log2 -Dlog10=iris_log10 -Dpow=iris_pow \
		-Dsin=iris_sin -Dcos=iris_cos -Dtan=iris_tan -Dasin=iris_asin -Dacos=iris_acos \
		-Datan=iris_atan -Datan2=iris_atan2 -Dsinh=iris_sinh -Dcosh=iris_cosh -Dtanh=iris_tanh \
		-c $< -o $@

build/iris_math_musl_bench.o: src/math.c include/math.h include/errno.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -DIRIS_DISABLE_IFUNC -Iinclude -Isrc \
		-Dfabs=iris_fabs -Dfabsf=iris_fabsf -Dcopysign=iris_copysign -Dcopysignf=iris_copysignf \
		-Dfloor=iris_floor -Dfloorf=iris_floorf -Dceil=iris_ceil -Dceilf=iris_ceilf \
		-Dtrunc=iris_trunc -Dtruncf=iris_truncf -Dround=iris_round -Droundf=iris_roundf \
		-Dfmod=iris_fmod -Dfmodf=iris_fmodf -Dmodf=iris_modf -Dfrexp=iris_frexp -Dldexp=iris_ldexp \
		-Dsqrt=iris_sqrt -Dsqrtf=iris_sqrtf -Dhypot=iris_hypot \
		-Dexp=iris_exp -Dlog=iris_log -Dlog2=iris_log2 -Dlog10=iris_log10 -Dpow=iris_pow \
		-Dsin=iris_sin -Dcos=iris_cos -Dtan=iris_tan -Dasin=iris_asin -Dacos=iris_acos \
		-Datan=iris_atan -Datan2=iris_atan2 -Dsinh=iris_sinh -Dcosh=iris_cosh -Dtanh=iris_tanh \
		-c $< -o $@

build/iris_stdio_musl_bench.o: src/stdio.c include/stdio.h include/unistd.h include/fcntl.h include/string.h include/errno.h
	mkdir -p build
	$(MUSL_CC) $(BENCH_CFLAGS) -Iinclude -Isrc \
		-Dprintf=iris_printf -Dvprintf=iris_vprintf \
		-Dfprintf=iris_fprintf -Dvfprintf=iris_vfprintf \
		-Dsnprintf=iris_snprintf -Dvsnprintf=iris_vsnprintf \
		-Dsprintf=iris_sprintf -Dvsprintf=iris_vsprintf \
		-Dfopen=iris_fopen -Dfreopen=iris_freopen -Dtmpfile=iris_tmpfile \
		-Dtmpnam=iris_tmpnam -Dsetvbuf=iris_setvbuf -Dremove=iris_remove \
		-Dmkstemp=iris_mkstemp -Dunlink=iris_unlink -Drmdir=iris_rmdir \
		-Dfclose=iris_fclose -Dfflush=iris_fflush \
		-Dfseek=iris_fseek -Dftell=iris_ftell -Drewind=iris_rewind \
		-Dfgets=iris_fgets -Dfputs=iris_fputs -Dputs=iris_puts \
		-Dfread=iris_fread -Dfwrite=iris_fwrite -Dfgetc=iris_fgetc \
		-Dgetc=iris_getc -Dungetc=iris_ungetc \
		-Dfputc=iris_fputc -Dfeof=iris_feof -Dferror=iris_ferror \
		-Dclearerr=iris_clearerr -Dstdin=iris_stdin -Dstdout=iris_stdout \
		-Dstderr=iris_stderr -Dopen=iris_open -Dclose=iris_close \
		-Dread=iris_read -Dwrite=iris_write -Dlseek=iris_lseek \
		-c $< -o $@

$(BENCH): benchmarks/bench_string.c $(BENCH_OBJECTS)
	$(HOST_CC) $(BENCH_CFLAGS) $^ -o $@

$(STDIO_BENCH): benchmarks/bench_stdio.c build/iris_stdio_bench.o build/iris_unistd_bench.o
	$(HOST_CC) $(BENCH_CFLAGS) $^ -o $@

$(UNISTD_BENCH): benchmarks/bench_unistd.c benchmarks/bench_common.h build/iris_unistd_bench.o build/iris_mman_bench.o build/iris_termios_bench.o build/iris_time_bench.o
	$(HOST_CC) $(BENCH_CFLAGS) $< build/iris_unistd_bench.o build/iris_mman_bench.o build/iris_termios_bench.o build/iris_time_bench.o -o $@

$(STDLIB_BENCH): benchmarks/bench_stdlib.c benchmarks/bench_common.h build/iris_stdlib_bench.o build/iris_stdio_extra_bench.o build/iris_string_extra_bench.o build/iris_ctype_bench.o build/iris_locale_bench.o build/iris_mman_bench.o build/iris_unistd_bench.o build/iris_stdio_bench.o build/iris_memory_bench.o build/iris_string_x86_64_bench.o
	$(HOST_CC) $(BENCH_CFLAGS) $< build/iris_stdlib_bench.o build/iris_stdio_extra_bench.o build/iris_string_extra_bench.o build/iris_ctype_bench.o build/iris_locale_bench.o build/iris_mman_bench.o build/iris_unistd_bench.o build/iris_stdio_bench.o build/iris_memory_bench.o build/iris_string_x86_64_bench.o -o $@

$(C11_BENCH): benchmarks/bench_c11.c benchmarks/bench_common.h build/iris_setjmp_bench.o build/iris_math_bench.o build/iris_stdlib_bench.o build/iris_string_extra_bench.o build/iris_locale_bench.o build/iris_mman_bench.o build/iris_unistd_bench.o build/iris_stdio_bench.o build/iris_memory_bench.o build/iris_string_x86_64_bench.o
	$(HOST_CC) $(BENCH_CFLAGS) $< build/iris_setjmp_bench.o build/iris_math_bench.o build/iris_stdlib_bench.o build/iris_string_extra_bench.o build/iris_locale_bench.o build/iris_mman_bench.o build/iris_unistd_bench.o build/iris_stdio_bench.o build/iris_memory_bench.o build/iris_string_x86_64_bench.o -lm -o $@

$(MUSL_BENCH): benchmarks/bench_string.c $(MUSL_BENCH_OBJECTS)
	$(MUSL_CC) $(BENCH_CFLAGS) -DBENCH_LIBC_NAME='"musl"' $^ -o $@

$(STDIO_MUSL_BENCH): benchmarks/bench_stdio.c build/iris_stdio_musl_bench.o build/iris_unistd_musl_bench.o
	$(MUSL_CC) $(BENCH_CFLAGS) -DBENCH_LIBC_NAME='"musl"' $^ -o $@

$(UNISTD_MUSL_BENCH): benchmarks/bench_unistd.c benchmarks/bench_common.h build/iris_unistd_musl_bench.o build/iris_mman_musl_bench.o build/iris_termios_musl_bench.o build/iris_time_musl_bench.o
	$(MUSL_CC) $(BENCH_CFLAGS) -DBENCH_LIBC_NAME='"musl"' $< build/iris_unistd_musl_bench.o build/iris_mman_musl_bench.o build/iris_termios_musl_bench.o build/iris_time_musl_bench.o -o $@

$(STDLIB_MUSL_BENCH): benchmarks/bench_stdlib.c benchmarks/bench_common.h build/iris_stdlib_musl_bench.o build/iris_stdio_extra_musl_bench.o build/iris_string_extra_musl_bench.o build/iris_ctype_musl_bench.o build/iris_locale_musl_bench.o build/iris_mman_musl_bench.o build/iris_unistd_musl_bench.o build/iris_stdio_musl_bench.o build/iris_memory_musl_bench.o build/iris_string_x86_64_musl_bench.o
	$(MUSL_CC) $(BENCH_CFLAGS) -DBENCH_LIBC_NAME='"musl"' $< build/iris_stdlib_musl_bench.o build/iris_stdio_extra_musl_bench.o build/iris_string_extra_musl_bench.o build/iris_ctype_musl_bench.o build/iris_locale_musl_bench.o build/iris_mman_musl_bench.o build/iris_unistd_musl_bench.o build/iris_stdio_musl_bench.o build/iris_memory_musl_bench.o build/iris_string_x86_64_musl_bench.o -o $@

$(C11_MUSL_BENCH): benchmarks/bench_c11.c benchmarks/bench_common.h build/iris_setjmp_musl_bench.o build/iris_math_musl_bench.o build/iris_stdlib_musl_bench.o build/iris_string_extra_musl_bench.o build/iris_locale_musl_bench.o build/iris_mman_musl_bench.o build/iris_unistd_musl_bench.o build/iris_stdio_musl_bench.o build/iris_memory_musl_bench.o build/iris_string_x86_64_musl_bench.o
	$(MUSL_CC) $(BENCH_CFLAGS) -DBENCH_LIBC_NAME='"musl"' $< build/iris_setjmp_musl_bench.o build/iris_math_musl_bench.o build/iris_stdlib_musl_bench.o build/iris_string_extra_musl_bench.o build/iris_locale_musl_bench.o build/iris_mman_musl_bench.o build/iris_unistd_musl_bench.o build/iris_stdio_musl_bench.o build/iris_memory_musl_bench.o build/iris_string_x86_64_musl_bench.o -lm -o $@

# Compile the x86-64 Linux syscall layer with the host UAPI headers.
# Both harnesses link the same renamed object to their Iris dependencies.
FS_NAMES = gethostname faccessat tcgetpgrp clock_gettime getxattr lgetxattr fgetxattr listxattr llistxattr flistxattr setxattr lsetxattr fsetxattr removexattr lremovexattr fremovexattr stat lstat fstat fstatat statx openat mkdir mkdirat umask chmod fchmod \
	lchmod chown lchown fchown readlink readlinkat chdir fchdir getcwd opendir \
	fdopendir dirfd readdir rewinddir closedir fork waitpid raise open close \
	lseek getpid malloc free
FS_BENCH = build/bench_filesystem
FS_MUSL_BENCH = build/bench_filesystem_musl
FS_INPUTS = benchmarks/bench_filesystem.c benchmarks/bench_common.h build/iris_filesystem_bench.o

build/iris_filesystem_bench.o: src/filesystem.c $(wildcard include/*.h include/sys/*.h) Makefile $(SYSCALL_HEADERS)
	mkdir -p build
	$(HOST_CC) $(BENCH_CFLAGS) -ffreestanding -Iinclude $(foreach fn,$(FS_NAMES),-D$(fn)=iris_$(fn)) -c $< -o $@

$(FS_BENCH): $(FS_INPUTS) $(BENCH_OBJECTS)
	$(HOST_CC) $(BENCH_CFLAGS) $< $(filter %.o,$^) -o $@

$(FS_MUSL_BENCH): $(FS_INPUTS) $(MUSL_BENCH_OBJECTS)
	$(MUSL_CC) $(BENCH_CFLAGS) -DBENCH_LIBC_NAME='"musl"' $< $(filter %.o,$^) -o $@

.PHONY: benchmark-filesystem
benchmark-filesystem: $(FS_BENCH)
	./$(FS_BENCH)

benchmark: $(BENCH) $(STDIO_BENCH) $(UNISTD_BENCH) $(STDLIB_BENCH) $(C11_BENCH) $(FS_BENCH)
	./$(BENCH)
	./$(STDIO_BENCH)
	./$(UNISTD_BENCH)
	./$(STDLIB_BENCH)
	./$(C11_BENCH)
	./$(FS_BENCH)

benchmark-musl: $(MUSL_BENCH) $(STDIO_MUSL_BENCH) $(UNISTD_MUSL_BENCH) $(STDLIB_MUSL_BENCH) $(C11_MUSL_BENCH) $(FS_MUSL_BENCH)
	./$(MUSL_BENCH)
	./$(STDIO_MUSL_BENCH)
	./$(UNISTD_MUSL_BENCH)
	./$(STDLIB_MUSL_BENCH)
	./$(C11_MUSL_BENCH)
	./$(FS_MUSL_BENCH)

clean:
	rm -rf build $(LIBRARY)

# Optional static backend for Bash's extended regular expressions.
PCRE2_ARCHIVE ?= $(wildcard $(shell $(CC) -print-file-name=libpcre2-8.a))
PCRE2_ARCHIVE := $(PCRE2_ARCHIVE)
ifneq ($(PCRE2_ARCHIVE),)
ABI_REGEX = -DIRIS_PCRE2 $(PCRE2_ARCHIVE) -Wl,--exclude-libs,libpcre2-8.a
endif
# Re-link when switching between the two backend configurations.
REGEX_CONFIG = build/.regex-$(if $(ABI_REGEX),pcre2,none)
$(REGEX_CONFIG):
	mkdir -p build
	if test -e build/.regex-$(if $(ABI_REGEX),none,pcre2); then rm build/.regex-$(if $(ABI_REGEX),none,pcre2); fi
	touch $@

ABI_LIB = build/abi/libc.so.6
ABI_SOURCES = $(patsubst build/%.o,src/%.c,$(OBJECTS)) $(wildcard abi/*.c)
ABI_DEPS = Makefile $(REGEX_CONFIG) $(PCRE2_ARCHIVE) $(ABI_SOURCES) loader/interface.h \
	abi/libc.map $(wildcard include/*.h include/sys/*.h) $(SYSCALL_HEADERS)

.PHONY: shared
shared: $(ABI_LIB)

$(ABI_LIB): $(ABI_DEPS)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -Iinclude -Isrc -DIRIS_SHARED -fPIC -shared -nostdlib \
		-Wl,-soname,libc.so.6,--version-script=abi/libc.map,-z,defs \
		$(ABI_SOURCES) $(ABI_REGEX) -Wl,--no-as-needed -l:ld-linux-x86-64.so.2 -o $@

ABI_LOADER ?= /lib64/ld-linux-x86-64.so.2
.PHONY: test-abi
build/%/probe/libprobe.so: tests/test_abi_library.c Makefile
	mkdir -p $(@D)
	$(HOST_CC) -std=gnu11 -Wall -Wextra -Werror -O2 -fPIC -shared $< -o $@

build/%/pie: tests/test_abi.c build/%/probe/libprobe.so Makefile
	$(HOST_CC) $(BENCH_CFLAGS) -fPIE -pie $< -L$(@D)/probe -lprobe -Wl,-rpath,'$$ORIGIN/probe' -o $@

build/%/exec: tests/test_abi.c build/%/probe/libprobe.so Makefile
	$(HOST_CC) $(BENCH_CFLAGS) -fno-pie -no-pie $< -L$(@D)/probe -lprobe -Wl,-rpath,'$$ORIGIN/probe' -o $@

test-abi: $(ABI_LIB) build/abi/probe/libprobe.so build/abi/pie build/abi/exec
	sh tests/test_abi.sh "$(ABI_LOADER)" "$(abspath build/abi)"

.PHONY: test-coreutils
test-coreutils: $(ABI_LIB)
	sh tests/test_coreutils.sh "$(ABI_LOADER)" "$(abspath build/abi)"

.PHONY: test-zlib
test-zlib: $(ABI_LIB)
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror tests/test_zlib.c -lz -o build/abi/zlib
	$(ABI_LOADER) --library-path "$(abspath build/abi)" --list build/abi/zlib
	./build/abi/zlib > build/abi/zlib.host
	LD_BIND_NOW=1 $(ABI_LOADER) --library-path "$(abspath build/abi)" build/abi/zlib > build/abi/zlib.iris
	cmp build/abi/zlib.host build/abi/zlib.iris

.PHONY: abi-report
abi-report: export BINARY := $(BINARY)
abi-report: $(ABI_LIB)
	@python3 tools/abi_report.py "$$BINARY" "$(ABI_LIB)"

.PHONY: test-filesystem
test-filesystem: $(ABI_LIB) $(LIBRARY) $(CRT0)
	$(CC) $(CFLAGS) -Iinclude -nostdlib -static tests/test_filesystem.c $(CRT0) $(LIBRARY) -o build/abi/fs-static
	$(HOST_CC) -std=c11 -O2 -Wall -Wextra -Werror -fno-builtin tests/test_filesystem.c -o build/abi/fs-host
	sh tests/test_filesystem.sh "$(ABI_LOADER)" "$(abspath build/abi)"

.PHONY: test-abi-report
test-abi-report: $(ABI_LIB)
	sh tests/test_abi_report.sh "$(abspath build/abi)" "$(HOST_CC)"

.PHONY: benchmark-coreutils
benchmark-coreutils: $(ABI_LIB)
	python3 benchmarks/bench_coreutils.py "$(ABI_LOADER)" "$(abspath build/abi)"

IRIS_LD = build/iris/ld-iris-x86-64.so.1
IRIS_LIB = build/iris/libc.so.6
.PHONY: loader
loader: $(IRIS_LD) $(IRIS_LIB) build/iris/libm.so.6

build/iris/libm.so.6: Makefile src/math.c include/math.h abi/libm.map $(IRIS_LIB)
	$(CC) $(CFLAGS) -Iinclude -fPIC -shared -nostdlib \
		-Wl,-soname,libm.so.6,--version-script=abi/libm.map,-z,defs,-z,now \
		src/math.c $(IRIS_LIB) -o $@

$(IRIS_LD): Makefile loader/entry.S loader/main.c loader/reloc.c loader/dynamic.c loader/loader.h loader/interface.h include/dlfcn.h
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -static-pie -nostdlib -fPIE -fvisibility=hidden \
		-Wl,-e,_start,--no-dynamic-linker,-z,noexecstack $(filter %.S %.c,$^) -o $@

$(IRIS_LIB): $(ABI_DEPS)
	mkdir -p $(@D)
	$(CC) $(CFLAGS) -Iinclude -Isrc -DIRIS_SHARED -DIRIS_STANDALONE -fPIC -shared -nostdlib \
		-Wl,-soname,libc.so.6,--version-script=abi/libc.map,-z,defs,-z,now,--hash-style=both \
		$(ABI_SOURCES) $(ABI_REGEX) -o $@

.PHONY: test-dlopen
test-dlopen: loader
	sh tests/test_dlopen.sh "$(abspath $(IRIS_LD))" "$(HOST_CC)"

.PHONY: test-loader
test-loader: test-dlopen build/iris/probe/libprobe.so build/iris/pie build/iris/exec
	$(HOST_CC) $(BENCH_CFLAGS) -fstack-protector-all tests/test_loader.c -o build/iris/maps
	$(HOST_CC) $(BENCH_CFLAGS) -fstack-protector-all tests/test_loader.c -Wl,--dynamic-linker,$(abspath $(IRIS_LD)) -o build/iris/kernel
	$(HOST_CC) $(BENCH_CFLAGS) tests/test_zlib.c -lz -o build/iris/zlib
	sh tests/test_loader_hash.sh "$(abspath $(IRIS_LD))" "$(HOST_CC)"
	sh tests/test_loader.sh "$(abspath $(IRIS_LD))" "$(abspath build/iris)"
	sh tests/test_abi.sh "$(abspath $(IRIS_LD))" "$(abspath build/iris)"
	sh tests/test_coreutils.sh "$(abspath $(IRIS_LD))" "$(abspath build/iris)"

BASH_BINARY ?= /usr/bin/bash
.PHONY: test-bash
test-bash: loader
	python3 tests/test_bash.py "$(abspath $(IRIS_LD))" "$(abspath $(BASH_BINARY))" "$(if $(ABI_REGEX),yes,no)"

.PHONY: benchmark-loader
benchmark-loader: loader
	python3 benchmarks/bench_loader.py "$(abspath $(IRIS_LD))" --bash "$(BASH_BINARY)" $(if $(BASELINE),--baseline "$(BASELINE)")

.PHONY: dashboard test-dashboard
dashboard test-dashboard: loader
	python3 tools/coreutils.py $(if $(DASHBOARD_BASELINE),--baseline "$(DASHBOARD_BASELINE)") $(if $(filter test-dashboard,$@),--check)

.PHONY: test-coreutils-abi
test-coreutils-abi: loader
	$(HOST_CC) $(BENCH_CFLAGS) $(if $(ABI_REGEX),-DTEST_GNU_REGEX) tests/test_coreutils_abi.c -lm -o build/iris/coreutils-abi
	printf '\05517:3:42!a\000b:end\000x' | build/iris/coreutils-abi
	printf '\05517:3:42!a\000b:end\000x' | $(IRIS_LD) build/iris/coreutils-abi

test-dashboard: test-coreutils-abi

build/benchmarks/measure-command: benchmarks/measure_command.c Makefile
	mkdir -p $(@D)
	$(HOST_CC) $(BENCH_CFLAGS) $< -o $@

.PHONY: benchmark-ram
benchmark-ram: loader build/benchmarks/measure-command
	python3 benchmarks/bench_ram.py $(RAM_ARGS)
