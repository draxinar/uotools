/*
 * uortp.c: list or apply a patch of RTPatch.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "rtp.h"
#include "util.h"

const char progname[] = "uortp";

/*
 * usage prints how to run the program to f, and exits.
 */
static void
usage(FILE *f, int status)
{
	fprintf(f, "usage: uortp [-iv] file.rtp\n"
	    "       uortp -x [-T] [-iv] [-d dir] file.rtp\n");
	exit(status);
}

/*
 * printfile prints the date and the hash of one version of a file.
 */
static void
printfile(const char *which, const RtpFile *f)
{
	char date[32];
	time_t t;

	strcpy(date, "no date");
	t = (time_t)rtp_date(f);
	if (t >= 0)
		strftime(date, sizeof date, "%Y-%m-%d %H:%M:%S", gmtime(&t));
	printf("\t%s  %s  %08x:%08x\n", which, date, (unsigned)f->hash[0],
	    (unsigned)f->hash[1]);
}

/*
 * list prints what an entry does, and with verbose the versions of its file.
 */
static void
list(const RtpEntry *e, int verbose)
{
	if (e->type == RTP_UPDATE)
		printf("%-14s  %8u -> %8u  (update, comp %u)\n", e->path,
		    (unsigned)e->old.size, (unsigned)e->new.size,
		    (unsigned)e->nblock);
	else
		printf("%-14s  %8u  (%s)\n", e->path,
		    (unsigned)(e->type == RTP_ADD ? e->new.size : e->old.size),
		    rtp_kind(e));
	if (verbose && e->type != RTP_ADD)
		printfile("old", &e->old);
	if (verbose && e->type != RTP_DELETE)
		printfile("new", &e->new);
}

/*
 * apply applies an entry to the files in dir, and prints with verbose what
 * it did. It returns -1 if the file is left without the update.
 *
 * Custom: the original gives up the patch at such a file.
 */
static int
apply(Rtp *r, const RtpEntry *e, const char *dir, int dated, int verbose)
{
	char *path;
	int status;

	path = check(rtp_findfile(dir, e->path));
	status = rtp_apply(r, e, path, path, dated);
	if (verbose)
		rtp_report(e, status);
	if (r->err != NULL)
		warn("cannot %s %s: %s", rtp_kind(e), path, r->err);
	free(path);
	return r->err != NULL ? -1 : 0;
}

int
main(int argc, char *argv[])
{
	Rtp r;
	const char *dir;
	char *p;
	int c, dated, extract, i, lower, status, verbose;

	dir = NULL;
	dated = 0;
	extract = 0;
	lower = 0;
	verbose = 0;
	while ((c = getopt(argc, argv, "d:hiTvx")) != -1) {
		switch (c) {
		case 'd':
			dir = optarg;
			break;
		case 'h':
			usage(stdout, 0);
			break;
		case 'i':
			lower = 1;
			break;
		case 'T':
			dated = 1;
			break;
		case 'v':
			verbose = 1;
			break;
		case 'x':
			extract = 1;
			break;
		default:
			usage(stderr, 2);
			break;
		}
	}
	if (argc - optind != 1 || (!extract && (dated || dir != NULL)))
		usage(stderr, 2);
	if (dir == NULL)
		dir = ".";
	if (rtp_open(&r, argv[optind]) < 0)
		error("cannot read %s: %s", argv[optind], r.err);
	if (access(dir, F_OK) != 0)
		error("cannot open %s: %s", dir, strerror(errno));
	if (extract)
		lockdir(dir);
	status = 0;
	for (i = 0; i < r.nentries; i++) {
		if (lower) {
			for (p = r.entries[i].path; *p != '\0'; p++)
				*p = (char)tolower((unsigned char)*p);
		}
		if (!extract)
			list(&r.entries[i], verbose);
		else if (apply(&r, &r.entries[i], dir, dated, verbose) < 0)
			status = 1;
	}
	rtp_close(&r);
	if (fflush(stdout) != 0 || ferror(stdout))
		error("cannot write standard output: %s", strerror(errno));
	return status;
}
