/*
 * ref.c: find and change what ref.h describes.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ref.h"
#include "save.h"
#include "util.h"

/*
 * The properties that name objects, and which of their numbers do.
 */
static const struct {
	const char *name;
	int first;
	int last;
} property[] = {
	{ "attackedby", 1, 1 },
	{ "attacking", 1, 1 },
	{ "cont", 1, 1 },
	{ "corpitem", 2, 2 },
	{ "followObjs", 1, 2 },
	{ "frnd", 1, 1 },
	{ "frndallw", 1, 1 },
	{ "homeInfo", 3, 3 },
	{ "lastcont", 1, 1 },
	{ "lastmob", 1, 1 },
	{ "master", 1, 1 },
	{ "multicomponent", 1, 1 },
	{ "multislave", 1, 1 },
	{ "owner", 1, 1 },
	{ "savedriding", 1, 1 },
	{ "sid", 1, 1 }
};

/*
 * isref reports whether a reference is in the property or variable name.
 */
int
isref(const Ref *r, const char *name)
{
	return strncmp(r->name, name, r->namelen) == 0 &&
	    name[r->namelen] == '\0';
}

/*
 * nextword returns what comes after a word and its space. A word can have
 * spaces behind backslashes.
 */
static const char *
nextword(const char *p)
{
	while (*p != '\0' && *p != ' ') {
		if (*p == '\\' && p[1] != '\0')
			p++;
		p++;
	}
	return *p == ' ' ? p + 1 : p;
}

/*
 * count returns the number of variables or elements that a word gives.
 */
static int
count(const char *p)
{
	long n;

	n = strtol(p, NULL, 10);
	return n > 0 && n < INT_MAX ? (int)n : 0;
}

/*
 * add adds the reference that a word is, unless it names no object.
 */
static void
add(Refs *r, const char *name, size_t namelen, const char *p)
{
	Ref *ref;
	char *end;
	long long id;

	id = strtoll(p, &end, 10);
	if (id <= 0 || id > UINT32_MAX)
		return;
	r->ref = grow(r->ref, (size_t)r->n, sizeof r->ref[0]);
	ref = &r->ref[r->n++];
	ref->id = (uint32_t)id;
	ref->name = name;
	ref->namelen = namelen;
	ref->at = p;
	ref->len = (size_t)(end - p);
}

/*
 * isobject reports whether a variable of a type has the number of an object.
 */
static int
isobject(const char *type, const char *name)
{
	return strncmp(type, "obj", 3) == 0 ||
	    (strncmp(type, "int", 3) == 0 &&
	    strncmp(name, "lockedContainer ", 16) == 0);
}

/*
 * findvalue adds the references in the value of a variable, and returns what
 * comes after it. The elements of a list are types and values.
 */
static const char *
findvalue(Refs *r, const char *name, const char *type, const char *p)
{
	size_t namelen;
	long long left;

	namelen = strcspn(name, " ");
	for (left = 0;; left--) {
		if (isobject(type, name)) {
			add(r, name, namelen, p);
			p = nextword(p);
		} else if (strncmp(type, "lis", 3) == 0) {
			left += count(p);
			p = nextword(p);
		} else if (strncmp(type, "loc", 3) == 0) {
			p = nextword(nextword(nextword(p)));
		} else if (strncmp(type, "int", 3) == 0 ||
		    strncmp(type, "str", 3) == 0 ||
		    strncmp(type, "ust", 3) == 0) {
			p = nextword(p);
		}
		if (left == 0 || *p == '\0')
			return p;
		type = p;
		p = nextword(p);
	}
}

/*
 * findrefs puts the references that a string of an object has into r, in
 * place of those that were there.
 */
void
findrefs(Refs *r, const char *str)
{
	const char *name, *p, *type;
	size_t i, len;
	int n;

	r->n = 0;
	len = strcspn(str, "=");
	if (str[len] == '\0')
		return;
	p = str + len + 1;
	if (strncmp(str, "wom_var=", len + 1) == 0) {
		type = p;
		name = nextword(type);
		findvalue(r, name, type, nextword(name));
		return;
	}
	if (strncmp(str, "wom_scr=", len + 1) == 0) {
		p = nextword(p);
		n = count(p);
		for (p = nextword(p); n > 0 && *p != '\0'; n--) {
			type = p;
			name = nextword(type);
			p = findvalue(r, name, type, nextword(name));
		}
		return;
	}
	for (i = 0; i < NELEM(property); i++) {
		if (strncmp(str, property[i].name, len) != 0 ||
		    property[i].name[len] != '\0')
			continue;
		for (n = 1; n <= property[i].last; n++) {
			while (isspace((unsigned char)*p))
				p++;
			if (n >= property[i].first)
				add(r, str, len, p);
			while (*p != '\0' && !isspace((unsigned char)*p))
				p++;
		}
	}
}

/*
 * changerefs replaces the number in each reference of an object by the one that
 * newid returns for it. 0 is that of no object.
 */
void
changerefs(Object *o, uint32_t (*newid)(uint32_t))
{
	static Refs r;
	FILE *f;
	const char *p;
	char *new;
	size_t n;
	int i, j;

	for (i = 1; i < o->nstr; i++) {
		findrefs(&r, o->str[i]);
		if (r.n == 0)
			continue;
		f = check(open_memstream(&new, &n));
		p = o->str[i];
		for (j = 0; j < r.n; j++) {
			fwrite(p, 1, (size_t)(r.ref[j].at - p), f);
			fprintf(f, "%lu", (unsigned long)newid(r.ref[j].id));
			p = r.ref[j].at + r.ref[j].len;
		}
		fputs(p, f);
		if (fclose(f) != 0)
			error("%s", strerror(errno));
		free(o->str[i]);
		o->str[i] = check(new);
	}
}
