/*
 * cliloc.c: read a cliloc file.
 *
 * It has a header of 6 bytes, which starts with the number 2, and then the
 * messages: a number, a byte for flags, the length of the text in 2 bytes, and
 * the text.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cliloc.h"
#include "util.h"

enum { HEADER = 6, RECORD = 7 };

/*
 * readcliloc reads the messages, or says why it cannot and exits.
 */
void
readcliloc(Cliloc *c, const char *path)
{
	Message *m;
	uint8_t *data;
	size_t i, len, n;

	data = readfile(path, &n);
	if (n < HEADER || get32(data) != 2)
		error("%s: want a cliloc file of client 3.0.8z or later", path);
	c->message = NULL;
	c->n = 0;
	for (i = HEADER; i < n; i += len) {
		len = RECORD;
		if (n - i >= RECORD)
			len += data[i + 5] | (size_t)data[i + 6] << 8;
		if (n - i < len)
			error("%s: the file is cut off", path);
		c->message = grow(c->message, (size_t)c->n, sizeof *m);
		m = &c->message[c->n++];
		m->number = (int)get32(data + i);
		m->text = check(malloc(len - RECORD + 1));
		memmove(m->text, data + i + RECORD, len - RECORD);
		m->text[len - RECORD] = '\0';
	}
	free(data);
}

/*
 * getmessage returns the text of a message, or NULL.
 */
const char *
getmessage(const Cliloc *c, int number)
{
	int i;

	for (i = 0; i < c->n; i++) {
		if (c->message[i].number == number)
			return c->message[i].text;
	}
	return NULL;
}
