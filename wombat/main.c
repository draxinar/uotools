/*
 * main.c: wombat, which converts scripts between bytecode and source text.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../lib/util.h"
#include "wombat.h"

const char progname[] = "wombat";

static void
usage(void)
{
	fprintf(stderr, "usage: wombat -d [-s sdb.txt] in.m [out.m]\n"
	    "       wombat -c [-r ref.m] [-s sdb.txt] in.m [out.m]\n"
	    "       wombat -f in.m [out.m]\n");
	exit(2);
}

/*
 * writefile writes b to path. It does so by way of path.tmp, so that a file
 * is always whole. It returns -1 if it cannot.
 */
static int
writefile(const char *path, const Buf *b)
{
	FILE *f;
	char *tmp;
	int device, failed;

	device = isdevice(path);
	tmp = format(device ? "%s" : "%s.tmp", path);
	f = fopen(tmp, "wb");
	if (f == NULL) {
		warn("cannot create %s: %s", tmp, strerror(errno));
		free(tmp);
		return -1;
	}
	failed = fwrite(b->p, 1, b->n, f) != b->n;
	failed |= fclose(f) != 0;
	if (failed || (!device && rename(tmp, path) != 0)) {
		warn("cannot write %s: %s", path, strerror(errno));
		if (!device)
			remove(tmp);
		failed = 1;
	}
	free(tmp);
	return failed ? -1 : 0;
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
	in.p = (char *)readfile(argv[0], &in.n);
	if (refname != NULL)
		ref.p = (char *)readfile(refname, &ref.n);
	status = 0;
	if ((mode != 'f' && loadstrings(&db, sdb, mode == 'c') < 0) ||
	    convert(mode, argv[0], &in, &ref, &db, &out) < 0 ||
	    savestrings(&db, sdb) < 0 ||
	    (argc == 2 && writefile(argv[1], &out) < 0)) {
		status = 1;
	} else if (argc == 1) {
		fwrite(out.p, 1, out.n, stdout);
		flush();
	}
	freestrings(&db);
	free(in.p);
	free(ref.p);
	free(out.p);
	return status;
}
