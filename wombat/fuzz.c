/*
 * fuzz.c: a libFuzzer target for the readers and writers. What a reader
 * accepts has to come back from the writers with the same meaning.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../lib/util.h"
#include "wombat.h"

const char progname[] = "fuzz";

int LLVMFuzzerTestOneInput(const unsigned char *data, size_t size);

/*
 * same reports whether two buffers hold the same bytes.
 */
static int
same(const Buf *a, const Buf *b)
{
	return a->n == b->n && (a->n == 0 || memcmp(a->p, b->p, a->n) == 0);
}

/*
 * decode writes bytecode as source text. It turns down the word default,
 * which may read back as a name.
 */
static int
decode(const Buf *in, const Strings *db, Buf *out)
{
	Script s;
	int i, status;

	memset(&s, 0, sizeof s);
	s.file = "bytecode";
	status = readbytecode(in, db, &s);
	for (i = 0; i < s.ntok; i++) {
		if (s.tok[i].type == TK_DEFAULT)
			status = -1;
	}
	if (status == 0)
		writesource(&s, out);
	freescript(&s);
	bputc(out, '\0');
	out->n--;
	return status;
}

/*
 * encode writes source text as bytecode, and as source text again. Both
 * writers must take every script that the reader takes, unless a name is too
 * long for bytecode. It returns 1 if checkbrackets refuses the script.
 */
static int
encode(const Buf *in, Strings *db, const Buf *ref, Buf *code, Buf *text)
{
	Script s;
	int i, status;

	memset(&s, 0, sizeof s);
	s.file = "source";
	status = readsource(in, &s);
	for (i = 0; i < s.ntok; i++) {
		if (s.tok[i].type == T_ID && strlen(s.tok[i].text) > MAXNAME)
			status = -1;
	}
	if (status == 0) {
		if (writebytecode(&s, db, ref, code) < 0)
			abort();
		writesource(&s, text);
		if (checkbrackets(&s) < 0)
			status = 1;
	}
	freescript(&s);
	bputc(text, '\0');
	text->n--;
	return status;
}

/*
 * testbytecode checks that source text from bytecode is in the formatter's
 * layout, and that the bytecode comes back from it.
 */
static void
testbytecode(const Buf *in, Strings *db)
{
	Buf text, again, code;

	memset(&text, 0, sizeof text);
	memset(&again, 0, sizeof again);
	memset(&code, 0, sizeof code);
	if (decode(in, db, &text) == 0) {
		if (encode(&text, db, in, &code, &again) < 0)
			abort();
		if (!same(&text, &again) || !same(&code, in))
			abort();
	}
	free(text.p);
	free(again.p);
	free(code.p);
}

/*
 * testsource checks that formatting source text a second time changes
 * nothing, and that it leaves the bytecode alone.
 */
static void
testsource(const Buf *in, Strings *db)
{
	Buf none, code, text, code2, text2;
	int status;

	memset(&none, 0, sizeof none);
	memset(&code, 0, sizeof code);
	memset(&text, 0, sizeof text);
	memset(&code2, 0, sizeof code2);
	memset(&text2, 0, sizeof text2);
	status = encode(in, db, &none, &code, &text);
	if (status >= 0) {
		if (encode(&text, db, &none, &code2, &text2) != status)
			abort();
		if (!same(&text, &text2) || !same(&code, &code2))
			abort();
	}
	free(code.p);
	free(text.p);
	free(code2.p);
	free(text2.p);
}

int
LLVMFuzzerTestOneInput(const unsigned char *data, size_t size)
{
	static const char *str[] = {
		"a", "\"b\"", "use", "\"\"", "\"\\\"\"", "7"
	};
	Strings db;
	Buf in;
	size_t i;

	/* the encoder turns down longer strings */
	if (size > MAXTEXT)
		return 0;

	memset(&db, 0, sizeof db);
	for (i = 0; i < NELEM(str); i++)
		addstring(&db, str[i]);
	db.nsaved = db.nstr;
	memset(&in, 0, sizeof in);
	bput(&in, data, size);
	bputc(&in, '\0');
	in.n--;
	testbytecode(&in, &db);
	testsource(&in, &db);
	free(in.p);
	freestrings(&db);
	return 0;
}
