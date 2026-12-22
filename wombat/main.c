/*
 * main.c: wombat, which converts scripts between bytecode and source text.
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
usage(void)
{
	fprintf(stderr, "usage: wombat -d [-s sdb.txt] in.m [out.m]\n"
	    "       wombat -c [-r ref.m] [-s sdb.txt] in.m [out.m]\n"
	    "       wombat -f in.m [out.m]\n");
	exit(2);
}

/*
 * readfile reads path into b, with a zero byte after the last. It returns
 * -1 if it cannot.
 */
static int
readfile(const char *path, Buf *b)
{
	char block[8192];
	FILE *f;
	size_t n;
	int status;

	f = fopen(path, "rb");
	if (f == NULL) {
		warn("cannot open %s: %s", path, strerror(errno));
		return -1;
	}
	do {
		n = fread(block, 1, sizeof block, f);
		bput(b, block, n);
	} while (n == sizeof block);
	status = 0;
	if (ferror(f)) {
		warn("cannot read %s: %s", path, strerror(errno));
		status = -1;
	}
	fclose(f);
	bputc(b, '\0');
	b->n--;
	return status;
}

/*
 * writestream writes b to f and closes it. It returns -1 if it cannot.
 */
static int
writestream(const char *path, FILE *f, const Buf *b)
{
	int failed;

	failed = fwrite(b->p, 1, b->n, f) != b->n;
	if (fclose(f) != 0 || failed) {
		warn("cannot write %s: %s", path, strerror(errno));
		return -1;
	}
	return 0;
}

/*
 * writefile writes b to path. It does so by way of path.tmp, so that a file
 * is always whole. It returns -1 if it cannot.
 */
static int
writefile(const char *path, const Buf *b)
{
	Buf tmp;
	FILE *f;
	int device, status;

	device = isdevice(path);
	memset(&tmp, 0, sizeof tmp);
	bputs(&tmp, path);
	if (!device)
		bputs(&tmp, ".tmp");
	bputc(&tmp, '\0');
	f = fopen(tmp.p, "wb");
	if (f == NULL) {
		warn("cannot create %s: %s", tmp.p, strerror(errno));
		free(tmp.p);
		return -1;
	}
	status = writestream(path, f, b);
	if (!device && status == 0 && rename(tmp.p, path) != 0) {
		warn("cannot write %s: %s", path, strerror(errno));
		status = -1;
	}
	if (!device && status < 0)
		remove(tmp.p);
	free(tmp.p);
	return status;
}

/*
 * convert writes the script in to out, as mode says. It returns -1 if it
 * cannot.
 */
static int
convert(int mode, const char *file, const Buf *in, const Buf *ref,
    Strings *db, Buf *out)
{
	Script s;
	int status;

	memset(&s, 0, sizeof s);
	s.file = file;
	if (mode == 'd')
		status = readbytecode(in, db, &s);
	else
		status = readsource(in, &s);
	if (status == 0 && mode == 'c')
		status = checkbrackets(&s);
	if (status == 0 && mode == 'c')
		status = writebytecode(&s, db, ref, out);
	else if (status == 0)
		writesource(&s, out);
	freescript(&s);
	return status;
}

/*
 * openstd opens those of standard input, output and error that are closed.
 * Otherwise sdb.txt takes their place, and what goes there ends up in it.
 */
static void
openstd(void)
{
	int fd;

	do
		fd = open("/dev/null", O_RDONLY);
	while (fd >= 0 && fd <= STDERR_FILENO);
	close(fd);
}

/*
 * differ checks that two paths are those of different files.
 */
static void
differ(const char *a, const char *b)
{
	if (issame(a, b)) {
		warn("%s and %s are the same file", a, b);
		exit(1);
	}
}

int
main(int argc, char *argv[])
{
	const char *sdb, *refname;
	Strings db;
	Buf in, ref, out;
	int c, mode, status;

	openstd();
	mode = 0;
	refname = NULL;
	sdb = "sdb.txt";
	while ((c = getopt(argc, argv, "cdfr:s:")) != -1) {
		switch (c) {
		case 'c':
		case 'd':
		case 'f':
			if (mode != 0)
				usage();
			mode = c;
			break;
		case 'r':
			refname = optarg;
			break;
		case 's':
			sdb = optarg;
			break;
		default:
			usage();
			break;
		}
	}
	argc -= optind;
	argv += optind;
	if (mode == 0 || (refname != NULL && mode != 'c') ||
	    argc < 1 || argc > 2)
		usage();
	if (mode != 'f' && argc == 2) {
		differ(argv[0], argv[1]);
		differ(sdb, argv[1]);
	}

	memset(&db, 0, sizeof db);
	memset(&in, 0, sizeof in);
	memset(&ref, 0, sizeof ref);
	memset(&out, 0, sizeof out);
	status = 0;
	if (readfile(argv[0], &in) < 0 ||
	    (refname != NULL && readfile(refname, &ref) < 0) ||
	    (mode != 'f' && loadstrings(&db, sdb, mode == 'c') < 0) ||
	    convert(mode, argv[0], &in, &ref, &db, &out) < 0 ||
	    savestrings(&db, sdb) < 0 ||
	    (argc == 2 ? writefile(argv[1], &out) :
	    writestream("standard output", stdout, &out)) < 0)
		status = 1;
	freestrings(&db);
	free(in.p);
	free(ref.p);
	free(out.p);
	return status;
}
