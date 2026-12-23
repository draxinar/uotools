/*
 * ground.h: the ground of the map, from map0.mul.
 */

typedef struct Land Land;
struct Land {
	uint16_t type;
	int8_t z;
};

uint8_t *readground(const char *path, int *nblock);
Land landat(const uint8_t *ground, int block, int x, int y);
