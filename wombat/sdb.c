/*
 * sdb.c: the string database, sdb.txt. Each line is an entry: a name, or a
 * string in its quotes. Bytecode holds the index of the entry.
 */

#include <errno.h>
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
	if (f == NULL) {
		warn("cannot open %s: %s", path, strerror(errno));
		return -1;
	}
	while (fgets(line, sizeof line, f) != NULL) {
		len = strlen(line);
		db->noeol = len == 0 || line[len-1] != '\n';
		if (!db->noeol)
			line[--len] = '\0';
		if (len > 0 && line[len-1] == '\r') {
			line[--len] = '\0';
			db->crlf = 1;
		}
		if (db->nstr > 0 && strcmp(line, db->str[db->nstr-1]) == 0)
			db->copied = 1;
		append(db, line);
	}
	db->nsaved = db->nstr;
	status = 0;
	if (ferror(f)) {
		warn("cannot read %s: %s", path, strerror(errno));
		status = -1;
	}
	fclose(f);
	return status;
}

/*
 * getstring returns an entry, or NULL if there is none. The server looks
 * for the end of the file before it reads a line. If the last line has an
 * end, it adds that line once more, and the demo's tutdragon.m has the
 * index of the copy.
 *
 * ouo b329347d wombat.c CScriptStringDB_Get, 0x00401381
 */
const char *
getstring(const Strings *db, int index)
{
	if (index == db->nstr && index == db->nsaved && index > 0 && !db->noeol)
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
 * many entries as an index can tell apart. The first addition to a file
 * starts with its last line, so that the index of the server's copy stays.
 */
int
addstring(Strings *db, const char *s)
{
	if (db->nstr == db->nsaved && db->nstr > 0 && !db->noeol && !db->copied)
		append(db, db->str[db->nstr-1]);
	if (db->nstr >= MAXENTRY)
		return -1;
	append(db, s);
	return db->nstr - 1;
}

/*
 * savestrings appends the new entries to path, with the line ends it has.
 * It returns -1 if it cannot.
 */
int
savestrings(const Strings *db, const char *path)
{
	const char *eol;
	FILE *f;
	int i, failed;

	if (db->nstr == db->nsaved)
		return 0;
	f = fopen(path, "ab");
	if (f == NULL) {
		warn("cannot open %s: %s", path, strerror(errno));
		return -1;
	}
	eol = db->crlf ? "\r\n" : "\n";
	if (db->noeol)
		fputs(eol, f);
	for (i = db->nsaved; i < db->nstr; i++)
		fprintf(f, "%s%s", db->str[i], eol);
	failed = ferror(f);
	if (fclose(f) != 0 || failed) {
		warn("cannot write %s: %s", path, strerror(errno));
		return -1;
	}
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
