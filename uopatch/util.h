/*
 * util.h: what the programs have in common.
 */

/*
 * The name of the program, which each one has. Its messages start with it.
 */
extern const char progname[];

void warn(const char *fmt, ...);
void error(const char *fmt, ...);
void *check(void *p);
char *format(const char *fmt, ...);
int isfilename(const char *name);
void lockdir(const char *dir);
