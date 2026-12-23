#!/bin/bash
#
# runuo2tmpl-test.sh: test runuo2tmpl.

unset CDPATH
cd "$(dirname "$0")" || exit 1
# shellcheck source=scripts/check.sh
. ../scripts/check.sh
../scripts/testdata.sh bodies creatures templates || exit 1
make -s -C ../uopatch uortp || exit 1

# class statement ...: write a class with these statements, and behind them what
# every class needs.
class() {
	{
		echo 'public class Thing : BaseCreature {'
		echo 'public Thing() : base( AIType.AI_Melee ) {'
		printf '%s\n' "$@"
		echo 'Name = "a thing"; Body = 1;'
		echo 'SetStr( 1 ); SetInt( 2 ); SetDex( 3 ); SetDamage( 4 );'
		echo '} }'
	} >"$tmp/Thing.cs"
}

convert() {
	./runuo2tmpl "$tmp/list" "$tmp" "$tmp/Body.def" "$tmp/table"
}

# gives statement line ...: check which lines a statement adds to the template.
# All others stay, but for those with another value of the same field.
gives() {
	class "$1"
	is "$1" "$(convert 2>&1 | diff "$tmp/least" - | tr -s ' ' | awk '
		/^>/ { print substr($0, 3); new[$2] = 1 }
		/^</ { old[$2] = $0 }
		END { for (f in old) if (!(f in new)) print "lost", old[f] }
		')" "$(printf '%s\n' "${@:2}")"
}

# broken line want: check that the class on standard input is not converted.
broken() {
	cat >"$tmp/Thing.cs"
	fails 1 "runuo2tmpl: $tmp/Thing.cs:$1: want $2" mute convert
}

usage='usage: runuo2tmpl creatures.txt Scripts Body.def templatestable.dat'
fails 2 "$usage" ./runuo2tmpl
fails 2 "$usage" ./runuo2tmpl a b c
fails 2 "$usage" ./runuo2tmpl a b c d e
fails 2 "./runuo2tmpl: invalid option -- 'o'"$'\n'"$usage" ./runuo2tmpl -o a b c

printf '<1>\n# man\n<type NORMAL 400>\n<@@@ END @@@>\n' >"$tmp/table"
printf '%s\r\n' '# bodies' '' '62 {60, 61} 1810' $'180\t{59} 1153' \
	'49 {12] 1153' >"$tmp/Body.def"
printf '# creatures\n\n4095 Thing.cs\n' >"$tmp/list"
class
prints '<1>
# man
<type NORMAL 400>
<@@@ END @@@>
<4095>
# Thing
<type           NORMAL { 1 1 }>
<sex            OTHER>
<realname       "a thing">
<alignment      NEUTRAL>
<script         monster>
<strength       1>
<intelligence   2>
<dexterity      3>
<hp             STR>
<mana           INT>
<stamina        DEX>
<naturalwc      4>
<@@@ END @@@>' convert
convert >"$tmp/least"

# A client without the pictures of a body draws an older one in a hue, unless
# the creature has a hue of its own.
gives 'Body = 0x1F;' '<type NORMAL { 31 1 }>'
gives 'Body = 62;' '<type NORMAL { 60 1 61 1 }>' '<hue { 1810 1810 1 }>'
gives 'Body = Utility.RandomBool() ? 180 : 49;' \
	'<type NORMAL { 59 1 12 1 }>' '<hue { 1153 1153 1 }>'
gives 'Body = Utility.RandomList( 2, 62, 3 );' \
	'<type NORMAL { 2 1 60 1 61 1 3 1 }>' '<hue { 1810 1810 1 }>'
gives 'Body = 62; Hue = 0x851;' '<type NORMAL { 60 1 61 1 }>' \
	'<hue { 2129 2129 1 }>'
gives 'Hue = Utility.RandomList( 5, 0x6 );' '<hue { 5 5 1 6 6 1 }>'
gives 'Hue = Utility.RandomList( 0, 5 );' '<hue { 0 0 1 5 5 1 }>'
gives 'Hue = Utility.RandomList( 1, 2, 3, 4, 5, 6, 7, 8 );' \
	'<hue { 1 1 1 2 2 1 3 3 1 4 4 1 5 5 1 6 6 1 7 7 1 8 8 1 }>'
gives 'Hue = 0;'
gives '/**/Hue = 5;' '<hue { 5 5 1 }>'
gives 'item.Hue = 5;'
gives 'Hue = Utility.RandomAnimalHue();' '<hue animal_colors>'
gives 'Hue = Utility.RandomBirdHue();' '<hue bird_colors>'
gives 'Hue = Utility.RandomHairHue() | 0x8000;' '<partialhue all_hair_colors>'
gives 'Hue = Utility.RandomNeutralHue();' '<hue neutral_colors>'
gives 'Hue = Utility.RandomSlimeHue() | 0x8000;' '<partialhue slime_colors>'
gives 'Hue = Utility.RandomSnakeHue();' '<hue snake_colors>'

gives 'Name = NameList.RandomName( "fire gargoyle" );' \
	'<realname "a fire gargoyle">'
gives 'Name = NameList.RandomName( "ancient lich" );' \
	'<realname "an ancient lich">'
gives 'string[] m_Names = new string[] { "a mage", "a sage" };
	Name = m_Names[Utility.Random( m_Names.Length )];' '<realname "a mage">'
gives '[CorpseName( "a giant toad corpse" )]' '<corpsename "giant toad">'
gives '[CorpseName( "an imp corpse" )]' '<corpsename "imp">'
gives '[CorpseName( "titans corpse" )]' '<corpsename "titans">'

undead='OppositionGroup { get{ return OppositionGroup.FeyAndUndead; } }'
gives 'FightMode.Closest' '<alignment EVIL>' '<notoriety -125>'
gives "FightMode.Closest $undead" '<alignment EVIL>' '<notoriety -125>' \
	'<fleeval 255>'
gives "FightMode.Aggressor $undead"
gives 'CanFly{ get{ return true; } }' '<movetype MT_FLYING>'
gives 'CanFly{ get{ return false; } }'
gives 'DisallowAllMoves{ get{ return true; } }' '<movetype MT_NONMOVER>'
gives 'CanSwim = true;' '<movetype MT_AMPHIBIOUS>'
gives 'CanSwim = true; CantWalk = true;' '<movetype 3>'
gives 'HasBreath { get { return true; } }' '<script dragonai>'
gives 'CanRummageCorpses{ get{ return true; } }' '<script loot>'
gives 'MinTameSkill = 29.1; BaseSoundID = 0x270;' \
	'<objvar int petCanTame 45>' '<objvar int petAckSfx 624>' \
	'<objvar int petRefuseSfx 627>' '<sfxnotice 624>' '<sfxidle 625>' \
	'<sfxhit 626>' '<sfxwashit 627>' '<sfxdie 628>' \
	'<resource food 15 3 MEAT>'
gives 'GetAngerSound() { return 1; } GetIdleSound() { return -1; }
	GetAttackSound() { return 3; } GetHurtSound() { return 4; }
	GetDeathSound() { return 5; } BaseSoundID = 9;' \
	'<sfxnotice 1>' '<sfxhit 3>' '<sfxwashit 4>' '<sfxdie 5>'
gives 'MinTameSkill = 29.1; GetHurtSound() { return 4; }' \
	'<objvar int petCanTame 45>' '<objvar int petRefuseSfx 4>' \
	'<sfxwashit 4>' '<resource food 15 3 MEAT>'
gives 'MinTameSkill = 29.1; GetAngerSound() { return 4; }' \
	'<objvar int petCanTame 45>' '<objvar int petAckSfx 4>' \
	'<sfxnotice 4>' '<resource food 15 3 MEAT>'
n=0
for poison in Lesser Regular Greater Deadly Lethal; do
	n=$((n + 1))
	gives "HitPoison{ get{ return Poison.$poison; } }" \
		"<objvar int poison_hit_strength $n>" '<script poiscreature>'
done
while read -r circle dice skill; do
	gives "AIType.AI_Mage; SetSkill( SkillName.Magery, $skill );" \
		"<objvar int spellCastersLevel $circle>" '<script spellai>' \
		"<sk skill_magic $dice>"
done <<'END'
1 0 0.0
2 228 22.8
3 229 22.9
1d3+5 1d250+700 70.1, 95.0
8 943 94.3
8 1200 120.0
END

gives 'SetStr( 202, 240 );' '<strength 1d39+201>'
gives 'SetHits( 10, 24 );' '<hp 1d25+15>'
gives 'SetMana( 7 ); SetStam( 1, 9 );' '<mana 7>' '<stamina 1d9+0>'
gives 'SetMana( 0 );' '<mana 0>'
gives 'VirtualArmor = 29;' '<naturalac 14>'
while read -r theirs ours; do
	gives "SetSkill( SkillName.$theirs, 0.1, 15.0 );" "<sk $ours 1d150+0>"
done <<'END'
Anatomy skill_anatomy
Archery skill_ranged_weapons
DetectHidden skill_detect_hidden
EvalInt skill_evaluate
Fencing skill_weapon_piercing
Healing skill_first_aid
Lumberjacking skill_lumberjack
Macing skill_weapon_bashing
MagicResist skill_magic_defense
Poisoning skill_poisoning
SpiritSpeak skill_seance
Swords skill_weapon_slashing
Tactics skill_melee
Wrestling skill_weapon_hand
END
gives 'SetSkill( SkillName.Meditation, 5.0 );'

# A creature wears the first backpack and has the rest in itself.
gives 'AddLoot( LootPack.Meager ); AddLoot( LootPack.Average, 2 );
	AddLoot( LootPack.Poor );' \
	'<eq random_coin_purse 0 0 1 SELFCONTAINED>' \
	'<eq { rich_backpack 3 filthyrich_backpack 1 } 0 0 1>' \
	'<eq { rich_backpack 3 filthyrich_backpack 1 } 0 0 1 SELFCONTAINED>'
gives 'AddLoot( LootPack.Rich );' \
	'<eq { rich_backpack 1 filthyrich_backpack 3 } 0 0 1>'
for pack in FilthyRich UltraRich SuperBoss; do
	gives "AddLoot( LootPack.$pack );" '<eq filthyrich_backpack 0 0 1>'
done
gives 'AddLoot( LootPack.LowScrolls );' '<eq { random_first_circle 1 '\
'random_second_circle 1 random_third_circle 1 } 0 0 1 SELFCONTAINED>'
gives 'AddLoot( LootPack.MedScrolls );' \
	'<eq random_upper_scroll 0 0 1 SELFCONTAINED>'
gives 'AddLoot( LootPack.HighScrolls );' \
	'<eq random_eighth_circle 0 0 1 SELFCONTAINED>'
gives 'AddLoot( LootPack.Potions );' '<eq random_potion 0 0 1 SELFCONTAINED>'
gem='<eq { random_jewel 1 0 1 } 0 0 1 SELFCONTAINED>'
gives 'AddLoot( LootPack.Gems, Utility.Random( 2, 2 ) );' "$gem" "$gem" "$gem"
gives 'AddLoot( LootPack.Gems, Utility.RandomMinMax( 1, 2 ) );' "$gem" "$gem"

gives 'PackReg( 5, 15 );' '<eq random_reagent 0 0 1d11+4 SELFCONTAINED>'
gives 'PackItem( Loot.RandomWeapon() );' \
	'<eq random_weapon 0 0 1 SELFCONTAINED>'
gives 'PackItem( Loot.RandomArmorOrShieldOrWeapon() );' \
	'<eq { random_weapon 4 random_shield 1 random_chest_armor 1 '\
'random_leg_armor 1 random_arm_armor 1 random_head_armor 1 } 0 0 1 '\
'SELFCONTAINED>'
while read -r theirs ours; do
	gives "PackItem( new $theirs( Utility.Random( 4, 10 ) ) );" \
		"<eq $ours 0 0 1d10+3 SELFCONTAINED>"
done <<'END'
BlackPearl black_pearl_reagent
Bone bone_item
Club club
DoubleAxe 3915
IronOre 6584
LesserPoisonPotion poison_potion
Log log
SpidersSilk spider_silk_reagent
SulfurousAsh sulfurous_ash_reagent
END

gives 'Meat{ get{ return 3; } } Hides{ get{ return 12; } }
	Feathers{ get{ return 25; } }' '<resource production 15 0 MEAT>' \
	'<resource production 12 0 LEATHER>' \
	'<resource production 25 0 FEATHERS>'
gives 'FightMode.Closest Meat{ get{ return 1; } }' '<alignment EVIL>' \
	'<notoriety -125>' '<resource production 5 0 CARNIVOREMEAT>'
gives 'Meat{ get{ return 1; } }
	FavoriteFood{ get{ return FoodType.Meat | FoodType.Fish; } }' \
	'<resource food 15 3 MEAT>' '<resource food 5 1 FISH>' \
	'<resource production 5 0 CARNIVOREMEAT>'
gives 'FavoriteFood{ get{ return FoodType.FruitsAndVegies |
	FoodType.GrainsAndHay; } }' '<resource food 55 1 CROPS>' \
	'<resource food 55 1 FRUIT>' '<resource food 55 1 GRAIN>' \
	'<resource food 55 1 HAY>'

# Of two values, the one for servers before Age of Shadows counts.
gives 'VirtualArmor = Core.AOS ? 60 : 40;' '<naturalac 20>'

# What depends on something says nothing about the class.
for statement in 'if ( a ) Body = 2;' 'if ( a ) { Body = 2; { } Body = 3; }' \
	'if ( a( 1 ) ) Body = 2; else Body = 3;' \
	'if ( a ) if ( b ) Body = 2; else if ( c ) { Body = 3; } else Body = 4;
	' \
	'switch ( a ) { case 0: PackItem( new Club() ); break; }' \
	'for ( ;; ) PackReg( 3 );' 'foreach ( A a in b ) { Body = 2; }' \
	'while ( a ) Body = 2;' '// Body = 2;' '/* Body = 2;
	*/' "#region it's" 'a = "{ Body = 2;";' "a = '\"'; b = '\\'';" \
	'a = "\"Body = 2;";'; do
	gives "$statement"
done

cat >"$tmp/Thing.cs" <<'END'
public class Pony : BaseMount
{
	public Pony() : this( "a pony" ) { }
	public Pony( string name ) : base( name, 0xDB, 0x3EA5 )
	{ SetStr( 1 ); SetInt( 2 ); SetDex( 3 ); SetDamage( 4 ); }
}
END
is 'a mount' "$(convert | diff "$tmp/least" - | grep '^>')" '> # Pony
> <type           NORMAL { 219 1 }>
> <realname       "a pony">'

least='Name = "a"; Body = 1; SetStr( 1 ); SetInt( 1 ); SetDex( 1 );
SetDamage( 1 );'
for want in 'class=' 'body=Body = 1;' 'name=Name = "a";' \
	'strength=SetStr( 1 );' 'intelligence=SetInt( 1 );' \
	'dexterity=SetDex( 1 );' 'naturalwc=SetDamage( 1 );'; do
	what=${want%%=*}
	{
		[ "$what" = class ] || echo 'public class A'
		echo "${least/"${want#*=}"/}"
	} >"$tmp/Thing.cs"
	fails 1 "runuo2tmpl: $tmp/Thing.cs: there is no $what" mute convert
done
class 'AIType.AI_Mage'
fails 1 "runuo2tmpl: $tmp/Thing.cs: there is no skill in magery" mute convert
for number in x '"1"' 1x 65536 nan '' - '- -5' 'Utility.RandomBool() ? 1 : x' \
	'Utility.RandomList( 1, )'; do
	broken 2 'a number' <<<$'public class A\n'"Body = $number;"
done
for number in -5 'Utility.RandomList( 1, -2 )'; do
	broken 2 'a number from 0 to 65535' \
		<<<$'public class A\n'"Body = $number;"
done
broken 2 'at most 8 numbers' <<<'public class A
Body = Utility.RandomList( 1, 2, 3, 4, 5, 6, 7, 8, 9 );'
broken 6 'a number' <<<$'public class A\n\n/*\n*/\n\nSetStr( 1, x ); '"$least"
broken 2 'a range' <<<$'public class A\nSetStr( 2, 1 ); '"$least"
broken 2 'a range' <<<$'public class A\nSetStr( -1 ); '"$least"
for string in name '""' '"a' '"a\"b"' '"a<b"' '"a>b"' '"' $'"a\nb"'; do
	broken 2 'a string' <<<$'public class A\nBody = 1; Name = '"$string"
done
for poison in null Poison.Parasitic 'a ? Poison.Lesser : Poison.Greater'; do
	broken 2 'a poison' <<<$'public class A\nHitPoison{ get{ return '\
"$poison; } } $least"
done
echo "public class A { Armor = Core.AOS ? 1; } $least" >"$tmp/Thing.cs"
fails 1 "runuo2tmpl: $tmp/Thing.cs: there is no value for older servers" \
	mute convert
broken 2 'the name of a corpse' <<<$'public class A
CorpseName( "a thing" ); " corpse" '"$least"
broken 2 'a number' <<<$', public class A\nPackReg( x ); '"$least"
broken 4 'a bracket that ends' <<<$'public class A\n{\nif ( a ) { }  }
switch ( a ) {'

# refused file line want: check that a wrong line in a file stops the program.
refused() {
	cp "$tmp/$1" "$tmp/keep"
	printf '%s\n' "$2" >>"$tmp/$1"
	fails 1 "runuo2tmpl: $3" mute convert
	mv "$tmp/keep" "$tmp/$1"
}

class
for line in x 'x Thing.cs' '-1 Thing.cs' '4096 Thing.cs'; do
	refused list "$line" "$tmp/list:4: want a number up to 4095"
done
refused list 601 "$tmp/list:4: want a class"
for line in '1 Thing.cs' '4095 Thing.cs'; do
	refused list "$line" "$tmp/list:4: want a number without a template"
done
refused list '601 none.cs' \
	"cannot open $tmp/none.cs: No such file or directory"
for line in x '62 {} 5' '62 {1, 2, 3, 4, 5, 6, 7} 5' '62 {1} 5x'; do
	refused Body.def "$line" \
		"$tmp/Body.def:6: want a body, older ones and a hue"
done
for line in '<2>' '<2><type NORMAL 1>' '<2' '<2><@@@ END @@@'; do
	refused table "$line" "$tmp/table: the last template has no end"
done
for line in '<4096>' '<-1>' '<type NORMAL 1>' '<2 3>'; do
	refused table "$line" \
		"$tmp/table: want the number of a template, not $line"
done
refused table $'<2\n<type NORMAL 1>' \
	"$tmp/table: want the number of a template, not <2"
for file in Thing.cs table; do
	cp "$tmp/$file" "$tmp/keep"
	printf '\0' >>"$tmp/$file"
	fails 1 "runuo2tmpl: $tmp/$file: a zero byte" mute convert
	mv "$tmp/keep" "$tmp/$file"
done
for file in list Body.def table; do
	mv "$tmp/$file" "$tmp/keep"
	fails 1 "runuo2tmpl: cannot open $tmp/$file: No such file or directory" \
		mute convert
	mv "$tmp/keep" "$tmp/$file"
done
fails 1 'runuo2tmpl: cannot write standard output: No space left on device' \
	full convert

# All creatures of the list become templates behind the server's own, with names
# that the server knows.
data=../testdata
mkdir "$tmp/client"
for patch in 3-0-4p 3-0-6e; do
	../uopatch/uortp -x -i -d "$tmp/client" $data/bodies/$patch.rtp \
		>/dev/null 2>&1
done
bank=$data/templates/bank
./runuo2tmpl creatures.txt $data/creatures/Scripts "$tmp/client/body.def" \
	$bank/templatestable.dat >"$tmp/all"
is 'status for all creatures' $? 0
size=$(stat -c %s $bank/templatestable.dat)
same "the server's own templates" <(head -c "$size" "$tmp/all") \
	$bank/templatestable.dat
tail -c +$((size + 1)) "$tmp/all" >"$tmp/new"
is 'creatures' "$(grep -c '^<[0-9]*>$' "$tmp/new")" 10
is 'the server knows all names' "$(awk '
	NR == FNR { known[tolower($1)] = 1; next }
	/^<(eq|hue|movetype|partialhue|sk) / {
		gsub(/[<>{}]/, "")
		for (i = 2; i <= NF; i++)
			if ($i ~ /^[a-z]/ && !($i in known) || $i ~ /^MT/ &&
			    !(tolower($i) in known))
				print $i
	}' $bank/defines "$tmp/new")" ''
is 'a fire gargoyle' "$(sed -n '/^<610>/,/END/p' "$tmp/new")" '<610>
# FireGargoyle
<type           NORMAL { 4 1 }>
<hue            { 1652 1652 1 }>
<sex            OTHER>
<realname       "a fire gargoyle">
<corpsename     "charred">
<alignment      EVIL>
<notoriety      -125>
<movetype       MT_FLYING>
<objvar         int spellCastersLevel 1d2+6>
<script         spellai>
<script         dragonai>
<script         monster>
<sfxnotice      372>
<sfxidle        373>
<sfxhit         374>
<sfxwashit      375>
<sfxdie         376>
<strength       1d50+350>
<intelligence   1d25+225>
<dexterity      1d20+125>
<hp             1d50+350>
<mana           INT>
<stamina        DEX>
<naturalwc      1d8+6>
<naturalac      16>
<sk             skill_anatomy 1d100+750>
<sk             skill_evaluate 1d150+900>
<sk             skill_magic 1d150+900>
<sk             skill_magic_defense 1d150+900>
<sk             skill_melee 1d200+800>
<sk             skill_weapon_hand 1d400+400>
<eq             { rich_backpack 1 filthyrich_backpack 3 } 0 0 1>
<eq             { random_jewel 1 0 1 } 0 0 1 SELFCONTAINED>
<resource       production 5 0 CARNIVOREMEAT>
<@@@ END @@@>'

finish runuo2tmpl
