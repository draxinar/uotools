/*
 * cliloc.h: the messages of the client, from a cliloc file.
 */

typedef struct Message Message;
struct Message {
	int number;
	char *text; /* in UTF-8 */
};

typedef struct Cliloc Cliloc;
struct Cliloc {
	Message *message;
	int n;
};

void readcliloc(Cliloc *c, const char *path);
const char *getmessage(const Cliloc *c, int number);
