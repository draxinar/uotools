/*
 * proto.h: what a patch server and its clients tell each other.
 *
 * This is the protocol of uopatch.exe, the updater of The Second Age. It has
 * numbers of four bytes, the high one first, and strings, which are a number
 * and that many bytes. The client opens with the number 21, and the server
 * answers with one of
 *
 *	1 1 1               go on
 *	1 1 2 text          show the text and go on
 *	1 1 3 text          show the text, and that is all
 *	1 1 0               there is an error
 *	1 0 address port    go to this server
 *
 * Then the client asks for one thing after the other:
 *
 *	1 component number  the files that come after this patch: a name and a
 *	                    size for each, and an empty name at the end
 *	2 name offset       a file, from an offset on: its name, its size, and
 *	                    strings with the data, the last one empty. The name
 *	                    is empty if the server does not give the file.
 *	3                   nothing, it is only busy
 *	0                   to end
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

enum {
	HELLO = 21,

	/* what the client asks for */
	END = 0,
	LIST = 1,
	GET = 2,
	BUSY = 3
};

/*
 * The size of a buffer for a name.
 */
enum { NAMESIZE = 256 };

/*
 * A connection. The functions that use it exit when it fails.
 */
typedef struct Conn Conn;
struct Conn {
	const char *peer; /* its other end, for messages */
	FILE *in;
	size_t nout;      /* how many bytes at out are still to send */
	unsigned char out[BUFSIZ];
};

void conn_open(Conn *c, int fd, const char *peer);
void conn_close(Conn *c);
void conn_read(Conn *c, void *p, size_t n);
uint32_t conn_getnum(Conn *c);
void conn_getname(Conn *c, char *name);
void conn_write(Conn *c, const void *p, size_t n);
void conn_putnum(Conn *c, uint32_t n);
void conn_putstring(Conn *c, const char *s);

int isport(const char *s);
