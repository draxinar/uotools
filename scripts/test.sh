#!/bin/bash
#
# test.sh: test testdata.sh and sync.sh.

# shellcheck disable=SC2046
unset CDPATH $(git rev-parse --local-env-vars)
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ./check.sh

# commit dir: commit what is in a repository, without the work that git does in
# the background, and print the hash.
commit() {
	git -C "$1" add -A
	git -C "$1" -c maintenance.auto=false commit -qm a
	git -C "$1" rev-parse HEAD
}

# pin commit sha256: put a copy of testdata.sh into $tmp/scripts, with one
# commit for all repositories and one checksum for all archives.
pin() {
	sed "s/[0-9a-f]\{40\}/$1/; s/[0-9a-f]\{64\}/$2/" testdata.sh \
		>"$tmp/scripts/testdata.sh"
	chmod +x "$tmp/scripts/testdata.sh"
}

# has name file ...: check which files are in $tmp/testdata.
has() {
	is "$1" "$(cd "$tmp/testdata" &&
		find . -type f ! -name .stamp | sort)" \
		"$(printf './%s\n' "${@:2}")"
}

fetch=$tmp/scripts/testdata.sh
site=https://github.com/draxinar/uodemo
mkdir "$tmp/bin" "$tmp/scripts" "$tmp/demo"
export GIT_CONFIG_GLOBAL=$tmp/config GIT_CONFIG_SYSTEM=/dev/null \
	GIT_DEFAULT_HASH=sha1
git config --global user.name a
git config --global user.email a
git config --global core.autocrlf true
git config --global core.safecrlf false
git config --global "url.$tmp/demo.insteadOf" "$site"
git init -q "$tmp/demo"
git -C "$tmp/demo" config uploadpack.allowFilter true
mkdir -p "$tmp"/demo/rundir/scripts{,.wombat}
echo 1 >"$tmp/demo/rundir/scripts/a.m"
echo 1 >"$tmp/demo/rundir/scripts.wombat/a.m"
echo 1 >"$tmp/demo/scripts"
first=$(commit "$tmp/demo")
pin "$first" 0

fails 2 'usage: testdata.sh set ...' "$fetch"
fails 2 'testdata.sh: none: no such set' "$fetch" none

# A set has the files that it names, and stays until its source changes.
fails 0 "testdata.sh: fetching $site" \
	env GIT_DEFAULT_HASH=sha256 GIT_TRACE="$tmp/trace" "$fetch" scripts
has 'a new set' scripts/rundir/scripts.wombat/a.m scripts/rundir/scripts/a.m
same 'its line ends' "$tmp/testdata/scripts/rundir/scripts/a.m" \
	"$tmp/demo/rundir/scripts/a.m"
is 'what git does in the background' \
	"$(grep 'maintenance run' "$tmp/trace")" ''
prints '' "$fetch" scripts
echo 2 >"$tmp/demo/rundir/scripts/b.m"
rm "$tmp/demo/rundir/scripts/a.m"
pin "$(commit "$tmp/demo")" 0
fails 0 "testdata.sh: fetching $site" "$fetch" scripts
has 'a set from a new commit' scripts/rundir/scripts.wombat/a.m \
	scripts/rundir/scripts/b.m

# What cannot be had leaves the old set alone.
pin 0123456789012345678901234567890123456789 0
"$fetch" scripts >"$tmp/out" 2>&1
is 'status without the commit' $? 128
has 'the old set' scripts/rundir/scripts.wombat/a.m scripts/rundir/scripts/b.m
# A server asks for a password when a repository is gone.
cat >"$tmp/bin/git-remote-gone" <<'END'
#!/bin/bash
echo url=https://gone | git credential fill
END
chmod +x "$tmp/bin/git-remote-gone"
git config --file "$tmp/gone" url.gone::.insteadOf https://github.com/
got=$(GIT_CONFIG_GLOBAL=$tmp/gone SSH_ASKPASS=echo PATH=$tmp/bin:$PATH \
	"$fetch" scripts 2>&1)
is 'a repository that is gone' "$? $(sed -n 2p <<<"$got")" \
	"128 fatal: could not read Username for 'https://gone': \
terminal prompts disabled"
echo 'version https://git-lfs.github.com/spec/v1' \
	>"$tmp/demo/rundir/scripts/big.m"
pin "$(commit "$tmp/demo")" 0
fails 1 "testdata.sh: fetching $site
testdata.sh: $site needs Git LFS" "$fetch" scripts
has 'the set before Git LFS' scripts/rundir/scripts.wombat/a.m \
	scripts/rundir/scripts/b.m

# It fetches to the same place from everywhere, also through a link, and leaves
# the repository alone whose hook runs it.
mkdir -p "$tmp/user/scripts"
git init -q "$tmp/user"
echo 1 >"$tmp/user/file"
commit "$tmp/user" >/dev/null
cp -rp "$tmp/user" "$tmp/before"
rm -rf "$tmp/testdata"
pin "$first" 0
ln -s scripts/testdata.sh "$tmp/fetch"
(cd "$tmp" && CDPATH=$tmp/user GIT_DIR=$tmp/user/.git ./fetch scripts) \
	>"$tmp/out" 2>&1
is 'a run from a hook' "$? $(cat "$tmp/out")" "0 testdata.sh: fetching $site"
has 'a set from a hook' scripts/rundir/scripts.wombat/a.m \
	scripts/rundir/scripts/a.m
is 'the repository of the hook' \
	"$(diff -r "$tmp/before" "$tmp/user" 2>&1)" ''

# Of runs at the same time, one fetches and the others wait for it.
rm -rf "$tmp/testdata"
pin "$first" 0
for _ in 1 2 3 4; do
	"$fetch" scripts 2>&1 &
done >"$tmp/out"
wait
is 'four runs' "$(cat "$tmp/out")" "testdata.sh: fetching $site"

# In place of curl, a script gives the next 4 bytes of $tmp/archive each time
# and fails until all are there. In place of bsdtar, another one copies them.
cat >"$tmp/bin/curl" <<'END'
#!/bin/bash
while [ "$1" != -o ]; do
	shift
done
touch "$2"
size=$(stat -c %s "$2")
tail -c +$((size + 1)) "${0%/bin/curl}/archive" | head -c 4 >>"$2"
cmp -s "$2" "${0%/bin/curl}/archive"
END
cat >"$tmp/bin/bsdtar" <<'END'
#!/bin/bash
cp "$2" "$4/file"
END
chmod +x "$tmp"/bin/*
PATH=$tmp/bin:$PATH
rm -rf "$tmp/testdata"
site=https://mirror.ashkantra.de/patches/GOLD/0_Patches_GOLD.rar
echo 0123456789 >"$tmp/archive"
read -r sum _ < <(sha256sum "$tmp/archive")
pin "$first" "$sum"
mkdir "$tmp/few"
for program in cat curl dirname flock mkdir readlink rm; do
	ln -s "$(command -v "$program")" "$tmp/few"
done
fails 1 'testdata.sh: this set needs git' env PATH="$tmp/few" "$fetch" scripts
fails 1 'testdata.sh: this set needs bsdtar' env PATH="$tmp/few" "$fetch" gold
fails 0 "testdata.sh: fetching $site" "$fetch" gold
same 'the archive' "$tmp/testdata/gold/file" "$tmp/archive"
prints '' "$fetch" gold

# A set of clients has each one under its own name.
fails 0 'testdata.sh: fetching https://mirror.ashkantra.de/clients' \
	"$fetch" clients
for client in client_1.23 UOSA_4.0.118.50; do
	same "$client" "$tmp/testdata/clients/$client.exe" "$tmp/archive"
done
prints '' "$fetch" clients
rm -r "$tmp/testdata/clients"

# The new archive has another checksum, and the last one never ends.
echo 01234567890 >"$tmp/archive"
rm "$tmp/testdata/gold/.stamp"
"$fetch" gold >"$tmp/out" 2>&1
is 'another archive' "$? $(grep -c "^$tmp/testdata/tmp/archive\|FAILED" \
	"$tmp/out")" '1 1'
has 'the set before another archive' gold/file
sed -i 's/^cmp.*/false/' "$tmp/bin/curl"
fails 1 "testdata.sh: fetching $site" timeout 60 "$fetch" gold
has 'the set before an archive without an end' gold/file

# A run that is stopped gives up its turn, even if curl goes on.
mkfifo "$tmp/pid"
cat >"$tmp/bin/curl" <<'END'
#!/bin/bash
echo $$ >"${0%/bin/curl}/pid"
exec sleep 100
END
"$fetch" gold >"$tmp/out" 2>&1 &
read -r pid <"$tmp/pid"
kill $!
wait $!
prints '' flock -n "$tmp/testdata" true
kill "$pid"

# sync.sh compares what the comments of $tmp/tool name.
mkdir "$tmp/ouo" "$tmp/tool"
git init -qb main "$tmp/ouo"
cat >"$tmp/ouo/a.c" <<'END'
int
f(int x)
{
	return x + 1;
}

const int table[] = {
	1, 2
};

int
unused(void)
{
	return f(table[0]);
}
END
commit=$(commit "$tmp/ouo" | cut -c1-8)
cat >"$tmp/tool/tool.c" <<END
/*
 * ouo $commit a.c f, 0x00401000
 * ouo $commit a.c table
 */
END
cp sync.sh "$tmp/scripts"
sync=$tmp/scripts/sync.sh
fails 2 'usage: sync.sh ouodir' "$sync"
fails 2 'usage: sync.sh ouodir' "$sync" a b
fails 1 'realpath: -: No such file or directory' "$sync" -
mkdir "$tmp/t"
prints '' env TMPDIR="$tmp/t" "$sync" "$tmp/ouo"
is 'the files that sync.sh leaves' "$(ls "$tmp/t")" ''
ln -s scripts/sync.sh "$tmp/sync"
(cd "$tmp" && CDPATH=$tmp/user GIT_DIR=$tmp/user/.git ./sync ouo) \
	>"$tmp/out" 2>&1
is 'sync.sh in a hook' "$? $(cat "$tmp/out")" '0 '
sed -i 's/f(table/2 * f(table/' "$tmp/ouo/a.c"
commit "$tmp/ouo" >/dev/null
prints '' "$sync" "$tmp/ouo"
sed -i '1s/int/long/; s/x + 1/x + 2/; s/1, 2$/1, 2, 3/' "$tmp/ouo/a.c"
commit "$tmp/ouo" >/dev/null
"$sync" "$tmp/ouo" >"$tmp/out" 2>&1
is 'a function and a table that changed' "$? $(grep '^[-+]' "$tmp/out")" \
	"1 --- a.c f $commit
+++ a.c f main
-int
+long
-	return x + 1;
+	return x + 2;
--- a.c table $commit
+++ a.c table main
-	1, 2
+	1, 2, 3"
echo "/* ouo $commit a.c none */" >"$tmp/tool/tool.c"
fails 1 "sync.sh: a.c at $commit defines no none" "$sync" "$tmp/ouo"
rm "$tmp/tool/tool.c"
fails 1 'sync.sh: no comment names a copy' "$sync" "$tmp/ouo"

# A file that is gone, and a repository without the branch.
git -C "$tmp/ouo" mv a.c b.c
commit "$tmp/ouo" >/dev/null
echo "/* ouo $commit a.c table */" >"$tmp/tool/tool.c"
"$sync" "$tmp/ouo" >"$tmp/out" 2>&1
is 'a table in a file that is gone' "$? $(grep '^[-+f]' "$tmp/out")" \
	"1 fatal: path 'a.c' does not exist in 'main'
--- a.c table $commit
+++ a.c table main
-const int table[] = {
-	1, 2
-};"
git -C "$tmp/ouo" branch -qm other
fails 128 'fatal: Needed a single revision' "$sync" "$tmp/ouo"

finish scripts
