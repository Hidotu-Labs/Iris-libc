/* Single-threaded ABI. Let callers fall back to serial execution. */
#include <errno.h>
#include <signal.h>
#include <string.h>

unsigned long pthread_self(void) { return 1; }
int pthread_create(unsigned long *id, const void *attr, void *(*run)(void *), void *arg)
{
    (void)id; (void)attr; (void)run; (void)arg;
    return EAGAIN;
}
int pthread_join(unsigned long id, void **result)
{
    (void)result;
    return id == pthread_self() ? EDEADLK : ESRCH;
}
int pthread_sigmask(int how, const sigset_t *set, sigset_t *old)
{
    int saved = errno;
    int error = sigprocmask(how, set, old) ? errno : 0;
    errno = saved;
    return error;
}

int pthread_attr_init(void *attr) { memset(attr, 0, 56); return 0; }
int pthread_attr_destroy(void *attr) { (void)attr; return 0; }
int pthread_attr_setdetachstate(void *attr, int state)
{
    if (state != 0 && state != 1) return EINVAL;
    *(int *)attr = state;
    return 0;
}

/* There is no competing thread, including for ld-linux's recursive locks. */
int pthread_mutex_init(void *m, const void *attr) { (void)m; (void)attr; return 0; }
int pthread_mutex_destroy(void *m) { (void)m; return 0; }
int pthread_mutex_lock(void *m) { (void)m; return 0; }
int pthread_mutex_unlock(void *m) { (void)m; return 0; }
int pthread_cond_init(void *c, const void *attr) { (void)c; (void)attr; return 0; }
int pthread_cond_destroy(void *c) { (void)c; return 0; }
int pthread_cond_signal(void *c) { (void)c; return 0; }
int pthread_cond_broadcast(void *c) { (void)c; return 0; }
int pthread_cond_wait(void *c, void *m) { (void)c; (void)m; return EDEADLK; }
int pthread_rwlock_init(void *l, const void *attr) { (void)l; (void)attr; return 0; }
int pthread_rwlock_destroy(void *l) { (void)l; return 0; }
int pthread_rwlock_rdlock(void *l) { (void)l; return 0; }
int pthread_rwlock_wrlock(void *l) { (void)l; return 0; }
int pthread_rwlock_unlock(void *l) { (void)l; return 0; }

int pthread_once(int *once, void (*init)(void))
{
    if (*once == 1) return EDEADLK;
    if (!*once) {
        *once = 1;
        init();
        *once = 2;
    }
    return 0;
}

#define KEY_COUNT 1024
static struct { int used; void *value; } keys[KEY_COUNT];

int pthread_key_create(unsigned *key, void (*destroy)(void *))
{
    /* Returning from main calls exit, which skips key destructors. */
    (void)destroy;
    for (unsigned i = 0; i < KEY_COUNT; i++) {
        if (keys[i].used) continue;
        keys[i].used = 1;
        *key = i;
        return 0;
    }
    return EAGAIN;
}
int pthread_key_delete(unsigned key)
{
    if (key >= KEY_COUNT || !keys[key].used) return EINVAL;
    keys[key].used = 0;
    keys[key].value = NULL;
    return 0;
}
void *pthread_getspecific(unsigned key)
{
    return key < KEY_COUNT ? keys[key].value : NULL;
}
int pthread_setspecific(unsigned key, const void *value)
{
    if (key >= KEY_COUNT || !keys[key].used) return EINVAL;
    keys[key].value = (void *)value;
    return 0;
}
