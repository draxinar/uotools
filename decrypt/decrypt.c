/*
 * decrypt.c: make a client that sends and receives plain data.
 *
 * A client mixes its data with the bytes of a key, by XOR. It has up to four
 * ciphers for that:
 *
 *	login		what it sends, from 1.26.0 on only to the login server,
 *			and up to 1.25.0 what it receives
 *	Blowfish	what it sends in the game, 1.26.0 to 2.0.3d
 *	Twofish		the same, from 2.0.0c on
 *	MD5		what it receives in the game, from 2.0.4 on
 *	AES		both, in Kingdom Reborn and the Enhanced Client, once
 *			the server sends packet 0xE3
 *
 * Each of them takes the next byte of its key out of memory with a load, such
 * as mov r8, m8. With 0 in place of that byte, the cipher leaves the data as it
 * is. For AES, a function of a library changes the data. Without the call of it
 * they stay as they are, too.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../lib/util.h"

typedef struct Load Load;

enum {
	ANY = -1, /* any byte */
	SENT = -2, /* a byte of the place of the login key for what it sends */
	RECEIVED = -3, /* the same for what it receives */
	END = -4, /* the end of a piece of code */
	MAXCODE = 20, /* the longest piece, with its end */
	LOGIN = 0x001F, /* the bits of the loads of the login cipher */
	NEAR = 64 /* how far behind its mask the login key is stored, at most */
};

/*
 * A load, and the code around it as the compiler wrote it.
 */
struct Load {
	const char *cipher;
	size_t start, size; /* the load within the code */
	int code[MAXCODE];
};

const char progname[] = "decrypt";

static Load loads[] = {
	/* 2.0.8, 0x0042CDDB: mov dl, [eax+300ECh] */
	{ "login", 0, 6, { 0x8A, ANY, SENT, SENT, SENT, SENT, END } },
	/* 1.25.0, 0x0046A4E0: mov dl, [esi+20018h] */
	{ "login", 0, 6, { 0x8A, ANY, RECEIVED, RECEIVED, RECEIVED, RECEIVED,
	    END } },
	/* 1.23, 0x00498503: movsx edx, byte [ecx+20010h] */
	{ "login", 0, 7, { 0x0F, 0xBE, ANY, SENT, SENT, SENT, SENT, END } },
	/* 1.23, 0x00498B3A: xor dl, [ecx+20018h] */
	{ "login", 0, 6, { 0x32, ANY, RECEIVED, RECEIVED, RECEIVED, RECEIVED,
	    END } },
	/* UOSA.exe 4.0.118.50, 0x00641037: mov cl, [esi+4] */
	{ "login", 0, 3, { 0x8A, ANY, 0x04, 0x30, 0x08, 0x8B, ANY, 0x04,
	    END } },
	/* 1.26.0, 0x0040DBD9: mov cl, [esi+edi] */
	{ "Blowfish", 0, 3, { 0x8A, 0x0C, 0x3E, 0x32, 0xC1, 0x8B, 0x4C, 0x24,
	    0x20, END } },
	/* 2.0.8, 0x004D876E: mov al, [ecx+ebx+114Ch] */
	{ "Twofish", 0, 7, { 0x8A, 0x84, 0x19, 0x4C, 0x11, 0x00, 0x00, 0x41,
	    0x89, 0x8B, 0x4C, 0x12, 0x00, 0x00, END } },
	/* 2.0.8, 0x004D87B3: mov al, [ebp] */
	{ "Twofish", 0, 3, { 0x8A, 0x45, 0x00, 0x83, 0xC4, 0x14, 0xC7, 0x83,
	    0x4C, 0x12, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, END } },
	/* uotd.exe 4.0.4t, 0x0049A845: mov al, [ebx+114Ch] */
	{ "Twofish", 0, 6, { 0x8A, 0x83, 0x4C, 0x11, 0x00, 0x00, 0x83, 0xC4,
	    0x14, 0xC7, 0x83, 0x4C, 0x12, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
	    END } },
	/* 7.0.24.2, 0x00484035: mov cl, [eax+ebx+114Ch] */
	{ "Twofish", 0, 7, { 0x8A, 0x8C, 0x18, 0x4C, 0x11, 0x00, 0x00, 0x83,
	    0xC0, 0x01, 0x89, 0x83, 0x4C, 0x12, 0x00, 0x00, END } },
	/* 7.0.24.2, 0x00484080: mov cl, [ebp] */
	{ "Twofish", 0, 3, { 0x8A, 0x4D, 0x00, 0x83, 0xC4, 0x14, 0xC7, 0x83,
	    0x4C, 0x12, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, END } },
	/* UOSA.exe 4.0.118.50, 0x0063E852: mov al, [edx+ebx+114Ch] */
	{ "Twofish", 0, 7, { 0x8A, 0x84, 0x1A, 0x4C, 0x11, 0x00, 0x00, 0x30,
	    0x45, 0x00, END } },
	/* 2.0.8, 0x0042D772: mov dl, [edx+esi+31370h], behind edx %= 16 */
	{ "MD5", 11, 7, { 0x0F, 0x00, 0x00, 0x80, 0x79, 0x05, 0x4A, 0x83, 0xCA,
	    0xF0, 0x42, 0x8A, 0x94, 0x32, ANY, ANY, ANY, ANY, END } },
	/* UOSA.exe 4.0.118.50, 0x00640727: mov dl, [ecx+esi+8] */
	{ "MD5", 11, 4, { 0x0F, 0x00, 0x00, 0x80, 0x79, 0x05, 0x49, 0x83, 0xC9,
	    0xF0, 0x41, 0x8A, 0x54, 0x31, 0x08, 0x30, 0x10, END } },
	/* UOSA.exe 4.0.118.50, 0x0063D97D: push eax, call edx */
	{ "AES", 2, 3, { 0x8B, 0x13, 0x50, 0xFF, 0xD2, 0x83, 0xC7, 0x08,
	    END } },
	/* UOKR.exe 2.45.3.13, 0x005138EA: push eax, mov ecx, ebx, call [edi] */
	{ "AES", 4, 5, { 0x8B, 0xCE, 0xFF, 0x10, 0x50, 0x8B, 0xCB, 0xFF, 0x17,
	    0x8D, 0x45, END } }
};

/*
 * The sets of loads that clients have, with a bit for each row of loads. A new
 * row goes behind the others, so that theirs stay.
 */
static const int known[] = {
	0x000C, /* 1.23 */
	0x0003, /* 1.23.37b to 1.25.0 */
	0x0001, /* 1.25.30 to 1.25.37g */
	0x0021, /* 1.26.0 to 2.0.0b */
	0x00E1, /* 2.0.0c to 2.0.3d */
	0x10C1, /* 2.0.4 to 6.0.6.1 */
	0x1141, /* uotd.exe */
	0x1601, /* 6.0.6.2 to 7.0.118.46 */
	0x8010, /* UOKR.exe 2.45.3.13 to 2.45.6.3 */
	0x4010, /* UOKR.exe 2.46.0.3 to 2.57.0.17 */
	0x6810 /* UOSA.exe 4.0.29.97 to 4.0.118.50 */
};

/*
 * The first bytes of the tables of Blowfish and of Twofish. A client with one
 * of them has more than the login cipher.
 */
static const int tables[][9] = {
	{ 0x88, 0x6A, 0x3F, 0x24, 0xD3, 0x08, 0xA3, 0x85, END },
	{ 0xA9, 0x67, 0xB3, 0xE8, 0x04, 0xFD, 0xA3, 0x76, END }
};

static uint8_t *file, *end; /* the client, and the end of it */

static void
usage(void)
{
	fprintf(stderr, "usage: decrypt client.exe [out.exe]\n");
	exit(2);
}

/*
 * match reports whether the client has a piece of code at p.
 */
static int
match(const uint8_t *p, const int *code)
{
	for (; *code != END; code++) {
		if (p == end || (*code != ANY && *code != *p))
			return 0;
		p++;
	}
	return 1;
}

/*
 * find counts the places that have a piece of code, and sets *place to the last
 * one.
 */
static int
find(const int *code, uint8_t **place)
{
	uint8_t *p;
	int n;

	n = 0;
	for (p = file; p < end; p++) {
		if (match(p, code)) {
			*place = p;
			n++;
		}
	}
	return n;
}

/*
 * setkey puts the place of the login key into the code of the loads. The key is
 * two words for what the client sends, and two more for what it receives.
 */
static void
setkey(uint32_t place)
{
	size_t i;
	int *p, n;

	for (i = 0; i < NELEM(loads); i++) {
		n = 0;
		for (p = loads[i].code; *p != END; p++) {
			if (*p == SENT)
				*p = (int)(place >> (8 * n++) & 0xFF);
			else if (*p == RECEIVED)
				*p = (int)((place + 8) >> (8 * n++) & 0xFF);
		}
	}
}

/*
 * findkey finds the login key in the object of a connection. Every client makes
 * the key from its seed, first of all with xor r32, 0xFFFFAAAA, or in 1.23 with
 * xor r32, 0xAAAA. The first store into the object behind that, mov
 * [r32+place], r32, is the one of the key (2.0.8, 0x0042CF65). Kingdom Reborn
 * and the Enhanced Client have an object for the key itself, and no such store.
 */
static void
findkey(void)
{
	static const int masks[][7] = {
		{ 0x81, ANY, 0xAA, 0xAA, 0xFF, 0xFF, END },
		{ 0x81, ANY, 0xAA, 0xAA, 0x00, 0x00, END }
	};
	uint8_t *p;
	int n;

	p = NULL;
	n = find(masks[0], &p);
	n += find(masks[1], &p);
	if (n != 1)
		return;
	for (n = 0; n < NEAR && end - p >= 6; n++, p++) {
		if (p[0] == 0x89 && (p[1] & 0xC0) == 0x80 && (p[1] & 7) != 4) {
			setkey(get32(p + 2));
			return;
		}
	}
}

/*
 * isknown reports whether a client has the set of loads that was found.
 */
static int
isknown(int set)
{
	uint8_t *p;
	size_t i;

	if ((set & ~LOGIN) == 0) {
		for (i = 0; i < NELEM(tables); i++) {
			if (find(tables[i], &p) > 0)
				return 0;
		}
	}
	for (i = 0; i < NELEM(known); i++) {
		if (set == known[i])
			return 1;
	}
	return 0;
}

/*
 * zero replaces a load by one of 0, and the call of the library by one that
 * takes the arguments pushed so far off the stack. What is left becomes nop.
 */
static void
zero(uint8_t *p, size_t size)
{
	size_t n;

	switch (p[0]) {
	case 0x8A: /* mov r8, m8 becomes mov r8, 0 */
		p[0] = (uint8_t)(0xB0 | (p[1] >> 3 & 7));
		p[1] = 0;
		n = 2;
		break;
	case 0x0F: /* movsx r32, m8 becomes mov r32, 0 */
		p[0] = (uint8_t)(0xB8 | (p[2] >> 3 & 7));
		memset(p + 1, 0, 4);
		n = 5;
		break;
	case 0x50: /* push eax and the call become add esp, 8 */
		memcpy(p, "\x83\xC4\x08", 3);
		n = 3;
		break;
	default: /* xor r8, m8 becomes nop */
		n = 0;
		break;
	}
	memset(p + n, 0x90, size - n);
}

/*
 * writefile writes the client to a file.
 */
static void
writefile(const char *path)
{
	FILE *f;
	size_t n;

	f = fopen(path, "wb");
	if (f == NULL)
		error("cannot create %s: %s", path, strerror(errno));
	n = fwrite(file, 1, (size_t)(end - file), f);
	if (fclose(f) != 0 || n != (size_t)(end - file))
		error("cannot write %s: %s", path, strerror(errno));
}

int
main(int argc, char *argv[])
{
	const char *in, *out;
	uint8_t *p;
	size_t i, n;
	int set;

	if (getopt(argc, argv, "") != -1 || argc - optind < 1 ||
	    argc - optind > 2)
		usage();
	in = argv[optind];
	out = argv[optind + 1];
	file = readfile(in, &n);
	end = file + n;
	findkey();
	set = 0;
	for (i = 0; i < NELEM(loads); i++) {
		if (find(loads[i].code, &p) != 1)
			continue;
		set |= 1 << i;
		p += loads[i].start;
		if (out == NULL)
			printf("0x%08zX\t%s\n", (size_t)(p - file),
			    loads[i].cipher);
		zero(p, loads[i].size);
	}
	if ((set & LOGIN) == 0)
		error("cannot decrypt %s: it has no login cipher", in);
	if (!isknown(set))
		error("cannot decrypt %s: it has an unknown cipher", in);
	if (out != NULL) {
		differ(in, out);
		writefile(out);
	}
	free(file);
	flush();
	return 0;
}
