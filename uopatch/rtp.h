/*
 * rtp.h: the patch files of RTPatch, with which Origin updated the client.
 *
 * The client's patcher gave them to Pocket Soft's patchw32.dll, and this
 * code follows the disassembly of that library. A comment line that starts
 * with "patchw32" gives the address of the original function in version
 * 4.00, which came with The Second Age and reads the patches up to client
 * 4.0.3a. Version 7.00, which came with 4.0.0p, reads the later ones too.
 * What the original does another way is marked Custom.
 */

#include <stddef.h>
#include <stdint.h>

/*
 * What a patch does to a file. The numbers are those in the patch.
 */
enum {
	RTP_ADD = 2,
	RTP_DELETE = 3,
	RTP_UPDATE = 4
};

/*
 * One version of a file.
 */
typedef struct RtpFile RtpFile;
struct RtpFile {
	const char *fname;
	uint32_t size;
	uint8_t extra[6]; /* MS-DOS date and time, size mod 31, size mod 30 */
	uint32_t hash[2];
};

/*
 * What a patch does to one file.
 */
typedef struct RtpEntry RtpEntry;
struct RtpEntry {
	int type;
	char path[512];       /* of the file, with / between folders */
	RtpFile old;          /* of RTP_UPDATE and RTP_DELETE */
	RtpFile new;          /* of RTP_UPDATE and RTP_ADD */
	const uint8_t *block; /* packed data */
	uint32_t nblock;
	uint32_t nunpacked;
};

typedef struct Rtp Rtp;
struct Rtp {
	int version; /* of the format, times 100 */
	RtpEntry *entries;
	int nentries;
	int capentries;
	void *map;       /* the file that rtp_open mapped into memory */
	size_t nmap;
	const char *err; /* why the last call failed */
	const char *errpath; /* the file that rtp_apply failed on, or NULL */
};

int rtp_open(Rtp *r, const char *path);
int rtp_parse(Rtp *r, const uint8_t *data, size_t n);
void rtp_close(Rtp *r);
const RtpEntry *rtp_entry(const Rtp *r, int i);
uint8_t *rtp_make(Rtp *r, const RtpEntry *e, const uint8_t *old);
void rtp_hash(RtpFile *f, const uint8_t *p, size_t n);
int rtp_equal(const RtpFile *a, const RtpFile *b);
int rtp_iscontrol(const char *s);

/*
 * What is to be done about a file, or what was done.
 */
enum {
	RTP_APPLY,
	RTP_CURRENT, /* the file is as the patch leaves it */
	RTP_MISSING, /* there is no file to update */
	RTP_OTHER    /* the file is neither the old nor the new one */
};

int rtp_check(const RtpEntry *e, const RtpFile *f);
int rtp_apply(Rtp *r, const RtpEntry *e, const char *from, char *to, int dated);
int64_t rtp_date(const RtpFile *f);
const char *rtp_kind(const RtpEntry *e);
void rtp_report(const RtpEntry *e, int status);

/*
 * Files on disk.
 */
uint8_t *rtp_readfile(const char *path, size_t *n);
int rtp_writefile(const char *path, const uint8_t *p, size_t n, int64_t date);
char *rtp_findfile(const char *dir, const char *path);
int rtp_hasext(const char *path, const char *ext);
