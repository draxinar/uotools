/*
 * uopatch.c: bring a client up to date from a patch server.
 *
 * It does the work of uopatch.exe, the updater of The Second Age. A comment
 * line that starts with "uopatch.exe" gives the address of the original
 * function, and what that does another way is marked Custom.
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <netdb.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#include "catalog.h"
#include "rtp.h"

#include "patpat.h"
#include "proto.h"
#include "util.h"

const char progname[] = "uopatch";

/*
 * How many servers may name another one, and how many files a server may list
 * at once. All patches there are make 862 files.
 */
enum {
	MAXDIVERTS = 8,
	MAXFILES = 4096
};

/*
 * A file that the server has.
 */
typedef struct File File;
struct File {
	char name[NAMESIZE];
	uint32_t size;
};

/*
 * A client, and the server that it gets its patches from.
 */
typedef struct Client Client;
struct Client {
	const char *dir;
	const char *version; /* to stop at, or NULL */
	char *patchdir;      /* for the files of the server */
	char *verpath;       /* of the file verinfo */
	Verinfo verinfo;
	int verbose;
	char *host;
	char *port;
	char *server; /* both of them, for messages */
	Conn conn;
	File *files;  /* in the last list */
	int nfiles;
	int last;     /* 1 if they end with the version */
};

/*
 * usage prints how to run the program to f, and exits.
 */
static void
usage(FILE *f, int status)
{
	fprintf(f, "usage: uopatch [-nv] [-p port] [-s host] [-V version] "
	    "[dir]\n");
	exit(status);
}

/*
 * configure takes the server from the client's file vercfg.cfg, or from vercfg,
 * which it replaces from 4.0.0p on. Without them it is the one on this
 * computer.
 *
 * uopatch.exe 0x404a93
 *
 * Custom: the original also takes the words before the server, which are a
 * number, the client's directory and the one for patches.
 */
static void
configure(Client *c)
{
	char *path, host[NAMESIZE], port[NAMESIZE];
	FILE *f;

	path = check(rtp_findfile(c->dir, "vercfg.cfg"));
	f = fopen(path, "r");
	if (f == NULL && errno == ENOENT) {
		free(path);
		path = check(rtp_findfile(c->dir, "vercfg"));
		f = fopen(path, "r");
	}
	snprintf(host, sizeof host, "localhost");
	snprintf(port, sizeof port, "8888");
	if (f != NULL) {
		if (fscanf(f, "%*s %*s %*s %255s %255s", host, port) != 2 ||
		    !isport(port))
			error("%s: it has no server", path);
		fclose(f);
	} else if (errno != ENOENT)
		error("%s: %s", path, strerror(errno));
	c->host = format("%s", host);
	c->port = format("%s", port);
	free(path);
}

/*
 * dial connects to the server.
 *
 * uopatch.exe 0x401780
 */
static void
dial(Client *c)
{
	struct addrinfo *a, hint, *list;
	int err, fd;

	c->server = format("%s:%s", c->host, c->port);
	if (c->verbose)
		printf("%s\n", c->server);
	memset(&hint, 0, sizeof hint);
	hint.ai_socktype = SOCK_STREAM;
	err = getaddrinfo(c->host, c->port, &hint, &list);
	if (err != 0)
		error("%s: %s", c->server, gai_strerror(err));
	fd = -1;
	for (a = list; a != NULL && fd < 0; a = a->ai_next) {
		fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
		if (fd >= 0 && connect(fd, a->ai_addr, a->ai_addrlen) != 0) {
			err = errno;
			close(fd);
			errno = err;
			fd = -1;
		}
	}
	if (fd < 0)
		error("%s: %s", c->server, strerror(errno));
	freeaddrinfo(list);
	conn_open(&c->conn, fd, c->server);
}

/*
 * start opens the session, with the server that the first one names if it
 * does.
 *
 * uopatch.exe 0x4042b7
 */
static void
start(Client *c)
{
	uint32_t a, n;
	int i;

	for (i = 0; i <= MAXDIVERTS; i++) {
		dial(c);
		conn_putnum(&c->conn, HELLO);
		n = conn_getnum(&c->conn);
		if (n != 1)
			error("%s: protocol %lu instead of 1", c->server,
			    (unsigned long)n);
		if (conn_getnum(&c->conn) == 1)
			return;
		a = conn_getnum(&c->conn);
		n = conn_getnum(&c->conn);
		conn_close(&c->conn);
		free(c->host);
		free(c->port);
		free(c->server);
		c->host = format("%d.%d.%d.%d", (int)(a >> 24),
		    (int)(a >> 16 & 255), (int)(a >> 8 & 255), (int)(a & 255));
		c->port = format("%d", (int)(n & 65535));
	}
	error("%s:%s: too many servers in a row", c->host, c->port);
}

/*
 * greet prints what the server has to say, and exits if that is all.
 *
 * uopatch.exe 0x40655a
 */
static void
greet(Client *c)
{
	uint32_t n, status;
	unsigned char ch, last;

	status = conn_getnum(&c->conn);
	if (status == 2 || status == 3) {
		last = 0;
		for (n = conn_getnum(&c->conn); n > 0; n--) {
			conn_read(&c->conn, &ch, 1);
			/* these two are a control character in UTF-8 */
			if (last == 0xC2 && ch >= 0x80 && ch < 0xA0)
				ch = '?';
			if (!iscntrl(ch) || ch == '\n' || ch == '\t')
				putchar(ch);
			last = ch;
		}
		putchar('\n');
	}
	if (status == 0)
		error("%s: the server reports an error", c->server);
	if (status == 3)
		error("%s: the server gives no patches", c->server);
	if (status > 3)
		error("%s: status %lu is unknown", c->server,
		    (unsigned long)status);
}

/*
 * ispair reports whether pat is the .pat file of the patch rtp.
 */
static int
ispair(const File *rtp, const File *pat)
{
	size_t n;

	n = strlen(rtp->name);
	return rtp_hasext(rtp->name, ".rtp") && rtp_hasext(pat->name, ".pat") &&
	    strlen(pat->name) == n &&
	    strncasecmp(rtp->name, pat->name, n - 4) == 0;
}

/*
 * move puts a file of the list in another place there.
 */
static void
move(Client *c, int from, int to)
{
	File f, *p;

	p = c->files;
	f = p[from];
	if (from < to)
		memmove(&p[from], &p[from + 1], (size_t)(to - from) * sizeof f);
	else
		memmove(&p[to + 1], &p[to], (size_t)(from - to) * sizeof f);
	p[to] = f;
}

/*
 * add adds a file to those to get, whose name must do in patchdir. The
 * numbers in a .pat file hold once its patch is applied, so that one goes
 * right behind the patch.
 */
static void
add(Client *c, const char *name, uint32_t size)
{
	File *f;
	int i, last;

	if (!isfilename(name))
		error("%s: a file in the list has a bad name", c->server);
	if (c->nfiles == MAXFILES)
		error("%s: the list is too long", c->server);
	last = c->nfiles++;
	c->files = check(realloc(c->files,
	    (size_t)c->nfiles * sizeof *c->files));
	f = &c->files[last];
	snprintf(f->name, sizeof f->name, "%s", name);
	f->size = size;
	for (i = 0; i < last; i++) {
		if (ispair(&c->files[i], f)) {
			move(c, last, i + 1);
			break;
		}
		if (ispair(f, &c->files[i])) {
			move(c, i, last);
			break;
		}
	}
}

/*
 * cut drops the files after the patch that makes the version to stop at.
 */
static void
cut(Client *c)
{
	char *version;
	int i;

	c->last = 0;
	for (i = 0; i < c->nfiles && !c->last; i++) {
		if (rtp_hasext(c->files[i].name, ".rtp")) {
			version = check(patch_version(c->files[i].name));
			c->last = strcmp(version, c->version) == 0;
			free(version);
		}
	}
	if (i < c->nfiles && ispair(&c->files[i - 1], &c->files[i]))
		i++;
	c->nfiles = i;
}

/*
 * ask asks for the files that come after the patches in v, up to the version to
 * stop at.
 *
 * uopatch.exe 0x402dc9 and 0x402ac9
 */
static void
ask(Client *c, const Verinfo *v)
{
	char name[NAMESIZE];
	const Component *comp;
	int i;

	c->nfiles = 0;
	for (i = 0; i < v->ncomps; i++) {
		comp = &v->comps[i];
		conn_putnum(&c->conn, LIST);
		conn_putstring(&c->conn, comp->name);
		conn_putnum(&c->conn, (uint32_t)comp->number);
		conn_getname(&c->conn, name);
		while (name[0] != '\0') {
			add(c, name, conn_getnum(&c->conn));
			conn_getname(&c->conn, name);
		}
	}
	if (c->version != NULL)
		cut(c);
}

/*
 * back takes one from the number of the last component, which is the one that
 * the client got last.
 */
static void
back(Verinfo *v)
{
	int i;

	for (i = v->ncomps - 1; i >= 0; i--) {
		if (v->comps[i].number > 0) {
			v->comps[i].number--;
			break;
		}
	}
}

/*
 * has reports whether the client has the version to stop at. The server offers
 * the patch that makes it to a client one number before, but not to this one.
 * If patpat.def gave the client its number, the patch has the one before, after
 * which the server offers nothing.
 */
static int
has(Client *c)
{
	Verinfo v;
	int offers;

	ask(c, &c->verinfo);
	if (c->last)
		return 0;
	offers = c->nfiles > 0;
	if (verinfo_read(&v, c->verpath) != 0)
		error("%s: %s", c->verpath, v.err);
	back(&v);
	ask(c, &v);
	if (offers && c->nfiles == 0) {
		back(&v);
		ask(c, &v);
	}
	verinfo_free(&v);
	return c->last;
}

/*
 * more asks for the files that come after the patches in v, and returns 0 when
 * there are none. The version to stop at must come before that.
 */
static int
more(Client *c, const Verinfo *v)
{
	ask(c, v);
	if (c->nfiles == 0 && c->version != NULL)
		error("%s: the server offers no patch that makes this version",
		    c->version);
	return c->nfiles > 0;
}

/*
 * receive writes a file that comes from the server, or its last left bytes if
 * the others are there.
 *
 * uopatch.exe 0x4031e0
 *
 * Custom: the original takes any number of bytes. Here a file of another size
 * goes, since some servers give all of it when they are asked for the rest.
 */
static void
receive(Client *c, const char *path, uint32_t left, int others)
{
	char buf[BUFSIZ], name[NAMESIZE];
	FILE *f;
	uint32_t len, n;

	conn_getname(&c->conn, name);
	if (name[0] == '\0')
		error("%s: the server does not give it", path);
	conn_getnum(&c->conn); /* its size, which the list has too */
	f = fopen(path, others ? "ab" : "wb");
	if (f == NULL)
		error("%s: %s", path, strerror(errno));
	while ((len = conn_getnum(&c->conn)) > 0) {
		if (len > left) {
			remove(path);
			error("%s: the server gives too much", path);
		}
		for (left -= len; len > 0; len -= n) {
			n = len < sizeof buf ? len : (uint32_t)sizeof buf;
			conn_read(&c->conn, buf, n);
			if (fwrite(buf, 1, n, f) != n)
				error("%s: %s", path, strerror(errno));
		}
	}
	if (fclose(f) != 0)
		error("%s: %s", path, strerror(errno));
	if (left > 0) {
		remove(path);
		error("%s: the server gives too little", path);
	}
}

/*
 * fetch gets a file, unless it is there, and returns its path for the caller
 * to free. It goes on where an earlier transfer stopped.
 *
 * uopatch.exe 0x403ae9 and 0x402fe0
 *
 * Custom: the original gets no more files after one that is there.
 */
static char *
fetch(Client *c, const File *f)
{
	struct stat st;
	char *path;
	uint32_t offset;

	path = check(rtp_findfile(c->patchdir, f->name));
	offset = 0;
	if (stat(path, &st) == 0) {
		if (st.st_size == (off_t)f->size)
			return path;
		if (st.st_size < (off_t)f->size)
			offset = (uint32_t)st.st_size;
	}
	if (mkdir(c->patchdir, 0777) != 0 && errno != EEXIST)
		error("%s: %s", c->patchdir, strerror(errno));
	if (c->verbose)
		printf("get %s\n", f->name);
	conn_putnum(&c->conn, GET);
	conn_putstring(&c->conn, f->name);
	conn_putnum(&c->conn, offset);
	receive(c, path, f->size - offset, offset > 0);
	return path;
}

/*
 * apply applies a patch, up to the first file that does not fit. A patch that
 * fails goes, since it may be damaged, and the next run gets it again.
 *
 * uopatch.exe 0x402280
 */
static void
apply(const Client *c, const char *patch)
{
	Rtp r;
	const RtpEntry *e;
	char *path;
	int i, status;

	if (rtp_open(&r, patch) < 0) {
		remove(patch);
		error("%s: %s", patch, r.err);
	}
	if (c->verbose)
		printf("%s\n", patch);
	for (i = 0; i < r.nentries; i++) {
		e = patpat_entry(&r, i);
		path = check(rtp_findfile(c->dir, e->path));
		status = rtp_apply(&r, e, path, path, 1);
		if (c->verbose)
			rtp_report(e, status);
		if (r.errpath == NULL) {
			remove(patch);
			error("%s: %s", patch, r.err);
		}
		if (r.err != NULL)
			error("%s: %s", path, r.err);
		free(path);
	}
	rtp_close(&r);
}

/*
 * renumber takes the numbers of a .pat file into v. A file that cannot be read
 * goes, as in apply.
 *
 * uopatch.exe 0x405fbf
 */
static void
renumber(Verinfo *v, const char *path)
{
	Verinfo pat;
	const Component *comp;
	int i;

	if (verinfo_read(&pat, path) != 0) {
		remove(path);
		error("%s: %s", path, pat.err);
	}
	for (i = 0; i < pat.ncomps; i++) {
		comp = &pat.comps[i];
		if (verinfo_set(v, comp->name, comp->number) != 0)
			check(NULL);
	}
	verinfo_free(&pat);
}

/*
 * progress adds up the numbers in v, and one for each component. Every list
 * of patches must raise that, or it would come again forever.
 */
static long long
progress(const Verinfo *v)
{
	long long sum;
	int i;

	sum = v->ncomps;
	for (i = 0; i < v->ncomps; i++)
		sum += v->comps[i].number;
	return sum;
}

/*
 * update gets the files one by one, applies them and removes them. After a
 * patch it also does what that leaves to the client.
 *
 * uopatch.exe 0x405b04, 0x405c48, 0x405b81 and 0x4061d2
 *
 * Custom: the original gets all files first, and it does not remove them or
 * write verinfo until it has applied them all.
 */
static void
update(Client *c)
{
	char *path;
	long long before;
	int i;

	before = progress(&c->verinfo);
	for (i = 0; i < c->nfiles; i++) {
		path = fetch(c, &c->files[i]);
		if (rtp_hasext(path, ".rtp"))
			apply(c, path);
		else if (rtp_hasext(path, ".pat")) {
			renumber(&c->verinfo, path);
			if (verinfo_write(&c->verinfo, c->verpath) != 0)
				error("%s: %s", c->verpath, strerror(errno));
			patpat_finish(&c->verinfo, c->verpath, c->dir,
			    c->verbose);
		}
		if (remove(path) != 0)
			error("%s: %s", path, strerror(errno));
		free(path);
	}
	if (progress(&c->verinfo) <= before)
		error("%s: the server gives the same patches again",
		    c->server);
}

/*
 * advance changes the numbers in v as the patches in the list will do. The
 * last one tells them. Files that are no patches can follow it.
 */
static void
advance(Client *c, Verinfo *v)
{
	const char *err;
	char *pat, *rtp;
	long long before;
	int i;

	before = progress(v);
	for (i = c->nfiles - 1; i > 0; i--) {
		if (ispair(&c->files[i - 1], &c->files[i]))
			break;
	}
	if (i > 0) {
		rtp = fetch(c, &c->files[i - 1]);
		pat = fetch(c, &c->files[i]);
		renumber(v, pat);
		err = patpat_peek(v, rtp);
		if (err != NULL) {
			remove(rtp);
			error("%s: %s", rtp, err);
		}
		free(rtp);
		free(pat);
	}
	if (progress(v) <= before)
		error("%s: the server gives the same patches again",
		    c->server);
}

/*
 * scan goes from list to list, as update does, but leaves the client as it
 * is. It gets every file with all set, or else only those that lead on.
 */
static void
scan(Client *c, int all)
{
	Verinfo v;
	int i;

	if (verinfo_read(&v, c->verpath) != 0)
		error("%s: %s", c->verpath, v.err);
	patpat_peekdir(&v, c->dir);
	while (more(c, &v)) {
		if (all) {
			for (i = 0; i < c->nfiles; i++)
				free(fetch(c, &c->files[i]));
		}
		if (c->last)
			break;
		advance(c, &v);
	}
	verinfo_free(&v);
}

/*
 * bring gets and applies the patches, list by list.
 */
static void
bring(Client *c)
{
	while (more(c, &c->verinfo)) {
		update(c);
		if (c->last)
			break;
	}
}

int
main(int argc, char *argv[])
{
	Client c;
	const char *host, *port;
	int fetchonly, opt;

	memset(&c, 0, sizeof c);
	c.dir = ".";
	fetchonly = 0;
	host = NULL;
	port = NULL;
	while ((opt = getopt(argc, argv, "hnp:s:vV:")) != -1) {
		switch (opt) {
		case 'h':
			usage(stdout, 0);
			break;
		case 'n':
			fetchonly = 1;
			break;
		case 'p':
			if (!isport(optarg))
				usage(stderr, 2);
			port = optarg;
			break;
		case 's':
			host = optarg;
			break;
		case 'v':
			c.verbose = 1;
			break;
		case 'V':
			c.version = optarg;
			break;
		default:
			usage(stderr, 2);
			break;
		}
	}
	if (argc - optind > 1)
		usage(stderr, 2);
	if (argc - optind == 1)
		c.dir = argv[optind];

	lockdir(c.dir);
	c.verpath = check(rtp_findfile(c.dir, "verinfo"));
	if (verinfo_read(&c.verinfo, c.verpath) != 0)
		error("%s: %s", c.verpath, c.verinfo.err);
	if (host == NULL || port == NULL)
		configure(&c);
	if (host != NULL) {
		free(c.host);
		c.host = format("%s", host);
	}
	if (port != NULL) {
		free(c.port);
		c.port = format("%s", port);
	}
	c.patchdir = check(rtp_findfile(c.dir, "patch"));
	if (!fetchonly)
		patpat_finish(&c.verinfo, c.verpath, c.dir, c.verbose);

	start(&c);
	greet(&c);
	if (c.version == NULL || !has(&c)) {
		if (c.version != NULL)
			scan(&c, 0);
		if (fetchonly)
			scan(&c, 1);
		else
			bring(&c);
	}
	conn_putnum(&c.conn, END);
	conn_close(&c.conn);
	if (fflush(stdout) != 0 || ferror(stdout))
		error("standard output: %s", strerror(errno));
	exit(0);
}
