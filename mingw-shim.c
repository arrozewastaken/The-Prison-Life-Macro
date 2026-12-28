#include <stdlib.h>
#include <string.h>
static int dupenv(char **b, size_t *n, const char *k) { const char *v = getenv(k); *b = v ? _strdup(v) : 0; if (n) *n = v ? strlen(v) + 1 : 0; return 0; }
void *__imp__dupenv_s = (void *)dupenv;
