/*
 * cliloc.c: read a cliloc file.
 *
 * From client 3.0.8z on, cliloc.enu has all messages. It starts with 6 bytes,
 * of which the first is 2. A message is a number, a byte for flags, the length
 * of the text in 2 bytes, and the text in UTF-8.
 *
 * From client 7.0.104.0 on, such a file is packed. It then starts with its size
 * before packing, with some bits flipped.
 *
 * Until 3.0.8z, each of many files, such as cliloc16.enu and intloc02.enu, has
 * some of the messages in the chunks of the Interchange File Format. An INFO
 * chunk has the language in 4 bytes and then the size of a character: 1 byte of
 * Windows-1252, or 2 bytes with its number in Unicode. A TEXT chunk has the
 * texts, with a zero after each. Their numbers follow from the name of the
 * file.
 */

#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cliloc.h"
#include "util.h"

/*
 * Sizes in bytes.
 */
enum { HEADER = 6, RECORD = 7, CHUNK = 8, SIZE = 4 };

/*
 * How many values a byte has.
 */
enum { VALUES = 256 };

/*
 * The characters of Windows-1252 from 0x80 on by their numbers in Unicode. Five
 * are unassigned, and from 0xA0 on the numbers are the same.
 */
static const uint16_t windows[] = {
	0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
	0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
	0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
	0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178
};

/*
 * addmessage adds a message, whose text has been allocated.
 */
static void
addmessage(Cliloc *c, int number, char *text)
{
	c->message = grow(c->message, (size_t)c->n, sizeof c->message[0]);
	c->message[c->n].number = number;
	c->message[c->n++].text = text;
}

/*
 * unlist decodes n bytes, each of which is the place of a value in a list. The
 * list starts in order, and a value moves to the front when it is used. In
 * client 7.0.118.46 this is at 0x0058F8A0.
 */
static void
unlist(uint8_t *data, size_t n)
{
	uint8_t list[VALUES], c;
	size_t i;

	for (i = 0; i < VALUES; i++)
		list[i] = (uint8_t)i;
	for (i = 0; i < n; i++) {
		c = list[data[i]];
		memmove(list + 1, list, data[i]);
		list[0] = c;
		data[i] = c;
	}
}

/*
 * ungroup writes a file of size bytes, given how often each value occurs in it
 * and a group of places for each, the most frequent value first. A list has the
 * values in the order in which they come next. The one at the front is the next
 * byte. Then it goes back to the next place of its group, or, when it was the
 * last of its kind, behind those that are still to come. The first place of a
 * group tells where the value starts. ungroup returns 0 if the places do not
 * fit. In client 7.0.118.46 this is at 0x004289E7.
 */
static int
ungroup(uint8_t *out, size_t size, uint32_t *count, const uint8_t *place)
{
	size_t next[VALUES], i, k, n;
	uint8_t list[VALUES], c;
	int most, v;

	for (v = 0; v < VALUES; v++) {
		list[v] = (uint8_t)v;
		next[v] = 0;
	}
	n = 0;
	for (i = 0; i < size; i += count[most]) {
		most = -1;
		for (v = 0; v < VALUES; v++) {
			if (next[v] == 0 &&
			    (most < 0 || count[v] > count[most]))
				most = v;
		}
		list[place[i]] = (uint8_t)most;
		next[most] = i + 1;
		n++;
	}
	for (i = 0; i < size && n > 0; i++) {
		c = list[0];
		out[i] = c;
		if (count[c] > 1) {
			count[c]--;
			k = place[next[c]++];
		} else {
			k = --n;
		}
		memmove(list, list + 1, k);
		list[k] = c;
	}
	return i == size && n == 0;
}

/*
 * unpack returns the file in a packed one of n bytes, which it frees, and sets
 * n to its size.
 */
static uint8_t *
unpack(uint8_t *packed, size_t *n, const char *path)
{
	uint32_t count[VALUES];
	uint64_t total;
	uint8_t *data, *p;
	size_t i, left, size;

	if (*n < SIZE + sizeof count)
		error("%s: want a cliloc file", path);
	size = get32(packed) ^ 0x8E2C9A3D;
	p = packed + SIZE;
	left = *n - SIZE;
	unlist(p, left);
	total = 0;
	for (i = 0; i < VALUES; i++) {
		count[i] = get32(p + 4 * i);
		total += count[i];
	}
	if (total != size)
		error("%s: want a cliloc file", path);
	if (left - sizeof count < size)
		error("%s: the file is cut off", path);
	data = check(malloc(size + 1));
	if (!ungroup(data, size, count, p + sizeof count))
		error("%s: the file is damaged", path);
	free(packed);
	*n = size;
	return data;
}

/*
 * readrecords reads the messages behind the header of a later file.
 */
static void
readrecords(Cliloc *c, const uint8_t *data, size_t n, const char *path)
{
	char *text;
	size_t i, len;

	for (i = HEADER; i < n; i += RECORD + len) {
		len = 0;
		if (n - i >= RECORD)
			len = get16(data + i + 5);
		if (n - i < RECORD + len)
			error("%s: the file is cut off", path);
		text = check(calloc(len + 1, 1));
		memmove(text, data + i + RECORD, len);
		addmessage(c, (int)get32(data + i), text);
	}
}

/*
 * toutf8 returns a text of n characters of width bytes in UTF-8. The numbers
 * from 0xD800 to 0xDFFF stand for no character, and give the one for that.
 */
static char *
toutf8(const uint8_t *p, size_t n, size_t width)
{
	char *s, *text;
	int c;

	text = check(malloc(3 * n + 1));
	for (s = text; n > 0; n--) {
		c = width == 1 ? p[0] : get16(p);
		if (width == 1 && c >= 0x80 && c < 0xA0)
			c = windows[c - 0x80];
		if (c >= 0xD800 && c < 0xE000)
			c = 0xFFFD;
		p += width;
		if (c < 0x80) {
			*s++ = (char)c;
			continue;
		}
		if (c < 0x800) {
			*s++ = (char)(0xC0 | c >> 6);
		} else {
			*s++ = (char)(0xE0 | c >> 12);
			*s++ = (char)(0x80 | (c >> 6 & 0x3F));
		}
		*s++ = (char)(0x80 | (c & 0x3F));
	}
	*s = '\0';
	return text;
}

/*
 * readtexts reads the texts of a TEXT chunk. The first one has the number
 * number.
 */
static void
readtexts(Cliloc *c, const uint8_t *data, size_t n, size_t width, int number,
    const char *path)
{
	size_t i, start;

	start = 0;
	for (i = 0; n - i >= width; i += width) {
		if (data[i] != 0 || data[i + width - 1] != 0)
			continue;
		addmessage(c, number++,
		    toutf8(data + start, (i - start) / width, width));
		start = i + width;
	}
	if (start != n)
		error("%s: the last text is cut off", path);
}

/*
 * firstnumber returns the number of the first message of an earlier file:
 * 1016000 for cliloc16.enu, 3002000 for intloc02.enu, and 500000 for
 * cliloc-1.enu, which is an exception.
 */
static int
firstnumber(const char *path)
{
	const char *name;
	int first;

	name = strrchr(path, '/');
	name = name == NULL ? path : name + 1;
	if (strncasecmp(name, "cliloc-1.", 9) == 0)
		return 500000;
	first = 0;
	if (strncasecmp(name, "cliloc", 6) == 0)
		first = 1000000;
	else if (strncasecmp(name, "intloc", 6) == 0)
		first = 3000000;
	if (first == 0 || strspn(name + 6, "0123456789") != 2 || name[8] != '.')
		error("%s: want a name such as cliloc16.enu", path);
	return first + ((name[6] - '0') * 10 + name[7] - '0') * 1000;
}

/*
 * readchunks reads the messages of an earlier file. A FORM chunk holds others,
 * behind the 4 bytes of its type.
 */
static void
readchunks(Cliloc *c, const uint8_t *data, size_t n, const char *path)
{
	const uint8_t *p;
	size_t i, size, width;

	width = 0;
	for (i = 0; i < n; i += CHUNK + size + size % 2) {
		p = data + i;
		size = 0;
		if (n - i >= CHUNK)
			size = (size_t)p[4] << 24 | (size_t)p[5] << 16 |
			    (size_t)p[6] << 8 | p[7];
		if (n - i < CHUNK || n - i - CHUNK < size)
			error("%s: the file is cut off", path);
		if (memcmp(p, "FORM", 4) == 0)
			size = 4;
		if (memcmp(p, "INFO", 4) == 0 && size > 4)
			width = p[CHUNK + 4];
		if (memcmp(p, "TEXT", 4) != 0)
			continue;
		if (width != 1 && width != 2)
			error("%s: want characters of 1 or 2 bytes", path);
		readtexts(c, p + CHUNK, size, width, firstnumber(path), path);
	}
}

/*
 * readcliloc reads the messages, or says why it cannot and exits.
 */
void
readcliloc(Cliloc *c, const char *path)
{
	uint8_t *data;
	size_t n;

	data = readfile(path, &n);
	c->message = NULL;
	c->n = 0;
	if (n >= CHUNK && memcmp(data, "FORM", 4) == 0) {
		readchunks(c, data, n, path);
		free(data);
		return;
	}
	if (n < HEADER || get32(data) != 2)
		data = unpack(data, &n, path);
	if (n < HEADER || get32(data) != 2)
		error("%s: want a cliloc file", path);
	readrecords(c, data, n, path);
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
