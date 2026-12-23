/*
 * mapimg.c: draw a map from above.
 *
 * The picture is made of rows of tiles. In each row the ground comes first,
 * then the items that are part of the map, the marks of resources and of
 * objects, and the regions.
 */

#define _POSIX_C_SOURCE 200809L

#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "../lib/ground.h"
#include "../lib/itemres.h"
#include "../lib/lines.h"
#include "../lib/map.h"
#include "../lib/region.h"
#include "../lib/save.h"
#include "../lib/statics.h"
#include "../lib/tiledata.h"
#include "../lib/util.h"

/*
 * Colors have a byte each for red, green and blue.
 */
enum { BLACK = 0, RED = 0xFF0000, WHITE = 0xFFFFFF };

/*
 * How many pixels names on the same row are apart, at least.
 */
enum { GAP = 6 };

/*
 * The colors of objects by their kinds.
 */
static const uint32_t kindcolor[] = {
	['B'] = 0xFF00FF,
	['C'] = 0xFFA500,
	['D'] = 0xFFFF00,
	['E'] = 0x00FF00,
	['G'] = 0xFFFFFF,
	['M'] = 0xFF8000,
	['N'] = 0x00FFFF,
	['P'] = 0xFF0000,
	['S'] = 0x0080FF,
	['W'] = 0xC000FF,
	['X'] = 0xFF8080,
	['Z'] = 0x80FF00
};

/*
 * The maps there are. The number of its blocks tells one from the others.
 */
static const Area maps[] = {
	{ 0, 0, 6144, 4096 },
	{ 0, 0, 7168, 4096 }, /* from client 5.0.0a on */
	{ 3328, 2304, 512, 768 } /* of the demo */
};

/*
 * The types of ground that yield resources, and the type of item that has the
 * resources of each. Where two rows have a type, the later one counts.
 *
 * ouo d60481a8 resbank.c IsAnimalBody, 0x004B07CB
 * ouo d60481a8 resbank.c GetBodyType, 0x004B0971
 * ouo d60481a8 terrain.c IsWaterTile, 0x0046A66F
 */
static const struct {
	int first;
	int last;
	int item;
} yields[] = {
	{ 0x0245, 0x026D, 0x1964 }, /* cave */
	{ 0x00C4, 0x00C7, 0x1965 }, /* forest */
	{ 0x0003, 0x0006, 0x1966 }, /* grass */
	{ 0x00AC, 0x00AF, 0x1967 }, /* jungle */
	{ 0x00E4, 0x00E7, 0x1968 }, /* rock */
	{ 0x00F4, 0x00F7, 0x1968 },
	{ 0x0104, 0x0107, 0x1968 },
	{ 0x0122, 0x0125, 0x1968 },
	{ 0x01D3, 0x01DA, 0x1968 },
	{ 0x021F, 0x0230, 0x1968 },
	{ 0x0235, 0x0238, 0x1968 },
	{ 0x025A, 0x0261, 0x1968 },
	{ 0x0266, 0x026D, 0x1968 },
	{ 0x02BC, 0x02CB, 0x1968 },
	{ 0x06DA, 0x06DD, 0x1968 },
	{ 0x06EB, 0x06FE, 0x1968 },
	{ 0x070D, 0x0714, 0x1968 },
	{ 0x071D, 0x0720, 0x1968 },
	{ 0x072B, 0x0732, 0x1968 },
	{ 0x073B, 0x073E, 0x1968 },
	{ 0x0749, 0x0750, 0x1968 },
	{ 0x0759, 0x075C, 0x1968 },
	{ 0x07C1, 0x07C8, 0x1968 },
	{ 0x07D1, 0x07D4, 0x1968 },
	{ 0x0016, 0x0019, 0x1969 }, /* sand */
	{ 0x011A, 0x011D, 0x196A }, /* snow */
	{ 0x3DC0, 0x3DF1, 0x196B }, /* swamp */
	{ 0x00A8, 0x00AB, 0x196C }, /* water */
	{ 0x0136, 0x0137, 0x196C },
	{ 0x0071, 0x0078, 0x1977 }, /* dirt */
	{ 0x0009, 0x0015, 0x1978 }, /* fields */
	{ 0x0150, 0x015C, 0x1978 },
	{ 0x01F4, 0x01F7, 0x1979 } /* lava */
};

/*
 * The number of types of ground, and of types of items in the earliest clients.
 * In radarcol.mul the items follow the ground.
 */
enum { NLAND = 0x4000, NITEM = 0x4000 };

/*
 * With textures, ground of this type is black. The client leaves it out (2.0.8,
 * 0x00409863).
 */
enum { NODRAW = 2 };

/*
 * The number of textures in the index of the earliest clients. Later ones have
 * more.
 */
enum { NTEXTURE = 0x1000 };

/*
 * A picture of a type of ground. It has as many rows as pixels in a row.
 */
typedef struct Texture Texture;
struct Texture {
	const uint8_t *pixel; /* 2 bytes each, or NULL if there is none */
	size_t size;
};

/*
 * A letter of the font for names.
 */
typedef struct Glyph Glyph;
struct Glyph {
	const uint8_t *pixel; /* 2 bytes each, which are 0 for no ink */
	int width;
	int height;
};

/*
 * The name of a region in the picture, with a rim of a pixel around its ink.
 */
typedef struct Label Label;
struct Label {
	const char *text;
	int x;
	int y;
	int width;
	int height;
	int blank; /* rows without ink at the top of the letters */
};

const char progname[] = "mapimg";

/*
 * The map, the part of it to draw, and how many pixels a tile is wide and high.
 */
static const Area *map;
static Area area;
static int scale = 1;

/*
 * What there is to draw. What nobody asked for is NULL or 0.
 */
static uint8_t *ground;
static uint16_t radar[NLAND + 0x10000]; /* colors by type */
static uint8_t *texmaps; /* the pixels of the textures */
static Texture texture[0x10000]; /* by type */
static Statics statics;
static int maxz = 127; /* the highest item */
static uint8_t *rich; /* for each block, whether it has the resource */
static uint8_t *marks; /* for each tile of the area, a kind of object or 0 */
static Regions regions;
static Glyph font[256 - ' ']; /* from the space on */
static Label *label; /* the names that found a place */
static int nlabel;

/*
 * The pixels of a row of tiles, 3 bytes for each, and how many rows of pixels
 * are above it in the picture.
 */
static uint8_t *band;
static int top;

static void
usage(void)
{
	fprintf(stderr, "usage: mapimg [-nrst] [-a x,y,WxH] [-g scale] "
	    "[-k kinds] [-m resource] [-z max] dir ...\n");
	exit(2);
}

/*
 * findfile returns the path of a file in the first directory that has it. The
 * name there can be in any case, and small letters win. The paths stay until
 * the program ends, and found keeps them in sight of a leak checker.
 */
static const char *
findfile(char *const dir[], const char *name)
{
	static char **found;
	static size_t n;
	struct dirent *e;
	DIR *d;
	char *p, *path;

	path = NULL;
	for (; path == NULL && *dir != NULL; dir++) {
		d = opendir(*dir);
		if (d == NULL)
			error("cannot read %s: %s", *dir, strerror(errno));
		while ((e = readdir(d)) != NULL) {
			if (strcasecmp(e->d_name, name) != 0)
				continue;
			p = format("%s/%s", *dir, e->d_name);
			if (path == NULL || strcmp(p, path) > 0) {
				free(path);
				path = p;
			} else {
				free(p);
			}
		}
		closedir(d);
	}
	if (path == NULL)
		error("there is no %s", name);
	found = grow(found, n, sizeof found[0]);
	found[n++] = path;
	return path;
}

/*
 * withblocks returns the map that has n blocks, or NULL.
 */
static const Area *
withblocks(int n)
{
	size_t i;

	for (i = 0; i < NELEM(maps); i++) {
		if (maps[i].width / 8 * (maps[i].height / 8) == n)
			return &maps[i];
	}
	return NULL;
}

/*
 * readmap reads the ground and returns the number of its blocks.
 */
static int
readmap(const char *path)
{
	int n;

	ground = readground(path, &n);
	map = withblocks(n);
	if (map == NULL)
		error("%s: no map has %d blocks", path, n);
	return n;
}

/*
 * readradar reads the colors, each of 2 bytes.
 */
static void
readradar(const char *path)
{
	uint8_t *data;
	size_t i, n;

	data = readfile(path, &n);
	if (n / 2 < NLAND + NITEM)
		error("%s: the file is cut off", path);
	for (i = 0; i < NELEM(radar) && i < n / 2; i++)
		radar[i] = get16(data + 2 * i);
	free(data);
}

/*
 * readtextures reads the textures of the ground.
 *
 * The index has three numbers of 4 bytes for each texture: where it starts in
 * the other file, its length, and an unused one.
 */
static void
readtextures(const char *tilepath, const char *idxpath, const char *path)
{
	static Tiledata tiledata;
	uint8_t *idx, *p;
	size_t len, n, nidx, size, start;
	int type;

	readtiledata(&tiledata, tilepath);
	idx = readfile(idxpath, &nidx);
	if (nidx / 12 < NTEXTURE)
		error("%s: the file is cut off", idxpath);
	texmaps = readfile(path, &n);
	radar[NODRAW] = 0;
	for (type = 0; type < NLAND; type++) {
		if (type == NODRAW || tiledata.texture[type] == 0 ||
		    tiledata.texture[type] >= nidx / 12)
			continue;
		p = idx + (size_t)tiledata.texture[type] * 12;
		start = get32(p);
		len = get32(p + 4);
		size = 64;
		if (len != size * size * 2)
			size = 128;
		if (len != size * size * 2)
			continue;
		if (start > n || len > n - start)
			error("%s: texture %d is past the end of %s", idxpath,
			    tiledata.texture[type], path);
		texture[type].pixel = texmaps + start;
		texture[type].size = size;
	}
	free(idx);
}

/*
 * readrich finds the blocks of the map whose ground yields a resource.
 */
static void
readrich(const char *path, int resource, int nblock)
{
	static uint8_t has[NLAND];
	static Itemres r;
	size_t row;
	int block, i, last, type;

	readitemres(&r, path);
	for (row = 0; row < NELEM(yields); row++) {
		i = r.first[yields[row].item];
		last = r.first[yields[row].item + 1];
		while (i < last && r.resource[i].id != resource)
			i++;
		for (type = yields[row].first; type <= yields[row].last; type++)
			has[type] = i < last;
	}
	rich = check(calloc((size_t)nblock, 1));
	for (block = 0; block < nblock; block++) {
		for (i = 0; i < 64; i++) {
			type = landat(ground, block, i % 8, i / 8).type;
			if (type < NLAND && has[type])
				rich[block] = 1;
		}
	}
}

/*
 * readmarks finds the objects of some kinds that stand in the area.
 */
static void
readmarks(const char *idxpath, const char *path, const char *kinds)
{
	const Object *o;
	Save *s;
	int i, x, y, z;

	marks = check(calloc((size_t)area.width, (size_t)area.height));
	s = readsave(idxpath, path);
	if (withblocks(s->nblock) == NULL)
		error("%s: no map has %d blocks", idxpath, s->nblock);
	for (i = 0; i < s->nblock; i++) {
		for (o = s->block[i].first; o != NULL; o = o->next) {
			if (strchr(kinds, getkind(o)) != NULL &&
			    getplace(o, &x, &y, &z) == 0 && inarea(&area, x, y))
				marks[(y - area.y) * area.width + x - area.x] =
				    (uint8_t)getkind(o);
		}
	}
	freesave(s);
}

/*
 * readfont reads the font for names, the last and smallest of ten. A font has
 * an unused byte and its letters. One has its width, its height and an unused
 * number, each in a byte, and its pixels.
 */
static void
readfont(const char *path)
{
	const uint8_t *data;
	size_t at, i, n;
	int f;

	data = readfile(path, &n);
	at = 0;
	for (f = 0; f < 10; f++) {
		at++;
		for (i = 0; i < NELEM(font); i++) {
			if (n < 3 || at > n - 3)
				error("%s: the file is cut off", path);
			font[i].width = data[at];
			font[i].height = data[at + 1];
			at += 3;
			font[i].pixel = data + at;
			at += (size_t)font[i].width * font[i].height * 2;
		}
	}
	if (at > n)
		error("%s: the file is cut off", path);
}

/*
 * fill draws a rectangle, as far as it is in the band.
 */
static void
fill(int x, int y, int width, int height, uint32_t color)
{
	uint8_t *p;
	int i, j;

	for (j = y > top ? y : top; j < y + height && j < top + scale; j++) {
		for (i = x > 0 ? x : 0;
		    i < x + width && i < area.width * scale; i++) {
			p = band +
			    ((size_t)(j - top) * area.width * scale + i) * 3;
			p[0] = (uint8_t)(color >> 16);
			p[1] = (uint8_t)(color >> 8);
			p[2] = (uint8_t)color;
		}
	}
}

/*
 * rgb returns a color of the client's files, which have 5 bits each for red,
 * green and blue.
 */
static uint32_t
rgb(int c)
{
	return (uint32_t)((c >> 10 & 31) * 255 / 31) << 16 |
	    (uint32_t)((c >> 5 & 31) * 255 / 31) << 8 |
	    (uint32_t)((c & 31) * 255 / 31);
}

/*
 * redden returns the color halfway from another one to red.
 */
static uint32_t
redden(uint32_t color)
{
	return (color & 0xFEFEFE) / 2 + 0x800000;
}

/*
 * itemat returns the type of the highest item of the map at a place, or 0.
 */
static int
itemat(int block, int x, int y)
{
	const Static *p, *best;
	int i;

	if (statics.first == NULL)
		return 0;
	best = NULL;
	for (i = statics.first[block]; i < statics.first[block + 1]; i++) {
		p = &statics.item[i];
		if (p->x == x % 8 && p->y == y % 8 && p->z <= maxz &&
		    (best == NULL || p->z > best->z))
			best = p;
	}
	return best != NULL ? best->type : 0;
}

/*
 * drawtile draws the tile at a place on the map.
 */
static void
drawtile(int x, int y)
{
	const uint8_t *p;
	const Texture *t;
	uint32_t color;
	int block, i, item, j, kind, left, red, type;

	block = (x - map->x) / 8 * (map->height / 8) + (y - map->y) / 8;
	left = (x - area.x) * scale;
	type = landat(ground, block, x, y).type;
	t = &texture[type];
	color = rgb(radar[type]);
	item = itemat(block, x, y);
	if (item != 0 && radar[NLAND + item] != 0) {
		t = NULL;
		color = rgb(radar[NLAND + item]);
	}
	red = rich != NULL && rich[block];
	for (j = 0; j < scale; j++) {
		for (i = 0; i < scale; i++) {
			if (t != NULL && t->pixel != NULL) {
				p = t->pixel + (j * t->size / scale * t->size +
				    i * t->size / scale) * 2;
				color = rgb(get16(p));
			}
			fill(left + i, top + j, 1, 1,
			    red ? redden(color) : color);
		}
	}
	kind = 0;
	if (marks != NULL)
		kind = marks[(y - area.y) * area.width + x - area.x];
	if (kind != 0)
		fill(left, top, scale, scale, kindcolor[kind]);
}

/*
 * drawoutline draws the edge of a region. The tiles at its far edges belong to
 * it.
 */
static void
drawoutline(const Region *r)
{
	int height, width, x, y;

	x = (r->x - area.x) * scale;
	y = (r->y - area.y) * scale;
	width = (r->width + 1) * scale;
	height = (r->height + 1) * scale;
	fill(x, y, width, 1, RED);
	fill(x, y + height - 1, width, 1, RED);
	fill(x, y, 1, height, RED);
	fill(x + width - 1, y, 1, height, RED);
}

/*
 * hasink reports whether a row of a text has ink.
 */
static int
hasink(const char *s, int row)
{
	const Glyph *g;
	const uint8_t *p;
	int i;

	for (; *s != '\0'; s++) {
		if ((unsigned char)*s < ' ')
			continue;
		g = &font[(unsigned char)*s - ' '];
		if (row >= g->height)
			continue;
		p = g->pixel + (size_t)row * (size_t)g->width * 2;
		for (i = 0; i < 2 * g->width; i++) {
			if (p[i] != 0)
				return 1;
		}
	}
	return 0;
}

/*
 * measure sets the size of a label.
 */
static void
measure(Label *l)
{
	const char *s;
	int end, row;

	l->width = 2;
	for (s = l->text; *s != '\0'; s++) {
		if ((unsigned char)*s >= ' ')
			l->width += font[(unsigned char)*s - ' '].width;
	}
	l->blank = end = 0;
	for (row = 0; row < 256; row++) {
		if (!hasink(l->text, row))
			continue;
		if (end == 0)
			l->blank = row;
		end = row + 1;
	}
	l->height = end - l->blank + 2;
}

/*
 * put adds a label at a place that is in the picture and free, and reports
 * whether it did.
 */
static int
put(Label *l, int x, int y)
{
	const Label *p;

	if (x < 0 || y < 0 || x + l->width > area.width * scale ||
	    y + l->height > area.height * scale)
		return 0;
	for (p = label; p < label + nlabel; p++) {
		if (x < p->x + p->width + GAP && p->x < x + l->width + GAP &&
		    y < p->y + p->height && p->y < y + l->height)
			return 0;
	}
	l->x = x;
	l->y = y;
	label = grow(label, (size_t)nlabel, sizeof label[0]);
	label[nlabel++] = *l;
	return 1;
}

/*
 * putname looks for a place for the name of a region: in a row of the region,
 * from the left edge on or up to the right one, then to the right of it, below
 * and above. A name without a place is left out.
 */
static void
putname(const Region *r)
{
	Label l;
	int bottom, done, left, right, upper, y;

	left = (r->x - area.x) * scale;
	upper = (r->y - area.y) * scale;
	right = left + (r->width + 1) * scale;
	bottom = upper + (r->height + 1) * scale;
	if (left < 0)
		left = 0;
	if (upper < 0)
		upper = 0;
	if (right > area.width * scale)
		right = area.width * scale;
	if (bottom > area.height * scale)
		bottom = area.height * scale;
	if (left >= right || upper >= bottom)
		return;
	l.text = r->name;
	measure(&l);
	done = 0;
	for (y = upper + 1; !done && y + l.height < bottom; y += l.height)
		done = put(&l, left + 1, y);
	for (y = upper + 1; !done && y + l.height < bottom; y += l.height)
		done = put(&l, right - 1 - l.width, y);
	if (!done)
		done = put(&l, right, (upper + bottom - l.height) / 2);
	if (!done)
		done = put(&l, left, bottom);
	if (!done)
		put(&l, left, upper - l.height);
}

/*
 * bysize compares two regions. The larger one comes first, and of two that are
 * as large the one that is first in the file.
 */
static int
bysize(const void *a, const void *b)
{
	const Region *p, *q;
	int m, n;

	p = *(const Region *const *)a;
	q = *(const Region *const *)b;
	m = p->width * p->height;
	n = q->width * q->height;
	if (m != n)
		return m > n ? -1 : 1;
	return p < q ? -1 : p > q;
}

/*
 * putnames finds a place for each name, those of larger regions first.
 */
static void
putnames(void)
{
	const Region **order;
	int i;

	order = check(calloc((size_t)regions.n, sizeof order[0]));
	for (i = 0; i < regions.n; i++)
		order[i] = &regions.region[i];
	qsort(order, (size_t)regions.n, sizeof order[0], bysize);
	for (i = 0; i < regions.n; i++)
		putname(order[i]);
	free(order);
}

/*
 * drawtext draws a text, whose top left corner is at x and y.
 */
static void
drawtext(int x, int y, const char *s, uint32_t color)
{
	const uint8_t *p;
	const Glyph *g;
	int i, j;

	for (; *s != '\0'; s++) {
		if ((unsigned char)*s < ' ')
			continue;
		g = &font[(unsigned char)*s - ' '];
		for (j = y > top ? 0 : top - y;
		    j < g->height && y + j < top + scale; j++) {
			p = g->pixel + (size_t)j * (size_t)g->width * 2;
			for (i = 0; i < g->width; i++, p += 2) {
				if (p[0] != 0 || p[1] != 0)
					fill(x + i, y + j, 1, 1, color);
			}
		}
		x += g->width;
	}
}

/*
 * drawlabel writes a name in white with a black rim.
 */
static void
drawlabel(const Label *l)
{
	int i, x, y;

	if (l->y + l->height <= top || l->y >= top + scale)
		return;
	x = l->x + 1;
	y = l->y + 1 - l->blank;
	for (i = 0; i < 9; i++)
		drawtext(x + i % 3 - 1, y + i / 3 - 1, l->text, BLACK);
	drawtext(x, y, l->text, WHITE);
}

/*
 * draw writes the picture as a PPM file.
 */
static void
draw(void)
{
	size_t n;
	int i, x, y;

	printf("P6\n%d %d\n255\n", area.width * scale, area.height * scale);
	n = (size_t)area.width * scale * scale * 3;
	band = check(malloc(n));
	for (y = area.y; y < area.y + area.height; y++) {
		top = (y - area.y) * scale;
		for (x = area.x; x < area.x + area.width; x++)
			drawtile(x, y);
		for (i = 0; i < regions.n; i++)
			drawoutline(&regions.region[i]);
		for (i = 0; i < nlabel; i++)
			drawlabel(&label[i]);
		fwrite(band, 1, n, stdout);
	}
}

/*
 * number returns the value of an option, a number from min to max.
 */
static int
number(char *s, int min, int max)
{
	int n;

	if (readint(&s, &n) != 0 || *s != '\0' || n < min || n > max)
		usage();
	return n;
}

int
main(int argc, char *argv[])
{
	const char *kinds;
	char **dir;
	int c, items, n, names, outlines, resource, textures;

	kinds = NULL;
	items = names = outlines = resource = textures = 0;
	while ((c = getopt(argc, argv, "a:g:k:m:nrstz:")) != -1) {
		switch (c) {
		case 'a':
			if (parsearea(&area, optarg) != 0 || area.width == 0 ||
			    area.height == 0)
				usage();
			break;
		case 'g':
			scale = number(optarg, 1, 64);
			break;
		case 'k':
			if (!iskinds(optarg))
				usage();
			kinds = optarg;
			break;
		case 'm':
			resource = number(optarg, 1, 0xFFFF);
			break;
		case 'n':
			names = outlines = 1;
			break;
		case 'r':
			outlines = 1;
			break;
		case 's':
			items = 1;
			break;
		case 't':
			textures = 1;
			break;
		case 'z':
			items = 1;
			maxz = number(optarg, -128, 127);
			break;
		default:
			usage();
			break;
		}
	}
	dir = argv + optind;
	if (*dir == NULL)
		usage();
	n = readmap(findfile(dir, "map0.mul"));
	if (area.width == 0)
		area = *map;
	if (!inarea(map, area.x, area.y) ||
	    area.width > map->x + map->width - area.x ||
	    area.height > map->y + map->height - area.y)
		error("the area is not on the map, which is %d,%d,%dx%d",
		    map->x, map->y, map->width, map->height);
	readradar(findfile(dir, "radarcol.mul"));
	if (textures)
		readtextures(findfile(dir, "tiledata.mul"),
		    findfile(dir, "texidx.mul"), findfile(dir, "texmaps.mul"));
	if (items)
		readstatics(&statics, findfile(dir, "staidx0.mul"),
		    findfile(dir, "statics0.mul"), n);
	if (resource != 0)
		readrich(findfile(dir, "itemres.mul"), resource, n);
	if (kinds != NULL)
		readmarks(findfile(dir, "dynidx0.mul"),
		    findfile(dir, "dynamic0.mul"), kinds);
	if (outlines)
		readregions(&regions, findfile(dir, "regions.txt"));
	if (names) {
		readfont(findfile(dir, "fonts.mul"));
		putnames();
	}
	draw();
	flush();
	return 0;
}
