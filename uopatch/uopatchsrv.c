/*
 * uopatchsrv.c: give clients their patches, as the server of Origin did.
 */

#define _POSIX_C_SOURCE 200809L

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <netdb.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "catalog.h"
#include "rtp.h"

#include "patpat.h"
#include "proto.h"
#include "util.h"

const char progname[] = "uopatchsrv";

/*
 * How many clients there can be at a time.
 */
enum { MAXCLIENTS = 128 };

/*
 * How many files a client learns of before it gets them. The original has
 * room for 512, and stops in the middle of a list that fills it.
 */
enum { MAXFILES = 510 };

/*
 * What the server gives to its clients.
 */
typedef struct Server Server;
struct Server {
	Catalog cat;
	const char *text; /* to show to the clients, or NULL */
	int closed;       /* 1 if there are no patches */
	uint32_t address; /* of the server to go to, or 0 */
	uint32_t port;    /* of that server */
	int verbose;
};

/*
 * usage prints how to run the program to f, and exits.
 */
static void
usage(FILE *f, int status)
{
	fprintf(f, "usage: uopatchsrv [-v] [-m text] [-p port] tree ...\n"
	    "       uopatchsrv [-v] [-p port] -D text\n"
	    "       uopatchsrv [-v] [-p port] -r host:port\n");
	exit(status);
}

/*
 * filename returns the last part of a path.
 */
static const char *
filename(const char *path)
{
	const char *s;

	s = strrchr(path, '/');
	return s != NULL ? s + 1 : path;
}

/*
 * lookup returns the path of the file called name, or NULL.
 */
static const char *
lookup(const Server *s, const char *name)
{
	const Patch *p;
	int i;

	for (i = 0; i < s->cat.npatches; i++) {
		p = &s->cat.patches[i];
		if (strcmp(filename(p->path), name) == 0)
			return p->path;
		if (strcmp(filename(p->patpath), name) == 0)
			return p->patpath;
	}
	return NULL;
}

/*
 * readtree adds the patches in dir. Clients ask for a file by its name, so
 * two files cannot have the same one.
 */
static void
readtree(Server *s, const char *dir)
{
	const Patch *p;
	int i;

	if (catalog_add(&s->cat, dir) < 0)
		error("%s", s->cat.err);
	for (i = 0; i < s->cat.npatches; i++) {
		p = &s->cat.patches[i];
		if (lookup(s, filename(p->path)) != p->path)
			error("%s: another tree has this name too", p->path);
	}
}

/*
 * divert makes the clients go to another server, host:port.
 */
static void
divert(Server *s, const char *to)
{
	struct addrinfo hint, *list;
	char *host;
	const char *port;
	int err;

	port = strrchr(to, ':');
	if (port == NULL || !isport(port + 1))
		usage(stderr, 2);
	host = format("%.*s", (int)(port - to), to);
	memset(&hint, 0, sizeof hint);
	hint.ai_family = AF_INET;
	hint.ai_socktype = SOCK_STREAM;
	err = getaddrinfo(host, NULL, &hint, &list);
	if (err != 0)
		error("%s: %s", host, gai_strerror(err));
	s->address = ntohl(
	    ((struct sockaddr_in *)(void *)list->ai_addr)->sin_addr.s_addr);
	s->port = (uint32_t)strtol(port + 1, NULL, 10);
	freeaddrinfo(list);
	free(host);
}

/*
 * greet answers the hello of a client. It returns 1 if the client can ask for
 * patches.
 */
static int
greet(const Server *s, Conn *c)
{
	if (conn_getnum(c) != HELLO)
		error("%s: this is no client", c->peer);
	conn_putnum(c, 1);
	if (s->address != 0) {
		conn_putnum(c, 0);
		conn_putnum(c, s->address);
		conn_putnum(c, s->port);
		return 0;
	}
	conn_putnum(c, 1);
	if (s->text == NULL)
		conn_putnum(c, 1);
	else {
		conn_putnum(c, s->closed ? 3 : 2);
		conn_putstring(c, s->text);
	}
	return !s->closed;
}

/*
 * waits reports whether a client whose last patch in a component has a number
 * must start before it gets the next one. That gives it a higher number.
 */
static int
waits(const Server *s, const char *name, int number)
{
	const Patch *p;
	int i;

	for (i = 0; i < s->cat.npatches; i++) {
		p = &s->cat.patches[i];
		if (verinfo_get(&p->pat, name) == number &&
		    access(p->path, R_OK) == 0 &&
		    patpat_number(p, name) > number)
			return 1;
	}
	return 0;
}

/*
 * list sends the names of the files that follow a patch of a component, at
 * most room of them, and returns how many more fit. It ends before a patch
 * that is missing, since the later ones need that, and where the client has
 * to start.
 */
static int
list(const Server *s, Conn *c, const char *name, uint32_t number, int room)
{
	const Patch *p;
	struct stat pat, rtp;
	int i, last, next;

	last = number < INT_MAX ? (int)number : INT_MAX;
	while (room >= 2 && (i = catalog_next(&s->cat, name, last)) >= 0) {
		p = &s->cat.patches[i];
		next = verinfo_get(&p->pat, name);
		if ((next > last + 1 && waits(s, name, last)) ||
		    stat(p->path, &rtp) != 0 || stat(p->patpath, &pat) != 0)
			break;
		conn_putstring(c, filename(p->path));
		conn_putnum(c, (uint32_t)rtp.st_size);
		conn_putstring(c, filename(p->patpath));
		conn_putnum(c, (uint32_t)pat.st_size);
		last = next;
		room -= 2;
	}
	conn_putstring(c, "");
	return room;
}

/*
 * give sends a file from an offset on, if the server has it.
 */
static void
give(const Server *s, Conn *c, const char *name, uint32_t offset)
{
	char buf[BUFSIZ];
	const char *path;
	struct stat st;
	ssize_t n;
	int fd;

	path = lookup(s, name);
	fd = path != NULL ? open(path, O_RDONLY) : -1;
	if (fd < 0) {
		if (path != NULL)
			warn("%s: %s", path, strerror(errno));
		conn_putstring(c, "");
		return;
	}
	if (fstat(fd, &st) != 0)
		error("%s: %s", path, strerror(errno));
	if (offset > (uint32_t)st.st_size)
		offset = (uint32_t)st.st_size;
	if (lseek(fd, (off_t)offset, SEEK_SET) < 0)
		error("%s: %s", path, strerror(errno));
	conn_putstring(c, name);
	conn_putnum(c, (uint32_t)st.st_size);
	while ((n = read(fd, buf, sizeof buf)) > 0) {
		conn_putnum(c, (uint32_t)n);
		conn_write(c, buf, (size_t)n);
	}
	if (n < 0)
		error("%s: %s", path, strerror(errno));
	conn_putstring(c, "");
	close(fd);
}

/*
 * serve does what a client asks for, until the client ends.
 */
static void
serve(const Server *s, Conn *c)
{
	char first[NAMESIZE], name[NAMESIZE];
	uint32_t n, request;
	int room;

	if (!greet(s, c))
		return;
	first[0] = '\0';
	room = 0;
	while ((request = conn_getnum(c)) != END) {
		if (request == BUSY)
			continue;
		if (request != LIST && request != GET)
			error("%s: request %lu is unknown", c->peer,
			    (unsigned long)request);
		conn_getname(c, name);
		n = conn_getnum(c);
		if (s->verbose)
			warn("%s: %s %s %lu", c->peer,
			    request == LIST ? "after" : "get", name,
			    (unsigned long)n);
		if (request == GET) {
			give(s, c, name, n);
			continue;
		}
		/* a client asks for its first component again in each round */
		if (first[0] == '\0')
			snprintf(first, sizeof first, "%s", name);
		if (strcmp(name, first) == 0)
			room = MAXFILES;
		room = list(s, c, name, n, room);
	}
}

/*
 * announce returns a socket that takes connections on a port.
 */
static int
announce(const char *port)
{
	struct sockaddr_in a;
	int fd, on;

	fd = socket(AF_INET, SOCK_STREAM, 0);
	on = 1;
	memset(&a, 0, sizeof a);
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = htonl(INADDR_ANY);
	a.sin_port = htons((uint16_t)strtol(port, NULL, 10));
	if (fd < 0 ||
	    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on) != 0 ||
	    bind(fd, (struct sockaddr *)&a, sizeof a) != 0 ||
	    listen(fd, SOMAXCONN) != 0)
		error("port %s: %s", port, strerror(errno));
	return fd;
}

/*
 * serveall gives every client a process of its own, MAXCLIENTS at a time.
 */
static void
serveall(const Server *s, int listener)
{
	struct sockaddr_in a;
	Conn c;
	socklen_t len;
	pid_t pid;
	int fd, n;

	n = 0;
	for (;;) {
		while (n > 0 &&
		    waitpid(-1, NULL, n < MAXCLIENTS ? WNOHANG : 0) > 0)
			n--;
		len = sizeof a;
		fd = accept(listener, (struct sockaddr *)&a, &len);
		if (fd < 0) {
			warn("accept: %s", strerror(errno));
			sleep(1);
			continue;
		}
		pid = fork();
		if (pid == 0) {
			close(listener);
			conn_open(&c, fd, inet_ntoa(a.sin_addr));
			serve(s, &c);
			conn_close(&c);
			exit(0);
		}
		if (pid < 0)
			warn("fork: %s", strerror(errno));
		else
			n++;
		close(fd);
	}
}

int
main(int argc, char *argv[])
{
	Server s;
	struct sockaddr_in a;
	const char *port;
	socklen_t len;
	int i, listener, opt;

	/* the clients' processes share a log, which gets whole lines */
	setvbuf(stderr, NULL, _IOLBF, BUFSIZ);
	/* serveall counts them, so it must hear of their end */
	signal(SIGCHLD, SIG_DFL);
	memset(&s, 0, sizeof s);
	port = "8888";
	while ((opt = getopt(argc, argv, "D:hm:p:r:v")) != -1) {
		switch (opt) {
		case 'D':
		case 'm':
			if (s.text != NULL)
				usage(stderr, 2);
			s.closed = opt == 'D';
			s.text = optarg;
			break;
		case 'h':
			usage(stdout, 0);
			break;
		case 'p':
			if (!isport(optarg))
				usage(stderr, 2);
			port = optarg;
			break;
		case 'r':
			divert(&s, optarg);
			break;
		case 'v':
			s.verbose = 1;
			break;
		default:
			usage(stderr, 2);
			break;
		}
	}
	if (s.address != 0 && s.text != NULL)
		usage(stderr, 2);
	if ((argc > optind) == (s.closed || s.address != 0))
		usage(stderr, 2);

	for (i = optind; i < argc; i++)
		readtree(&s, argv[i]);
	for (i = 0; i < s.cat.npatches; i++) {
		if (access(s.cat.patches[i].path, R_OK) != 0)
			warn("%s: %s", s.cat.patches[i].path, strerror(errno));
	}
	listener = announce(port);
	len = sizeof a;
	if (s.verbose &&
	    getsockname(listener, (struct sockaddr *)&a, &len) == 0)
		warn("port %d", ntohs(a.sin_port));

	serveall(&s, listener);
}
