/*
 * rtpatch.c: apply a patch with Pocket Soft's patchw32.dll, on Windows.
 *
 * usage: rtpatch patchw32.dll file.rtp dir
 *
 * It prints what the DLL has to say, and exits with 1 if that fails. The two
 * options keep the DLL to the files that the patch names, as uortp does.
 */

#include <stdio.h>
#include <windows.h>

typedef UINT (WINAPI *Apply)(LPSTR, LPVOID, BOOL);
typedef LPVOID (CALLBACK *Callback)(UINT, LPVOID);

/*
 * callback prints the messages of the DLL. To go on, it has to return some
 * string. NULL makes the DLL give up when it asks for a disk.
 */
static LPVOID CALLBACK
callback(UINT id, LPVOID arg)
{
	static char more[1];

	if (id <= 4 || (id >= 9 && id <= 12))
		printf("%s\n", (const char *)arg);
	return id == 13 || id == 14 ? NULL : more;
}

int
main(int argc, char *argv[])
{
	static char line[4096];
	char *p;
	HMODULE dll;
	Apply apply;
	Callback fn;
	UINT status;

	if (argc != 4) {
		fprintf(stderr, "usage: rtpatch patchw32.dll file.rtp dir\n");
		return 2;
	}
	dll = LoadLibraryA(argv[1]);
	apply = NULL;
	if (dll != NULL)
		apply = (Apply)(void (*)(void))GetProcAddress(dll,
		    "RTPatchApply32@12");
	if (apply == NULL) {
		fprintf(stderr, "rtpatch: cannot load %s: error %lu\n",
		    argv[1], GetLastError());
		return 1;
	}
	snprintf(line, sizeof line,
	    "-nopathsearch -nosubdirsearch \"%s\" \"%s\"", argv[2], argv[3]);
	/* a slash starts an option */
	for (p = line; *p != '\0'; p++) {
		if (*p == '/')
			*p = '\\';
	}
	fn = callback;
	status = apply(line, *(LPVOID *)&fn, TRUE);
	return status != 0;
}
