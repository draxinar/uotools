/*
 * The string database, sdb.txt. Each line is an entry: a name, or a
 * string in its quotes. Bytecode holds the index of the entry.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wombat.h"

/*
 * CScriptStringDB_Load reads the entries of path, without their line
 * ends. It returns -1 if it cannot.
 *
 * ouo b329347d wombat.c CScriptStringDB_Load, 0x0040107D
 */
int
CScriptStringDB_Load(CScriptStringDB *db, const char *path)
{
	FILE *f;
	char line[MAXLINE];
	size_t len;
	int status;

	memset(db, 0, sizeof *db);
	f = fopen(path, "r");
	if (f == NULL)
		return -1;
	status = 0;
	while (status == 0 && fgets(line, sizeof line, f) != NULL) {
		len = strlen(line);
		if (len > 0 && line[len-1] == '\n')
			line[--len] = '\0';
		if (len > 0 && line[len-1] == '\r') {
			line[--len] = '\0';
			db->crlf = 1;
		}
		if (CScriptStringDB_Add(db, line) < 0)
			status = -1;
	}
	if (ferror(f))
		status = -1;
	fclose(f);
	return status;
}

/*
 * CScriptStringDB_Get returns an entry. The server looks for the end of
 * the file before it reads a line, so it adds the last line once more, and
 * the entry after the last is the last again. The demo's tutdragon.m has
 * the index of that extra entry.
 *
 * ouo b329347d wombat.c CScriptStringDB_Get, 0x00401381
 */
const char *
CScriptStringDB_Get(const CScriptStringDB *db, int index)
{
	if (index == db->count && index > 0)
		index--;
	return db->strings[index];
}

/*
 * CScriptStringDB_Find returns the index of the entry s, or -1.
 */
int
CScriptStringDB_Find(const CScriptStringDB *db, const char *s)
{
	int i;

	for (i = 0; i < db->count; i++) {
		if (strcmp(db->strings[i], s) == 0)
			return i;
	}
	return -1;
}

/*
 * CScriptStringDB_FindString returns the index of an entry that the server
 * reads as the string s, or -1. The server drops the first byte of an
 * entry, whatever it is, and then a quote at the end.
 */
int
CScriptStringDB_FindString(const CScriptStringDB *db, const char *s)
{
	size_t len, n;
	int i;

	len = strlen(s);
	for (i = 0; i < db->count; i++) {
		n = strlen(db->strings[i]);
		if (n == len + 2 && db->strings[i][n-1] == '"' &&
		    memcmp(db->strings[i] + 1, s, len) == 0)
			return i;
	}
	return -1;
}

/*
 * CScriptStringDB_Add adds a copy of s and returns its index, or -1 if it
 * cannot.
 */
int
CScriptStringDB_Add(CScriptStringDB *db, const char *s)
{
	char **p;
	int cap;

	if (db->count == db->capacity) {
		cap = db->capacity > 0 ? 2 * db->capacity : 1024;
		p = realloc(db->strings, cap * sizeof p[0]);
		if (p == NULL)
			return -1;
		db->strings = p;
		db->capacity = cap;
	}
	db->strings[db->count] = strdup(s);
	if (db->strings[db->count] == NULL)
		return -1;
	return db->count++;
}

/*
 * CScriptStringDB_Save writes the entries to path, with the line ends they
 * were read with.
 */
int
CScriptStringDB_Save(const CScriptStringDB *db, const char *path)
{
	FILE *f;
	int i;

	f = fopen(path, "wb");
	if (f == NULL)
		return -1;
	for (i = 0; i < db->count; i++)
		fprintf(f, "%s%s", db->strings[i], db->crlf ? "\r\n" : "\n");
	fclose(f);
	return 0;
}

/*
 * CScriptStringDB_Free frees the entries.
 */
void
CScriptStringDB_Free(CScriptStringDB *db)
{
	int i;

	for (i = 0; i < db->count; i++)
		free(db->strings[i]);
	free(db->strings);
	memset(db, 0, sizeof *db);
}
