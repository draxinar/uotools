/*
 * uochain.c: bring a client to another version, patch by patch.
 *
 * The patches of a component form a line, in which each one starts from the
 * files that the one before it left. A client can also change to another
 * line, by a patch there that updates the same client.exe. That is how the
 * first patch of Win32_AOS2D follows on Win32_UO_Gold 156.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "catalog.h"
#include "rtp.h"

#include "patpat.h"
#include "util.h"

const char progname[] = "uochain";

/*
 * A patch, and the way to it.
 */
typedef struct Node Node;
struct Node {
	const Verinfo *pat;
	char *err;      /* why the patch cannot be read, or NULL */
	int stops;      /* 1 if it does not follow on one in reach */
	int had;        /* 1 if it is the last one that the client has */
	int type;       /* of its entry for client.exe, 0 without one */
	RtpFile old;
	RtpFile new;
	int steps;      /* patches on the way, with this one, or 0 */
	int from;       /* the patch before it */
	int crosses;    /* 1 if that one is of another line */
	RtpFile client; /* the client.exe that it leaves */
	int guess;      /* 1 if no patch up to this one tells that */
};

/*
 * A file that the patches change.
 */
typedef struct File File;
struct File {
	char *name;      /* in the client's directory */
	char *path;      /* of its last version */
	const char *err; /* why that is not the one of the last patch */
};

/*
 * A client, the patches, and what to do with them.
 */
typedef struct Chain Chain;
struct Chain {
	const char *dir;
	const char *outdir;  /* NULL to patch dir itself */
	const char *version; /* to stop at, or NULL */
	int clients;         /* 1 if outdir gets client.exe alone */
	int verbose;
	Catalog cat;
	Node *nodes; /* the patches, and then the client as it is */
	int start;   /* the index of the client */
	int to;      /* the one that makes the version, or -1 */
	int *found;  /* the patches in reach */
	int nfound;
	Verinfo verinfo;
	char *verpath; /* of the file verinfo */
	File *files;
	int nfiles;
};

/*
 * usage prints how to run the program to f, and exits.
 */
static void
usage(FILE *f, int status)
{
	fprintf(f, "usage: uochain dir tree ...\n"
	    "       uochain [-v] -V version dir tree ...\n"
	    "       uochain [-v] -c outdir [-V version] dir tree ...\n"
	    "       uochain [-v] -s outdir [-V version] dir tree ...\n");
	exit(status);
}

/*
 * isclient reports whether a path in a patch is that of client.exe.
 */
static int
isclient(const char *path)
{
	return strcasecmp(path, "client.exe") == 0;
}

/*
 * readclient reads the version of the client in dir.
 */
static void
readclient(Chain *c)
{
	char *path;
	uint8_t *p;
	size_t n;

	path = check(rtp_findfile(c->dir, "client.exe"));
	p = rtp_readfile(path, &n);
	if (p == NULL)
		error("%s: %s", path, strerror(errno));
	rtp_hash(&c->nodes[c->start].client, p, n);
	free(p);
	free(path);
	c->verpath = check(rtp_findfile(c->dir, "verinfo"));
	if (access(c->verpath, F_OK) == 0 &&
	    verinfo_read(&c->verinfo, c->verpath) != 0)
		error("%s: %s", c->verpath, c->verinfo.err);
	c->nodes[c->start].pat = &c->verinfo;
}

/*
 * readpatches sees what each patch does to client.exe.
 */
static void
readpatches(Chain *c)
{
	Rtp r;
	const RtpEntry *e;
	Node *n;
	int i, j;

	for (i = 0; i < c->cat.npatches; i++) {
		n = &c->nodes[i];
		n->pat = &c->cat.patches[i].pat;
		if (rtp_open(&r, c->cat.patches[i].path) < 0) {
			n->err = format("%s", r.err);
			continue;
		}
		for (j = 0; j < r.nentries; j++) {
			e = rtp_entry(&r, j);
			if (isclient(e->path)) {
				n->type = e->type;
				n->old = e->old;
				n->new = e->new;
			}
		}
		rtp_close(&r);
	}
}

/*
 * fits reports whether patch i can follow when client.exe is f. That can also
 * be the one that the patch makes, if it was interrupted.
 */
static int
fits(const Chain *c, int i, const RtpFile *f)
{
	const Node *n;

	n = &c->nodes[i];
	return n->err == NULL && (n->type != RTP_UPDATE ||
	    rtp_equal(&n->old, f) || rtp_equal(&n->new, f));
}

static void follow(Chain *c, int from);

/*
 * makes reports whether patch i makes the version to stop at.
 */
static int
makes(const Chain *c, int i)
{
	return c->version != NULL &&
	    strcmp(c->cat.patches[i].version, c->version) == 0;
}

/*
 * visit notes the way to patch i by the patch from, unless one is known, and
 * goes on from there. The search ends at the version to stop at.
 */
static void
visit(Chain *c, int i, int from, int crosses)
{
	Node *n;

	n = &c->nodes[i];
	if (n->steps > 0 || c->to >= 0)
		return;
	if (makes(c, i))
		c->to = i;
	n->steps = c->nodes[from].steps + 1;
	n->from = from;
	n->crosses = crosses;
	n->client = n->type != 0 ? n->new : c->nodes[from].client;
	n->guess = n->err != NULL || (n->type == 0 && c->nodes[from].guess);
	c->found[c->nfound++] = i;
	follow(c, i);
}

/*
 * step visits the patch after the one from in a component. If it does not
 * follow, the line ends there. But the way to a version to stop at is the one
 * that whole trees give, so that search goes on as if it did.
 */
static void
step(Chain *c, int from, const Component *comp)
{
	Node *n;
	int i, last;

	i = catalog_next(&c->cat, comp->name, comp->number);
	if (i < 0 || c->nodes[i].steps > 0 || c->to >= 0)
		return;
	n = &c->nodes[i];
	/* one that cannot be read leaves what the next update starts from */
	last = from;
	while (n->type == RTP_UPDATE && c->nodes[last].guess) {
		c->nodes[last].client = n->old;
		last = c->nodes[last].from;
	}
	if (!fits(c, i, &c->nodes[from].client)) {
		n->stops = 1;
		if (c->version == NULL)
			return;
	}
	visit(c, i, from, 0);
}

/*
 * follow visits the patch after the one from in each of its components.
 */
static void
follow(Chain *c, int from)
{
	const Verinfo *pat;
	int i;

	pat = c->nodes[from].pat;
	for (i = 0; i < pat->ncomps; i++)
		step(c, from, &pat->comps[i]);
}

/*
 * before returns the patch before patch i in its line, or -1.
 */
static int
before(const Chain *c, int i)
{
	const Component *comp;
	int last, next, number;

	comp = &c->nodes[i].pat->comps[0];
	last = -1;
	next = catalog_next(&c->cat, comp->name, -1);
	while ((number = verinfo_get(c->nodes[next].pat, comp->name)) <
	    comp->number) {
		last = next;
		next = catalog_next(&c->cat, comp->name, number);
	}
	return last;
}

/*
 * enter visits patch i, which is in another line than the patch from. If those
 * right before it cannot be read, one of them may be the place to change.
 */
static void
enter(Chain *c, int i, int from)
{
	int last;

	if (c->nodes[i].steps > 0)
		return;
	last = before(c, i);
	while (last >= 0 && c->nodes[last].err != NULL) {
		c->nodes[last].stops = 1;
		if (c->version != NULL)
			i = last;
		last = before(c, last);
	}
	visit(c, i, from, 1);
}

/*
 * cross visits the patches in other lines that make or update the client.exe
 * of the patch from. If the next patch in the line leaves the same one, that is
 * the place to change, so that no patch is left out.
 */
static void
cross(Chain *c, int from)
{
	const Node *n, *to;
	int i, j;

	n = &c->nodes[from];
	for (j = 0; j < n->pat->ncomps; j++) {
		i = catalog_next(&c->cat, n->pat->comps[j].name,
		    n->pat->comps[j].number);
		if (i >= 0 && c->nodes[i].steps > 0 &&
		    rtp_equal(&c->nodes[i].client, &n->client))
			return;
	}
	for (i = 0; i < c->cat.npatches; i++) {
		to = &c->nodes[i];
		if (to->type != RTP_UPDATE || !fits(c, i, &n->client))
			continue;
		for (j = 0; j < n->pat->ncomps; j++) {
			if (verinfo_get(to->pat, n->pat->comps[j].name) >= 0)
				break;
		}
		if (j == n->pat->ncomps)
			enter(c, i, from);
	}
}

/*
 * agrees reports whether client.exe is the one that a component of verinfo
 * tells of: the last patch that changed it made it, or the next one fits. Where
 * no patch can tell, as they leave client.exe alone or the next one cannot be
 * read, any one will do.
 */
static int
agrees(const Chain *c, const Component *comp)
{
	const Node *n;
	const RtpFile *client;
	int fit, i, number;

	i = catalog_next(&c->cat, comp->name, -1);
	if (i < 0)
		return 0;
	client = &c->nodes[c->start].client;
	fit = -1;
	for (; i >= 0; i = catalog_next(&c->cat, comp->name, number)) {
		n = &c->nodes[i];
		number = verinfo_get(n->pat, comp->name);
		if (n->err != NULL && number > comp->number)
			break;
		if (n->type == 0)
			continue;
		if (number > comp->number)
			return fit > 0 || fits(c, i, client);
		fit = rtp_equal(&n->new, client);
	}
	return fit != 0;
}

/*
 * has reports whether patch i gave the client its number in a component of
 * verinfo, by itself or by patpat.def.
 */
static int
has(const Chain *c, int i, const Component *comp)
{
	const Node *n;

	n = &c->nodes[i];
	if (n->err != NULL || (n->type != 0 &&
	    !rtp_equal(&n->new, &c->nodes[c->start].client)))
		return 0;
	return verinfo_get(n->pat, comp->name) == comp->number ||
	    patpat_number(&c->cat.patches[i], comp->name) == comp->number;
}

/*
 * resume visits the last patch that the client has in a component of verinfo,
 * and the one after it.
 */
static void
resume(Chain *c, const Component *comp)
{
	int i;

	for (i = 0; i < c->cat.npatches; i++) {
		if (has(c, i, comp)) {
			c->nodes[i].had = 1;
			visit(c, i, c->start, 0);
		}
	}
	step(c, c->start, comp);
}

/*
 * retrace visits the patches that make the client.exe in dir, or with own
 * only those in the components of verinfo.
 */
static void
retrace(Chain *c, int own)
{
	const Node *n;
	int i;

	for (i = 0; i < c->cat.npatches; i++) {
		n = &c->nodes[i];
		if (n->type != 0 &&
		    rtp_equal(&n->new, &c->nodes[c->start].client) &&
		    (!own ||
		    verinfo_get(&c->verinfo, n->pat->comps[0].name) >= 0))
			visit(c, i, c->start, 0);
	}
}

/*
 * leave removes the components that the patches know from verinfo.
 */
static void
leave(Chain *c)
{
	const char *name;
	int i;

	for (i = c->verinfo.ncomps - 1; i >= 0; i--) {
		name = c->verinfo.comps[i].name;
		if (catalog_next(&c->cat, name, -1) >= 0)
			verinfo_remove(&c->verinfo, name);
	}
}

/*
 * search finds the patches in reach, first those that need the fewest changes
 * of line. The way starts with the patch that the client had last.
 */
static void
search(Chain *c)
{
	const Component *comp;
	int agreed, i;

	agreed = 0;
	for (i = 0; i < c->verinfo.ncomps; i++) {
		comp = &c->verinfo.comps[i];
		if (agrees(c, comp)) {
			agreed = 1;
			resume(c, comp);
		}
	}
	if (!agreed) {
		retrace(c, 1);
		if (c->nfound == 0)
			retrace(c, 0);
		leave(c);
	}
	cross(c, c->start);
	for (i = 0; i < c->nfound; i++)
		cross(c, c->found[i]);
}

/*
 * sort puts the patches in reach in the order of their steps, and keeps the
 * first one for each version.
 */
static void
sort(Chain *c)
{
	const Patch *patches;
	int i, j, n, p;

	patches = c->cat.patches;
	n = 0;
	for (i = 0; i < c->nfound; i++) {
		p = c->found[i];
		for (j = 0; j < n; j++) {
			if (strcmp(patches[c->found[j]].version,
			    patches[p].version) == 0)
				break;
		}
		if (j < n)
			continue;
		for (j = n++; j > 0 && c->nodes[c->found[j - 1]].steps >
		    c->nodes[p].steps; j--)
			c->found[j] = c->found[j - 1];
		c->found[j] = p;
	}
	c->nfound = n;
}

/*
 * list prints the versions in reach.
 */
static void
list(const Chain *c)
{
	const Component *comp;
	const Patch *p;
	int i;

	for (i = 0; i < c->nfound; i++) {
		p = &c->cat.patches[c->found[i]];
		comp = &p->pat.comps[0];
		printf("%-10s %s %d  %s\n", p->version, comp->name,
		    comp->number, p->path);
	}
}

/*
 * passes reports whether patch i is on the way to the version to stop at.
 */
static int
passes(const Chain *c, int i)
{
	int n;

	for (n = c->to; n != c->start && n != i; n = c->nodes[n].from)
		;
	return n == i;
}

/*
 * ends names the patches that do not follow, or only those on the way if there
 * is one to a version to stop at. It returns 1 if there are any.
 */
static int
ends(const Chain *c)
{
	const Node *n;
	int i, status;

	status = 0;
	for (i = 0; i < c->cat.npatches; i++) {
		n = &c->nodes[i];
		if (!n->stops || (c->to >= 0 && !passes(c, i)))
			continue;
		warn("%s: %s", c->cat.patches[i].path, n->err != NULL ?
		    n->err : "it starts from another client.exe");
		status = 1;
	}
	return status;
}

/*
 * refuse tells why no way leads to the version to stop at, and exits. If
 * several lines have it, one of the client's own comes first.
 */
static void
refuse(Chain *c)
{
	const char *name;
	int i, to;

	to = -1;
	for (i = 0; i < c->cat.npatches; i++) {
		name = c->nodes[i].pat->comps[0].name;
		if (makes(c, i) &&
		    (to < 0 || verinfo_get(&c->verinfo, name) >= 0))
			to = i;
	}
	if (to < 0)
		error("%s: no patch makes this version", c->version);
	c->nodes[to].stops = 1;
	ends(c);
	exit(1);
}

/*
 * getfile returns the file for a path in a patch. No patch changes a file that
 * patpat.def has put in its place, so such moves are left out of the list.
 */
static File *
getfile(Chain *c, const char *path)
{
	File *f;
	int i;

	for (i = 0; i < c->nfiles; i++) {
		if (strcasecmp(c->files[i].name, path) == 0)
			return &c->files[i];
	}
	c->files = check(realloc(c->files,
	    ((size_t)c->nfiles + 1) * sizeof *f));
	f = &c->files[c->nfiles++];
	f->path = check(rtp_findfile(c->dir, path));
	f->name = format("%s", f->path + strlen(c->dir) + 1);
	f->err = NULL;
	return f;
}

/*
 * report names the files that are not what the last patch wants them to be,
 * and returns 1 if there are any.
 */
static int
report(const Chain *c)
{
	int i, status;

	status = 0;
	for (i = 0; i < c->nfiles; i++) {
		if (c->files[i].err != NULL) {
			warn("%s: %s", c->files[i].path, c->files[i].err);
			status = 1;
		}
	}
	return status;
}

/*
 * stop ends a walk that cannot go on with a file.
 */
static void
stop(const Chain *c, const char *path, const char *err)
{
	report(c);
	error("%s: %s", path, err);
}

/*
 * apply applies an entry of a patch.
 */
static void
apply(Chain *c, const Patch *p, Rtp *r, const RtpEntry *e)
{
	File *f;
	char *to;
	int status;

	f = getfile(c, e->path);
	if (c->outdir == NULL)
		to = format("%s", f->path);
	else if (c->clients)
		to = format("%s/client_%s.exe", c->outdir, p->version);
	else
		to = format("%s/%s/%s", c->outdir, p->version, f->name);
	status = rtp_apply(r, e, f->path, to, 1);
	if (c->verbose)
		rtp_report(e, status);
	if (status < 0)
		stop(c, r->errpath != NULL ? r->errpath : p->path, r->err);
	f->err = r->err;
	if (status == RTP_APPLY ||
	    (status == RTP_CURRENT && e->type != RTP_DELETE)) {
		free(f->path);
		f->path = to;
	} else
		free(to);
}

/*
 * walk applies the patches on the way to one, and does what they leave to the
 * client. It saves verinfo after each, so that an interrupted walk can go on.
 * In dir itself it leaves out the patch that the client has.
 */
static void
walk(Chain *c, int to)
{
	Rtp r;
	const Patch *p;
	const RtpEntry *e;
	char *dir, *path;
	int i;

	if (to == c->start || (c->outdir == NULL && c->nodes[to].had))
		return;
	walk(c, c->nodes[to].from);
	p = &c->cat.patches[to];
	if (rtp_open(&r, p->path) < 0)
		stop(c, p->path, r.err);
	if (c->verbose)
		printf("%s\n", p->path);
	for (i = 0; i < r.nentries; i++) {
		e = patpat_entry(&r, i);
		if (!c->clients || isclient(e->path))
			apply(c, p, &r, e);
	}
	rtp_close(&r);
	if (c->clients)
		return;
	if (c->nodes[to].crosses)
		leave(c);
	for (i = 0; i < p->pat.ncomps; i++) {
		if (verinfo_set(&c->verinfo, p->pat.comps[i].name,
		    p->pat.comps[i].number) != 0)
			check(NULL);
	}
	dir = c->outdir == NULL ? format("%s", c->dir) :
	    format("%s/%s", c->outdir, p->version);
	path = format("%s%s", dir, c->verpath + strlen(c->dir));
	if (verinfo_write(&c->verinfo, path) != 0)
		stop(c, path, strerror(errno));
	patpat_finish(&c->verinfo, path, dir, c->verbose);
	free(dir);
	free(path);
}

/*
 * target returns the patch to go to: the one that makes the version to stop at,
 * or without a version the last one in reach. If there is none, or if the way
 * to it is cut, it says why and exits.
 */
static int
target(Chain *c)
{
	if (c->version != NULL) {
		if (c->to < 0)
			refuse(c);
		if (ends(c))
			exit(1);
		return c->to;
	}
	if (c->nfound == 0) {
		if (!ends(c))
			warn("%s: no patch starts from its client.exe", c->dir);
		exit(1);
	}
	sort(c);
	return c->found[c->nfound - 1];
}

int
main(int argc, char *argv[])
{
	Chain c;
	size_t n;
	int i, opt, status, to;

	memset(&c, 0, sizeof c);
	c.to = -1;
	while ((opt = getopt(argc, argv, "c:hs:vV:")) != -1) {
		switch (opt) {
		case 'c':
		case 's':
			if (c.outdir != NULL)
				usage(stderr, 2);
			c.clients = opt == 'c';
			c.outdir = optarg;
			break;
		case 'h':
			usage(stdout, 0);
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
	if (argc - optind < 2 ||
	    (c.verbose && c.version == NULL && c.outdir == NULL))
		usage(stderr, 2);
	c.dir = argv[optind];
	for (i = optind + 1; i < argc; i++) {
		if (catalog_add(&c.cat, argv[i]) < 0)
			error("%s", c.cat.err);
	}
	n = (size_t)c.cat.npatches;
	c.start = c.cat.npatches;
	c.nodes = check(calloc(n + 1, sizeof *c.nodes));
	c.found = check(calloc(n + 1, sizeof *c.found));
	if (c.version != NULL && c.outdir == NULL)
		lockdir(c.dir);
	readclient(&c);
	readpatches(&c);
	search(&c);
	to = target(&c);

	status = 0;
	if (c.version == NULL && c.outdir == NULL)
		list(&c);
	else {
		if (c.outdir == NULL)
			patpat_finish(&c.verinfo, c.verpath, c.dir, c.verbose);
		walk(&c, to);
		status = report(&c);
	}
	if (ends(&c))
		status = 1;
	catalog_free(&c.cat);
	if (fflush(stdout) != 0 || ferror(stdout))
		error("standard output: %s", strerror(errno));
	exit(status);
}
