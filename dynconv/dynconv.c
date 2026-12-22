/*
 * dynconv.c: convert a save between the files of the server and text.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../lib/save.h"
#include "../lib/util.h"

const char progname[] = "dynconv";

static void
usage(void)
{
	fprintf(stderr, "usage: dynconv -d dynidx.mul dynamic.mul [out.txt]\n"
	    "       dynconv -e in.txt dynidx.mul dynamic.mul\n");
	exit(2);
}

/*
 * decode writes a save as text to a file, or to standard output if path is
 * NULL. It returns -1 if it cannot.
 */
static int
decode(const char *idxpath, const char *datpath, const char *path)
{
	FILE *f;
	Save *s;
	int failed;

	s = readsave(idxpath, datpath);
	f = path != NULL ? fopen(path, "w") : stdout;
	if (f == NULL) {
		warn("cannot create %s: %s", path, strerror(errno));
		freesave(s);
		return -1;
	}
	writetext(s, f);
	freesave(s);
	if (path == NULL) {
		flush();
		return 0;
	}
	failed = ferror(f);
	if (fclose(f) != 0 || failed) {
		warn("cannot write %s: %s", path, strerror(errno));
		return -1;
	}
	return 0;
}

/*
 * replace gives a new index and its data the names of the old ones. The index
 * comes first, as in a save of the server, which moves the data at its next
 * start if a crash comes between the two. If replace cannot, it leaves the old
 * files as they are and returns -1.
 *
 * ouo 90991e3e dynamic.c finishSave
 */
static int
replace(const char *idxtmp, const char *idxpath, const char *dattmp,
    const char *datpath)
{
	struct stat st;
	char *old;
	int err, isnew, saved;

	old = format("%s.old.tmp", idxpath);
	remove(old);
	saved = link(idxpath, old) == 0;
	isnew = !saved && stat(idxpath, &st) != 0;
	/* some file systems have no links */
	if (!saved && !isnew && S_ISREG(st.st_mode))
		saved = rename(idxpath, old) == 0;
	err = 0;
	if (rename(idxtmp, idxpath) != 0 || rename(dattmp, datpath) != 0) {
		err = errno;
		if (saved)
			rename(old, idxpath);
		else if (isnew)
			remove(idxpath);
	}
	remove(old);
	free(old);
	errno = err;
	return err == 0 ? 0 : -1;
}

/*
 * finish puts a file on the disk and closes it. It returns -1 if it cannot.
 */
static int
finish(FILE *f)
{
	int failed;

	failed = fflush(f) != 0 || fsync(fileno(f)) != 0;
	return fclose(f) != 0 || failed ? -1 : 0;
}

/*
 * encode writes the save in a text to its two files, by way of idxpath.tmp
 * and datpath.tmp, so that the old ones stay if it fails. It returns -1 if it
 * cannot.
 */
static int
encode(const char *path, const char *idxpath, const char *datpath)
{
	FILE *dat, *idx;
	Save *s;
	char *dattmp, *idxtmp;
	int failed;

	idxtmp = format("%s.tmp", idxpath);
	dattmp = format("%s.tmp", datpath);
	differ(path, idxtmp);
	differ(path, dattmp);
	s = readtext(path);
	idx = fopen(idxtmp, "wb");
	dat = fopen(dattmp, "wb");
	failed = idx == NULL || dat == NULL || writesave(s, idx, dat) != 0;
	if (idx != NULL)
		failed |= finish(idx) != 0;
	if (dat != NULL)
		failed |= finish(dat) != 0;
	if (failed || replace(idxtmp, idxpath, dattmp, datpath) != 0) {
		warn("cannot write %s and %s: %s", idxpath, datpath,
		    strerror(errno));
		remove(dattmp);
		remove(idxtmp);
		failed = 1;
	}
	free(idxtmp);
	free(dattmp);
	freesave(s);
	return failed ? -1 : 0;
}

int
main(int argc, char *argv[])
{
	int c, mode, status;

	mode = 0;
	while ((c = getopt(argc, argv, "de")) != -1) {
		if (c == '?' || mode != 0)
			usage();
		mode = c;
	}
	argc -= optind;
	argv += optind;
	if (mode == 0 || (argc != 3 && (mode == 'e' || argc != 2)))
		usage();
	if (argc == 3) {
		differ(argv[0], argv[1]);
		differ(argv[0], argv[2]);
		differ(argv[1], argv[2]);
	}
	if (mode == 'd')
		status = decode(argv[0], argv[1], argv[2]);
	else
		status = encode(argv[0], argv[1], argv[2]);
	return status == 0 ? 0 : 1;
}
