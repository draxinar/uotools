/*
 * proto.c: read and write what proto.h describes.
 */

#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "rtp.h"

#include "proto.h"
#include "util.h"

/*
 * How long to wait for the other end, in seconds. The client of 1998 shows
 * each name of a list before it asks for a file, which can take minutes.
 */
enum { PATIENCE = 600 };

/*
 * fail tells why a connection failed, by errno or 0 at its end, and exits.
 */
static void
fail(const Conn *c, int err)
{
	if (err == 0 || err == EPIPE || err == ECONNRESET)
		error("%s: the connection was closed", c->peer);
	if (err == EAGAIN)
		error("%s: no answer for %d seconds", c->peer, PATIENCE);
	error("%s: %s", c->peer, strerror(err));
}

/*
 * conn_open makes a connection of a socket.
 *
 * uopatch.exe 0x403fd1
 */
void
conn_open(Conn *c, int fd, const char *peer)
{
	struct timeval tv;

	signal(SIGPIPE, SIG_IGN);
	tv.tv_sec = PATIENCE;
	tv.tv_usec = 0;
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
	c->peer = peer;
	c->in = check(fdopen(fd, "r"));
	c->nout = 0;
}

/*
 * flush sends what is left to send. It returns -1 if it cannot.
 *
 * A socket with a time limit returns EINTR to a process that goes on after a
 * stop, see signal(7). A stream would then lose what is left.
 */
static int
flush(Conn *c)
{
	const unsigned char *p;
	ssize_t n;

	for (p = c->out; c->nout > 0; p += n, c->nout -= (size_t)n) {
		n = write(fileno(c->in), p, c->nout);
		if (n < 0 && errno != EINTR)
			return -1;
		if (n < 0)
			n = 0;
	}
	return 0;
}

/*
 * conn_close sends what is left to send, if it can, and closes a connection.
 */
void
conn_close(Conn *c)
{
	flush(c);
	fclose(c->in);
}

/*
 * conn_read reads n bytes, after it has sent all that was written.
 *
 * uopatch.exe 0x401969
 */
void
conn_read(Conn *c, void *p, size_t n)
{
	unsigned char *q;
	size_t got;

	if (flush(c) != 0)
		fail(c, errno);
	for (q = p; (got = fread(q, 1, n, c->in)) < n; q += got, n -= got) {
		if (!ferror(c->in))
			fail(c, 0);
		if (errno != EINTR)
			fail(c, errno);
		clearerr(c->in);
	}
}

/*
 * conn_getnum reads a number.
 */
uint32_t
conn_getnum(Conn *c)
{
	unsigned char b[4];

	conn_read(c, b, sizeof b);
	return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 |
	    (uint32_t)b[2] << 8 | b[3];
}

/*
 * conn_getname reads a string without control characters into name, which has
 * NAMESIZE bytes.
 */
void
conn_getname(Conn *c, char *name)
{
	uint32_t i, n;

	n = conn_getnum(c);
	if (n >= NAMESIZE)
		error("%s: a name has %lu bytes", c->peer, (unsigned long)n);
	conn_read(c, name, n);
	name[n] = '\0';
	for (i = 0; i < n; i++) {
		if (rtp_iscontrol(name + i))
			error("%s: a name has a control character", c->peer);
	}
}

/*
 * conn_write writes n bytes.
 *
 * uopatch.exe 0x4019c2
 */
void
conn_write(Conn *c, const void *p, size_t n)
{
	const unsigned char *q;

	for (q = p; n > 0; n--) {
		if (c->nout == sizeof c->out && flush(c) != 0)
			fail(c, errno);
		c->out[c->nout++] = *q++;
	}
}

/*
 * conn_putnum writes a number.
 *
 * uopatch.exe 0x403e32
 */
void
conn_putnum(Conn *c, uint32_t n)
{
	unsigned char b[4];

	b[0] = (unsigned char)(n >> 24);
	b[1] = (unsigned char)(n >> 16);
	b[2] = (unsigned char)(n >> 8);
	b[3] = (unsigned char)n;
	conn_write(c, b, sizeof b);
}

/*
 * conn_putstring writes a string.
 */
void
conn_putstring(Conn *c, const char *s)
{
	size_t n;

	n = strlen(s);
	conn_putnum(c, (uint32_t)n);
	conn_write(c, s, n);
}

/*
 * isport reports whether s is the number of a port.
 */
int
isport(const char *s)
{
	return *s != '\0' && s[strspn(s, "0123456789")] == '\0' &&
	    strtol(s, NULL, 10) <= 65535;
}
