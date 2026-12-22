/*
 * mkrtp.c: make a patch of RTPatch for the tests.
 *
 * usage: mkrtp [-clw] [-b bits] [-i bytes] name old new ... >file.rtp
 *
 * Each name is a file in the patch, with / between its folders if it has
 * any. The patch changes the contents of the file old to those of new. If
 * old is -, the patch adds the file, and if new is -, the patch deletes it.
 *
 *	-b bits   packed data, as binary digits that follow its header
 *	-c        say in that header that bytes have codes
 *	-i bytes  instructions of an update, as hexadecimal digits
 *	-l        use the format with long names
 *	-w        say in the header of the data that copies reach back 4 KB
 *
 * Without -b, data is stored as it is. Without -i, an update keeps what the
 * two files have in common at their start.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "rtp.h"
#include "util.h"

const char progname[] = "mkrtp";

typedef struct Options Options;
struct Options {
	const char *bits;
	const char *instructions;
	int coded;
	int longnames;
	int window;
};

/*
 * Bytes that are written bit by bit, the high bit first.
 */
typedef struct Bits Bits;
struct Bits {
	uint8_t *p;
	size_t n;
	int left; /* free bits in the last byte */
};

/*
 * putint writes a number of n bytes.
 */
static void
putint(uint32_t v, int n)
{
	for (; n > 0; n--) {
		putchar((int)(v & 0xff));
		v >>= 8;
	}
}

/*
 * putstring writes the first n characters of a string.
 */
static void
putstring(const char *s, size_t n)
{
	putint((uint32_t)n + 1, 1);
	fwrite(s, 1, n, stdout);
	putint(0, 1);
}

/*
 * putbits appends the low n bits of v.
 */
static void
putbits(Bits *b, int v, int n)
{
	while (n-- > 0) {
		if (b->left == 0) {
			b->p[b->n++] = 0;
			b->left = 8;
		}
		b->left--;
		b->p[b->n - 1] |= (uint8_t)((v >> n & 1) << b->left);
	}
}

/*
 * putdigits appends digits of n bits each. It skips spaces.
 */
static void
putdigits(Bits *b, const char *s, int n)
{
	static const char digits[] = "0123456789abcdef";
	const char *d;

	for (; *s != '\0'; s++) {
		if (*s == ' ')
			continue;
		d = strchr(digits, *s);
		if (d == NULL || d - digits >= 1 << n)
			error("bad digit %c", *s);
		putbits(b, (int)(d - digits), n);
	}
}

/*
 * pack returns packed data for the n bytes at p.
 */
static Bits
pack(const Options *o, const uint8_t *p, size_t n)
{
	Bits b;

	memset(&b, 0, sizeof b);
	b.p = check(malloc(2 * n + 16 +
	    (o->bits != NULL ? strlen(o->bits) : 0)));
	putbits(&b, 0xb59c, 16);
	putbits(&b, !o->coded, 8);
	putbits(&b, 0, 8);
	putbits(&b, 64, 12);
	putbits(&b, 16, 12);
	putbits(&b, o->window ? 0 : 8, 4);
	if (o->bits != NULL) {
		putdigits(&b, o->bits, 1);
		return b;
	}
	for (; n > 0; n--)
		putbits(&b, *p++, 9);
	putbits(&b, 1, 1); /* a copy from the distance 0 is the end */
	putbits(&b, 0, 7 + 1 + 6);
	return b;
}

/*
 * diff returns the instructions that make new out of old.
 */
static Bits
diff(const Options *o, const uint8_t *old, size_t nold, const uint8_t *new,
    size_t nnew)
{
	Bits b;
	size_t n;

	memset(&b, 0, sizeof b);
	if (o->instructions != NULL) {
		b.p = check(malloc(strlen(o->instructions)));
		putdigits(&b, o->instructions, 4);
		return b;
	}
	b.p = check(malloc(nnew + 16));
	for (n = 0; n < nold && n < nnew && old[n] == new[n]; n++)
		;
	putdigits(&b, "02 00 03 00 78", 4);
	putbits(&b, (int)(n & 0xff), 8);
	putbits(&b, (int)(n >> 8 & 0xff), 8);
	putbits(&b, (int)(n >> 16 & 0xff), 8);
	putbits(&b, (int)(n >> 24 & 0xff), 8);
	putbits(&b, 5, 8);
	for (; n < nnew; n++)
		putbits(&b, new[n], 8);
	putbits(&b, 1, 8);
	return b;
}

/*
 * load reads the file at path, or returns NULL if it is -.
 */
static uint8_t *
load(const char *path, RtpFile *f, struct tm *date)
{
	struct stat st;
	uint8_t *p;
	size_t n;

	if (strcmp(path, "-") == 0)
		return NULL;
	p = rtp_readfile(path, &n);
	if (p == NULL || stat(path, &st) != 0 ||
	    gmtime_r(&st.st_mtime, date) == NULL)
		error("%s: %s", path, strerror(errno));
	rtp_hash(f, p, n);
	return p;
}

/*
 * putdate writes a date and time.
 */
static void
putdate(const Options *o, const struct tm *t)
{
	int date;

	date = (t->tm_year - 80) << 9 | (t->tm_mon + 1) << 5 | t->tm_mday;
	if (o->longnames && t->tm_sec % 2 != 0)
		date |= 0x8000;
	putint((uint32_t)date, 2);
	putint((uint32_t)(t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2),
	    2);
}

/*
 * putfile writes what the patch says of a file.
 */
static void
putfile(const Options *o, const char *name, const RtpFile *f,
    const struct tm *t)
{
	char shortname[14];

	memset(shortname, 0, sizeof shortname);
	strncpy(shortname, name, 12);
	fwrite(shortname, 1, sizeof shortname, stdout);
	putint(0x20, 2);
	putint(f->size, 4);
	putdate(o, t);
	putint(f->size % 31, 1);
	putint(f->size % 30, 1);
	putint(f->hash[0], 4);
	putint(f->hash[1], 4);
	if (o->longnames) {
		putdate(o, t);
		putdate(o, t);
		putstring(name, strlen(name));
	}
}

/*
 * putentry writes the entry of a file in the given folder of the table, or
 * in the top one if folder is negative.
 */
static void
putentry(const Options *o, const char *path, int folder, const char *oldpath,
    const char *newpath)
{
	RtpFile old, new;
	Bits data, packed;
	struct tm olddate, newdate;
	const char *name;
	uint8_t *p, *q;
	int kind;

	packed.p = NULL;
	packed.n = 0;
	p = load(oldpath, &old, &olddate);
	q = load(newpath, &new, &newdate);
	if (q == NULL)
		kind = RTP_DELETE;
	else if (p == NULL)
		kind = RTP_ADD;
	else
		kind = RTP_UPDATE;

	putint((uint32_t)(kind << 12 | 0x0440 | (folder >= 0 ? 6 : 0)), 2);
	name = path;
	if (folder >= 0) {
		putint(0x01b0, 2);
		putstring(path, strlen(path));
		putint((uint32_t)folder, 1);
		if (o->longnames)
			putint((uint32_t)folder, 1);
		name = strrchr(path, '\\') + 1;
	}
	putint(0, 4);
	putint(0, 4);
	putint(0, 2);
	if (kind == RTP_UPDATE)
		putint(9, 2);
	if (p != NULL)
		putint(1, 1);
	if (q != NULL)
		putint(1, 1);
	if (q != NULL) {
		data.p = q;
		data.n = new.size;
		if (p != NULL)
			data = diff(o, p, old.size, q, new.size);
		packed = pack(o, data.p, data.n);
		putint((uint32_t)data.n, 4);
		putint((uint32_t)packed.n, 4);
		if (p != NULL)
			free(data.p);
	}
	if (p != NULL)
		putfile(o, name, &old, &olddate);
	if (q != NULL) {
		putfile(o, name, &new, &newdate);
		fwrite(packed.p, 1, packed.n, stdout);
		free(packed.p);
	}
	free(p);
	free(q);
}

/*
 * putheader writes the header of a patch with nfolder folders.
 */
static void
putheader(const Options *o, int nfolder)
{
	putint(0x2a4b, 2);
	putint(o->longnames ? 650 : 320, 2);
	putint(nfolder > 0 ? 0x92e4 : 0x90e4, 2);
	putint(o->longnames ? 0x10000 : 0, 4);
	putint(0x0030, 2);
	putint(1 << 20, 4); /* disk space */
	putint(1 << 20, 4);
	if (o->longnames)
		putint(0, 4);
	putint(0, 4);
	putint(4, 2); /* the next number is there */
	putint(0, 4);
	putint(0, 4);
	if (nfolder > 0)
		putint((uint32_t)nfolder, 2);
}

int
main(int argc, char *argv[])
{
	Options o;
	char *p;
	int c, i, nfolder;

	memset(&o, 0, sizeof o);
	while ((c = getopt(argc, argv, "b:ci:lw")) != -1) {
		switch (c) {
		case 'b':
			o.bits = optarg;
			break;
		case 'c':
			o.coded = 1;
			break;
		case 'i':
			o.instructions = optarg;
			break;
		case 'l':
			o.longnames = 1;
			break;
		case 'w':
			o.window = 1;
			break;
		default:
			return 2;
		}
	}
	argc -= optind;
	argv += optind;
	if (argc == 0 || argc % 3 != 0) {
		fprintf(stderr, "usage: mkrtp [-clw] [-b bits] [-i bytes] "
		    "name old new ...\n");
		return 2;
	}

	nfolder = 0;
	for (i = 0; i < argc; i += 3) {
		for (p = argv[i]; (p = strchr(p, '/')) != NULL; p++)
			*p = '\\';
		if (strchr(argv[i], '\\') != NULL)
			nfolder++;
	}
	putheader(&o, nfolder);
	for (i = 0; i < argc; i += 3) {
		p = strrchr(argv[i], '\\');
		if (p != NULL)
			putstring(argv[i], (size_t)(p - argv[i]));
	}
	nfolder = 0;
	for (i = 0; i < argc; i += 3)
		putentry(&o, argv[i],
		    strchr(argv[i], '\\') != NULL ? nfolder++ : -1,
		    argv[i + 1], argv[i + 2]);
	putint(0x1000, 2);
	if (fflush(stdout) != 0 || ferror(stdout))
		error("standard output: %s", strerror(errno));
	return 0;
}
