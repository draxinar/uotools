/*
 * lines.h: read text files line by line.
 */

/*
 * A file and its last line, which has the number lineno.
 */
typedef struct Lines Lines;
struct Lines {
	const char *path;
	FILE *f;
	char *line;
	size_t size; /* of the memory at line */
	int lineno;
};

void openlines(Lines *l, const char *path);
char *nextline(Lines *l);
void badline(const Lines *l, const char *want);
int readint(char **s, int *n);
int readplace(char **s, int *x, int *y, int *z);
int skip(char **s, const char *text);
int nextnumber(char **s, int *n);
