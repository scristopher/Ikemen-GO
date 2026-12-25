#if defined(PORT_PS5)
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

FILE *tmpfile(void)
{
    errno = ENOSYS;
    return NULL;
}

char *tmpnam(char *s)
{
    (void)s;
    errno = ENOSYS;
    return NULL;
}

#ifdef PORT_OPENGL
void __assert(const char *function, const char *file, int line, const char *expression)
{
    printf("assertion failed: %s (%s:%d, %s)\n", expression, file, line, function);
    fflush(stdout);
    abort();
}

int mkstemps(char *name, int suffix)
{
    (void)name;
    (void)suffix;
    errno = ENOSYS;
    return -1;
}

void openlog(const char *name, int option, int facility)
{
    (void)name;
    (void)option;
    (void)facility;
}

FILE *popen(const char *command, const char *mode)
{
    (void)command;
    (void)mode;
    errno = ENOSYS;
    return NULL;
}

int pclose(FILE *stream)
{
    (void)stream;
    errno = ENOSYS;
    return -1;
}
#endif
#endif
