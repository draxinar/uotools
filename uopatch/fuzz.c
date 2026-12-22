/*
 * fuzz.c: a libFuzzer target for the readers of patches. An input is a
 * patch, unless its first byte says that the others are a part of one.
 */

#include <stdlib.h>
#include <string.h>

#include "rtp.h"
#include "pack.h"

enum {
	MAXFILE = 1 << 20 /* the largest file to make */
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t n);

/*
 * The start of packed data, and the headers of a patch without and with long
 * names. They have a table with one folder.
 */
static const uint8_t mark[] = { 0xb5, 0x9c };
static const uint8_t header[] = {
	0x4b, 0x2a, 0x40, 0x01, 0xe4, 0x92, 0, 0, 0, 0, 0x30, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	1, 0, 3, 'a', 'b', 0
};
static const uint8_t longheader[] = {
	0x4b, 0x2a, 0x8a, 0x02, 0xe4, 0x92, 0, 0, 1, 0, 0x30, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	1, 0, 3, 'a', 'b', 0
};

/*
 * join returns the npre bytes at pre and the n bytes at data, without any
 * room after them.
 */
static uint8_t *
join(const uint8_t *pre, size_t npre, const uint8_t *data, size_t n)
{
	uint8_t *p;

	p = malloc(npre + n);
	if (p == NULL)
		abort();
	memcpy(p, pre, npre);
	memcpy(p + npre, data, n);
	return p;
}

/*
 * zeros returns n bytes, without any room after them.
 */
static uint8_t *
zeros(size_t n)
{
	uint8_t *p;

	p = calloc(n, 1);
	if (p == NULL && n > 0)
		abort();
	return p;
}

/*
 * testunpack unpacks data to size bytes.
 */
static void
testunpack(const uint8_t *data, size_t n, size_t size)
{
	uint8_t *new, *p;

	p = join(mark, sizeof mark, data, n);
	new = zeros(size);
	rtp_unpack(p, sizeof mark + n, new, size);
	free(new);
	free(p);
}

/*
 * testundiff follows instructions, from size bytes to as many.
 */
static void
testundiff(const uint8_t *data, size_t n, size_t size)
{
	uint8_t *new, *old;

	old = zeros(size);
	new = zeros(size);
	rtp_undiff(data, n, old, size, new, size);
	free(new);
	free(old);
}

/*
 * testpatch reads a patch with the given header, and makes its files from
 * old ones that are all zeros.
 */
static void
testpatch(const uint8_t *head, size_t nhead, const uint8_t *data, size_t n)
{
	Rtp r;
	const RtpEntry *e;
	uint8_t *old, *p;
	int i;

	p = join(head, nhead, data, n);
	if (rtp_parse(&r, p, nhead + n) == 0) {
		for (i = 0; i < r.nentries; i++) {
			e = rtp_entry(&r, i);
			rtp_date(&e->new);
			if (e->type == RTP_DELETE || e->old.size > MAXFILE ||
			    e->new.size > MAXFILE || e->nunpacked > MAXFILE)
				continue;
			old = zeros(e->old.size);
			free(rtp_make(&r, e, old));
			free(old);
		}
		rtp_close(&r);
	}
	free(p);
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t n)
{
	size_t size;

	if (n < 3)
		return 0;
	size = (size_t)data[1] << 8 | data[2];
	switch (data[0]) {
	case 0:
		testunpack(data + 3, n - 3, size);
		break;
	case 1:
		testundiff(data + 3, n - 3, size);
		break;
	case 2:
		testpatch(header, sizeof header, data + 1, n - 1);
		break;
	case 3:
		testpatch(longheader, sizeof longheader, data + 1, n - 1);
		break;
	default:
		testpatch(header, 0, data, n);
		break;
	}
	return 0;
}
