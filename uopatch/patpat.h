/*
 * patpat.h: what a patch leaves to the client.
 */

const RtpEntry *patpat_entry(const Rtp *r, int i);
int patpat_number(const Patch *p, const char *name);
const char *patpat_peek(Verinfo *v, const char *patch);
void patpat_peekdir(Verinfo *v, const char *dir);
void patpat_finish(Verinfo *v, const char *verpath, const char *dir,
    int verbose);
