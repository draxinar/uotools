#!/bin/bash
#
# trees-test.sh: test uochain and uortp with all patches of the mirror.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=uopatch/cases.sh
. ./cases.sh
../scripts/testdata.sh client gold aos2d uoml uosa || exit 1

mkdir "$tmp/t2a"
cp ../testdata/client/client_1.25.35.exe "$tmp/t2a/client.exe"
LC_ALL=C sort clients.sha1 >"$tmp/want"
is 'the versions in reach' "$(./uochain "$tmp/t2a" ../testdata/gold \
	../testdata/aos2d ../testdata/uoml ../testdata/uosa | wc -l)" 304

# rebuild tree ...: start to save the clients that the trees make.
rebuild() {
	local out=$tmp/$*

	mkdir "$out"
	./uochain -c "$out" "$tmp/t2a" "${@/#/../testdata/}" >"$out/said" \
		2>&1 &
}
rebuild gold
rebuild gold uoml
rebuild gold aos2d uosa
wait
while read -r count trees; do
	(cd "$tmp/$trees" && sha1sum -- *.exe) | LC_ALL=C sort \
		>"$tmp/$trees/sums"
	is "what uochain says about $trees" "$(cat "$tmp/$trees/said")" ''
	is "the clients of $trees" "$(wc -l <"$tmp/$trees/sums")" "$count"
	is "the clients of $trees that differ" \
		"$(LC_ALL=C comm -23 "$tmp/$trees/sums" "$tmp/want")" ''
done <<'END'
173 gold
210 gold uoml
275 gold aos2d uosa
END

# Every patch reads to its end, and the files that they add have the size
# and the hash that the patch gives them.
for tree in gold aos2d uoml uosa; do
	outcomes "../testdata/$tree" >"$tmp/$tree.out" &
done
wait
is 'the entries of gold' "$(cat "$tmp/gold.out")" '968 add   ] applied
323 delete] skip (already current)
1182 update] skip (file missing)'
is 'the entries of aos2d' "$(cat "$tmp/aos2d.out")" '44 add   ] applied
817 update] skip (file missing)'
is 'the entries of uoml' "$(cat "$tmp/uoml.out")" '83 add   ] applied
811 update] skip (file missing)'
is 'the entries of uosa' "$(cat "$tmp/uosa.out")" '56 add   ] applied
919 update] skip (file missing)'

finish trees
