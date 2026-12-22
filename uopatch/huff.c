/*
 * huff.c: unpack the data of a patch.
 *
 * Packed data is a series of literal bytes and of copies from the last 8 KB,
 * in Huffman codes. The codes change with the data. Both sides count the
 * symbols, and give shorter codes to those that come up more often.
 */

#include <string.h>

#include "rtp.h"
#include "pack.h"

enum {
	MAXLEN = 16,     /* of a code */
	MAXSYM = 256 + 2 /* the bytes, the escape and a filler */
};

/*
 * Bits to read, the high ones of a byte first.
 */
typedef struct Bits Bits;
struct Bits {
	Reader in;
	int byte;
	int nbit; /* that are left in byte */
};

/*
 * A Huffman code. The symbols seen so far are in sym, the frequent ones
 * first. The first count[1] of them have codes of 1 bit, the next count[2]
 * codes of 2 bits, and so on. The codes of i bits are for the symbols from
 * sym[first[i]] on, and count up from base[i]. A value below base[i] starts
 * a longer code.
 *
 * The escape comes before a symbol that has no code yet. The filler takes
 * the second code of 1 bit until there are two symbols.
 *
 * Every period symbols the codes are made anew, and every halveperiod
 * times that, the frequencies are halved. wait and halvewait count down.
 */
typedef struct Code Code;
struct Code {
	int bits;   /* of a symbol that follows the escape */
	int maxlen; /* of a code */
	int len;    /* of the longest code */
	int escape;
	int nsym;
	int sym[MAXSYM];
	int count[MAXLEN + 1];
	int first[MAXLEN + 1];
	int base[MAXLEN + 1];

	/* the original counts in 16 bits */
	uint16_t freq[MAXSYM];
	uint16_t wait;
	uint16_t period;
	uint16_t startperiod;
	uint16_t halvewait;
	uint16_t halveperiod;
	uint16_t starthalveperiod;
};

/*
 * getbits reads n bits.
 *
 * patchw32 0x1000f2f0
 */
static int
getbits(Bits *b, int n)
{
	int v;

	for (v = 0; n > 0; n--) {
		if (b->nbit == 0) {
			b->byte = (int)rtp_getint(&b->in, 1);
			b->nbit = 8;
		}
		b->nbit--;
		v = v << 1 | (b->byte >> b->nbit & 1);
	}
	return v;
}

/*
 * setcodes works first and base out from count.
 *
 * patchw32 0x1000f570
 */
static void
setcodes(Code *c)
{
	int i, base, first;

	base = 1;
	first = 0;
	for (i = 1; i <= c->maxlen; i++) {
		base = 2 * base - c->count[i];
		c->base[i] = base;
		c->first[i] = first;
		first += c->count[i];
	}
}

/*
 * initcode makes a code for symbols of the given bits, which has the escape
 * and the filler.
 *
 * patchw32 0x1000f500, 0x1000faa0
 */
static void
initcode(Code *c, int bits, int maxlen, int period, int halveperiod)
{
	memset(c, 0, sizeof *c);
	c->bits = bits;
	c->maxlen = maxlen;
	c->len = 1;
	c->escape = 1 << bits;
	c->nsym = 1;
	c->sym[0] = c->escape;
	c->sym[1] = c->escape + 1;
	c->count[1] = 2;
	c->wait = c->period = c->startperiod = (uint16_t)period;
	c->halvewait = c->halveperiod = (uint16_t)halveperiod;
	c->starthalveperiod = (uint16_t)halveperiod;
	setcodes(c);
}

/*
 * addsymbol gives a code to the symbol s. The symbol with the longest code
 * gets one more bit, and s the other code of that length.
 *
 * patchw32 0x1000f9b0
 */
static void
addsymbol(Code *c, int s)
{
	int i;

	c->freq[s] = 1;
	c->sym[c->nsym++] = s;
	if (c->nsym == 2)
		return;
	if (c->len < c->maxlen)
		i = c->len++;
	else {
		i = c->len - 1;
		while (c->count[i] == 0)
			i--;
	}
	c->count[i]--;
	c->count[i + 1] += 2;
	setcodes(c);
}

/*
 * sortsymbols puts the symbols in order of the highest bit of their
 * frequency, which is all the order that the codes need.
 */
static void
sortsymbols(Code *c, int max)
{
	int i, j, m, s;

	for (m = 0x8000; m > max; m >>= 1)
		;
	do {
		i = 0;
		for (j = 0; j < c->nsym; j++) {
			if (c->freq[c->sym[j]] >= m) {
				s = c->sym[i];
				c->sym[i++] = c->sym[j];
				c->sym[j] = s;
			}
		}
	} while ((m >>= 1) > 1);
}

/*
 * freqof returns the frequency of the symbol sym[i].
 */
static int
freqof(const Code *c, int i)
{
	return c->freq[c->sym[i]];
}

/*
 * spread takes a bit from the first symbol of length i and gives one to the
 * last two of that length, if those come up no more often together. It
 * returns 0 if it leaves the codes alone.
 */
static int
spread(Code *c, int i)
{
	int first, last;

	first = c->first[i];
	last = first + c->count[i] - 1;
	if (c->count[i] <= 2 || i == c->maxlen ||
	    freqof(c, last) + freqof(c, last - 1) > freqof(c, first))
		return 0;
	c->count[i - 1]++;
	c->count[i] -= 3;
	c->count[i + 1] += 2;
	if (i == c->len)
		c->len++;
	return 1;
}

/*
 * sink gives a bit to the last symbol of length i. That lets the first two
 * symbols of a length j, and the first of each length between, lose one. It
 * returns 0 if no j makes the data shorter that way.
 */
static int
sink(Code *c, int i)
{
	int j, cost;

	cost = freqof(c, c->first[i] + c->count[i] - 1);
	for (j = i + 2; j <= c->len; j++) {
		cost -= freqof(c, c->first[j]);
		if (c->count[j] > 1 && freqof(c, c->first[j] + 1) > cost) {
			c->count[i]--;
			c->count[i + 1] += 2;
			c->count[j - 1]++;
			c->count[j] -= 2;
			if (c->count[c->len] == 0)
				c->len--;
			return 1;
		}
	}
	return 0;
}

/*
 * rebuild fits the codes to the frequencies. It then waits longer for the
 * next time if few codes changed, and as long as at the start if many did.
 *
 * patchw32 0x1000f620
 */
static void
rebuild(Code *c)
{
	int i, s, max, changes;

	c->halvewait--;
	max = 0;
	for (i = 0; i < c->nsym; i++) {
		s = c->sym[i];
		if (c->halvewait == 0)
			c->freq[s] /= 2;
		if (c->freq[s] > max)
			max = c->freq[s];
	}
	sortsymbols(c, max);

	changes = 0;
	i = 1;
	while (i <= c->len) {
		if (c->count[i] > 0 && (spread(c, i) || sink(c, i))) {
			setcodes(c);
			changes++;
			i = 1;
		} else
			i++;
	}

	if (changes >= 16) {
		c->period = c->startperiod;
		c->halveperiod = c->starthalveperiod;
	} else if (changes < 8 && c->halveperiod != 1) {
		c->period *= 2;
		c->halveperiod /= 2;
		c->halvewait /= 2;
	}
	c->wait = c->period;
	if (c->halvewait == 0)
		c->halvewait = c->halveperiod;
}

/*
 * getsymbol reads a symbol.
 *
 * patchw32 0x1000e800, 0x1000fa70
 */
static int
getsymbol(Bits *b, Code *c)
{
	int i, s, v;

	v = getbits(b, 1);
	for (i = 1; v < c->base[i]; i++)
		v = v << 1 | getbits(b, 1);
	s = c->sym[c->first[i] + v - c->base[i]];
	c->freq[s]++;
	c->wait--;
	if (c->wait == 0)
		rebuild(c);
	if (s == c->escape) {
		s = getbits(b, c->bits);
		/* Custom: the original writes past its table */
		if (c->nsym > c->escape)
			b->in.bad = 1;
		else
			addsymbol(c, s);
	}
	return s;
}

/*
 * rtp_unpack unpacks the n bytes at p, which make the nout bytes at out. It
 * returns -1 if they are damaged.
 *
 * patchw32 0x1000ef40, 0x1000e6e0, 0x1000e9f0
 */
int
rtp_unpack(const uint8_t *p, size_t n, uint8_t *out, size_t nout)
{
	Code literal, distance, length;
	Bits b;
	size_t i;
	int d, k, lowbits, period, halveperiod, raw;

	memset(&b, 0, sizeof b);
	b.in.p = p;
	b.in.n = n;
	if (getbits(&b, 16) != 0xb59c)
		return -1;
	raw = getbits(&b, 8);
	getbits(&b, 8);
	period = getbits(&b, 12);
	halveperiod = getbits(&b, 12);
	lowbits = getbits(&b, 4) == 8 ? 7 : 6;
	initcode(&literal, 8, 16, period, halveperiod);
	initcode(&distance, 6, 12, period, halveperiod);
	initcode(&length, 6, 12, period, halveperiod);

	i = 0;
	while (!b.in.bad) {
		if (getbits(&b, 1) == 0) {
			if (i == nout)
				return -1;
			out[i++] = (uint8_t)(raw != 0 ? getbits(&b, 8) :
			    getsymbol(&b, &literal));
			continue;
		}
		d = getbits(&b, lowbits);
		d |= getsymbol(&b, &distance) << lowbits;
		if (d == 0)
			return b.in.bad || i != nout ? -1 : 0;
		k = getsymbol(&b, &length);
		/* the original cannot copy bytes that the same copy writes */
		if (k > d + 1 || (size_t)k > nout - i)
			return -1;
		/* there are zeros before the start */
		for (; k > 0; k--, i++)
			out[i] = i > (size_t)d ? out[i - (size_t)d - 1] : 0;
	}
	return -1;
}
