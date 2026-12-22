/*
 * pack.h: the parts of rtp.c, huff.c and diff.c that the others use.
 */

/*
 * Bytes to read. A read past the end returns zero and sets bad.
 */
typedef struct Reader Reader;
struct Reader {
	const uint8_t *p;
	size_t n;
	int bad;
};

const uint8_t *rtp_getbytes(Reader *r, size_t n);
uint32_t rtp_getint(Reader *r, int n);
uint32_t rtp_getvar(Reader *r);

int rtp_unpack(const uint8_t *p, size_t n, uint8_t *out, size_t nout);
int rtp_undiff(const uint8_t *p, size_t n, const uint8_t *old, size_t nold,
    uint8_t *new, size_t nnew);
