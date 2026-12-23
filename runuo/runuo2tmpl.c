/*
 * runuo2tmpl.c: convert the creatures of RunUO.
 *
 * RunUO has a class for each creature:
 *
 *	[CorpseName( "a wyvern corpse" )]
 *	public class Wyvern : BaseCreature
 *	{
 *		public Wyvern () : base( AIType.AI_Melee, ... )
 *		{
 *			Name = "a wyvern";
 *			Body = 62;
 *			SetStr( 202, 240 );
 *			SetSkill( SkillName.Tactics, 65.1, 90.0 );
 *		}
 *
 *		public override int Hides{ get{ return 20; } }
 *	}
 *
 * The server has a template, where 1d39+201 is a die with 39 sides plus 201:
 *
 *	<606>
 *	# Wyvern
 *	<type           NORMAL { 60 1 61 1 }>
 *	<realname       "a wyvern">
 *	<corpsename     "wyvern">
 *	<strength       1d39+201>
 *	<sk             skill_melee 1d250+650>
 *	<resource       production 20 0 LEATHER>
 *	<@@@ END @@@>
 *
 * The program takes a class as a list of words and looks for the statements
 * that it knows. The scales between the two servers are those of the creatures
 * that both have.
 *
 * ouo d60481a8 template.c CTemplateManager_LoadTemplates, 0x004BE297
 * ouo d60481a8 template.c CTemplateManager_CreateEntity, 0x004BD7C6
 */

#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../lib/lines.h"
#include "../lib/util.h"

/*
 * The last line of a template.
 */
#define END "<@@@ END @@@>"

/*
 * The way of moving that keeps to the water. The server's defines have no name
 * for it.
 */
#define SWIMMER "3"

/*
 * The highest number of a template, the highest number in a class, and the most
 * numbers in a list.
 */
enum { MAXID = 0xFFF, MAXNUM = 0xFFFF, MAXCHOICE = 8 };

/*
 * The statistics: the call that sets one, its field, the server's scale, and
 * the statistic that takes the place of one that is not set.
 */
static const struct {
	const char *call;
	const char *field;
	int num;
	int den;
	const char *other;
} stats[] = {
	{ "SetStr (", "strength", 1, 1, NULL },
	{ "SetInt (", "intelligence", 1, 1, NULL },
	{ "SetDex (", "dexterity", 1, 1, NULL },
	{ "SetHits (", "hp", 5, 3, "STR" },
	{ "SetMana (", "mana", 1, 1, "INT" },
	{ "SetStam (", "stamina", 1, 1, "DEX" },
	{ "SetDamage (", "naturalwc", 1, 1, NULL }
};

/*
 * The skills of creatures. RunUO has more, which came after this server.
 */
static const char *const skills[][2] = {
	{ "Anatomy", "skill_anatomy" },
	{ "Archery", "skill_ranged_weapons" },
	{ "DetectHidden", "skill_detect_hidden" },
	{ "EvalInt", "skill_evaluate" },
	{ "Fencing", "skill_weapon_piercing" },
	{ "Healing", "skill_first_aid" },
	{ "Lumberjacking", "skill_lumberjack" },
	{ "Macing", "skill_weapon_bashing" },
	{ "Magery", "skill_magic" },
	{ "MagicResist", "skill_magic_defense" },
	{ "Poisoning", "skill_poisoning" },
	{ "SpiritSpeak", "skill_seance" },
	{ "Swords", "skill_weapon_slashing" },
	{ "Tactics", "skill_melee" },
	{ "Wrestling", "skill_weapon_hand" }
};

/*
 * The sounds in the order of their numbers, which start with BaseSoundID, and
 * the methods that give one another number.
 */
static const char *const sounds[][2] = {
	{ "GetAngerSound ( ) { return", "sfxnotice" },
	{ "GetIdleSound ( ) { return", "sfxidle" },
	{ "GetAttackSound ( ) { return", "sfxhit" },
	{ "GetHurtSound ( ) { return", "sfxwashit" },
	{ "GetDeathSound ( ) { return", "sfxdie" }
};

/*
 * The ranges of hues.
 */
static const char *const hues[][2] = {
	{ "RandomAnimalHue", "animal_colors" },
	{ "RandomBirdHue", "bird_colors" },
	{ "RandomHairHue", "all_hair_colors" },
	{ "RandomNeutralHue", "neutral_colors" },
	{ "RandomSlimeHue", "slime_colors" },
	{ "RandomSnakeHue", "snake_colors" }
};

/*
 * The poisons and their strengths.
 */
static const char *const poisons[][2] = {
	{ "Lesser", "1" },
	{ "Regular", "2" },
	{ "Greater", "3" },
	{ "Deadly", "4" },
	{ "Lethal", "5" }
};

/*
 * What a creature eats, and how the server's creatures ask for it.
 */
static const char *const foods[][2] = {
	{ "Meat", "15 3 MEAT" },
	{ "Fish", "5 1 FISH" },
	{ "FruitsAndVegies", "55 1 CROPS" },
	{ "FruitsAndVegies", "55 1 FRUIT" },
	{ "GrainsAndHay", "55 1 GRAIN" },
	{ "GrainsAndHay", "55 1 HAY" }
};

/*
 * The treasure of a creature. The server's creatures have none where RunUO's
 * are Poor.
 */
static const char *const treasures[][2] = {
	{ "Meager", "random_coin_purse" },
	{ "Average", "{ rich_backpack 3 filthyrich_backpack 1 }" },
	{ "Rich", "{ rich_backpack 1 filthyrich_backpack 3 }" },
	{ "FilthyRich", "filthyrich_backpack" },
	{ "UltraRich", "filthyrich_backpack" },
	{ "SuperBoss", "filthyrich_backpack" },
	{ "LowScrolls", "{ random_first_circle 1 random_second_circle 1 "
	    "random_third_circle 1 }" },
	{ "MedScrolls", "random_upper_scroll" },
	{ "HighScrolls", "random_eighth_circle" },
	{ "Gems", "{ random_jewel 1 0 1 }" },
	{ "Potions", "random_potion" }
};

/*
 * The other goods of creatures, by name or by the number of their type.
 */
static const char *const goods[][2] = {
	{ "PackReg (", "random_reagent" },
	{ "Loot . RandomWeapon (", "random_weapon" },
	{ "Loot . RandomArmorOrShieldOrWeapon (", "{ random_weapon 4 "
	    "random_shield 1 random_chest_armor 1 random_leg_armor 1 "
	    "random_arm_armor 1 random_head_armor 1 }" },
	{ "new BlackPearl (", "black_pearl_reagent" },
	{ "new Bone (", "bone_item" },
	{ "new Club (", "club" },
	{ "new DoubleAxe (", "3915" },
	{ "new IronOre (", "6584" },
	{ "new LesserPoisonPotion (", "poison_potion" },
	{ "new Log (", "log" },
	{ "new SpidersSilk (", "spider_silk_reagent" },
	{ "new SulfurousAsh (", "sulfurous_ash_reagent" }
};

/*
 * A row of Body.def: a body, the older ones that a client without its pictures
 * draws in its place, and last their hue.
 */
typedef struct Body Body;
struct Body {
	int num[MAXCHOICE];
	int n;
};

/*
 * A word of a class: a name, a number, a sign, or a string with its quotes.
 */
typedef struct Word Word;
struct Word {
	const char *s;
	int n;
	int lineno;
};

const char progname[] = "runuo2tmpl";

/*
 * The rows of Body.def.
 */
static Body *bodies;
static int nbodies;

/*
 * The numbers that have a template.
 */
static char taken[MAXID + 1];

/*
 * The class: its file, the text there, and the words, with an empty one behind
 * them.
 */
static char *path;
static char *source;
static Word *words;
static int nwords;

static void
usage(void)
{
	fprintf(stderr, "usage: runuo2tmpl creatures.txt Scripts Body.def "
	    "templatestable.dat\n");
	exit(2);
}

/*
 * bad says what should have been at i, and exits.
 */
static void
bad(int i, const char *want)
{
	error("%s:%d: want %s", path, words[i].lineno, want);
}

/*
 * readbodies reads the Body.def of a client, which has rows such as
 * 62 {60, 61} 1810.
 */
static void
readbodies(const char *file)
{
	Body *b;
	Lines l;
	char *s;

	openlines(&l, file);
	while ((s = nextline(&l)) != NULL) {
		if (*s == '#' || *s == '\0')
			continue;
		bodies = grow(bodies, (size_t)nbodies, sizeof *b);
		b = &bodies[nbodies++];
		for (b->n = 0; b->n < MAXCHOICE; b->n++) {
			if (nextnumber(&s, &b->num[b->n]) != 0)
				break;
		}
		if (b->n < 3 || *s != '\0')
			badline(&l, "a body, older ones and a hue");
	}
}

/*
 * older returns the row of Body.def for a body, or NULL.
 */
static const Body *
older(int body)
{
	int i;

	for (i = 0; i < nbodies; i++) {
		if (bodies[i].num[0] == body)
			return &bodies[i];
	}
	return NULL;
}

/*
 * copytable prints the templates that the server has and notes their numbers.
 */
static void
copytable(const char *file)
{
	char *end, *p, *s, *table;
	int id, inside;

	table = readstring(file);
	fputs(table, stdout);
	inside = 0;
	for (s = strchr(table, '<'); s != NULL; s = strchr(end, '<')) {
		end = strchr(s, '>');
		if (end == NULL)
			break;
		if (inside) {
			inside = strncmp(s, END, strlen(END)) != 0;
			continue;
		}
		p = s + 1;
		if (readint(&p, &id) != 0 || p != end || id < 0 || id > MAXID)
			error("%s: want the number of a template, not %.*s",
			    file, (int)strcspn(s, "\r\n"), s);
		taken[id] = 1;
		inside = 1;
	}
	if (s != NULL || inside)
		error("%s: the last template has no end", file);
	free(table);
}

/*
 * blank returns the length of the space, comment or directive at s.
 */
static size_t
blank(const char *s)
{
	const char *end;

	if (*s == '#' || strncmp(s, "//", 2) == 0)
		return strcspn(s, "\n");
	if (strncmp(s, "/*", 2) == 0) {
		end = strstr(s + 2, "*/");
		return end != NULL ? (size_t)(end - s) + 2 : strlen(s);
	}
	return strspn(s, " \t\r\n");
}

/*
 * span returns the length of the word at s.
 */
static size_t
span(const char *s)
{
	size_t n;

	n = 1;
	if (*s == '"' || *s == '\'') {
		while (s[n] != *s && s[n] != '\0')
			n += s[n] == '\\' && s[n + 1] != '\0' ? 2 : 1;
		return n + (s[n] != '\0');
	}
	if (isalnum((unsigned char)*s) || *s == '_') {
		while (isalnum((unsigned char)s[n]) || s[n] == '_' ||
		    (s[n] == '.' && isdigit((unsigned char)*s)))
			n++;
	}
	return n;
}

static void
addword(const char *s, size_t n, int lineno)
{
	words = grow(words, (size_t)nwords, sizeof *words);
	words[nwords].s = s;
	words[nwords].n = (int)n;
	words[nwords++].lineno = lineno;
}

/*
 * match returns the place behind the words of s if they stand at i, or -1.
 */
static int
match(int i, const char *s)
{
	size_t n;

	for (; i >= 0 && *s != '\0'; s += n + strspn(s + n, " ")) {
		n = strcspn(s, " ");
		if (i >= nwords || (size_t)words[i].n != n ||
		    strncmp(words[i].s, s, n) != 0)
			return -1;
		i++;
	}
	return i;
}

/*
 * is reports whether the words of s stand at i.
 */
static int
is(int i, const char *s)
{
	return match(i, s) >= 0;
}

/*
 * after returns the place behind the next words of s from i on, or -1. A dot
 * before them makes them part of something else.
 */
static int
after(int i, const char *s)
{
	for (; i < nwords; i++) {
		if (is(i, s) && !is(i - 1, "."))
			return match(i, s);
	}
	return -1;
}

/*
 * need returns i, the place of something that each class must have.
 */
static int
need(int i, const char *what)
{
	if (i < 0)
		error("%s: there is no %s", path, what);
	return i;
}

/*
 * lookup returns what a table has for the word at i, or NULL.
 */
static const char *
lookup(const char *const table[][2], size_t n, int i)
{
	size_t k;

	for (k = 0; k < n; k++) {
		if (is(i, table[k][0]))
			return table[k][1];
	}
	return NULL;
}

/*
 * closing returns the place behind the bracket that closes the one at i.
 */
static int
closing(int i)
{
	const char *close, *open;
	int depth, j;

	open = is(i, "(") ? "(" : "{";
	close = is(i, "(") ? ")" : "}";
	depth = 0;
	for (j = i; j < nwords; j++) {
		depth += is(j, open) - is(j, close);
		if (depth == 0)
			return j + 1;
	}
	bad(i, "a bracket that ends");
	return -1;
}

/*
 * isconditional reports whether the statement at i has a condition.
 */
static int
isconditional(int i)
{
	return is(i, "else") || is(i, "if (") || is(i, "switch (") ||
	    is(i, "for (") || is(i, "foreach (") || is(i, "while (");
}

/*
 * dropconditions takes the statements with a condition out, so that the others
 * hold for every creature of the class. Of the two values in Core.AOS ? a : b
 * it keeps b, the one for servers before Age of Shadows.
 */
static void
dropconditions(void)
{
	int i, n;

	n = 0;
	for (i = 0; i < nwords;) {
		if (is(i, "Core . AOS ?")) {
			i = need(after(i, ":"), "value for older servers");
			continue;
		}
		if (!isconditional(i)) {
			words[n++] = words[i++];
			continue;
		}
		while (isconditional(i))
			i = is(i, "else") ? i + 1 : closing(i + 1);
		if (is(i, "{"))
			i = closing(i);
		else {
			while (i < nwords && !is(i, ";"))
				i++;
		}
	}
	words[n] = words[nwords];
	nwords = n;
}

/*
 * readclass reads the words of a class.
 */
static void
readclass(void)
{
	const char *s;
	size_t i, n;
	int lineno;

	free(source);
	source = readstring(path);
	nwords = 0;
	lineno = 1;
	for (s = source; *s != '\0'; s += n) {
		n = blank(s);
		if (n == 0) {
			n = span(s);
			addword(s, n, lineno);
		}
		for (i = 0; i < n; i++)
			lineno += s[i] == '\n';
	}
	addword(s, 0, lineno);
	nwords--;
	dropconditions();
}

/*
 * number returns the number at i times scale.
 */
static int
number(int i, int scale)
{
	char *end;
	double x;
	int sign;

	sign = 1;
	if (is(i, "-")) {
		sign = -1;
		i++;
	}
	x = strtod(words[i].s, &end) * scale;
	if (words[i].n == 0 || end != words[i].s + words[i].n || !(x <= MAXNUM))
		bad(i, "a number");
	return sign * (int)(x + 0.5);
}

/*
 * range reads the lowest and the highest number at i, or one for both.
 */
static void
range(int i, int scale, int *lo, int *hi)
{
	*lo = number(i, scale);
	*hi = is(i + 1, ",") ? number(i + 2, scale) : *lo;
	if (*lo < 0 || *lo > *hi)
		bad(i, "a range");
}

/*
 * count reads how many there are of something from i to the end of a call, one
 * if it does not say. Random takes the lowest number and how many there are to
 * choose from.
 */
static void
count(int i, int *lo, int *hi)
{
	int j;

	if (is(i, ","))
		i++;
	j = match(i, "Utility . Random (");
	if (is(i, ")")) {
		*lo = *hi = 1;
	} else if (j >= 0 && is(j + 1, ",")) {
		*lo = number(j, 1);
		*hi = *lo + number(j + 2, 1) - 1;
	} else {
		j = match(i, "Utility . RandomMinMax (");
		range(j >= 0 ? j : i, 1, lo, hi);
	}
}

/*
 * choice reads the numbers at i that a class chooses from, up to MAXCHOICE, and
 * returns how many there are.
 */
static int
choice(int i, int *list)
{
	const char *sep;
	int j, n;

	j = match(i, "Utility . RandomList (");
	sep = j >= 0 ? "," : ":";
	if (j < 0)
		j = match(i, "Utility . RandomBool ( ) ?");
	if (j < 0)
		j = i;
	for (n = 0;; j += 2) {
		if (n == MAXCHOICE)
			bad(j, "at most 8 numbers");
		list[n] = number(j, 1);
		if (list[n++] < 0)
			bad(j, "a number from 0 to 65535");
		if (!is(j + 1, sep))
			return n;
	}
}

/*
 * string returns the word at i, a string that can go into a template as it is.
 */
static const Word *
string(int i)
{
	const Word *w;

	w = &words[i];
	if (w->n < 3 || w->s[0] != '"' || w->s[w->n - 1] != '"' ||
	    strcspn(w->s + 1, "\"\\<>\n") != (size_t)w->n - 2)
		bad(i, "a string");
	return w;
}

/*
 * dice returns a number from lo to hi as the server rolls it. The next call
 * overwrites it.
 */
static const char *
dice(int lo, int hi)
{
	static char s[32];

	if (lo == hi)
		snprintf(s, sizeof s, "%d", lo);
	else
		snprintf(s, sizeof s, "1d%d%+d", hi - lo + 1, lo - 1);
	return s;
}

/*
 * field prints a line of a template.
 */
static void
field(const char *name, const char *fmt, ...)
{
	va_list ap;

	printf("<%-15s", name);
	va_start(ap, fmt);
	vprintf(fmt, ap);
	va_end(ap);
	puts(">");
}

/*
 * putbody prints the bodies to choose from, each as the oldest client draws it,
 * and returns their hue. A mount gives its body to its base class.
 */
static int
putbody(void)
{
	const Body *b;
	int hue, i, j, list[MAXCHOICE], n;

	i = after(0, "Body =");
	if (i < 0)
		i = after(0, ": base ( name ,");
	n = choice(need(i, "body"), list);
	hue = 0;
	printf("<%-15sNORMAL {", "type");
	for (i = 0; i < n; i++) {
		b = older(list[i]);
		if (b == NULL) {
			printf(" %d 1", list[i]);
			continue;
		}
		for (j = 1; j < b->n - 1; j++)
			printf(" %d 1", b->num[j]);
		hue = b->num[b->n - 1];
	}
	puts(" }>");
	return hue;
}

/*
 * puthue prints the hues to choose from, or the one of the body if the class
 * has none.
 */
static void
puthue(int hue)
{
	const char *name;
	int i, j, list[MAXCHOICE], n;

	i = after(0, "Hue =");
	j = match(i, "Utility .");
	name = lookup(hues, NELEM(hues), j);
	if (name != NULL) {
		field(is(j + 1, "( ) | 0x8000") ? "partialhue" : "hue", "%s",
		    name);
		return;
	}
	n = 1;
	list[0] = hue;
	if (i >= 0)
		n = choice(i, list);
	if (n == 1 && list[0] == 0)
		return;
	printf("<%-15s{", "hue");
	for (j = 0; j < n; j++)
		printf(" %d %d 1", list[j], list[j]);
	puts(" }>");
}

/*
 * putname prints the name of a creature. A class that takes one from a list of
 * RunUO's gives its kind, and one that takes it from its own list gives the
 * first. A mount gives its name to its other constructor.
 */
static void
putname(void)
{
	const Word *w;
	int i;

	i = after(0, "Name = NameList . RandomName (");
	if (i >= 0) {
		w = string(i);
		field("realname", "\"%s %.*s", strchr("aeiou", w->s[1]) !=
		    NULL ? "an" : "a", w->n - 1, w->s + 1);
		return;
	}
	i = after(0, "m_Names = new string [ ] {");
	if (i < 0)
		i = after(0, "Name =");
	if (i < 0)
		i = after(0, ": this (");
	w = string(need(i, "name"));
	field("realname", "%.*s", w->n, w->s);
}

/*
 * putcorpse prints what stands between the article and the word corpse in the
 * name of a corpse, as the server adds both.
 */
static void
putcorpse(void)
{
	const char *end, *s;
	int i;

	i = after(0, "CorpseName (");
	if (i < 0)
		return;
	s = string(i)->s + 1;
	if (strncmp(s, "a ", 2) == 0 || strncmp(s, "an ", 3) == 0)
		s = strchr(s, ' ') + 1;
	end = strstr(s, " corpse\"");
	if (end == NULL || end > words[i].s + words[i].n)
		bad(i, "the name of a corpse");
	field("corpsename", "\"%.*s\"", (int)(end - s), s);
}

/*
 * isevil reports whether a creature attacks people.
 */
static int
isevil(void)
{
	return after(0, "FightMode . Closest") >= 0;
}

/*
 * eats reports whether a creature eats a kind of food. One that players can
 * tame eats meat if its class does not say.
 */
static int
eats(const char *food)
{
	int i;

	i = after(0, "FavoriteFood { get { return");
	if (i < 0)
		return after(0, "MinTameSkill =") >= 0 &&
		    strcmp(food, "Meat") == 0;
	for (; !is(i, food); i++) {
		if (i == nwords || is(i, ";"))
			return 0;
	}
	return 1;
}

/*
 * sound returns the number of a sound, or -1 if there is none, as RunUO does.
 */
static int
sound(size_t k)
{
	int i;

	i = after(0, sounds[k][0]);
	if (i >= 0)
		return number(i, 1);
	i = after(0, "BaseSoundID =");
	return i >= 0 ? number(i, 1) + (int)k : -1;
}

/*
 * circle returns the highest circle of spells for a skill in magery, which has
 * a scale of 1000, by the rule of RunUO.
 */
static int
circle(int magery)
{
	int n;

	n = (magery + 200) * 7 / 1000;
	return n < 8 ? n : 8;
}

/*
 * putnature prints how a creature behaves. The scripts read the variables:
 * tame.m asks for a skill of 12 times petCanTame, give or take 250, where RunUO
 * asks for at least MinTameSkill.
 */
static void
putnature(void)
{
	const char *poison;
	int hi, i, lo;
	size_t k;

	field("alignment", isevil() ? "EVIL" : "NEUTRAL");
	if (isevil())
		field("notoriety", "-125");
	if (isevil() && after(0, "OppositionGroup . FeyAndUndead") >= 0)
		field("fleeval", "255");
	if (after(0, "CanFly { get { return true") >= 0)
		field("movetype", "MT_FLYING");
	if (after(0, "DisallowAllMoves { get { return true") >= 0)
		field("movetype", "MT_NONMOVER");
	if (after(0, "CanSwim = true") >= 0)
		field("movetype", after(0, "CantWalk = true") >= 0 ?
		    SWIMMER : "MT_AMPHIBIOUS");
	i = after(0, "MinTameSkill =");
	if (i >= 0) {
		field("objvar", "int petCanTame %d",
		    (number(i, 10) + 249) / 12);
		if (sound(0) >= 0)
			field("objvar", "int petAckSfx %d", sound(0));
		if (sound(3) >= 0)
			field("objvar", "int petRefuseSfx %d", sound(3));
	}
	i = after(0, "HitPoison { get { return");
	if (i >= 0) {
		poison = lookup(poisons, NELEM(poisons), match(i, "Poison ."));
		if (poison == NULL)
			bad(i, "a poison");
		field("objvar", "int poison_hit_strength %s", poison);
		field("script", "poiscreature");
	}
	if (after(0, "AIType . AI_Mage") >= 0) {
		i = after(0, "SetSkill ( SkillName . Magery ,");
		range(need(i, "skill in magery"), 10, &lo, &hi);
		field("objvar", "int spellCastersLevel %s",
		    dice(circle(lo), circle(hi)));
		field("script", "spellai");
	}
	if (after(0, "HasBreath { get { return true") >= 0)
		field("script", "dragonai");
	if (after(0, "CanRummageCorpses { get { return true") >= 0)
		field("script", "loot");
	field("script", "monster");
	for (k = 0; k < NELEM(sounds); k++) {
		if (sound(k) >= 0)
			field(sounds[k][1], "%d", sound(k));
	}
}

/*
 * putskills prints the statistics and the skills. A creature has half the armor
 * that it has in RunUO.
 */
static void
putskills(void)
{
	const char *skill;
	int hi, i, lo;
	size_t k;

	for (k = 0; k < NELEM(stats); k++) {
		i = after(0, stats[k].call);
		if (i < 0 && stats[k].other != NULL) {
			field(stats[k].field, "%s", stats[k].other);
			continue;
		}
		range(need(i, stats[k].field), 1, &lo, &hi);
		field(stats[k].field, "%s", dice(lo * stats[k].num /
		    stats[k].den, hi * stats[k].num / stats[k].den));
	}
	i = after(0, "VirtualArmor =");
	if (i >= 0)
		field("naturalac", "%d", number(i, 1) / 2);
	for (i = 0; (i = after(i, "SetSkill ( SkillName .")) >= 0;) {
		skill = lookup(skills, NELEM(skills), i);
		if (skill == NULL || !is(i + 1, ","))
			continue;
		range(i + 2, 10, &lo, &hi);
		field("sk", "%s %s", skill, dice(lo, hi));
	}
}

/*
 * putgoods prints what a creature carries: the goods, a hue of 0 0, how many
 * there are, and SELFCONTAINED for what lies in the creature itself. It wears
 * its first backpack.
 */
static void
putgoods(void)
{
	const char *name;
	int hi, i, ispack, lo, worn;
	size_t k;

	worn = 0;
	for (i = 0; (i = after(i, "AddLoot ( LootPack .")) >= 0;) {
		name = lookup(treasures, NELEM(treasures), i);
		if (name == NULL)
			continue;
		ispack = strstr(name, "_backpack") != NULL;
		for (count(i + 1, &lo, &hi); hi > 0; hi--) {
			field("eq", "%s 0 0 1%s", name,
			    ispack && !worn ? "" : " SELFCONTAINED");
			worn |= ispack;
		}
	}
	for (k = 0; k < NELEM(goods); k++) {
		for (i = 0; (i = after(i, goods[k][0])) >= 0;) {
			count(i, &lo, &hi);
			field("eq", "%s 0 0 %s SELFCONTAINED", goods[k][1],
			    dice(lo, hi));
		}
	}
}

/*
 * putresources prints what a creature eats and what its corpse gives. Five
 * units of meat make a rib.
 */
static void
putresources(void)
{
	int i;
	size_t k;

	for (k = 0; k < NELEM(foods); k++) {
		if (eats(foods[k][0]))
			field("resource", "food %s", foods[k][1]);
	}
	i = after(0, "Meat { get { return");
	if (i >= 0)
		field("resource", "production %d 0 %s", 5 * number(i, 1),
		    isevil() || eats("Meat") ? "CARNIVOREMEAT" : "MEAT");
	i = after(0, "Hides { get { return");
	if (i >= 0)
		field("resource", "production %d 0 LEATHER", number(i, 1));
	i = after(0, "Feathers { get { return");
	if (i >= 0)
		field("resource", "production %d 0 FEATHERS", number(i, 1));
}

static void
puttemplate(int id)
{
	const Word *name;

	name = &words[need(after(0, "public class"), "class")];
	printf("<%d>\n", id);
	printf("# %.*s\n", name->n, name->s);
	puthue(putbody());
	field("sex", "OTHER");
	putname();
	putcorpse();
	putnature();
	putskills();
	putgoods();
	putresources();
	puts(END);
}

int
main(int argc, char *argv[])
{
	Lines l;
	char *s;
	int id;

	if (getopt(argc, argv, "") != -1 || argc - optind != 4)
		usage();
	argv += optind;
	openlines(&l, argv[0]);
	readbodies(argv[2]);
	copytable(argv[3]);
	while ((s = nextline(&l)) != NULL) {
		if (*s == '#' || *s == '\0')
			continue;
		if (readint(&s, &id) != 0 || id < 0 || id > MAXID)
			badline(&l, "a number up to 4095");
		if (taken[id])
			badline(&l, "a number without a template");
		taken[id] = 1;
		s += strspn(s, " \t");
		if (*s == '\0')
			badline(&l, "a class");
		path = format("%s/%s", argv[1], s);
		readclass();
		puttemplate(id);
		free(path);
	}
	flush();
	return 0;
}
