/*
 * sdb.c: the string database, sdb.txt. Each line is an entry: a name, or a
 * string in its quotes. Bytecode holds the index of the entry.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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
 * lock waits until no other wombat adds to a file, and keeps them from it
 * until the file is closed. It returns -1 if it cannot.
 */
static int
lock(FILE *f)
{
	struct flock l;

	memset(&l, 0, sizeof l);
	l.l_type = F_WRLCK;
	l.l_whence = SEEK_SET;
	return fcntl(fileno(f), F_SETLKW, &l);
}

/*
 * openstrings opens path, and locks it if savestrings is to add to it. It
 * returns -1 if it cannot.
 */
static int
openstrings(Strings *db, const char *path, int add)
{
	if (add && !isdevice(path)) {
		db->file = fopen(path, "r+");
		if (db->file == NULL) {
			db->error = errno;
		} else if (lock(db->file) < 0) {
			warn("cannot lock %s: %s", path, strerror(errno));
			return -1;
		}
	}
	if (db->file == NULL)
		db->file = fopen(path, "r");
	if (db->file == NULL) {
		warn("cannot open %s: %s", path, strerror(errno));
		return -1;
	}
	return 0;
}

/*
 * loadstrings reads the entries of path into db, which starts out as zeros,
 * without their line ends. With add, new entries can go to the file, which
 * belongs to this wombat until freestrings. It returns -1 if it cannot.
 *
 * ouo b329347d wombat.c CScriptStringDB_Load, 0x0040107D
 */
int
loadstrings(Strings *db, const char *path, int add)
{
	char line[MAXLINE];
	size_t len;

	if (openstrings(db, path, add) < 0)
		return -1;
	while (fgets(line, sizeof line, db->file) != NULL) {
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
	if (ferror(db->file)) {
		warn("cannot read %s: %s", path, strerror(errno));
		return -1;
	}
	return 0;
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
 * appendfile adds a buffer to the end of a file, or leaves the file as it
 * was and returns -1.
 */
static int
appendfile(int fd, const Buf *b)
{
	off_t end;
	size_t done;
	ssize_t n;
	int error;

	end = lseek(fd, 0, SEEK_END);
	if (end < 0)
		return -1;
	for (done = 0; done < b->n; done += (size_t)n) {
		n = write(fd, b->p + done, b->n - done);
		if (n < 0) {
			error = errno;
			if (ftruncate(fd, end) < 0)
				warn("cannot take back a part of the strings");
			errno = error;
			return -1;
		}
	}
	return 0;
}

/*
 * savestrings adds the new entries to path, which loadstrings has opened,
 * with the line ends it has. It returns -1 if it cannot.
 */
int
savestrings(const Strings *db, const char *path)
{
	const char *eol;
	Buf b;
	int i, status;

	if (db->nstr == db->nsaved)
		return 0;
	if (db->error != 0) {
		warn("cannot write %s: %s", path, strerror(db->error));
		return -1;
	}
	eol = db->crlf ? "\r\n" : "\n";
	memset(&b, 0, sizeof b);
	if (db->noeol)
		bputs(&b, eol);
	for (i = db->nsaved; i < db->nstr; i++) {
		bputs(&b, db->str[i]);
		bputs(&b, eol);
	}
	status = appendfile(fileno(db->file), &b);
	if (status < 0)
		warn("cannot write %s: %s", path, strerror(errno));
	free(b.p);
	return status;
}

/*
 * freestrings frees the entries and closes their file.
 */
void
freestrings(Strings *db)
{
	int i;

	for (i = 0; i < db->nstr; i++)
		free(db->str[i]);
	free(db->str);
	if (db->file != NULL)
		fclose(db->file);
}
