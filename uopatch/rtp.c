/*
 * rtp.c: read a patch, and make the files that it describes.
 *
 * All numbers have their low byte first. A number of n bytes is what
 * rtp_getvar reads. A string is a byte with its length and then its
 * characters, the last of which is a zero byte.
 *
 * A patch starts with a header:
 *
 *	2   4B 2A
 *	2   version of the format, times 100: 320 or 650
 *	2   flags
 *	4   more flags
 *	2   flags of the entries
 *	8   disk space to ask for, 12 bytes since version 650
 *	2   attributes of the new files
 *	2   unused
 *	2   still more flags
 *	4   steps for a progress bar, if a flag says so
 *	4   unused
 *
 * A flag says that a table of folders follows: 2 bytes with their number
 * and a string for each. Then come the entries, and 00 10 after the last.
 * An entry starts with
 *
 *	2   kind in the high 4 bits, flags in the others
 *	2   flags of this entry, if a flag says so
 *	n   string with the path of the file, if a flag says so
 *	n   folder of the file, if a flag says so
 *	n   the same for its long name, if there are any
 *	10  zeros
 *
 * An update goes on with
 *
 *	2   flags
 *	n   number of old files, 1
 *	n   number of new files, 1
 *	4   size of the data
 *	4   size of the packed data
 *	n   the old file
 *	n   the new file
 *	n   the packed data
 *
 * An added file lacks the flags and what is about the old file. A deleted
 * one has only the number of old files and the old file. A file is
 *
 *	14  name, of up to 8 and 3 characters
 *	2   attributes
 *	4   size
 *	4   date and time of MS-DOS, which counts every other second
 *	2   size mod 31, size mod 30
 *	8   hash
 *	8   dates of creation and last access, if there are long names
 *	n   string with the long name, if there are any
 *
 * In patches with long names, the high bit of a date adds a second.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include "rtp.h"
#include "pack.h"

enum {
	MAGIC = 0x2a4b,
	END = 0x1000,

	/* flags of the header */
	FOLDERS = 0x0200,
	MOREFLAGS = 0x8000,
	OTHERHEADER = 0x080b, /* parts that the client's patches lack */
	LONGNAMES = 0x10000,
	STEPS = 0x0004,

	/* flags beside the kind of an entry */
	OWNFLAGS = 0x0002,
	PATH = 0x0004,
	HASH = 0x0040,       /* the hashes are those of rtp_hash */
	OTHERENTRY = 0x0388, /* parts that the client's patches lack */

	/* flags of an entry */
	SEARCH = 0x0030, /* look for the old file in other folders */
	INFOLDER = 0x0080,
	MAKEFOLDER = 0x0100,

	/* flags of an update */
	CONTENTS = 0x0001,
	NAME = 0x0002
};

/*
 * What is left of a patch, and what its header says of the entries.
 */
typedef struct Rest Rest;
struct Rest {
	Reader in;
	Reader folders;
	uint32_t nfolder;
	int flags; /* of an entry without its own */
	int longnames;
};

/*
 * rtp_getbytes returns the next n bytes, or NULL if fewer are left.
 */
const uint8_t *
rtp_getbytes(Reader *r, size_t n)
{
	const uint8_t *p;

	if (n > r->n) {
		r->n = 0;
		r->bad = 1;
		return NULL;
	}
	p = r->p;
	r->p += n;
	r->n -= n;
	return p;
}

/*
 * rtp_getint reads a number of n bytes, up to 4.
 *
 * patchw32 0x10004780
 */
uint32_t
rtp_getint(Reader *r, int n)
{
	const uint8_t *p;
	uint32_t v;

	p = rtp_getbytes(r, (size_t)n);
	v = 0;
	while (p != NULL && n-- > 0)
		v = v << 8 | p[n];
	return v;
}

/*
 * rtp_getvar reads a number of 1 to 5 bytes. The high bit of the first byte is
 * the sign. Each 1 after it stands for a byte that follows, up to 4. What
 * is left of the first byte are the high bits of the number.
 *
 * patchw32 0x100046c0, 0x1000d790
 */
uint32_t
rtp_getvar(Reader *r)
{
	uint32_t v;
	int b, n;

	b = (int)rtp_getint(r, 1);
	for (n = 0; n < 4 && (b & 0x40 >> n) != 0; n++)
		;
	v = rtp_getint(r, n);
	if (n < 4)
		v |= (uint32_t)(b & 0x3f >> n) << (8 * n);
	return (b & 0x80) != 0 ? -v : v;
}

/*
 * getstring returns the next string.
 *
 * patchw32 0x1000d700
 */
static const char *
getstring(Reader *r)
{
	const uint8_t *p;
	size_t n;

	n = rtp_getint(r, 1);
	p = rtp_getbytes(r, n);
	if (p == NULL || n == 0 || p[n - 1] != '\0') {
		r->bad = 1;
		return "";
	}
	return (const char *)p;
}

/*
 * getfolder reads a number and returns the folder that it stands for.
 */
static const char *
getfolder(Rest *p)
{
	Reader r;
	uint32_t i;

	i = rtp_getvar(&p->in);
	if (i >= p->nfolder) {
		p->in.bad = 1;
		return "";
	}
	for (r = p->folders; i > 0; i--)
		getstring(&r);
	return getstring(&r);
}

/*
 * getfile reads one version of a file.
 *
 * Custom: the original gives a file its attributes too. They make 288 files
 * of the client's patches read-only.
 *
 * patchw32 0x10006c70
 */
static void
getfile(Rest *p, RtpFile *f)
{
	const uint8_t *name, *extra;

	name = rtp_getbytes(&p->in, 14);
	if (name == NULL || memchr(name, '\0', 14) == NULL) {
		p->in.bad = 1;
		return;
	}
	f->fname = (const char *)name;
	rtp_getbytes(&p->in, 2);
	f->size = rtp_getint(&p->in, 4);
	extra = rtp_getbytes(&p->in, sizeof f->extra);
	if (extra != NULL)
		memmove(f->extra, extra, sizeof f->extra);
	f->hash[0] = rtp_getint(&p->in, 4);
	f->hash[1] = rtp_getint(&p->in, 4);
	if (p->longnames) {
		rtp_getbytes(&p->in, 8);
		f->fname = getstring(&p->in);
	}
}

/*
 * rtp_iscontrol reports whether a control character starts at s, in ASCII or
 * in UTF-8.
 */
int
rtp_iscontrol(const char *s)
{
	const unsigned char *p;

	p = (const unsigned char *)s;
	return iscntrl(p[0]) || (p[0] == 0xC2 && p[1] >= 0x80 && p[1] < 0xA0);
}

/*
 * setpath sets the path of an entry. It returns 0 if the path is too long,
 * could lead out of the folder that is patched, or has a control character.
 */
static int
setpath(RtpEntry *e, const char *folder, const char *name)
{
	char *p;
	size_t n;

	n = (size_t)snprintf(e->path, sizeof e->path, "%s%s%s", folder,
	    folder[0] != '\0' ? "\\" : "", name);
	if (n >= sizeof e->path)
		return 0;
	for (p = e->path; *p != '\0'; p++) {
		if (rtp_iscontrol(p))
			return 0;
		if (*p == '\\')
			*p = '/';
	}
	for (p = e->path;; p += n + 1) {
		n = strcspn(p, "/");
		if (n == 0 || strncmp(p, ".", n) == 0 ||
		    strncmp(p, "..", n) == 0)
			return 0;
		if (p[n] == '\0')
			return 1;
	}
}

/*
 * getentry reads the entry of the given kind. It returns the reason if it
 * cannot, or else NULL.
 *
 * patchw32 0x10009df0
 */
static const char *
getentry(Rest *p, int kind, RtpEntry *e)
{
	const char *folder;
	int flags;

	memset(e, 0, sizeof *e);
	e->type = kind >> 12;
	e->old.fname = "";
	e->new.fname = "";
	flags = p->flags;
	if ((kind & OWNFLAGS) != 0)
		flags = (int)rtp_getint(&p->in, 2);
	if ((kind & PATH) != 0)
		getstring(&p->in);
	folder = "";
	if ((flags & INFOLDER) != 0) {
		folder = getfolder(p);
		if (p->longnames)
			folder = getfolder(p);
	}
	rtp_getbytes(&p->in, 10);
	if ((e->type != RTP_UPDATE && e->type != RTP_ADD &&
	    e->type != RTP_DELETE) ||
	    (kind & (HASH | OTHERENTRY)) != HASH ||
	    (flags & ~(SEARCH | INFOLDER | MAKEFOLDER)) != 0)
		return "an unknown kind of entry";

	if (e->type == RTP_UPDATE &&
	    (rtp_getint(&p->in, 2) & (CONTENTS | NAME)) != CONTENTS)
		return "an unknown kind of update";
	if ((e->type != RTP_ADD && rtp_getvar(&p->in) != 1) ||
	    (e->type != RTP_DELETE && rtp_getvar(&p->in) != 1))
		return "an entry for several files";
	if (e->type != RTP_DELETE) {
		e->nunpacked = rtp_getint(&p->in, 4);
		e->nblock = rtp_getint(&p->in, 4);
	}
	if (e->type != RTP_ADD)
		getfile(p, &e->old);
	if (e->type != RTP_DELETE)
		getfile(p, &e->new);
	/* in memory each has a byte more, and size_t can have 32 bits */
	if (e->nunpacked == UINT32_MAX || e->new.size == UINT32_MAX)
		return "a damaged size";
	e->block = rtp_getbytes(&p->in, e->nblock);
	if (!setpath(e, folder,
	    e->type == RTP_DELETE ? e->old.fname : e->new.fname))
		return "a bad file name";
	return NULL;
}

/*
 * addentry returns room for one more entry, or NULL.
 */
static RtpEntry *
addentry(Rtp *r)
{
	RtpEntry *e;
	int cap;

	if (r->nentries == r->capentries) {
		cap = r->capentries > 0 ? 2 * r->capentries : 16;
		e = realloc(r->entries, (size_t)cap * sizeof *e);
		if (e == NULL)
			return NULL;
		r->entries = e;
		r->capentries = cap;
	}
	return &r->entries[r->nentries++];
}

/*
 * getpatch reads the header and the entries. It returns the reason if it
 * cannot, or else NULL.
 *
 * patchw32 0x10008ab0, 0x10008470
 */
static const char *
getpatch(Rtp *r, Rest *p)
{
	RtpEntry *e;
	const char *err;
	uint32_t i, more;
	int flags, kind, last;

	if (rtp_getint(&p->in, 2) != MAGIC)
		return "not a patch of RTPatch";
	r->version = (int)rtp_getint(&p->in, 2);
	flags = (int)rtp_getint(&p->in, 2);
	more = rtp_getint(&p->in, 4);
	p->longnames = (more & LONGNAMES) != 0;
	p->flags = (int)rtp_getint(&p->in, 2);
	rtp_getbytes(&p->in, r->version < 650 ? 8 : 12);
	rtp_getbytes(&p->in, 4);
	last = (int)rtp_getint(&p->in, 2);
	rtp_getbytes(&p->in, (last & STEPS) != 0 ? 8 : 4);
	/* version 2.10 has another header */
	if (r->version > 700 || r->version == 210 ||
	    (flags & (MOREFLAGS | OTHERHEADER)) != MOREFLAGS ||
	    (more & ~(uint32_t)LONGNAMES) != 0 || (last & ~STEPS) != 0)
		return "an unknown kind of patch";
	if ((flags & FOLDERS) != 0)
		p->nfolder = rtp_getint(&p->in, 2);
	p->folders = p->in;
	for (i = 0; i < p->nfolder; i++)
		getstring(&p->in);

	while ((kind = (int)rtp_getint(&p->in, 2)) != END) {
		e = addentry(r);
		if (e == NULL)
			return strerror(errno);
		err = getentry(p, kind, e);
		if (err != NULL)
			return err;
	}
	if (p->in.n > 0)
		return "more data after the last entry";
	return NULL;
}

/*
 * rtp_parse reads a patch from memory, which has to stay there. It returns
 * -1 if it cannot.
 */
int
rtp_parse(Rtp *r, const uint8_t *data, size_t n)
{
	Rest p;
	const char *err;

	memset(r, 0, sizeof *r);
	memset(&p, 0, sizeof p);
	p.in.p = data;
	p.in.n = n;
	err = getpatch(r, &p);
	if (p.in.bad)
		err = "damaged or cut short";
	if (err == NULL)
		return 0;
	rtp_close(r);
	r->err = err;
	return -1;
}

/*
 * mapfile maps the n bytes of a file into memory, and one more so that there
 * is something to map. It returns NULL if it cannot.
 */
static void *
mapfile(const char *path, size_t *n)
{
	struct stat st;
	void *p;
	int err, fd;

	fd = open(path, O_RDONLY);
	if (fd < 0)
		return NULL;
	p = MAP_FAILED;
	if (fstat(fd, &st) == 0) {
		*n = (size_t)st.st_size;
		p = mmap(NULL, *n + 1, PROT_READ, MAP_PRIVATE, fd, 0);
		if (S_ISDIR(st.st_mode))
			errno = EISDIR;
	}
	err = errno;
	close(fd);
	errno = err;
	return p != MAP_FAILED ? p : NULL;
}

/*
 * rtp_open reads the patch in a file, of which only the parts in use come
 * into memory. The file has to stay as it is until rtp_close. It returns -1
 * if it cannot.
 */
int
rtp_open(Rtp *r, const char *path)
{
	void *map;
	size_t n;

	memset(r, 0, sizeof *r);
	map = mapfile(path, &n);
	if (map == NULL) {
		r->err = strerror(errno);
		return -1;
	}
	if (rtp_parse(r, map, n) < 0) {
		munmap(map, n + 1);
		return -1;
	}
	r->map = map;
	r->nmap = n + 1;
	return 0;
}

/*
 * rtp_close frees what rtp_open or rtp_parse made.
 */
void
rtp_close(Rtp *r)
{
	free(r->entries);
	if (r->map != NULL)
		munmap(r->map, r->nmap);
	memset(r, 0, sizeof *r);
}

/*
 * rtp_entry returns entry i.
 */
const RtpEntry *
rtp_entry(const Rtp *r, int i)
{
	return &r->entries[i];
}

/*
 * rtp_hash sets the size and the hash of f to those of the n bytes at p. The
 * hash is two numbers of 31 and 30 bits, which take each byte in and then
 * turn by 8 bits.
 *
 * patchw32 0x1000d900
 */
void
rtp_hash(RtpFile *f, const uint8_t *p, size_t n)
{
	uint32_t a, b;

	f->size = (uint32_t)n;
	a = 0;
	b = 0;
	for (; n > 0; n--) {
		a ^= *p;
		b ^= *p++;
		a = (a << 8 | a >> 23) & 0x7fffffff;
		b = (b << 8 | b >> 22) & 0x3fffffff;
	}
	f->hash[0] = a;
	f->hash[1] = b;
}

/*
 * rtp_equal reports whether two files have the same contents, by their size
 * and hash.
 *
 * patchw32 0x10009c50
 */
int
rtp_equal(const RtpFile *a, const RtpFile *b)
{
	return a->size == b->size && a->hash[0] == b->hash[0] &&
	    a->hash[1] == b->hash[1];
}

/*
 * make writes the new file of an entry to new, which is all zeros. It
 * returns the reason if it cannot, or else NULL.
 */
static const char *
make(const RtpEntry *e, const uint8_t *old, uint8_t *new)
{
	RtpFile f;
	uint8_t *data;
	int status;

	if (e->type == RTP_ADD)
		status = rtp_unpack(e->block, e->nblock, new, e->new.size);
	else {
		data = malloc((size_t)e->nunpacked + 1);
		if (data == NULL)
			return strerror(errno);
		status = rtp_unpack(e->block, e->nblock, data, e->nunpacked);
		if (status == 0)
			status = rtp_undiff(data, e->nunpacked, old,
			    e->old.size, new, e->new.size);
		free(data);
	}
	if (status == 0) {
		rtp_hash(&f, new, e->new.size);
		if (rtp_equal(&f, &e->new))
			return NULL;
	}
	return "damaged data";
}

/*
 * rtp_make returns the new file of an update or an addition, for the caller
 * to free, or NULL if it cannot. old is the old file of an update.
 */
uint8_t *
rtp_make(Rtp *r, const RtpEntry *e, const uint8_t *old)
{
	uint8_t *new;

	new = calloc((size_t)e->new.size + 1, 1);
	if (new == NULL) {
		r->err = strerror(errno);
		return NULL;
	}
	r->err = make(e, old, new);
	if (r->err != NULL) {
		free(new);
		return NULL;
	}
	return new;
}
