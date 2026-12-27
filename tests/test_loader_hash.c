/* Link the same provider and caller using GNU, SysV and dual hash tables. */
typedef int (*operation)(void);

#ifdef PROVIDER
int original(void) { return 11; }
int current(void) { return 22; }
__asm__(".symver original,choice@TEST_1");
__asm__(".symver current,choice@@TEST_2");

/* The resolver must run after this DSO's ordinary data relocations. */
static operation volatile target = current;
static operation choose(void) { return target; }
int selected(void) __attribute__((ifunc("choose")));

/* The executable gets a COPY of this table after IFUNC resolution.
   More than 128 entries exercise the dynamically allocated queue. */
operation callbacks[160] = { [0 ... 159] = selected };
operation *provider_table(void) { return callbacks; }
#else
extern int previous(void), choice(void), selected(void);
__asm__(".symver previous,choice@TEST_1");
extern int missing(void) __attribute__((weak));
extern operation callbacks[160];
extern operation *provider_table(void);

int main(void)
{
    if (missing || previous() != 11 || choice() != 22 || selected() != 22) return 1;
    if (provider_table() != callbacks) return 2;
    for (int i = 0; i < 160; ++i)
        if (!callbacks[i] || callbacks[i]() != 22) return 3;
    return 0;
}
#endif
