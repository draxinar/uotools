/*
 * item.h: the kind of an item, what keeps it at its place, and what makes the
 * server's scripts work on it.
 */

const char *kindof(const Tiledata *t, int type);
int isthere(const Save *s, int type, int x, int y, int z);
int turned(int type);
void addhome(Object *o, int x, int y, int z);
void fasten(Object *o, int weight);
int isfilled(const Regions *r, int type, int x, int y, int z);
void addscript(Object *o, const char *script);
void addfilled(Object *o, int x, int y, int z);
void addtrap(Object *o, int type, int x, int y, int z);
int isfruittree(int type);
void addresources(Object *o, const Itemres *r, int type);
