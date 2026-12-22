/*
 * diff.c: make a file from its old version.
 *
 * The data of an update is a list of instructions. They write the new file
 * from its start to its end, and can then change bytes of it. Each is a
 * byte with some operands. gap, off, n, i and file are numbers of the kind
 * that rtp_getvar reads, and the values b, w and d have 1, 2 and 4 bytes.
 *
 *	1                 end
 *	2 file            work on this file of the entry, always 0
 *	3 off n           copy n bytes from off in the old file
 *	4 gap off n       leave a gap, and do 3
 *	5                 read what fills the gaps, then the rest of the file
 *	6 off b           add b to a byte
 *	7 b n off ...     add b to n bytes
 *	8 off n           remember a copy
 *	9 i               do the copy i of those remembered
 *	10 gap i          leave a gap, and do 9
 *	11 n              write n zeros
 *	12 gap n          leave a gap, and do 11
 *	13 n off b ...    add to n bytes, to each a b of its own
 *	14 b n off ...    same as 7
 *	15 w n off ...    add w to n words
 *	16 d n off ...    add d to n double words
 *	17 b n            write n bytes, each b
 *	18 w n            write n bytes, w again and again
 *	19 d n            write n bytes, d again and again
 *	20 gap b n        leave a gap, and do 17
 *	21 gap w n        leave a gap, and do 18
 *	22 gap d n        leave a gap, and do 19
 *
 * The off of 6 counts from the place of the last change. In 7 and 13 to 16 the
 * first off counts from the start of the file, and the next ones from the place
 * before.
 */

#include <stdlib.h>
#include <string.h>

#include "rtp.h"
#include "pack.h"

typedef struct Span Span;
struct Span {
	size_t off;
	size_t n;
};

typedef struct Spans Spans;
struct Spans {
	Span *s;
	size_t n;
	size_t cap;
};

typedef struct Diff Diff;
struct Diff {
	Reader in;
	const uint8_t *old;
	size_t nold;
	uint8_t *new; /* zeros, up to what the instructions wrote */
	size_t nnew;
	size_t pos;      /* of the next byte to write in new */
	uint32_t change; /* where the last change was */
	Spans copies;    /* that are remembered, in old */
	Spans gaps;      /* in new */
};

/*
 * addspan appends n bytes at off to a list.
 */
static void
addspan(Diff *d, Spans *l, size_t off, size_t n)
{
	Span *s;
	size_t cap;

	if (l->n == l->cap) {
		cap = l->cap > 0 ? 2 * l->cap : 1024;
		s = realloc(l->s, cap * sizeof l->s[0]);
		if (s == NULL) {
			d->in.bad = 1;
			return;
		}
		l->s = s;
		l->cap = cap;
	}
	l->s[l->n].off = off;
	l->s[l->n].n = n;
	l->n++;
}

/*
 * extend makes n more bytes part of the new file, and returns them.
 */
static uint8_t *
extend(Diff *d, size_t n)
{
	uint8_t *p;

	if (n > d->nnew - d->pos) {
		d->in.bad = 1;
		return NULL;
	}
	p = d->new + d->pos;
	d->pos += n;
	return p;
}

/*
 * leave leaves a gap of n bytes.
 */
static void
leave(Diff *d, size_t n)
{
	addspan(d, &d->gaps, d->pos, n);
	extend(d, n);
}

/*
 * copy copies a span of the old file.
 *
 * patchw32 0x1000b000
 */
static void
copy(Diff *d, size_t off, size_t n)
{
	uint8_t *p;

	if (off > d->nold || n > d->nold - off) {
		d->in.bad = 1;
		return;
	}
	p = extend(d, n);
	if (p != NULL)
		memmove(p, d->old + off, n);
}

/*
 * fill repeats a value of width bytes.
 *
 * patchw32 0x1000b550
 */
static void
fill(Diff *d, size_t width)
{
	const uint8_t *value;
	uint8_t *p;
	size_t i, n;

	value = rtp_getbytes(&d->in, width);
	n = rtp_getvar(&d->in);
	p = extend(d, n);
	if (value == NULL || p == NULL)
		return;
	for (i = 0; i < n; i++)
		p[i] = value[i % width];
}

/*
 * fillgaps reads the bytes of the gaps and of the rest of the new file.
 *
 * patchw32 0x1000b3e0
 */
static void
fillgaps(Diff *d)
{
	const uint8_t *p;
	size_t i;

	leave(d, d->nnew - d->pos);
	for (i = 0; i < d->gaps.n && !d->in.bad; i++) {
		p = rtp_getbytes(&d->in, d->gaps.s[i].n);
		if (p != NULL)
			memmove(d->new + d->gaps.s[i].off, p, d->gaps.s[i].n);
	}
	d->gaps.n = 0;
}

/*
 * add adds v to the width bytes that lie off bytes after the last change.
 *
 * patchw32 0x1000b4c0, 0x1000b4f0, 0x1000b520
 */
static void
add(Diff *d, uint32_t off, uint32_t v, size_t width)
{
	uint8_t *p;

	d->change += off;
	if (d->change > d->nnew || width > d->nnew - d->change) {
		d->in.bad = 1;
		return;
	}
	for (p = d->new + d->change; width > 0; width--) {
		v += *p;
		*p++ = (uint8_t)v;
		v >>= 8;
	}
}

/*
 * addall adds one value of width bytes in several places.
 *
 * patchw32 0x1000b170, 0x1000b1e0, 0x1000b250, 0x1000b370
 */
static void
addall(Diff *d, int width)
{
	uint32_t n, v;

	d->change = 0;
	v = rtp_getint(&d->in, width);
	for (n = rtp_getvar(&d->in); n > 0 && !d->in.bad; n--)
		add(d, rtp_getvar(&d->in), v, (size_t)width);
}

/*
 * addeach adds to several bytes, to each a value of its own.
 *
 * patchw32 0x1000b2c0
 */
static void
addeach(Diff *d)
{
	uint32_t n, off;

	d->change = 0;
	for (n = rtp_getvar(&d->in); n > 0 && !d->in.bad; n--) {
		off = rtp_getvar(&d->in);
		add(d, off, rtp_getint(&d->in, 1), 1);
	}
}

/*
 * follow follows one instruction.
 *
 * patchw32 0x1000a8a0
 */
static void
follow(Diff *d, int op)
{
	uint32_t i, off;

	if (op == 4 || op == 10 || op == 12 || op >= 20)
		leave(d, rtp_getvar(&d->in));
	switch (op) {
	case 2:
		rtp_getvar(&d->in);
		break;
	case 3:
	case 4:
		off = rtp_getvar(&d->in);
		copy(d, off, rtp_getvar(&d->in));
		break;
	case 5:
		fillgaps(d);
		break;
	case 6:
		off = rtp_getvar(&d->in);
		add(d, off, rtp_getint(&d->in, 1), 1);
		break;
	case 7:
	case 14:
		addall(d, 1);
		break;
	case 8:
		off = rtp_getvar(&d->in);
		addspan(d, &d->copies, off, rtp_getvar(&d->in));
		break;
	case 9:
	case 10:
		i = rtp_getvar(&d->in);
		if (i < d->copies.n)
			copy(d, d->copies.s[i].off, d->copies.s[i].n);
		else
			d->in.bad = 1;
		break;
	case 11:
	case 12:
		extend(d, rtp_getvar(&d->in));
		break;
	case 13:
		addeach(d);
		break;
	case 15:
		addall(d, 2);
		break;
	case 16:
		addall(d, 4);
		break;
	case 17:
	case 20:
		fill(d, 1);
		break;
	case 18:
	case 21:
		fill(d, 2);
		break;
	case 19:
	case 22:
		fill(d, 4);
		break;
	default:
		d->in.bad = 1;
		break;
	}
}

/*
 * rtp_undiff makes the nnew bytes at new, which are zeros, from the nold bytes
 * at old, as the n bytes at p say. It returns -1 if they are damaged, or if
 * memory runs out.
 */
int
rtp_undiff(const uint8_t *p, size_t n, const uint8_t *old, size_t nold,
    uint8_t *new, size_t nnew)
{
	Diff d;
	int op;

	memset(&d, 0, sizeof d);
	d.in.p = p;
	d.in.n = n;
	d.old = old;
	d.nold = nold;
	d.new = new;
	d.nnew = nnew;
	while (!d.in.bad) {
		op = (int)rtp_getint(&d.in, 1);
		if (op == 1)
			break;
		follow(&d, op);
	}
	free(d.copies.s);
	free(d.gaps.s);
	return d.in.bad ? -1 : 0;
}
