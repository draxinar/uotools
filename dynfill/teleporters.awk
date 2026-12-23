# teleporters.awk: print the teleporters and serpent pillars of RunUO as a table
# for scriptfill.
#
# usage: awk -f teleporters.awk table.cfg ... GenTeleporter.cs decoration.cfg ...
#
# Most of them are in GenTeleporter.cs. With true, another one leads back:
#
#	CreateTeleporter( 512, 1559, 0, 5394, 127, 0, map, true );
#
# The decoration has groups of places that lead to the same one:
#
#	Teleporter 0x1BC3 (PointDest=(5690, 569, 25))
#	5827 593 0
#
# Its serpent pillars take a ship to a place somewhere in an area:
#
#	SerpentPillar 0x233F (Word=om; DestStart=(50, 60); DestEnd=(70, 80))
#	2983 2888 -5
#
# A teleporter takes the place of an earlier one. The tables are those of
# scriptfill. Where they have stairs or teleporters with scripts of their own,
# within three tiles, those of RunUO are left out.

BEGIN {
	# The scripts of Wrong know where they lead, and sparkle.
	wrong["5703 639 0"] = "one"
	wrong["5793 527 10"] = "two"
	wrong["5690 569 25"] = "three"
	wrong["5829 595 0"] = "four"

	# The side entrance of Khaldun has one end in the void of this map.
	avoid(5880, 3818)
}

# avoid: leave out the teleporters that start or end near a place.
function avoid(x, y)
{
	avoidx[++navoid] = x
	avoidy[navoid] = y
}

function isavoided(x, y,	i)
{
	for (i = 1; i <= navoid; i++)
		if (x >= avoidx[i] - 3 && x <= avoidx[i] + 3 &&
		    y >= avoidy[i] - 3 && y <= avoidy[i] + 3)
			return 1
	return 0
}

# put: add a teleporter at a place to another one. RunUO's map is wider.
function put(place, dest, what,	from, to)
{
	split(place, from, " ")
	split(dest, to, " ")
	if (from[1] >= 6144 || to[1] >= 6144 ||
	    isavoided(from[1], from[2]) || isavoided(to[1], to[2]))
		return
	if (!(place in row))
		places[++n] = place
	row[place] = what
}

function plain(dest)
{
	return "- teleporter @loc dest " dest
}

# param: the value of a parameter of a group.
function param(name,	s)
{
	s = $0
	sub(".*" name "=", "", s)
	sub(/[;)].*/, "", s)
	return s
}

# point: a parameter that is a place, as "x y" or "x y z".
function point(name,	s)
{
	s = param(name)
	gsub(/[(,]/, "", s)
	return s
}

{ sub(/\r$/, "") }

$5 ~ /stairs|_tele/ { avoid($1, $2) }

# RunUO has a function for each map.
/void CreateTeleporters/ {
	isfelucca = /CreateTeleporters(Map|Felucca)\(/
}

isfelucca && /^[ \t]*CreateTeleporter\(/ {
	back = /true/
	gsub(/[^-0-9]+/, " ")
	a = $1 " " $2 " " $3
	b = $4 " " $5 " " $6
	put(a, b, plain(b))
	if (back)
		put(b, a, plain(a))
	next
}

/^[A-Za-z]/ {
	what = ""
	dest = point("PointDest")
}

/^Teleporter / {
	what = plain(dest)
	if (dest in wrong)
		what = "0x375A despise_teleporter_" wrong[dest]
}

/^KeywordTeleporter / {
	word = param("Substring")
	gsub(/ /, "\\\\&", word)
	what = "- kwdteleporter loc toLocation " dest " str keyword " word \
	    " int range " param("Range")
}

/^SerpentPillar / {
	dest = point("DestStart") " 0"
	what = $2 " serpentpillar str word " param("Word") " loc first " dest \
	    " loc last " point("DestEnd") " 0"
}

what != "" && /^[0-9]/ { put($1 " " $2 " " $3, dest, what) }

END {
	for (i = 1; i <= n; i++)
		print places[i], row[places[i]]
}
