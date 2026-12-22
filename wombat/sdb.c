/*
 * sdb.c: the string database, sdb.txt. Each line is an entry: a name, or a
 * string in its quotes. Bytecode holds the index of the entry.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wombat.h"

static void
append(Strings *db, const char *s)
{
	size_t n;

	if (db->nstr == db->capstr) {
		db->capstr = db->capstr > 0 ? 2 * db->capstr : 1024;
		db->str = erealloc(db->str, db->capstr * sizeof db->str[0]);
	}
	n = strlen(s) + 1;
	db->str[db->nstr] = erealloc(NULL, n);
	memmove(db->str[db->nstr], s, n);
	db->nstr++;
}

/*
 * loadstrings reads the entries of path, without their line ends. It
 * returns -1 if it cannot.
 *
 * ouo b329347d wombat.c CScriptStringDB_Load, 0x0040107D
 */
int
loadstrings(Strings *db, const char *path)
{
	FILE *f;
	char line[MAXLINE];
	size_t len;
	int status;

	memset(db, 0, sizeof *db);
	f = fopen(path, "r");
	if (f == NULL)
		return -1;
	while (fgets(line, sizeof line, f) != NULL) {
		len = strlen(line);
		if (len > 0 && line[len-1] == '\n')
			line[--len] = '\0';
		if (len > 0 && line[len-1] == '\r') {
			line[--len] = '\0';
			db->crlf = 1;
		}
		append(db, line);
	}
	status = ferror(f) ? -1 : 0;
	fclose(f);
	return status;
}

/*
 * getstring returns an entry, or NULL if there is none. The server looks
 * for the end of the file before it reads a line, so it adds the last line
 * once more, and the entry after the last is the last again. The demo's
 * tutdragon.m has the index of that extra entry.
 *
 * ouo b329347d wombat.c CScriptStringDB_Get, 0x00401381
 */
const char *
getstring(const Strings *db, int index)
{
	if (index == db->nstr && index > 0)
		index--;
	return index < db->nstr ? db->str[index] : NULL;
}

/*
 * findname returns the index of the entry s, or -1.
 */
int
findname(const Strings *db, const char *s)
{
	int i;

	for (i = 0; i < db->nstr; i++) {
		if (strcmp(db->str[i], s) == 0)
			return i;
	}
	return -1;
}

/*
 * findstring returns the index of an entry that the server reads as the
 * string s, or -1. The server drops the first byte of an entry, whatever it
 * is, and then a quote at the end.
 */
int
findstring(const Strings *db, const char *s)
{
	size_t len, n;
	int i;

	len = strlen(s);
	for (i = 0; i < db->nstr; i++) {
		n = strlen(db->str[i]);
		if (n == len + 2 && db->str[i][n-1] == '"' &&
		    memcmp(db->str[i] + 1, s, len) == 0)
			return i;
	}
	return -1;
}

/*
 * addstring adds a copy of s and returns its index, or -1 if there are as
 * many entries as an index can tell apart.
 */
int
addstring(Strings *db, const char *s)
{
	if (db->nstr >= MAXENTRY)
		return -1;
	append(db, s);
	return db->nstr - 1;
}

/*
 * savestrings writes the entries to path, with the line ends they were
 * read with.
 */
int
savestrings(const Strings *db, const char *path)
{
	FILE *f;
	int i;

	f = fopen(path, "wb");
	if (f == NULL)
		return -1;
	for (i = 0; i < db->nstr; i++)
		fprintf(f, "%s%s", db->str[i], db->crlf ? "\r\n" : "\n");
	fclose(f);
	return 0;
}

/*
 * freestrings frees the entries.
 */
void
freestrings(Strings *db)
{
	int i;

	for (i = 0; i < db->nstr; i++)
		free(db->str[i]);
	free(db->str);
	memset(db, 0, sizeof *db);
}
