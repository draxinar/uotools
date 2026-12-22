#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wombat.h"

static char *argv0;

static void
usage(FILE *out, int code)
{
	fprintf(out,
	        "usage: %s -d [-s sdb.txt] input.m output.m\n"
	        "       %s -c [-s sdb.txt] [-r ref.m] input.m output.m\n"
	        "       %s -f [-s sdb.txt] input.m output.m\n"
	        "\n"
	        "  -d    decode bytecode to text\n"
	        "  -c    encode text to bytecode\n"
	        "  -f    format source text to canonical layout (keeps "
	        "comments)\n"
	        "  -s    path to sdb.txt (default: sdb.txt)\n"
	        "  -r    reference binary for variant-preserving re-encode\n"
	        "  -h    show this help and exit\n",
	        argv0, argv0, argv0);
	exit(code);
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
 * writefile writes b to path by way of path.tmp, so that path is always
 * whole. It returns -1 if it cannot.
 */
static int
writefile(const char *path, const Buf *b)
{
	Buf tmp;
	FILE *f;
	int failed;

	memset(&tmp, 0, sizeof tmp);
	bputs(&tmp, path);
	bputs(&tmp, ".tmp");
	bputc(&tmp, '\0');
	f = fopen(tmp.p, "wb");
	if (f == NULL) {
		warn("cannot create %s: %s", tmp.p, strerror(errno));
		free(tmp.p);
		return -1;
	}
	failed = fwrite(b->p, 1, b->n, f) != b->n;
	failed |= fclose(f) != 0;
	if (failed || rename(tmp.p, path) != 0) {
		warn("cannot write %s: %s", path, strerror(errno));
		remove(tmp.p);
		free(tmp.p);
		return -1;
	}
	free(tmp.p);
	return 0;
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
		status = writebytecode(&s, db, ref, out);
	else if (status == 0)
		writesource(&s, out);
	freescript(&s);
	return status;
}

int
main(int argc, char *argv[])
{
	const char *sdbpath, *refpath, *inpath, *outpath;
	Strings db;
	Buf in, ref, out;
	int mode, status;

	argv0 = argv[0];
	argc--;
	argv++;

	mode = 0;
	sdbpath = "sdb.txt";
	refpath = NULL;

	while (argc > 0 && argv[0][0] == '-') {
		if (strncmp(argv[0], "-d", 2) == 0)
			mode = 'd';
		else if (strncmp(argv[0], "-c", 2) == 0)
			mode = 'c';
		else if (strncmp(argv[0], "-f", 2) == 0)
			mode = 'f';
		else if (strncmp(argv[0], "-h", 2) == 0)
			usage(stdout, 0);
		else if (strncmp(argv[0], "-s", 2) == 0) {
			argc--;
			argv++;
			if (argc == 0)
				usage(stderr, 1);
			sdbpath = argv[0];
		} else if (strncmp(argv[0], "-r", 2) == 0) {
			argc--;
			argv++;
			if (argc == 0)
				usage(stderr, 1);
			refpath = argv[0];
		} else
			usage(stderr, 1);
		argc--;
		argv++;
	}

	if (argc != 2 || mode == 0)
		usage(stderr, 1);
	inpath = argv[0];
	outpath = argv[1];

	memset(&db, 0, sizeof db);
	memset(&in, 0, sizeof in);
	memset(&ref, 0, sizeof ref);
	memset(&out, 0, sizeof out);
	status = 0;
	if (readfile(inpath, &in) < 0 ||
	    (refpath != NULL && readfile(refpath, &ref) < 0) ||
	    (mode != 'f' && loadstrings(&db, sdbpath, mode == 'c') < 0) ||
	    convert(mode, inpath, &in, &ref, &db, &out) < 0 ||
	    savestrings(&db, sdbpath) < 0 || writefile(outpath, &out) < 0)
		status = 1;
	freestrings(&db);
	free(in.p);
	free(ref.p);
	free(out.p);
	return status;
}
