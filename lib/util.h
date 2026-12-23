/*
 * util.h: what the tools have in common.
 */

#define NELEM(a) (sizeof (a) / sizeof (a)[0])

/*
 * The name of the program, which each one has. Its messages start with it.
 */
extern const char progname[];

void warn(const char *fmt, ...);
void error(const char *fmt, ...);
void *check(void *p);
void *grow(void *p, size_t n, size_t size);
char *format(const char *fmt, ...);
void differ(const char *a, const char *b);
uint8_t *readfile(const char *path, size_t *n);
char *readstring(const char *path);
void flush(void);
uint16_t get16(const uint8_t *p);
uint32_t get32(const uint8_t *p);
void put32(uint32_t n, FILE *f);
