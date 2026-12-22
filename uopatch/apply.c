/*
 * apply.c: apply the entries of a patch to the files in a folder.
 *
 * As on Windows, a name in a patch means the file that has this name in any
 * case. A file that changes gets the case that its name has in the patch.
 */

#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#include "rtp.h"

/*
 * rtp_readfile returns the n bytes of a file, for the caller to free, or NULL.
 */
uint8_t *
rtp_readfile(const char *path, size_t *n)
{
	struct stat st;
	FILE *f;
	uint8_t *p;
	int err;

	f = fopen(path, "rb");
	if (f == NULL)
		return NULL;
	p = NULL;
	if (fstat(fileno(f), &st) == 0) {
		if (S_ISDIR(st.st_mode))
			errno = EISDIR;
		else
			p = malloc((size_t)st.st_size + 1);
	}
	if (p != NULL)
		*n = fread(p, 1, (size_t)st.st_size, f);
	err = errno;
	if (ferror(f)) {
		free(p);
		p = NULL;
	}
	fclose(f);
	errno = err;
	return p;
}

/*
 * rtp_writefile writes n bytes to a file by way of path.tmp, so that a program
 * that is stopped leaves the old file or the new one. It makes the folders
 * that the path needs. A file that is there keeps its permissions, and also its
 * owner when root changes it. The file gets the date, in seconds since 1970,
 * unless that is negative or the file system refuses it. It returns -1 if it
 * cannot.
 */
int
rtp_writefile(const char *path, const uint8_t *p, size_t n, int64_t date)
{
	struct stat st;
	struct timespec times[2];
	FILE *f;
	char *s, *tmp;
	size_t len;
	int err;

	len = strlen(path) + sizeof ".tmp";
	tmp = malloc(len);
	if (tmp == NULL)
		return -1;
	snprintf(tmp, len, "%s.tmp", path);
	for (s = tmp + 1; (s = strchr(s, '/')) != NULL; s++) {
		*s = '\0';
		if (mkdir(tmp, 0777) != 0 && errno != EEXIST) {
			err = errno;
			free(tmp);
			errno = err;
			return -1;
		}
		*s = '/';
	}
	unlink(tmp); /* one that is left can be a link, or another user's */
	f = fopen(tmp, "wb");
	if (f == NULL) {
		err = errno;
		free(tmp);
		errno = err;
		return -1;
	}
	if (stat(path, &st) == 0 && (geteuid() != 0 ||
	    fchown(fileno(f), st.st_uid, st.st_gid) == 0))
		fchmod(fileno(f), st.st_mode);
	err = 0;
	if (fwrite(p, 1, n, f) != n || fflush(f) != 0)
		err = errno;
	if (date >= 0) {
		memset(times, 0, sizeof times);
		times[0].tv_sec = (time_t)date;
		times[1].tv_sec = (time_t)date;
		futimens(fileno(f), times);
	}
	if (fclose(f) != 0 && err == 0)
		err = errno;
	if (err == 0 && rename(tmp, path) != 0)
		err = errno;
	if (err != 0)
		remove(tmp);
	free(tmp);
	errno = err;
	return err == 0 ? 0 : -1;
}

/*
 * rtp_hasext reports whether a path ends with an extension, in any case.
 */
int
rtp_hasext(const char *path, const char *ext)
{
	size_t n, next;

	n = strlen(path);
	next = strlen(ext);
	return n >= next && strcasecmp(path + n - next, ext) == 0;
}

/*
 * fixcase puts in place of name, the last part of the path file, the name of
 * a file in the same folder that differs from it in case only. It returns -1 if
 * it cannot read the folder.
 */
static int
fixcase(char *file, char *name)
{
	struct dirent *e;
	DIR *d;

	name[-1] = '\0';
	d = opendir(file);
	name[-1] = '/';
	if (d == NULL)
		return errno == ENOENT || errno == ENOTDIR ? 0 : -1;
	while ((e = readdir(d)) != NULL) {
		if (strcasecmp(e->d_name, name) == 0) {
			memmove(name, e->d_name, strlen(name));
			break;
		}
	}
	closedir(d);
	return 0;
}

/*
 * rtp_findfile returns dir/path, for the caller to free, or NULL if it cannot.
 * The parts of path that are on disk in another case only get that case.
 *
 * Custom: the original also looks for the file in every folder below dir,
 * unless its option -NOSUBDIRSEARCH is given.
 */
char *
rtp_findfile(const char *dir, const char *path)
{
	char c, *end, *file, *name;
	size_t len;

	len = strlen(dir) + 1 + strlen(path) + 1;
	file = malloc(len);
	if (file == NULL)
		return NULL;
	snprintf(file, len, "%s/%s", dir, path);
	for (name = file + strlen(dir) + 1;; name = end + 1) {
		end = name + strcspn(name, "/");
		c = *end;
		*end = '\0';
		if (access(file, F_OK) != 0 && fixcase(file, name) != 0) {
			free(file);
			return NULL;
		}
		*end = c;
		if (c == '\0')
			return file;
	}
}

/*
 * rtp_date returns the date of a file in seconds since 1970, or -1 if it has
 * none. The patch has no time zone for it. In UTC the file gets the same
 * date everywhere.
 *
 * patchw32 0x1000c1f0, in version 7.00 0x1001a170
 *
 * Custom: the original takes the time zone of the computer.
 */
int64_t
rtp_date(const RtpFile *f)
{
	int64_t date, time, year, month, day;

	date = f->extra[0] | f->extra[1] << 8;
	time = f->extra[2] | f->extra[3] << 8;
	year = 1980 + (date >> 9 & 63);
	month = date >> 5 & 15;
	day = date & 31;
	if (month == 0 || month > 12 || day == 0)
		return -1;
	/* let years start in March, so that a leap day is their last */
	if (month < 3) {
		year--;
		month += 12;
	}
	day += 365 * year + year / 4 + (153 * month - 457) / 5;
	day -= 719484; /* up to 1970-01-01 */
	return day * 86400 + (time >> 11) * 3600 + (time >> 5 & 63) * 60 +
	    (time & 31) * 2 + (date >> 15);
}

/*
 * rtp_check tells what an entry does if the file is f, or NULL if there is
 * none. Like the original, it takes a file that was to be deleted for done
 * if it is another version.
 *
 * patchw32 0x10001000, 0x10002120, 0x10003d20
 */
int
rtp_check(const RtpEntry *e, const RtpFile *f)
{
	if (e->type == RTP_DELETE)
		return f != NULL && rtp_equal(f, &e->old) ? RTP_APPLY :
		    RTP_CURRENT;
	if (f != NULL && rtp_equal(f, &e->new))
		return RTP_CURRENT;
	if (e->type == RTP_ADD)
		return RTP_APPLY;
	if (f == NULL)
		return RTP_MISSING;
	return rtp_equal(f, &e->old) ? RTP_APPLY : RTP_OTHER;
}

/*
 * recase renames the file path if its name differs from the one in a patch in
 * case only, and changes path as well. A file with that name keeps it. It
 * returns -1 if it cannot.
 */
static int
recase(char *path, const char *patched)
{
	const char *name;
	char *last, *old;
	int err;

	last = strrchr(path, '/');
	last = last != NULL ? last + 1 : path;
	name = strrchr(patched, '/');
	name = name != NULL ? name + 1 : patched;
	if (strcasecmp(last, name) != 0 || strcmp(last, name) == 0)
		return 0;
	old = strdup(path);
	if (old == NULL)
		return -1;
	memcpy(last, name, strlen(name));
	err = 0;
	if (access(path, F_OK) == 0)
		memcpy(path, old, strlen(old));
	else if (rename(old, path) != 0)
		err = errno;
	free(old);
	errno = err;
	return err == 0 ? 0 : -1;
}

/*
 * put writes the new version of a file, and dates it if dated is set.
 */
static void
put(Rtp *r, const RtpEntry *e, char *path, const uint8_t *p, int dated)
{
	int64_t date;

	date = dated ? rtp_date(&e->new) : -1;
	if (rtp_writefile(path, p, e->new.size, date) != 0 ||
	    recase(path, e->path) != 0) {
		r->err = strerror(errno);
		r->errpath = path;
	}
}

/*
 * rtp_apply makes the file to, as an entry leaves it, out of the file from.
 * They can be the same one. The file gets the date in the patch if dated is
 * set. If to has the name in the patch in another case, the name changes, in
 * the string as well. It returns what rtp_check tells, or -1 if it cannot. If
 * to is not what the patch wants it to be, r->err is the reason, or else NULL,
 * and r->errpath is the file at fault, or NULL if it is the patch.
 */
int
rtp_apply(Rtp *r, const RtpEntry *e, const char *from, char *to, int dated)
{
	RtpFile f;
	uint8_t *new, *old;
	size_t n;
	int status;

	r->err = NULL;
	r->errpath = from;
	old = rtp_readfile(from, &n);
	if (old != NULL)
		rtp_hash(&f, old, n);
	else if (errno != ENOENT) {
		r->err = strerror(errno);
		return -1;
	}
	status = rtp_check(e, old != NULL ? &f : NULL);
	if (status == RTP_MISSING) {
		r->err = "the file is missing";
	} else if (status == RTP_OTHER) {
		r->err = "the file is another version";
	} else if (status == RTP_CURRENT) {
		if (e->type != RTP_DELETE && strcmp(from, to) != 0)
			put(r, e, to, old, dated);
	} else if (e->type == RTP_DELETE) {
		if (remove(to) != 0 && errno != ENOENT) {
			r->err = strerror(errno);
			r->errpath = to;
		}
	} else {
		new = rtp_make(r, e, old);
		if (new != NULL)
			put(r, e, to, new, dated);
		else
			r->errpath = NULL;
		free(new);
	}
	free(old);
	if (r->err != NULL && status != RTP_MISSING && status != RTP_OTHER)
		status = -1;
	return status;
}

/*
 * rtp_kind returns the name for what an entry does.
 */
const char *
rtp_kind(const RtpEntry *e)
{
	switch (e->type) {
	case RTP_ADD:
		return "add";
	case RTP_DELETE:
		return "delete";
	default:
		return "update";
	}
}

/*
 * rtp_report prints what became of the file of an entry, by the status that
 * rtp_apply returned.
 */
void
rtp_report(const RtpEntry *e, int status)
{
	const char *s;

	s = "failed";
	switch (status) {
	case RTP_APPLY:
		s = "applied";
		break;
	case RTP_CURRENT:
		s = "skip (already current)";
		break;
	case RTP_MISSING:
		s = "skip (file missing)";
		break;
	case RTP_OTHER:
		s = "skip (hash mismatch)";
		break;
	}
	printf("  %-14s [%-6s] %s\n", e->path, rtp_kind(e), s);
}
