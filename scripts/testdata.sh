#!/bin/bash
#
# testdata.sh: fetch sets of test data into testdata/ and keep them there.
#
# usage: testdata.sh set ...
#
# A set is some files of a GitHub repository at a fixed commit, or files of a
# mirror with fixed checksums, so every run tests the same bytes. A set that is
# already there from the same source is kept.

set -euo pipefail

if [ $# -eq 0 ]; then
	echo 'usage: testdata.sh set ...' >&2
	exit 2
fi

cd "$(dirname "$(readlink -f "$0")")/.."
mkdir -p testdata

# Runs take turns, so that none fetches what another one is about to have. The
# programs that a run starts, below, have no part in its lock: one that goes on
# after its run was stopped would keep the others waiting.
exec 9<testdata
flock 9

tmp=testdata/tmp
trap 'rm -rf -- "$tmp"' EXIT

# needs program ...: stop if one of the programs is missing.
needs() {
	local program

	for program; do
		if ! command -v "$program" >/dev/null; then
			echo "testdata.sh: this set needs $program" >&2
			exit 1
		fi
	done
}

# have set source ...: tell whether testdata/set is there from that source.
have() {
	[ "$(cat "testdata/$1/.stamp" 2>/dev/null)" = "${*:2}" ]
}

# fetching url: make $tmp an empty directory for what comes from url.
fetching() {
	echo "testdata.sh: fetching $1" >&2
	rm -rf -- "$tmp"
	mkdir -p "$tmp"
}

# keep set source ...: move $tmp/set to testdata/set.
keep() {
	echo "${*:2}" >"$tmp/$1/.stamp"
	if [ -e "testdata/$1" ]; then
		mv -- "testdata/$1" "$tmp/old"
	fi
	mv -- "$tmp/$1" testdata
}

# github set repository commit path ...: check the paths of a repository
# at commit out into testdata/set.
github() {
	local new=$tmp/$1 url=https://github.com/$2 commit=$3 source=("$@")

	if have "$@"; then
		return
	fi
	shift 3
	needs git
	fetching "$url"
	# in a hook, git has the names of another repository in variables
	# shellcheck disable=SC2046
	unset $(git rev-parse --local-env-vars)
	# git asks for a password if the repository is gone, and would wait
	export GIT_ASKPASS='' GIT_TERMINAL_PROMPT=0
	git init -q --object-format=sha1 "$new"
	git -C "$new" config core.autocrlf false
	git -C "$new" config maintenance.auto false
	git -C "$new" lfs install --local --skip-repo >/dev/null 2>&1 || true
	git -C "$new" remote add origin "$url"
	git -C "$new" sparse-checkout set --no-cone "$@"
	git -C "$new" fetch -q --depth 1 --filter=blob:none origin "$commit"
	GIT_LFS_SKIP_SMUDGE=0 git -C "$new" checkout -q FETCH_HEAD
	rm -rf -- "$new/.git"
	if grep -rqm 1 '^version https://git-lfs' "$new"; then
		echo "testdata.sh: $url needs Git LFS" >&2
		exit 1
	fi
	keep "${source[@]}"
}

# download file url sha256: fetch a file of the mirror. It stalls at times, so
# go on as long as more comes.
download() {
	local last=0 size

	: >"$1"
	until curl -fsS -C - --speed-time 20 -o "$1" "$2"; do
		size=$(stat -c %s "$1")
		if [ "$size" -eq "$last" ]; then
			exit 1
		fi
		last=$size
	done
	echo "$3  $1" | sha256sum -c --quiet
}

# mirror set archive sha256: unpack an archive of UO patches into testdata/set.
mirror() {
	local url=https://mirror.ashkantra.de/patches/$2

	if have "$@"; then
		return
	fi
	needs curl bsdtar
	fetching "$url"
	download "$tmp/archive" "$url" "$3"
	mkdir "$tmp/$1"
	bsdtar -xf "$tmp/archive" -C "$tmp/$1"
	keep "$@"
}

# clients set [file sha256] ...: fetch clients of the mirror into testdata/set.
clients() {
	local new=$tmp/$1 url=https://mirror.ashkantra.de/clients source=("$@")

	if have "$@"; then
		return
	fi
	needs curl
	fetching "$url"
	mkdir "$new"
	shift
	while [ $# -gt 0 ]; do
		download "$new/$1" "$url/$1" "$2"
		shift 2
	done
	keep "${source[@]}"
}

for set; do
	case "$set" in
	# the scripts of the 1998 demo server, compiled and decoded
	scripts)
		github scripts draxinar/uodemo \
			77ca798a101a0eaa00ffe6703cae0a32a35907d3 \
			/rundir/scripts/ /rundir/scripts.wombat/
		;;
	# the world of the 1998 demo server
	demo)
		github demo draxinar/uodemo \
			77ca798a101a0eaa00ffe6703cae0a32a35907d3 \
			/rundir/uogolddemo/dynidx0.mul \
			/rundir/uogolddemo/dynamic0.mul
		;;
	# the world of a server with all of Britannia
	world)
		github world draxinar/rundir \
			556084d46c8d1f9e06f44679af0526c06adba915 \
			/uogolddemo/dynidx0.mul /uogolddemo/dynamic0.mul
		;;
	# what the server makes that world from
	rundir)
		github rundir draxinar/rundir \
			556084d46c8d1f9e06f44679af0526c06adba915 \
			/itemres.mul /tiledata.mul /scripts/objscr.txt \
			/scripts.wombat/ /uogolddemo/map0.mul \
			/uogolddemo/regions.txt /uogolddemo/staidx0.mul \
			/uogolddemo/statics0.mul
		;;
	# the decoration, teleporters and rules for doors of RunUO
	runuo)
		github runuo runuo/runuo \
			71b2794f12eb6f948b1c5598ae8b350401a22d4d \
			/Data/Decoration/Britannia/ /Data/Decoration/Felucca/ \
			/Data/signs.cfg /Scripts/Commands/GenTeleporter.cs \
			/Scripts/Items/Addons/ /Scripts/Misc/DoorGenerator.cs
		;;
	# the doors of UOX3
	doors)
		github doors UOX3DevTeam/UOX3 \
			4560ae841bac898817143d7aa95ce59f47ab98e0 \
			/data/js/jsdata/worldtemplates/felucca_doors.jsdata
		;;
	# the regions of RunUO
	regions)
		github regions runuo/runuo \
			71b2794f12eb6f948b1c5598ae8b350401a22d4d \
			/Data/Regions.xml
		;;
	# the creatures of RunUO
	creatures)
		github creatures runuo/runuo \
			71b2794f12eb6f948b1c5598ae8b350401a22d4d \
			/Scripts/Mobiles/Animals/ /Scripts/Mobiles/Monsters/ \
			/Scripts/Mobiles/Special/
		;;
	# the creatures of the server, and the names that it gives to numbers
	templates)
		github templates draxinar/rundir \
			556084d46c8d1f9e06f44679af0526c06adba915 \
			/bank/defines /bank/templatestable.dat
		;;
	# the patches to client 3.0.6e that make its Body.def
	bodies)
		github bodies Delphi79/Ultima-Online-OSI-Patch-Library \
			6357df95c63f55f32ce10221fd731b05c3273ac6 \
			/3-0-4p.rtp /3-0-6e.rtp
		;;
	# the patch to client 3.0.8z, which has the text of all signs
	cliloc)
		github cliloc Delphi79/Ultima-Online-OSI-Patch-Library \
			6357df95c63f55f32ce10221fd731b05c3273ac6 /3-0-8z.rtp
		;;
	# two patches with message files of the earlier kind
	oldcliloc)
		github oldcliloc Delphi79/Ultima-Online-OSI-Patch-Library \
			6357df95c63f55f32ce10221fd731b05c3273ac6 \
			/1-26-4i.rtp /3-0-5e.rtp
		;;
	# Origin's patches from client 1.25.35 up to 4.0.11f, 0.2 GB
	patches)
		github patches Delphi79/Ultima-Online-OSI-Patch-Library \
			6357df95c63f55f32ce10221fd731b05c3273ac6 '/[1-4]-*'
		;;
	# the client of The Second Age
	client)
		github client draxinar/uoclients \
			6e9411097a47842af2d357cf6a15e11164c5a9a6 \
			/client_1.25.35.exe
		;;
	# clients with different ciphers, and the God client, which sends plain
	# data
	ciphers)
		github ciphers draxinar/uoclients \
			6e9411097a47842af2d357cf6a15e11164c5a9a6 \
			/client_1.25.35.exe /client_1.26.0.exe \
			/client_2.0.0c.exe /client_2.0.8.exe \
			/client_7.0.24.2.exe /godclient208n.exe
		;;
	# the oldest clients, one that has the bytes of the mask of its login
	# key twice, the latest one, two of Kingdom Reborn, and an Enhanced
	# Client
	clients)
		clients clients \
			client_1.23.exe \
			e5ebe07148034b8d7f47e2828075ce93ef779c53fb3acf8edc7cdca5aac35195 \
			client_1.25.0.exe \
			35c4903d50c56c5f8f1de5e5fb72ec310d0e5b074656be31a20ebf82946d6f02 \
			client_1.25.32_nont2a.exe \
			f17d6269e36cd345f177023683aed99c15a851e52ed0fed773400374eda26ec7 \
			client_7.0.118.46.exe \
			3e5a0193cd8af909c00ed3642475854ba360b9cd1f3fa0dfaa325afc9824f41e \
			UOKR.2-45-3-13.exe \
			e94190c52febc13585a159f44f976686835ee4140197d0363a4d00ce6ab6e25b \
			UOKR.2-57-0-17.exe \
			b6ab0422c25e22c3e97d6220d3284723f2fb44039c4a4e7a0c3b7cc10acb1715 \
			UOSA_4.0.118.50.exe \
			9383c2439f97585c16978a942922ace87cce0d9af3241dc3e79834cefbc6c66a
		;;
	# RTPatch 7.00, which came with 4.0.0p
	dll)
		mirror dll PatchServer/UOPatch-1.0%20by%20StaticZ.zip \
			dc888541943f858efd15cd9d8ea9ef0c67febd17c9119c83dff56cd0030ac630
		;;
	# all of Origin's patches, a tree for each line of the client, 2.8 GB
	gold)
		mirror gold GOLD/0_Patches_GOLD.rar \
			15506f55e47c7599e16cb14437887dca5b76ff74a529957691d1740488ffc3e8
		;;
	aos2d)
		mirror aos2d AOS2D/0_Patches_AOS2D.rar \
			31624d26fb7e5b5f066518854f3ffa3d2cc544cb027f837b8c67ad9ec15cedb1
		;;
	uoml)
		mirror uoml UOML/0_Patches_UOML.zip \
			92e69e67364fd1644b2f9e982016073e21e072a4e251fb816edb11faaf3d758c
		;;
	uosa)
		mirror uosa UOSA/0_Patches_UOSA.rar \
			04d4cdca9502713661272bd35822c07203fc97ebd51523f42887589f74dcc47e
		;;
	*)
		echo "testdata.sh: $set: no such set" >&2
		exit 2
		;;
	esac
done 9<&-
