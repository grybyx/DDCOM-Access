/* DDAccess: the two arcade games inside the emulator.
 * Everything is read from the emulated memory (big endian, 68000 address A at base + A):
 * players, enemies, bosses, items, boxes, dialogue windows, path choices, shop texts.
 * Memory layout: own analysis of the arcade programs; field names of Shadow over Mystara partly
 * after the public documentation of yves-chevallier/shadow-over-mystara (see THIRD_PARTY_NOTICES). */
#include "mod.h"

#define TOD 0
#define SOM 1
#define A5 0xFF8000u

static u8* B;
static u8* V;      /* video memory, address 0x900000 at V[0] */
static int G;

static int r8(u32 a) { return B[a]; }
static int r16(u32 a) { return (B[a] << 8) | B[a + 1]; }
static int s16(u32 a) { return (short)((B[a] << 8) | B[a + 1]); }
static u32 r32(u32 a) { return ((u32)B[a] << 24) | ((u32)B[a + 1] << 16) | ((u32)B[a + 2] << 8) | B[a + 3]; }
static void w16(u32 a, int v) { B[a] = (u8)(v >> 8); B[a + 1] = (u8)v; }
static int v16(u32 a) { a -= 0x900000; return (V[a] << 8) | V[a + 1]; }
static int bcd(u32 v) { int r = 0, m = 1; while (v) { r += (int)(v & 15) * m; m *= 10; v >>= 4; } return r; }
static int iabs(int v) { return v < 0 ? -v : v; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ------------------------------------------------------------------ names */
typedef struct { const char* de; const char* dep; const char* en; const char* enp; u8 flags; } Name;   /* flags: 1 ranged, 2 boss */
static const Name N_SOM[] = {
    { "Kobold", "Kobolde", "Kobold", "kobolds", 0 }, { "Skelett", "Skelette", "Skeleton", "skeletons", 0 },
    { "Troglodyt", "Troglodyten", "Troglodyte", "troglodytes", 0 }, { "Bogen-Gnoll", "Bogen-Gnolle", "Bow Gnoll", "bow gnolls", 1 },
    { "Eulenbär", "Eulenbären", "Owlbear", "owlbears", 0 }, { "Ghul", "Ghule", "Ghoul", "ghouls", 0 },
    { "Höllenhund", "Höllenhunde", "Hellhound", "hellhounds", 1 }, { "Wyvern", "Wyvern", "Wyvern", "wyverns", 0 },
    { "Gargyl", "Gargyle", "Gargoyle", "gargoyles", 0 }, { "Riesenkäfer", "Riesenkäfer", "Giant Beetle", "giant beetles", 0 },
    { "Riesenskorpion", "Riesenskorpione", "Giant Scorpion", "giant scorpions", 0 }, { "Schlammgolem", "Schlammgolems", "Mud Golem", "mud golems", 0 },
    { "Schattenelf", "Schattenelfen", "Shadow Elf", "shadow elves", 1 }, { "Schattenelf", "Schattenelfen", "Shadow Elf", "shadow elves", 1 },
    { "Schattenelf", "Schattenelfen", "Shadow Elf", "shadow elves", 1 }, { "Schattenelf", "Schattenelfen", "Shadow Elf", "shadow elves", 1 },
    { "Axt-Gnoll", "Axt-Gnolle", "Axe Gnoll", "axe gnolls", 0 }, { "Troll", "Trolle", "Troll", "trolls", 0 },
    { "Goblin", "Goblins", "Goblin", "goblins", 0 }, { "Goblin", "Goblins", "Goblin", "goblins", 0 },
    { "Goblin-Karren", "Goblin-Karren", "Goblin cart", "goblin carts", 0 }, { "Wyvern", "Wyvern", "Wyvern", "wyverns", 0 },
};
/* the order is the one of the name table at 0x1a01a, by the type of the enemy */
static const Name N_TOD[] = {
    { "Kobold", "Kobolde", "Kobold", "kobolds", 0 }, { "Skelett", "Skelette", "Skeleton", "skeletons", 0 },
    { "Höllenhund", "Höllenhunde", "Hellhound", "hellhounds", 1 }, { "Eulenbär", "Eulenbären", "Owlbear", "owlbears", 0 },
    { "Troglodyt", "Troglodyten", "Troglodyte", "troglodytes", 0 }, { "Axt-Gnoll", "Axt-Gnolle", "Axe Gnoll", "axe gnolls", 0 },
    { "Feuerkäfer", "Feuerkäfer", "Fire Beetle", "fire beetles", 0 }, { "Skorpion", "Skorpione", "Scorpion", "scorpions", 0 },
    { "Ghul", "Ghule", "Ghoul", "ghouls", 0 }, { "Sporenpilz", "Sporenpilze", "Blast Spore", "blast spores", 0 },
    { "Oger", "Oger", "Ogre", "ogres", 0 }, { "Troll", "Trolle", "Troll", "trolls", 0 },
    { "Bogen-Gnoll", "Bogen-Gnolle", "Bow Gnoll", "bow gnolls", 1 }, { "Ghul", "Ghule", "Ghoul", "ghouls", 0 },
    { "Höllenhund", "Höllenhunde", "Hellhound", "hellhounds", 1 }, { "Oger-Anführer", "Oger-Anführer", "Ogre Leader", "ogre leaders", 2 },
    { "Mantikor", "Mantikore", "Manticore", "manticores", 3 }, { "Displacer Beast", "Displacer Beasts", "Displacer Beast", "displacer beasts", 2 },
    { "Troll-Anführer", "Troll-Anführer", "Troll Leader", "troll leaders", 2 }, { "Schwarzer Drache", "Schwarze Drachen", "Black Dragon", "black dragons", 3 },
    { "Schattenelf", "Schattenelfen", "Shadow Elf", "shadow elves", 3 }, { "Roter Drache", "Rote Drachen", "Red Dragon", "red dragons", 3 },
    { "Betrachter", "Betrachter", "Beholder", "beholders", 3 }, { "Schlammgolem", "Schlammgolems", "Mud Golem", "mud golems", 0 },
    { "Deimos", "Deimos", "Deimos", "Deimos", 3 },
};
typedef struct { u8 kind; Name n; } BossName;
static const BossName N_BOSS[] = {   /* life bar names at 0xd6232 */
    { 0, { "Oger", 0, "Ogre", 0, 2 } },
    { 1, { "Displacer Beast", 0, "Displacer Beast", 0, 2 } },
    { 2, { "Skorpionmensch", 0, "Man Scorpion", 0, 2 } },
    { 3, { "Harpyie", 0, "Harpy", 0, 2 } },
    { 4, { "Chimäre", 0, "Chimera", 0, 3 } },
    { 5, { "Ezerhorden", 0, "Ezerhorden", 0, 2 } },
    { 6, { "Mantikor", 0, "Manticore", 0, 3 } },
    { 7, { "Dunkler Krieger", 0, "Dark Warrior", 0, 2 } },
    { 8, { "Dunkler Krieger", 0, "Dark Warrior", 0, 2 } },
    { 9, { "Kriegsmaschine", 0, "War Machine", 0, 3 } },
    { 10, { "Nagpa", 0, "Nagpa", 0, 3 } },
    { 11, { "Frostsalamander", 0, "Frost Salamander", 0, 3 } },
    { 12, { "Flammensalamander", 0, "Flame Salamander", 0, 3 } },
    { 13, { "Schwarzer Drache", 0, "Black Dragon", 0, 3 } },
    { 14, { "Grüner Drache", 0, "Green Dragon", 0, 3 } },
    { 15, { "Roter Drache", 0, "Red Dragon", 0, 3 } },
    { 16, { "Betrachter", 0, "Beholder", 0, 3 } },
    { 17, { "Tel'Arin", 0, "Tel'Arin", 0, 3 } },
    { 18, { "Lich", 0, "Lich", 0, 3 } },
    { 19, { "Schwarzer Drache", 0, "Black Dragon", 0, 3 } },
    { 20, { "Synn", 0, "Synn", 0, 3 } },
    { 21, { "Begleiter von Tel'Arin", 0, "Companion of Tel'Arin", 0, 2 } },
};
static const Name N_BOSS_ANY = { "Boss", 0, "Boss", 0, 2 };
static const Name N_ENEMY_ANY = { "Gegner", "Gegner", "Enemy", "enemies", 0 };
#define DE (mod_lang() == L_DE)
static const char* nm(const Name* n, int plural) { return DE ? (plural && n->dep ? n->dep : n->de) : (plural && n->enp ? n->enp : n->en); }

typedef struct { const char* de; const char* en; } DE2;
#define PICK(x) (DE ? (x).de : (x).en)
static const DE2 CLS_SOM[] = { { "Kämpfer", "Fighter" }, { "Kleriker", "Cleric" }, { "Elfe", "Elf" }, { "Zwerg", "Dwarf" }, { "Zauberkundiger", "Magic-User" }, { "Dieb", "Thief" } };
static const DE2 CLS_TOD[] = { { "Kämpfer", "Fighter" }, { "Kleriker", "Cleric" }, { "Elfe", "Elf" }, { "Zwerg", "Dwarf" } };

/* Tower of Doom: names of things on the ground / picked up */
static const DE2 TOD_THING[] = {
    { "10 Goldmünzen", "10 gold pieces" }, { "50 Goldmünzen", "50 gold pieces" }, { "10 Silbermünzen", "10 silver pieces" }, { "50 Silbermünzen", "50 silver pieces" },
    { "Achat", "Agate" }, { "Onyx", "Onyx" }, { "Granat", "Garnet" }, { "Aquamarin", "Aquamarine" }, { "Opal", "Opal" }, { "Smaragd", "Emerald" }, { "Diamant", "Diamond" },
    { "Wandteppich", "Tapestry" }, { "Parfüm", "Perfume" }, { "Buch", "Book" }, { "Armband", "Bracelet" }, { "Brosche", "Brooch" }, { "Fußkettchen", "Anklet" },
    { "Halskette", "Necklace" }, { "Tiara", "Tiara" }, { "Orb", "Orb" }, { "Ohrring", "Earring" }, { "Figur", "Figurine" },
    { "Ring des magischen Geschosses", "Ring of Magic Missile" }, { "Ring des Feuerballs", "Ring of Fire Ball" }, { "Ring des Blitzes", "Ring of Lightning Bolt" },
    { "Ring der Unsichtbarkeit", "Ring of Invisibility" }, { "Ring der Verwandlung", "Ring of Polymorph Others" }, { "Ring der Heilung", "Ring of Cure Serious Wounds" },
    { "Ring des Dauerlichts", "Ring of Continual Light" },
    { "Rote Schriftrolle Magisches Geschoss", "Red scroll Magic Missile" }, { "Rote Schriftrolle Feuerball", "Red scroll Fire Ball" }, { "Rote Schriftrolle Blitz", "Red scroll Lightning Bolt" },
    { "Rote Schriftrolle Verwandlung", "Red scroll Polymorph Others" }, { "Rote Schriftrolle Eissturm", "Red scroll Ice Storm" }, { "Rote Schriftrolle Todeswolke", "Red scroll Cloud Kill" }, { "Rote Schriftrolle Unsichtbarkeit", "Red scroll Invisibility" },
    { "Blaue Schriftrolle Stöcke zu Schlangen", "Blue scroll Sticks to Snakes" }, { "Blaue Schriftrolle Schlagkraft", "Blue scroll Striking" }, { "Blaue Schriftrolle Person festhalten", "Blue scroll Hold Person" },
    { "Blaue Schriftrolle Schwere Wunden heilen", "Blue scroll Cure Serious Wounds" }, { "Blaue Schriftrolle Dauerlicht", "Blue scroll Continual Light" },
    { "Dolch", "Dagger" }, { "Pfeile plus 1", "Arrows plus 1" }, { "Wurfhammer", "Hammer" }, { "Brennendes Öl", "Burning Oil" }, { "Heiltrank", "Healing Potion" }, { "Großer Heiltrank", "Super Healing Potion" },
    { "Ring des Feuerschutzes", "Fire Resistance Ring" }, { "Schutzring plus 1", "Protection Ring plus 1" }, { "Schutzring plus 2", "Protection Ring plus 2" }, { "Stiefel der Schnelligkeit", "Boots of Speed" },
    { "Handschuhe der Ogerkraft", "Gauntlets of Ogre Power" }, { "Schlüssel", "Key" }, { "Fass", "Barrel" }, { "Kiste", "Box" }, { "Truhe", "Chest" }, { "Stuhl", "Chair" }, { "Felsbrocken", "Rock" }, { "Schild", "Shield" },
};
/* Tower of Doom: inventory */
static const DE2 TOD_INV[] = {
    { "Dolch", "Dagger" }, { "Hammer", "Hammer" }, { "Pfeil plus 1", "Arrow plus 1" }, { "Brennendes Öl", "Burning Oil" },
    { "Ring des magischen Geschosses", "Ring of Magic Missile" }, { "Ring der Unsichtbarkeit", "Ring of Invisibility" }, { "Ring des Feuerballs", "Ring of Fire Ball" }, { "Ring des Blitzes", "Ring of Lightning Bolt" }, { "Ring der Verwandlung", "Ring of Polymorph Others" },
    { "Ring des Dauerlichts", "Ring of Continual Light" }, { "Ring der Heilung", "Ring of Cure Serious Wounds" }, { "Schwere Wunden heilen", "Cure Serious Wounds" }, { "Person festhalten", "Hold Person" },
    { "Dauerlicht", "Continual Light" }, { "Stöcke zu Schlangen", "Sticks to Snakes" }, { "Zauber", "Spell" },
    { "Magisches Geschoss", "Magic Missile" }, { "Unsichtbarkeit", "Invisibility" }, { "Feuerball", "Fire Ball" }, { "Eissturm", "Ice Storm" }, { "Todeswolke", "Cloud Kill" },
    { "Verwandlung", "Polymorph Others" }, { "Blitz", "Lightning Bolt" }, { "Schlagkraft", "Striking" }, { "leer", "empty" },
};
/* Tower of Doom: signs and messages, number of the text (table 0x48314) */
static const DE2 TOD_SIGN[] = {
    { "Dein Schutzring plus 1 ist verloren.", "Your ring of protection plus 1 has been lost." }, { "Dein Schutzring plus 2 ist verloren.", "Your ring of protection plus 2 has been lost." },
    { "Deine Stiefel der Schnelligkeit sind kaputt.", "Your boots of speed have been damaged." }, { "Deine Handschuhe der Ogerkraft sind kaputt.", "Your gauntlets of ogre power have been damaged." },
    { "Elfische Schrift.", "Elven language." }, { "Zwergische Schrift.", "Dwarven language." }, { "Nach Darokin, Pfeil.", "Darokin, arrow." },
    { "Die Fackel der Göttin bringt Unglück.", "The goddess's torch brings misfortune." }, { "Das Buch der Göttin bringt Schätze.", "The goddess's book brings treasure." },
    { "Das Unglück kommt bei Sonnenaufgang.", "Misfortune comes at sunrise." }, { "Reichtum liegt dort, wo die Sonne untergeht.", "Wealth lies where the sun sets." },
    { "Die Falle ist links von dir. Unterschrift: Lügner.", "The trap is to your left. Signed: Liar." }, { "Die Falle ist rechts von dir. Unterschrift: ehrlicher Mensch.", "The trap is to your right. Signed: Honest person." },
    { "Wahrer Reichtum ist in deinem Herzen.", "True wealth is in your heart." }, { "Wahrer Reichtum ist in deinem Herzen.", "True wealth is in your heart." },
    { "Die Fackel der Göttin bringt Reichtum.", "The goddess's torch brings wealth." }, { "Das Buch der Göttin bringt den Tod.", "The goddess's book brings death." },
    { "Das Unglück kommt bei Sonnenuntergang.", "Misfortune comes at sunset." }, { "Reichtum liegt dort, wo die Sonne aufgeht.", "Wealth lies where the sun rises." },
    { "Die Falle ist rechts von dir. Unterschrift: Lügner.", "The trap is to your right. Signed: Liar." }, { "Die Falle ist links von dir. Unterschrift: ehrlicher Mensch.", "The trap is to your left. Signed: Honest person." },
    { "Hüte dich vor deinem Herzen.", "Watch out for your heart." }, { "Hüte dich vor deinem Herzen.", "Watch out for your heart." },
    { "Aushilfe gesucht. Gasthaus zum Schattendrachen.", "Help wanted. Shady Dragon Inn." }, { "Parken verboten.", "No parking." }, { "Du hast die Falle entschärft.", "You've neutralized the trap." },
    { "Abenteurer gesucht. Corwyn Linton.", "Adventurers wanted. Corwyn Linton." }, { "Sei demütig.", "Humble yourself." }, { "Zur Festung Runnels.", "Fort Runnels." }, { "Vorsicht, Steinschlag.", "Watch for falling rocks." },
    { "Schatz eines Toten.", "Treasure of dead person." }, { "Die Wahrheit ist dein Herz.", "The truth is your heart." }, { "Das Feuer nicht füttern.", "Don't feed the fire." }, { "Leer.", "Empty." },
};
static const char* tod_thing(int code) { return code >= 0 && code < (int)(sizeof TOD_THING / sizeof TOD_THING[0]) ? PICK(TOD_THING[code]) : 0; }

typedef struct { u8 id; DE2 n; } IdName;
static const IdName SOM_ITEM[] = {
    { 0x20, { "Silberdolch", "Silver Dagger" } }, { 0x21, { "Dolch", "Dagger" } }, { 0x22, { "Silberdolch", "Silver Dagger" } }, { 0x23, { "Pfeil", "Arrow" } },
    { 0x24, { "Besonderer Pfeil", "Special Arrow" } }, { 0x25, { "Silberpfeil", "Silver Arrow" } }, { 0x26, { "Besonderer Pfeil", "Special Arrow" } },
    { 0x27, { "Brennendes Öl", "Burning Oil" } }, { 0x28, { "Große Ölflasche", "Large Burning Oil" } }, { 0x29, { "Wurfhammer", "Hammer" } }, { 0x2D, { "Schild", "Shield" } }, { 0x56, { "leer", "empty" } },
    { 0x0B, { "Magisches Geschoss", "Magic Missile" } }, { 0x0C, { "Blitzstrahl", "Lightning Bolt" } }, { 0x0D, { "Feuerball", "Fire Ball" } }, { 0x0F, { "Elementar beschwören", "Conjure Elemental" } }, { 0x13, { "Schwerkraft umkehren", "Reverse Gravity" } },
    { 0x15, { "Meteorschwarm", "Meteor Swarm" } }, { 0x16, { "Machtwort Tod", "Power Word Kill" } }, { 0x1B, { "Heiliges Wort", "Holy Word" } }, { 0x1C, { "Erdbeben", "Earthquake" } },
};
static const char* som_item(int id) {
    int i;
    for (i = 0; i < (int)(sizeof SOM_ITEM / sizeof SOM_ITEM[0]); i++) if (SOM_ITEM[i].id == id) return PICK(SOM_ITEM[i].n);
    return 0;
}

/* ------------------------------------------------------------------ objects */
typedef struct { int act, cls, x, h, z, face, hp, max, silver, level, free, down; u32 a; } Player;
typedef struct { int slot, x, h, z, hp, max, boss, ranged, kind; const Name* n; u32 a; } Foe;
typedef struct { int id, x, h, z, box, kind, var, sign, no, lock; char name[110]; } Thing;

static void read_player(int p, Player* o) {
    memset(o, 0, sizeof *o);
    if (G == SOM) {
        u32 a = 0xFF85DE + 0x200 * p;
        o->a = a; o->act = r8(a) != 0;
        o->cls = clampi(r8(a + 3) >> 1, 0, 5);
        o->x = s16(a + 8); o->h = s16(a + 0xC); o->z = s16(a + 0x10);
        o->face = r8(a + 0x2C) == 0x20 ? 1 : -1;   /* 0x20 = right (test of 30.12.) */
        o->max = s16(a + 0x60); o->hp = s16(a + 0x62);
        o->silver = bcd(r32(a + 0x114)); o->level = r8(a + 0x10C);
        o->free = r8(a + 4) == 2; o->down = r8(a + 4) == 4;
    } else {
        u32 a = 0xFF86C8 + 0x100 * p;
        o->a = a; o->act = r8(a) != 0;
        o->cls = clampi(r8(a + 3), 0, 3);
        o->x = s16(a + 8); o->h = s16(a + 0xC); o->z = s16(a + 0x10);
        o->face = r8(a + 0x3C) == 0x20 ? 1 : -1;
        o->max = s16(a + 0x52); o->hp = s16(a + 0x50);
        o->silver = bcd(r32(a + 0x84)); o->level = r8(a + 0x90);
        o->free = r8(a + 4) == 2; o->down = r16(a + 4) == 0x230;
    }
}

static int read_foes(Foe* f, int cap) {
    int n = 0, i;
    if (G == SOM) {
        for (i = 0; i < 25 && n < cap; i++) {
            int boss = i >= 22;
            u32 a = boss ? 0xFFBA1E + 0xC0 * (i - 22) : 0xFFA99E + 0xC0 * i;
            int k = r8(a + 2), j;
            if (!r8(a) || r8(a + 4) == 6 || s16(a + 0x62) <= 0) continue;
            /* no enemies of their own: riders on a cart, parts and shadows of bigger creatures */
            if (!boss && ((k == 19 && s16(a + 0x60) == 1) || (k >= 22 && k <= 26) || k == 28 || s16(a + 0x62) == 0x7FFF)) continue;
            f[n].slot = i; f[n].a = a; f[n].kind = k; f[n].boss = boss;
            f[n].x = s16(a + 8); f[n].h = s16(a + 0xC); f[n].z = s16(a + 0x10); f[n].max = s16(a + 0x60); f[n].hp = s16(a + 0x62);
            f[n].n = &N_ENEMY_ANY;
            if (boss) { f[n].n = &N_BOSS_ANY; for (j = 0; j < (int)(sizeof N_BOSS / sizeof N_BOSS[0]); j++) if (N_BOSS[j].kind == k) f[n].n = &N_BOSS[j].n; }
            else if (k < (int)(sizeof N_SOM / sizeof N_SOM[0])) f[n].n = &N_SOM[k];
            f[n].ranged = f[n].n->flags & 1;
            n++;
        }
    } else {
        for (i = 0; i < 24 && n < cap; i++) {
            u32 a = 0xFFA5C8 + 0xC0 * i;
            int k = r16(a + 0x50);
            if (!r8(a) || s16(a + 0x62) <= 0) continue;
            f[n].slot = i; f[n].a = a; f[n].kind = k;
            f[n].x = s16(a + 8); f[n].h = s16(a + 0xC); f[n].z = s16(a + 0x10); f[n].max = s16(a + 0x60); f[n].hp = s16(a + 0x62);
            f[n].n = k < (int)(sizeof N_TOD / sizeof N_TOD[0]) ? &N_TOD[k] : &N_ENEMY_ANY;
            f[n].boss = (f[n].n->flags & 2) != 0; f[n].ranged = f[n].n->flags & 1;
            n++;
        }
    }
    return n;
}

static int s_me(void);
static int read_things(Thing* t, int cap) {
    int n = 0, i;
    static const DE2 K[] = { { "Schatz", "Treasure" }, { "Verbrauchsgegenstand", "Consumable" }, { "Ausrüstung", "Gear" }, { "Ausrüstung", "Gear" }, { "Gegenstand", "Item" }, { "Münzen", "Coins" } };
    static const u8 SOM_VAR[18] = { 0, 1, 2, 3, 4, 5, 6, 7, 0x21, 0x22, 0x23, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B };   /* table 0xdc1fa */
    static const DE2 WAND = { "Zauberstab oder Schriftrolle", "Wand or scroll" };
    static const DE2 FOOD = { "Essen", "Food" }, POT = { "Trank", "Potion" }, KEY = { "Schlüssel", "Key" }, CH = { "Truhe", "Chest" }, CHL = { "Verschlossene Truhe", "Locked chest" }, CR = { "Kiste oder Fass", "Crate or barrel" };
    static const DE2 SIGN = { "Hinweisschild", "Sign" }, BOX = { "Kiste oder Truhe", "Crate or chest" }, METAL = { "Metalltruhe", "Metal chest" }, LOCK = { ", braucht einen Schlüssel", ", needs a key" }, ELF = { ", nur für die Elfe", ", elf only" }, CLER = { ", nur für den Kleriker", ", cleric only" };
    int cls = G == TOD && s_me() >= 0 ? r8(0xFF86C8 + 0x100 * s_me() + 3) & 15 : -1;
    int keys = G == TOD ? r8(A5 + 0x5C) : 0;       /* shared by all players */
    static const DE2 HAVE = { ", Schlüssel vorhanden", ", you have a key" };
    memset(t, 0, sizeof *t * cap);
    if (G == SOM) {
        for (i = 0; i < 32 && n < cap; i++) {
            u32 a = A5 + 0x62DE + 0x60 * i;
            int k = r8(a + 2), v = r8(a + 3);
            if (!r8(a) || k > 5 || r8(a + 5) != 2) continue;
            t[n].id = i; t[n].box = 0; t[n].kind = k; t[n].var = v; t[n].x = s16(a + 8); t[n].h = s16(a + 0xC); t[n].z = s16(a + 0x10);
            str_cpy(t[n].name, 80, k == 1 && v <= 1 ? PICK(FOOD) : k == 1 && v <= 3 ? PICK(POT) : k == 1 && v == 5 ? PICK(KEY) :
                k == 4 && v < 8 ? PICK(WAND) : k == 4 && v < 18 && som_item(SOM_VAR[v]) ? som_item(SOM_VAR[v]) : PICK(K[k]));
            n++;
        }
        for (i = 0; i < 21 && n < cap; i++) {
            u32 a = A5 + 0x6EDE + 0x80 * i;
            if (!r8(a) || r8(a + 2) != 0) continue;
            t[n].id = 64 + i; t[n].box = 1; t[n].kind = r8(a + 0x60); t[n].var = r8(a + 3); t[n].x = s16(a + 8); t[n].h = s16(a + 0xC); t[n].z = s16(a + 0x10);
            str_cpy(t[n].name, 80, r8(a + 0x60) >= 3 ? (r8(a + 0x61) ? PICK(CHL) : PICK(CH)) : PICK(CR));
            n++;
        }
    } else {
        for (i = 0; i < 16 && n < cap; i++) {
            u32 a = A5 + 0x5FC8 + 0x80 * i;
            int k = r8(a + 2);
            const char* s;
            if (!r8(a) || k > 2) continue;
            t[n].id = i; t[n].box = 0; t[n].kind = k; t[n].var = r8(a + 3); t[n].x = s16(a + 8); t[n].h = s16(a + 0xC); t[n].z = s16(a + 0x10);
            s = tod_thing(r8(a + (k == 0 ? 0x54 : 0x53)));
            str_cpy(t[n].name, 80, s ? s : PICK(K[4]));
            {   /* red scrolls are for the elf, blue ones for the cleric */
                int code = r8(a + (k == 0 ? 0x54 : 0x53));
                if (code >= 29 && code <= 35 && cls != 2) { t[n].no = 1; str_cat(t[n].name, sizeof t[n].name, PICK(ELF)); }
                if (code >= 36 && code <= 40 && cls != 1) { t[n].no = 1; str_cat(t[n].name, sizeof t[n].name, PICK(CLER)); }
            }
            n++;
        }
        for (i = 0; i < 16 && n < cap; i++) {
            u32 a = A5 + 0x67C8 + 0x80 * i;
            if (!r8(a) || (r8(a + 2) != 0 && r8(a + 2) != 3)) continue;
            t[n].id = 64 + i; t[n].box = 1; t[n].kind = r8(a + 2); t[n].var = r8(a + 3); t[n].x = s16(a + 8); t[n].h = s16(a + 0xC); t[n].z = s16(a + 0x10);
            /* kind 3 is a sign: +0x60 number of the text, +0x61 bit per player who has read it. Boxes: +0x60 kind (3 metal), +0x61 needs a key */
            if (r8(a + 2) == 3) { t[n].sign = 1; t[n].no = s_me() >= 0 && ((r8(a + 0x61) >> s_me()) & 1); str_cpy(t[n].name, 80, PICK(SIGN)); }
            else { str_cpy(t[n].name, 80, r8(a + 0x60) >= 3 ? PICK(METAL) : PICK(BOX)); t[n].lock = r8(a + 0x61) && !keys; if (r8(a + 0x61)) str_cat(t[n].name, sizeof t[n].name, keys ? PICK(HAVE) : PICK(LOCK)); }
            n++;
        }
    }
    return n;
}

/* ------------------------------------------------------------------ state */
typedef struct {
    int phase, scene, playing;
    int me, meSeen;
    /* depth direction: +1 = larger value is further back, learned from the stick */
    int zVotes, zSign, lastZ;
    /* own values */
    int hp, silver, level, hpStep, critAt, downSaid;
    int dmg; u32 dmgAt;
    int silverAcc; u32 silverAt;
    int invKey, invQty[256];
    int invInit;
    /* enemies */
    int foeHp[32], foeKind[32], foeNew[32]; u32 foeNewAt; int foeAny; u32 clearAt; int bossStep[32];
    u32 pulseAt, bossPulseAt, itemPulseAt, heartAt;
    /* items */
    int nearId; u32 nearSince; int doneId[8]; int doneN; u32 thingQuiet;
    /* wall */
    int wx, wz; u32 wallSince, wallAt; u32 actAt;
    /* shots */
    int shotX[40]; u8 shotSaid[40];
    /* log */
    u32 logAt;
    int started; u32 stageAt;
    int wasIn, out;
    int dialog;
    int todClock;
    int players;
    /* Tower of Doom: figure and name selection */
    int sub; u32 subAt; int sel; u32 selGap; int secs; int nmCell, nmPos, nmOn;
    /* things of the last picture, to notice what was picked up */
    Thing last[56]; int lastN; char took[110]; u32 tookAt; u32 popAt;
    int pendId, pendN; u32 pendAt;
} St;
static St s;
static u32 now;
static int s_me(void) { return s.me; }

/* reach and line, learned from own hits (kept across sessions of the program) */
static u8 g_hx[2][32], g_hz[2][32];
static int g_hn[2];
static int g_reach[2] = { 80, 80 }, g_tol[2] = { 12, 12 };

void arcade_reset(void) { memset(&s, 0, sizeof s); s.me = -1; s.phase = -1; s.scene = -1; s.zSign = 1; s.invKey = -1; s.sub = -1; s.sel = -1; }

static int cur_phase(void) { return G == SOM ? r8(A5 + 0x2C) : r8(A5 + 0x42); }
static int phase_playing(int ph) { return G == SOM ? ph == 0xC : ph == 0x10; }
static int cur_scene(void) { return G == SOM ? r8(A5 + 0x34) : r8(A5 + 0x56); }

static int find_me(void) {
    int p, n = 0, first = -1;
    Player q;
    for (p = 0; p < 4; p++) { read_player(p, &q); if (q.act) { n++; if (first < 0) first = p; } }
    s.players = n;
    if (S.PlayerNo > 0) { read_player(S.PlayerNo - 1, &q); return q.act ? S.PlayerNo - 1 : -1; }
    if (s.me >= 0) { read_player(s.me, &q); if (q.act) return s.me; }
    return first;
}

/* ------------------------------------------------------------------ tones */
static int pan_of(int dx) { return clampi(dx * 100 / 170, -100, 100); }
static int vol(int v, int group) { return clampi(v * group / 100, 0, 100); }
static u32 pulse_ms(int d, int reach) {
    d = clampi(d - reach, 0, 300);
    return 130 + (u32)(d * 1270 / 300);
}
void arcade_tone_foe(int state, int dir, int pan, int ranged, int volume) {
    /* state 0 = other line, 1 = same line, 2 = in reach; dir: +1 further back (glide up), -1 further front (glide down) */
    int f = state == 2 ? 1100 : state == 1 ? 740 : 260;
    int e = state ? f : dir > 0 ? 420 : 160;
    sp_tone(f, state ? 45 : 70, pan, vol(ranged ? 45 : 65, volume), ranged ? W_SQUARE : W_SINE, e, 0);
}
void arcade_tone_boss(int state, int dir, int pan, int volume) {
    int f = state == 2 ? 520 : state == 1 ? 350 : 130;
    int e = state ? f : dir > 0 ? 210 : 80;
    sp_tone(f, state ? 80 : 110, pan, vol(55, volume), W_SAW, e, 0);
}
void arcade_tone_item(int state, int dir, int pan, int box, int volume) {
    if (box) { int f = state ? 500 : 300; int e = state ? f : dir > 0 ? 400 : 200; sp_tone(f, 30, pan, vol(70, volume), W_TRI, e, 0); sp_tone(f, 30, pan, vol(70, volume), W_TRI, e, 70); }
    else { int f = state ? 1760 : 1320; int e = state ? f : dir > 0 ? 1700 : 950; sp_tone(f, 90, pan, vol(45, volume), W_BELL, e, 0); if (state) sp_tone(2217, 90, pan, vol(45, volume), W_BELL, 0, 60); }
}
void arcade_tone_dead(int pan) { sp_tone(500, 60, pan, vol(60, S.VolEnemy), W_TRI, 300, 0); sp_tone(260, 110, pan, vol(60, S.VolEnemy), W_TRI, 110, 60); }
void arcade_tone_clear(void) { sp_tone(523, 80, 0, vol(55, S.VolEnemy), W_SINE, 0, 0); sp_tone(659, 80, 0, vol(55, S.VolEnemy), W_SINE, 0, 80); sp_tone(784, 140, 0, vol(55, S.VolEnemy), W_SINE, 0, 160); }
void arcade_tone_hurt(void) { sp_tone(170, 110, 0, vol(75, S.VolHealth), W_SQUARE, 90, 0); }
void arcade_tone_heal(void) { sp_tone(600, 70, 0, vol(55, S.VolHealth), W_SINE, 900, 0); sp_tone(900, 110, 0, vol(55, S.VolHealth), W_SINE, 1300, 70); }
void arcade_tone_heart(void) { sp_tone(85, 70, 0, vol(95, S.VolHealth), W_SINE, 60, 0); sp_tone(75, 90, 0, vol(85, S.VolHealth), W_SINE, 55, 150); }
void arcade_tone_pick(void) { sp_tone(1047, 50, 0, vol(50, S.VolItems), W_SINE, 0, 0); sp_tone(1568, 80, 0, vol(50, S.VolItems), W_SINE, 0, 50); }
void arcade_tone_wall(int dx, int dz) {
    sp_tone(400, 70, dx * 100, vol(40, S.VolEdge), W_NOISE, 0, 0);
    if (dz) sp_tone(dz > 0 ? 600 : 200, 50, 0, vol(45, S.VolEdge), W_TRI, 0, 60);
}
void arcade_tone_shot(int pan) { sp_tone(1900, 35, pan, vol(50, S.VolEnemy), W_SQUARE, 2600, 0); sp_tone(1900, 35, pan, vol(50, S.VolEnemy), W_SQUARE, 2600, 55); }
void arcade_tone_choice(void) { sp_tone(880, 40, 0, 55, W_SINE, 0, 0); }

/* ------------------------------------------------------------------ texts */
static struct { u32 h; u32 at; } g_said[160];
static int g_saidN;
static u32 hash_s(const char* t) { u32 h = 2166136261u; while (*t) { h ^= (u8)*t++; h *= 16777619u; } return h; }
static int said_recently(const char* t, u32 ms) {
    u32 h = hash_s(t);
    int i;
    for (i = 0; i < 160; i++) if (g_said[i].h == h && g_said[i].at && now - g_said[i].at < ms) { g_said[i].at = now; return 1; }
    g_said[g_saidN].h = h; g_said[g_saidN].at = now ? now : 1; g_saidN = (g_saidN + 1) % 160;
    return 0;
}
static char g_dialog[1400];      /* last dialogue (with line structure removed) */
static int g_choice = -1;

static int memcmp_n(const char* a, const char* b, int l) { int i; for (i = 0; i < l; i++) if (a[i] != b[i]) return 1; return 0; }
static void out_c(char* o, int* n, int cap, const char* t) { while (*t && *n < cap - 1) o[(*n)++] = *t++; o[*n] = 0; }
static void out_space(char* o, int* n, int cap) {
    /* "Aus-" + line break + "rüstung" becomes one word */
    if (*n > 1 && o[*n - 1] == '-' && (((o[*n - 2] | 32) >= 'a' && (o[*n - 2] | 32) <= 'z') || (u8)o[*n - 2] >= 0x80)) { o[*n] = 1; (*n)++; o[*n] = 0; return; }
    if (*n && o[*n - 1] != ' ' && o[*n - 1] != 1) out_c(o, n, cap, " ");
}
static void join_hyphens(char* o, int cap) {
    /* marker 1 after '-': drop the hyphen if a small letter follows, else keep it */
    int i, k = 0;
    for (i = 0; o[i]; i++) {
        if (o[i] == 1) {
            u8 c = (u8)o[i + 1];
            while (o[i + 1] == ' ') { i++; c = (u8)o[i + 1]; }
            if (k && ((c >= 'a' && c <= 'z') || c == 0xC3)) k--;
            continue;
        }
        if (o[i] == ' ' && (k == 0 || o[k - 1] == ' ')) continue;
        o[k++] = o[i];
    }
    while (k > 0 && o[k - 1] == ' ') k--;
    o[k] = 0;
    /* "A.Zur Stadt" -> "A. Zur Stadt" */
    for (i = 0; i + 2 < k && k < cap - 2; i++)
        if (o[i] >= 'A' && o[i] <= 'F' && o[i + 1] == '.' && o[i + 2] != ' ' && (i == 0 || o[i - 1] == ' ')) { memmove(o + i + 3, o + i + 2, k - i - 1); o[i + 2] = ' '; k++; }
}
/* text in byte format (all languages but English); returns number of letters */
static int dec_bytes(u32 a, char* o, int cap) {
    int n = 0, letters = 0, i;
    o[0] = 0;
    for (i = 0; i < 900 && n < cap - 8; ) {
        int c = r8(a + i);
        if (c == 0xFD) break;
        if (c == 0xFF) { out_space(o, &n, cap); i += 3; continue; }
        if (c == 0xFE) { i += 2; continue; }
        if (c == 0x04) {
            static const char* U[] = { "Ä", "Ö", "Ü", "ä", "ö", "ü", "ß" };
            int k = r8(a + i + 1) - 0x10;
            if (k >= 0 && k < 7) { out_c(o, &n, cap, U[k]); letters++; }
            i += 2; continue;
        }
        if (c < 0x80) { i += 2; continue; }
        c -= 0x80;
        if (c == 0) { if (n && o[n - 1] != ' ' && o[n - 1] != 1) out_c(o, &n, cap, " "); }
        else if (c >= 0x21 && c < 0x7B) { char t[2]; t[0] = (char)c; t[1] = 0; out_c(o, &n, cap, t); if ((c | 32) >= 'a' && (c | 32) <= 'z') letters++; }
        i++;
    }
    join_hyphens(o, cap);
    return letters;
}
static int dec_words(u32 a, char* o, int cap) {
    int n = 0, letters = 0, i;
    o[0] = 0;
    for (i = 0; i < 1600 && n < cap - 4; ) {
        int w = r16(a + i);
        if (w == 0) break;
        if (w == 0xFFFF) { out_space(o, &n, cap); i += 6; continue; }
        if (w == 0xFFFE) { i += 4; continue; }
        w -= 0x1880;
        if (w > 0x20 && w < 0x7B) { char t[2]; t[0] = (char)w; t[1] = 0; out_c(o, &n, cap, t); if ((w | 32) >= 'a' && (w | 32) <= 'z') letters++; }
        else if (n && o[n - 1] != ' ' && o[n - 1] != 1) out_c(o, &n, cap, " ");
        i += 2;
    }
    join_hyphens(o, cap);
    return letters;
}
static int text_addr_ok(u32 a) { return (a >= 0x400 && a < 0x3FFC00) || (a >= 0xFF0000 && a < 0xFFFB00); }

static void say_dialog(const char* t, const char* src) {
    proto("bildtext", "%s: %s", src, t);
    str_cpy(g_dialog, sizeof g_dialog, t);
    g_choice = -1;
    if (S.ReadDialogs) { if (said_recently(t, 2500)) return; sp_queue(t); }
}

/* Shadow over Mystara: dialogue windows, speech bubbles, choices, shop */
static struct { int act, var; u32 ptr; } g_win[32];
static u32 g_bubLo, g_bubHi;
static void som_texts(void) {
    char t[1400];
    int i, open = 0;
    for (i = 0; i < 32; i++) {
        u32 a = A5 + 0x4A9E + 0x50 * i, p;
        int k = r8(a + 2), var = r8(a + 3), l;
        if (!r8(a) || (k != 3 && k != 33 && k != 24) || r8(a + 4) != 2) { g_win[i].act = 0; continue; }
        open = 1;
        if (r8(a + 5) != 4) continue;
        p = r32(a + 0x24);
        if (r8(a + 0x2F)) p = 0xFF2072;
        if (g_win[i].act && g_win[i].var == var && g_win[i].ptr == p) continue;
        g_win[i].act = 1; g_win[i].var = var; g_win[i].ptr = p;
        if (!text_addr_ok(p)) { proto("bildtext", "Fenster %d Art %d Variante %d: Zeiger %x", i, k, var, p); continue; }
        l = k == 24 ? dec_words(p, t, sizeof t) : dec_bytes(p, t, sizeof t);
        if (l < 2) { proto("bildtext", "Fenster %d Art %d Variante %d: ohne Text (%x)", i, k, var, p); continue; }
        say_dialog(t, "Fenster");
    }
    /* speech bubble: the text engine cell walks through the text */
    {
        u32 p = r32(A5 + 0x5CE), st;
        int bubble = 0;
        for (i = 0; i < 32; i++) { u32 a = A5 + 0x4A9E + 0x50 * i; if (r8(a) && r8(a + 2) == 10) bubble = 1; }
        if (bubble) open = 1;
        if (bubble && p >= 0x400 && p < 0x3FFC00 && !(p >= g_bubLo && p <= g_bubHi)) {
            int l, word = r16(A5 + 0x72) == 2, n;
            st = p;
            if (word) { for (n = 0; n < 400 && st > 0x402 && r16(st - 2) != 0; n++) st -= 2; }
            else for (n = 0; n < 600 && st > 0x401 && r8(st - 1) != 0xFD; n++) st--;
            if (p - st > 12) st = p;               /* a later page: start where the engine starts */
            l = word ? dec_words(st, t, sizeof t) : dec_bytes(st, t, sizeof t);
            g_bubLo = st;
            for (n = 0; n < 900; n++) if (word ? r16(st + 2 * n) == 0 : r8(st + n) == 0xFD) break;
            g_bubHi = st + (word ? 2 * n + 2 : n + 1);
            if (l >= 2) say_dialog(t, "Sprechblase");
        }
        if (!bubble) g_bubLo = g_bubHi = 0;
    }
    s.dialog = open;
}

/* option "B." out of "... A.xxx B.yyy C.zzz" */
static int option_text(const char* d, int k, char* o, int cap) {
    char key = (char)('A' + k);
    int i, n = 0;
    for (i = 0; d[i]; i++) if (d[i] == key && d[i + 1] == '.' && (i == 0 || d[i - 1] == ' ' || d[i - 1] == '?' || d[i - 1] == '.')) {
        i += 2;
        while (d[i] == ' ') i++;
        while (d[i] && n < cap - 1) {
            if (d[i] == key + 1 && d[i + 1] == '.' && d[i - 1] == ' ') break;
            o[n++] = d[i++];
        }
        while (n && o[n - 1] == ' ') n--;
        o[n] = 0;
        return n > 0;
    }
    return 0;
}
static void som_choice(void) {
    int i, me = s.me < 0 ? 0 : s.me;
    for (i = 0; i < 38; i++) {
        u32 a = A5 + 0x549E + 0x60 * i;
        int c;
        char o[300];
        if (!r8(a) || r8(a + 2) != 23 || r8(a + 3) != 1 || r8(a + 0x2F) != me) continue;
        s.dialog = 1;
        c = r8(a + 0x42);
        if (c == g_choice || c > 7) return;
        proto("bildtext", "Auswahl %d (vorher %d), Rohdaten %x %x", c, g_choice, r32(a + 0x40), r32(a + 0x2C));
        arcade_tone_choice();
        if (S.ReadDialogs) {
            int first = g_choice < 0;
            if (option_text(g_dialog, c, o, sizeof o)) sp_sayf(!first, T("choice_text"), 'A' + c, o);
            else sp_sayf(!first, T("choice_n"), c + 1);
            if (first) sp_queue(T("choice_hint"));
        }
        g_choice = c;
        return;
    }
    g_choice = -1;
}

/* The German texts of Tower of Doom are written with ae, oe, ue and have typing errors: put them right for the voice */
static void de_clean(char* t, int cap) {
    static const char* const FIX[][2] = {
        { "Vergolgt", "Verfolgt" }, { "Helfte", "Hilfe" }, { " urn ", " um " }, { "befrein", "befreien" }, { " nocht", " nicht" }, { "Karawanene", "Karawanen" }, { "Euchekt", "direkt" }, { "unheimlichcs", "unheimliches" },
        { "IIoehle", "Höhle" }, { "Halloechen", "Hallöchen" }, { "Nein,wir", "Nein, wir" }, { "gefluechter", "geflüchtet" }, { "Wir werde ", "Wir werden " }, { "NAMISTON", "NEMISTON" },
    };
    static const char* const KEEP[] = { "zuerst", "Zuerst", "zuein", "Zuein", "zuent", "Duell", "duell", "aktuell", "Poesie", "zuerk", "soeben", "Soeben", "tatue", "entuell", "iduell", "anuell", 0 };
    char o[1400];
    int i, n = 0, k;
    if (!DE || game_lang_index() != 3) return;
    for (i = 0; t[i] && n < (int)sizeof o - 24; ) {
        int hit = 0;
        for (k = 0; k < (int)(sizeof FIX / sizeof FIX[0]); k++) { int l = str_len(FIX[k][0]); if (!memcmp_n(t + i, FIX[k][0], l)) { out_c(o, &n, sizeof o, FIX[k][1]); i += l; hit = 1; break; } }
        if (hit) continue;
        for (k = 0; KEEP[k]; k++) { int l = str_len(KEEP[k]); if (!memcmp_n(t + i, KEEP[k], l)) { out_c(o, &n, sizeof o, KEEP[k]); i += l; hit = 1; break; } }
        if (hit) continue;
        if (t[i + 1] == 'e') {
            char pr = i ? t[i - 1] : ' ';
            const char* u = 0;
            if (t[i] == 'a') u = "ä"; else if (t[i] == 'A') u = "Ä"; else if (t[i] == 'o') u = "ö"; else if (t[i] == 'O') u = "Ö";
            else if (t[i] == 'u' && pr != 'a' && pr != 'e' && pr != 'q' && pr != 'A' && pr != 'E' && pr != 'Q') u = "ü"; else if (t[i] == 'U') u = "Ü";
            if (u) { out_c(o, &n, sizeof o, u); i += 2; continue; }
        }
        o[n++] = t[i++];
    }
    o[n] = 0;
    str_cpy(t, cap, o);
}

/* Tower of Doom: texts are drawn as letter tiles, 64 columns x 32 rows */
static int tod_glyph(int t, char* o) {
    static const char* const PR = "0123456789";
    if (t >= 0x1440 && t <= 0x144F) { *o = (char)('A' + t - 0x1440); return 1; }
    if (t >= 0x1460 && t <= 0x1469) { *o = (char)('Q' + t - 0x1460); return 1; }
    if (t >= 0x146A && t <= 0x146F) { *o = (char)('a' + t - 0x146A); return 1; }
    if (t >= 0x1480 && t <= 0x148F) { *o = (char)('g' + t - 0x1480); return 1; }
    if (t >= 0x14A0 && t <= 0x14A3) { *o = (char)('w' + t - 0x14A0); return 1; }
    if (t >= 0x14C3 && t <= 0x14CC) { *o = PR[t - 0x14C3]; return 1; }
    switch (t) {
    case 0x14A4: *o = ' '; return 1; case 0x14A7: *o = ','; return 1; case 0x14A8: *o = '.'; return 1; case 0x14A9: *o = '\''; return 1;
    case 0x14AE: *o = '!'; return 1; case 0x14AF: *o = '?'; return 1; case 0x14C2: *o = '+'; return 1; case 0x2CE7: *o = 2; return 1;
    case 0x3660: case 0x3662: case 0x3664: case 0x3666: case 0x3668: case 0x366A: case 0x366C: case 0x366E: *o = (char)('0' + (t - 0x3660) / 2); return 2;
    case 0x36E0: *o = '8'; return 2; case 0x36E2: *o = '9'; return 2;
    }
    return 0;
}
typedef struct { int row, col, small; char t[140]; } Line;
static Line g_ln[60];
/* small = 0: tall letters (tile t, below it t + 0x10); 1: letters of 8x8 dots, tile = ASCII (both games) */
static int text_lines(int n, int small) {
    int row, col;
    if (!V) return n;
    for (row = 0; row < 31; row++) {
        int k = 0, gap = 0, start = 0, letters = 0;
        char b[140];
        for (col = 0; col <= 64; col++) {
            char c = 0;
            int w = 0;
            if (col < 64) {
                u32 a = 0x912000 + (u32)(col * 32 + row) * 4;
                int t = v16(a);
                if (small) { if (t > 0x20 && t < 0x7B && t != 0x5F) { c = (char)t; w = 1; } }
                else { w = tod_glyph(t, &c); if (w && c != ' ' && v16(a + 4) != t + 0x10) w = 0; }
            }
            if (w && c != ' ') {
                if (!k) start = col;
                else if (gap) b[k++] = ' ';
                gap = 0;
                if (c == 2) { if (k < 130) { b[k++] = (char)0xC3; b[k++] = (char)0xBC; } letters++; }
                else if (k < 134) { b[k++] = c; if ((c | 32) >= 'a' && (c | 32) <= 'z') letters++; }
                if (w == 2) col++;
            } else if (k) {
                gap++;
                if (gap >= 3 || col == 64) {
                    b[k] = 0;
                    if ((letters >= 2 || (!small && letters == 0 && k >= 2)) && n < 60) { g_ln[n].row = row; g_ln[n].col = start; g_ln[n].small = small; str_cpy(g_ln[n].t, sizeof g_ln[n].t, b); n++; }
                    k = 0; gap = 0; letters = 0;
                }
            }
        }
    }
    return n;
}
static int screen_lines(void) { int n = G == TOD ? text_lines(0, 0) : 0; return text_lines(n, 1); }
static u32 g_scrHash, g_scrAt, g_scrPoll;
static int g_scrDone;
static char g_scrText[1400];
static char g_choiceRaw[900];    /* question and answers of the last choice: they are spoken by tod_choice */
static int only_digits(const char* t) { for (; *t; t++) if ((*t < '0' || *t > '9') && *t != ' ') return 0; return 1; }
static int tod_noise(const char* t) { return str_ifind(t, "CREDIT") || str_ifind(t, "INSERT") || str_ifind(t, "PRESS") || str_ifind(t, "PUSH") || str_ifind(t, "COIN"); }
static void tod_texts(void) {
    int n, i;
    u32 h = 2166136261u;
    if (now - g_scrPoll < 100) return;
    g_scrPoll = now;
    n = screen_lines();
    if (G == TOD && s.phase == 8 && S.VerboseLog) {      /* story pictures always have text: keep the proof if none is found */
        static u32 since; static int dumped;
        if (n || !since) since = now;
        else if (!dumped && now - since > 5000) { dumped = 1; proto("bildtext", "Phase 8 ohne erkannten Text"); game_dump_gfx(); }
    }
    for (i = 0; i < n; i++) h = (h ^ hash_s(g_ln[i].t) ^ (u32)(g_ln[i].row * 64 + g_ln[i].col)) * 16777619u;
    if (h != g_scrHash) { g_scrHash = h; g_scrAt = now; g_scrDone = 0; return; }
    if (g_scrDone || now - g_scrAt < 250) return;
    g_scrDone = 1;
    {
        char out[1400];
        int k = 0, lastRow = -9;
        out[0] = 0; g_scrText[0] = 0;
        for (i = 0; i < n; i++) {
            const char* t = g_ln[i].t;
            if (!said_recently(t, 60000)) proto("bildtext", "[%d,%d%s] %s", g_ln[i].row, g_ln[i].col, g_ln[i].small ? " klein" : "", t);
            if (G == SOM || tod_noise(t) || only_digits(t)) continue;    /* numbers: the countdown, see tod_select */
            if (g_choiceRaw[0] && str_find(g_choiceRaw, t)) continue;
            if (g_ln[i].small && (s.playing || !str_find(t, " "))) continue;   /* small letters: score line and the like */
            str_cat(g_scrText, sizeof g_scrText, t); str_cat(g_scrText, sizeof g_scrText, " ");
            if (s.playing && str_len(t) < 5) continue;
            { char key[150]; fmt(key, sizeof key, "#%s", t); if (said_recently(key, 20000)) continue; }
            if (k) { if (g_ln[i].row - lastRow > 3) str_cat(out, sizeof out, ". "); else str_cat(out, sizeof out, " "); }
            str_cat(out, sizeof out, t);
            lastRow = g_ln[i].row; k++;
        }
        de_clean(g_scrText, sizeof g_scrText);
        if (k && S.ReadDialogs) { de_clean(out, sizeof out); sp_queue(out); }
    }
}
/* text in the program memory: column, row, then tile words */
static void tod_string(u32 p, char* o, int cap) {
    int j, n = 0;
    o[0] = 0;
    if (!text_addr_ok(p)) return;
    p += 2;
    for (j = 0; j < 160 && n < cap - 4; j++) {
        int w = r16(p + 2 * j);
        char ch;
        if (w == 0x4040) break;
        if (w == 0x2F2F) { if (n) o[n++] = ' '; continue; }
        if (tod_glyph(w, &ch)) { if (ch == 2) { o[n++] = (char)0xC3; o[n++] = (char)0xBC; } else if (ch != ' ' || n) o[n++] = ch; }
    }
    while (n && o[n - 1] == ' ') n--;
    o[n] = 0;
}
static void tod_choice(void) {
    int i;
    for (i = 0; i < 32; i++) {
        u32 a = A5 + 0x4BC8 + 0xA0 * i, p;
        int c, m, j;
        char o[200];
        if (!r8(a) || r8(a + 2) != 12) continue;
        s.dialog = 1;
        if (r8(a + 5) < 2) { g_choice = -1; return; }      /* the list still begins with the question */
        p = r32(a + 0x84); c = r8(a + 0x88); m = r8(a + 0x89);
        if (!text_addr_ok(p) || c > 7 || m > 7) return;
        if (c == g_choice) return;
        if (g_choice < 0) {       /* remember what the picture will show in a moment */
            char q[200];
            tod_string(r32(p - 4), g_choiceRaw, 200);
            for (j = 0; j <= m; j++) { tod_string(r32(p + 4 * j), q, sizeof q); str_cat(g_choiceRaw, sizeof g_choiceRaw, " | "); str_cat(g_choiceRaw, sizeof g_choiceRaw, q); }
        }
        tod_string(r32(p + 4 * c), o, sizeof o); de_clean(o, sizeof o);
        proto("bildtext", "Auswahl %d von %d: %s", c, m, o);
        arcade_tone_choice();
        if (S.ReadDialogs) {
            int first = g_choice < 0;
            if (first) {       /* the question and all answers, then where the cursor is */
                char q[200];
                tod_string(r32(p - 4), q, sizeof q); de_clean(q, sizeof q);
                if (q[0]) sp_queue(q);
                for (j = 0; j <= m; j++) { tod_string(r32(p + 4 * j), q, sizeof q); de_clean(q, sizeof q); if (q[0]) sp_sayf(0, T("choice_text"), '1' + j, q); }
                sp_sayf(0, T("choice_n"), c + 1);
            } else if (o[0]) sp_sayf(1, T("choice_text"), '1' + c, o); else sp_sayf(1, T("choice_n"), c + 1);
            if (first) sp_queue(T("choice_hint"));
        }
        g_choice = c;
        return;
    }
    g_choice = -1;
}

/* Tower of Doom: choosing the figure (a hand that moves freely) and entering the name */
static const u8 NM_CELL[60] = {     /* letter table of the game: 10 cells per row */
    0, 1, 2, 3, 4, 26, 27, 28, 29, 30, 5, 6, 7, 8, 9, 31, 32, 33, 34, 35, 10, 11, 12, 13, 14, 36, 37, 38, 39, 40,
    15, 16, 17, 18, 19, 41, 42, 43, 44, 45, 20, 21, 22, 23, 24, 46, 46, 46, 46, 46, 25, 46, 46, 46, 46, 46, 46, 46, 47, 46 };
static void nm_char(int v, char* o, int cap) {
    o[0] = 0;
    if (v < 26) { o[0] = (char)('A' + v); o[1] = 0; }
    else if (v < 36) { o[0] = (char)('0' + v - 26); o[1] = 0; }
    else if (v < 41) fmt(o, cap, T("nm_sym"), v - 35);
    else if (v < 46) { static const DE2 P[5] = { { "Punkt", "Period" }, { "Und-Zeichen", "Ampersand" }, { "Ausrufezeichen", "Exclamation mark" }, { "Fragezeichen", "Question mark" }, { "Strich", "Dash" } }; str_cpy(o, cap, PICK(P[v - 41])); }
    else str_cpy(o, cap, T("nm_space"));
}
int arcade_selecting(void) { return s.phase == 4 && B && G == TOD; }
static void tod_select(void) {
    int me = s.me < 0 ? 0 : s.me, sub = r8(A5 + 0x43), sec = bcd(r8(A5 + 0x46));
    u32 a = 0xFF86C8 + 0x100 * me;
    if (s.phase != 4 && s.phase != 8) { s.sub = -1; s.sel = -1; s.nmOn = 0; return; }
    sub += s.phase * 256;
    if (sub != s.sub) { proto("arcade", "Auswahl-Abschnitt %x", sub); s.sub = sub; s.subAt = now; s.secs = 99; }
    if (!r8(a) || !S.ReadMenus) return;
    if (sec != s.secs) {
        if ((sec == 10 || sec == 5) && s.secs != 99 && now - s.subAt > 1500 && (s.phase == 4 ? sub == 0x402 : r8(a + 0xA) == 0)) sp_sayf(0, T("secs_left"), sec);
        s.secs = sec;
    }
    if (sub == 0x402) {
        int e = r8(a + 0xE0);
        if (now - s.subAt < 300) return;
        if (e > 3) {               /* the hand is between the figures */
            if (!s.selGap) s.selGap = now ? now : 1;
            else if (s.sel >= 0 && now - s.selGap > 600) { s.sel = -1; sp_say(T("sel_none")); }
            return;
        }
        s.selGap = 0;
        if (e == s.sel) return;
        proto("arcade", "Figur unter dem Zeiger: %d (vorher %d), frei %x", e, s.sel, r8(A5 + 0x48));
        sp_sayf(s.sel >= 0 || now - s.subAt > 3000, (r8(A5 + 0x48) >> e) & 1 ? "%s" : T("sel_taken"), PICK(CLS_TOD[e]));
        s.sel = e;
        return;
    }
    if (s.phase == 4) {
        int c = r8(a + 3);
        if (s.sel >= 0 && (c & 0xF0) == 0xF0 && (c & 15) < 4) { sp_sayf(1, T("sel_done"), PICK(CLS_TOD[c & 15])); s.sel = -1; }
        return;
    }
    if (sub >= 0x804) {
        int cell = r8(a + 8), pos = r8(a + 9), i;
        char t[60];
        if (r8(a + 0xA) || pos > 8 || cell > 59) {
            if (s.nmOn == 1 && r8(a + 0xA)) {       /* finished: read the whole name */
                char nmx[24]; int n = 0;
                if (now - s.subAt < 400) return;
                for (i = 0; i < 8; i++) { int v = r8(a + 0x88 + i); if (v < 26) { nmx[n] = (char)(n ? 'a' + v : 'A' + v); n++; } else if (v < 36) nmx[n++] = (char)('0' + v - 26); }
                nmx[n] = 0;
                s.nmOn = 2;
                sp_sayf(1, T("nm_done"), nmx);
            }
            return;
        }
        if (!s.nmOn) {
            if (now - s.subAt < 500) return;
            s.nmOn = 1; s.nmCell = cell; s.nmPos = pos;
            sp_queue(T("nm_hint"));
            nm_char(NM_CELL[cell], t, sizeof t); sp_queue(t);
            return;
        }
        if (s.nmOn != 1) return;
        if (pos != s.nmPos) {
            if (pos > s.nmPos) { nm_char(r8(a + 0x88 + pos - 1), t, sizeof t); sp_sayf(1, pos >= 8 ? T("nm_full") : T("nm_set"), t); }
            else sp_say(T("nm_deleted"));
            s.nmPos = pos;
        }
        if (cell != s.nmCell) {
            s.nmCell = cell;
            if (cell == 0x38) sp_say(T("nm_del")); else if (cell == 0x3A) sp_say(T("nm_end")); else { nm_char(NM_CELL[cell], t, sizeof t); sp_say(t); }
        }
    }
}
/* signs and messages at the edge of the picture: number, figure, time */
static int g_todSign;
static void tod_sign(const Player* me) {
    int c = r8(0xFF14D8), who = r8(0xFF14D9), t = r16(0xFF14DA), key = t ? c * 256 + who + 1 : 0;
    if (key == g_todSign) return;
    g_todSign = key;
    if (!key || c >= (int)(sizeof TOD_SIGN / sizeof TOD_SIGN[0])) return;
    proto("arcade", "Meldung %x fuer Figur %d, Zeit %d: %s", c, who, t, TOD_SIGN[c].de);
    if (c < 4 && who != me->cls) return;
    if (S.ReadDialogs) { sp_sayf(0, c < 4 || c == 0x19 || c == 0x21 ? "%s" : T("sign"), PICK(TOD_SIGN[c])); str_cpy(g_scrText, sizeof g_scrText, PICK(TOD_SIGN[c])); }
}

/* ------------------------------------------------------------------ words for places */
static int up_dir(int dz) { return dz * (s.zSign < 0 ? -1 : 1) > 0 ? 1 : -1; }
static void place_text(int dx, int dz, int h, char* o, int cap) {
    int d = iabs(dx), tol = g_tol[G] + S.LineTol - 12;
    o[0] = 0;
    str_cat(o, cap, d < 14 ? T("pl_here") : dx > 0 ? T("pl_right") : T("pl_left"));
    if (d >= 14) { str_cat(o, cap, " "); str_cat(o, cap, d <= g_reach[G] ? T("pl_reach") : d < 130 ? T("pl_near") : d < 250 ? T("pl_mid") : T("pl_far")); }
    str_cat(o, cap, ", ");
    str_cat(o, cap, iabs(dz) <= tol ? T("pl_line") : up_dir(dz) > 0 ? T("pl_back") : T("pl_front"));
    if (iabs(h) > 40) { str_cat(o, cap, ", "); str_cat(o, cap, T("pl_air")); }
}
static int pct(int v, int m) { return m > 0 ? clampi((v * 100 + m / 2) / m, v > 0 ? 1 : 0, 100) : 0; }

/* ------------------------------------------------------------------ inventory */
static void inv_name(const Player* me, char* o, int cap, int* key, int* qty) {
    o[0] = 0; *qty = -1; *key = -1;
    if (G == SOM) {
        int row = r8(me->a + 0x15D), id, lv;
        const char* t;
        if (row > 7) return;
        id = r8(me->a + 0x120 + 16 * row);
        lv = r8(me->a + 0x128 + 16 * row);
        *key = row * 256 + id;
        *qty = row < 2 ? (lv < 13 ? r8(me->a + 0x150 + lv) : -1) : lv;
        if (id == 0x56 || id == 0) *qty = -1;      /* empty place: no number */
        t = som_item(id);
        if (t) str_cpy(o, cap, t);
        else if (row < 2) fmt(o, cap, T("spell_level"), lv);
        else fmt(o, cap, "%s", T("inv_unknown"));
    } else {
        u32 a = A5 + 0x488 + 0x40 * s.me;
        int id = r8(a + 0x10);
        if (id == 0xFF || id >= (int)(sizeof TOD_INV / sizeof TOD_INV[0])) { *key = 999; str_cpy(o, cap, T("inv_empty")); return; }
        *key = id; *qty = r8(a + 0x20 + id);
        str_cpy(o, cap, PICK(TOD_INV[id]));
    }
}
static void inventory(const Player* me) {
    char n[100];
    int key, q, i;
    inv_name(me, n, sizeof n, &key, &q);
    /* counts of all things, to notice what was picked up */
    if (G == SOM) {
        int cur[256];
        memset(cur, 0, sizeof cur);
        for (i = 0; i < 8; i++) {
            int id = r8(me->a + 0x140 + i), c = r8(me->a + 0x148 + i);
            if (id && id != 0x56 && c != 0xFF) cur[id] += c;
        }
        for (i = 1; i < 256; i++) {
            if (cur[i] == s.invQty[i]) continue;
            if (s.invInit && s.playing && me->hp > 0 && som_item(i)) {
                proto("arcade", "Menge %s: %d -> %d", som_item(i), s.invQty[i], cur[i]);
                if (cur[i] > s.invQty[i]) { if (S.ReadPickups) { arcade_tone_pick(); sp_sayf(0, T("inv_got"), som_item(i), cur[i]); } }
                else if (S.ReadInventory) { if (cur[i]) sp_sayf(0, T("inv_used"), som_item(i), cur[i]); else sp_sayf(0, T("inv_last"), som_item(i)); }
            }
            s.invQty[i] = cur[i];
        }
    } else {
        u32 a = A5 + 0x488 + 0x40 * s.me;
        for (i = 0; i < 24; i++) {
            int c = r8(a + 0x20 + i);
            if (c == 0xFF) c = 0;
            if (s.invInit && c != s.invQty[i] && s.playing && me->hp > 0) {
                proto("arcade", "Menge %s: %d -> %d", TOD_INV[i].de, s.invQty[i], c);
                if (c > s.invQty[i]) { s.pendId = i + 1; s.pendN = c; s.pendAt = now; }     /* wait for the message of the game with the name */
                else if (S.ReadInventory) { if (c) sp_sayf(0, T("inv_used"), PICK(TOD_INV[i]), c); else sp_sayf(0, T("inv_last"), PICK(TOD_INV[i])); }
            }
            s.invQty[i] = c;
        }
        if (s.pendId && now - s.pendAt > 350) {
            if (S.ReadPickups) {
                if (s.popAt && now - s.popAt < 1200) { if (s.pendN > 1) sp_sayf(0, T("inv_now"), s.pendN); }
                else { arcade_tone_pick(); sp_sayf(0, T("inv_got"), PICK(TOD_INV[s.pendId - 1]), s.pendN); }
            }
            s.pendId = 0;
        }
    }
    if (!s.invInit) { s.invInit = 1; s.invKey = key; return; }
    if (key != s.invKey) {
        s.invKey = key;
        proto("arcade", "Auswahl Inventar %x: %s, Menge %d", key, n, q);
        if (S.ReadInventory && n[0]) { if (q >= 0 && q != 0xFF) sp_sayf(1, "%s, %d", n, q); else sp_say(n); }
        if (S.ReadInventory && n[0] && q > 0 && q != 0xFF) { static int hints; if (hints < 4) { hints++; sp_sayf(0, T("inv_hint"), controls_button(1)); } }
    }
}

/* ------------------------------------------------------------------ hits: learn reach and line */
static int pctl(const u8* v, int n, int p) {
    u8 t[32]; int i, j;
    memcpy(t, v, n);
    for (i = 1; i < n; i++) { u8 x = t[i]; for (j = i - 1; j >= 0 && t[j] > x; j--) t[j + 1] = t[j]; t[j + 1] = x; }
    return t[(n - 1) * p / 100];
}
static void learn_hit(const Player* me, const Foe* f, int loss) {
    int dx = iabs(f->x - me->x), dz = iabs(f->z - me->z), n;
    proto("treffer", "%s Klasse %d gegen %s: Abstand %d, Tiefe %d, Hoehe %d, Schaden %d, Rest %d", G == SOM ? "som" : "tod", me->cls, nm(f->n, 0), f->x - me->x, f->z - me->z, f->h - me->h, loss, f->hp);
    if (dx > 120 || dz > 28 || s.players != 1 || now - s.actAt > 500) return;
    /* thrown things and spells say nothing about the reach of the weapon */
    for (n = 0; n < (G == SOM ? 18 : 24); n++) if (r8((G == SOM ? A5 + 0x10DE : A5 + 0xAC8) + 0x60 * n)) return;
    g_hx[G][g_hn[G] & 31] = (u8)dx; g_hz[G][g_hn[G] & 31] = (u8)dz; g_hn[G]++;
    n = g_hn[G] > 32 ? 32 : g_hn[G];
    if (n >= 10) {
        int r = clampi(pctl(g_hx[G], n, 75), 40, 100), z = clampi(pctl(g_hz[G], n, 80), 12, 20);
        if (iabs(r - g_reach[G]) > 4 || z != g_tol[G]) proto("treffer", "Gelernt: Reichweite %d, Linie %d (aus %d Treffern)", r, z, n);
        g_reach[G] = r; g_tol[G] = z;
    }
}

/* ------------------------------------------------------------------ enemies */
static void group_say(const Foe* f, int n, const Player* me) {
    char line[400];
    int side, i, j, any = 0;
    line[0] = 0;
    for (side = 0; side < 2; side++) {
        char part[240];
        int c = 0;
        u32 done = 0;
        part[0] = 0;
        for (i = 0; i < n; i++) {
            int k = 0;
            if (!s.foeNew[f[i].slot] || (done & (1u << i)) || (f[i].x >= me->x) != side || f[i].boss) continue;
            for (j = i; j < n; j++) if (s.foeNew[f[j].slot] && !f[j].boss && (f[j].x >= me->x) == side && f[j].n == f[i].n) { k++; done |= 1u << j; }
            if (c) str_cat(part, sizeof part, ", ");
            if (k > 1) { char t[80]; fmt(t, sizeof t, "%d %s", k, nm(f[i].n, 1)); str_cat(part, sizeof part, t); }
            else str_cat(part, sizeof part, nm(f[i].n, 0));
            c++;
        }
        if (!c) continue;
        if (any) str_cat(line, sizeof line, ". ");
        str_cat(line, sizeof line, side ? T("grp_right") : T("grp_left"));
        str_cat(line, sizeof line, part);
        any = 1;
    }
    if (any && !said_recently(line, 20000)) sp_queue(line);   /* the same group again and again: say it once */
}

static void enemies(const Player* me, const Foe* f, int n, int quiet) {
    int i, best = -1, bestD = 0, bossI = -1, seen[32], tol = g_tol[G] + S.LineTol - 12, reach = g_reach[G];
    memset(seen, 0, sizeof seen);
    for (i = 0; i < n; i++) {
        int sl = f[i].slot, d;
        seen[sl] = 1;
        if (s.foeHp[sl] <= 0 || s.foeKind[sl] != f[i].kind) {
            s.foeNew[sl] = 1; s.foeNewAt = now; s.foeKind[sl] = f[i].kind; s.bossStep[sl] = 100;
            proto("arcade", "Neu: %s%s Platz %d bei %d,%d (ich %d,%d), Energie %d von %d", f[i].boss ? "Boss " : "", nm(f[i].n, 0), sl, f[i].x, f[i].z, me->x, me->z, f[i].hp, f[i].max);
            if (f[i].boss && S.EnemyNames) { char pl[120]; place_text(f[i].x - me->x, f[i].z - me->z, 0, pl, sizeof pl); sp_sayf(0, T("boss_new"), nm(f[i].n, 0), pl); }
        } else if (f[i].hp < s.foeHp[sl]) learn_hit(me, &f[i], s.foeHp[sl] - f[i].hp);
        s.foeHp[sl] = f[i].hp;
        if (f[i].boss) {
            int p = pct(f[i].hp, f[i].max), st = p > 75 ? 100 : p > 50 ? 75 : p > 25 ? 50 : 25;
            if (st < s.bossStep[sl] && S.BossHealth) sp_sayf(0, T("boss_hp"), nm(f[i].n, 0), p);
            if (st != s.bossStep[sl]) s.bossStep[sl] = st;
        }
        d = iabs(f[i].x - me->x) + 2 * iabs(f[i].z - me->z);
        if (iabs(f[i].x - me->x) > 420) continue;
        if (f[i].boss) { if (bossI < 0) bossI = i; continue; }
        if (best < 0 || d < bestD) { best = i; bestD = d; }
    }
    for (i = 0; i < 32; i++) if (!seen[i] && s.foeHp[i] > 0) {
        u32 a = G == SOM ? (i >= 22 ? 0xFFBA1E + 0xC0 * (i - 22) : 0xFFA99E + 0xC0 * i) : 0xFFA5C8 + 0xC0 * i;
        int died = s16(a + 0x62) <= 0 || (G == SOM && r8(a + 4) == 6);
        proto("arcade", "Weg: Platz %d, besiegt %d", i, died);
        s.foeHp[i] = 0; s.foeNew[i] = 0;
        if (died && S.EnemyDefeated) arcade_tone_dead(pan_of(s16(a + 8) - me->x));
    }
    if (n) { s.foeAny = 1; s.clearAt = 0; }
    else if (s.foeAny) {
        if (!s.clearAt) s.clearAt = now ? now : 1;
        else if (now - s.clearAt > 1500 && !quiet) {
            s.foeAny = 0; s.clearAt = 0;
            if (S.AreaClear) { arcade_tone_clear(); sp_queue(T("area_clear")); }
        }
    }
    if (s.foeNewAt && now - s.foeNewAt > 700 && (!quiet || now - s.foeNewAt > 5000)) {
        s.foeNewAt = 0;
        if (S.EnemyNames && !quiet) group_say(f, n, me);
        memset(s.foeNew, 0, sizeof s.foeNew);
    }
    if (quiet) return;
    if (best >= 0 && S.EnemyTone && (int)(now - s.pulseAt) >= 0) {
        int dx = f[best].x - me->x, dz = f[best].z - me->z, line = iabs(dz) <= tol;
        int st = line ? (iabs(dx) <= reach && (dx == 0 || (dx > 0) == (me->face > 0)) && iabs(f[best].h - me->h) < 48 ? 2 : 1) : 0;
        arcade_tone_foe(st, up_dir(dz), pan_of(dx), f[best].ranged, S.VolEnemy);
        s.pulseAt = now + pulse_ms(bestD, reach);
    }
    if (bossI >= 0 && S.BossTone && (int)(now - s.bossPulseAt) >= 0) {
        int dx = f[bossI].x - me->x, dz = f[bossI].z - me->z, line = iabs(dz) <= tol + 8;
        int st = line ? (iabs(dx) <= reach + 30 ? 2 : 1) : 0;
        arcade_tone_boss(st, up_dir(dz), pan_of(dx), S.VolBoss);
        s.bossPulseAt = now + 80 + pulse_ms(iabs(dx) + 2 * iabs(dz), reach + 30) * 5 / 4;
    }
}

/* shots flying towards the player on the own line */
static void shots(const Player* me, int quiet) {
    int i, cnt = G == SOM ? 38 : 32;
    u32 base = G == SOM ? A5 + 0x3C5E : A5 + 0x37C8;
    for (i = 0; i < cnt; i++) {
        u32 a = base + 0x60 * i;
        int x, dx, v;
        if (!r8(a)) { s.shotX[i] = 0x7FFF; s.shotSaid[i] = 0; continue; }
        x = s16(a + 8); dx = x - me->x;
        v = s.shotX[i] == 0x7FFF ? 0 : x - s.shotX[i];
        s.shotX[i] = x;
        if (s.shotSaid[i] || quiet || !S.ShotWarning) continue;
        if (v && (v > 0) != (dx > 0) && iabs(dx) < 260 && iabs(dx) > 10 && iabs(s16(a + 0x10) - me->z) <= 16) { s.shotSaid[i] = 1; arcade_tone_shot(pan_of(dx)); }
    }
}

/* ------------------------------------------------------------------ things on the ground */
static void picked(const Player* me) {      /* Tower of Doom: which coins have just vanished right beside the player? */
    Thing t[56];
    int n = read_things(t, 56), i, j;
    for (i = 0; i < s.lastN; i++) {
        if (s.last[i].box || s.last[i].kind != 0 || iabs(s.last[i].x - me->x) > 60 || iabs(s.last[i].z - me->z) > 26) continue;
        for (j = 0; j < n; j++) if (t[j].id == s.last[i].id && iabs(t[j].x - s.last[i].x) < 30) break;
        if (j == n) { str_cpy(s.took, sizeof s.took, s.last[i].name); s.tookAt = now; proto("arcade", "Verschwunden neben mir: %s", s.took); }
    }
    memcpy(s.last, t, sizeof *t * n); s.lastN = n;
}
static int is_done(int id) { int i; for (i = 0; i < s.doneN; i++) if (s.doneId[i] == id) return 1; return 0; }
static void things(const Player* me, const Foe* f, int nf, int quiet) {
    Thing t[56];
    int n = read_things(t, 56), i, best = -1, bd = 0, foeNear = 0;
    /* forget finished places when the thing is gone */
    for (i = 0; i < s.doneN; i++) { int j, there = 0; for (j = 0; j < n; j++) if (t[j].id == s.doneId[i]) there = 1; if (!there) { s.doneId[i] = s.doneId[--s.doneN]; i--; } }
    for (i = 0; i < nf; i++) if (iabs(f[i].x - me->x) < 230) foeNear = 1;
    for (i = 0; i < n; i++) {
        int d = iabs(t[i].x - me->x) + 2 * iabs(t[i].z - me->z);
        if (iabs(t[i].x - me->x) > 330 || t[i].no || is_done(t[i].id)) continue;
        if (best < 0 || d < bd) { best = i; bd = d; }
    }
    if (best < 0) { s.nearId = -1; return; }
    {
        int dx = t[best].x - me->x, dz = t[best].z - me->z, tol = 14;
        int at = t[best].sign ? iabs(dx) <= 27 && iabs(dz) <= 5 : iabs(dx) <= (t[best].box ? g_reach[G] : 20) && iabs(dz) <= tol;    /* signs: numbers of the game */
        if (at) {
            if (s.nearId != t[best].id) {
                s.nearId = t[best].id; s.nearSince = now;
                if (!quiet && S.ItemHints && !(foeNear && s.foeAny) && !said_recently(t[best].name, 5000)) {
                    static int traps;
                    int box = t[best].box && !t[best].sign && G == TOD;
                    sp_sayf(0, T(t[best].sign ? "at_sign" : box ? (t[best].lock ? "at_box_lock" : "at_box_tod") : t[best].box ? "at_box" : "at_item"), t[best].name);
                    if (box && !t[best].lock && traps < 2) { traps++; sp_queue(T("box_trap")); }
                }
            } else if (now - s.nearSince > (t[best].box ? 15000u : 6000u)) {   /* cannot be taken or already open: leave it alone */
                if (s.doneN < 8) s.doneId[s.doneN++] = t[best].id;
                proto("arcade", "Gegenstand %d (%s) uebergangen", t[best].id, t[best].name);
            }
        } else if (s.nearId == t[best].id && iabs(dx) > 70) s.nearId = -1;
        if (quiet || foeNear || !S.ItemTone || (int)(now - s.itemPulseAt) < 0) return;
        arcade_tone_item(iabs(dz) <= (t[best].sign ? 5 : tol), up_dir(dz), pan_of(dx), t[best].box, S.VolItems);
        s.itemPulseAt = now + 200 + pulse_ms(bd, 16);
    }
}

/* ------------------------------------------------------------------ own values */
/* Shadow over Mystara counts its level internally (starts at 12 for the fighter), the shown number is not known yet */
static void sp_say_level(int l) { if (G == SOM) sp_queue(T("level_new")); else sp_sayf(0, T("level_up"), l); }
static void own_values(const Player* me, int quiet) {
    int p = pct(me->hp, me->max);
    if (!s.meSeen) {
        s.meSeen = 1; s.hp = me->hp; s.silver = me->silver; s.level = me->level; s.hpStep = p > 75 ? 100 : p > 50 ? 75 : p > 25 ? 50 : 25;
        proto("arcade", "Eigener Spieler %d: Klasse %d, Energie %d von %d, Silber %d, Stufe %d, Position %d,%d,%d", s.me + 1, me->cls, me->hp, me->max, me->silver, me->level, me->x, me->h, me->z);
        return;
    }
    if (me->hp != s.hp) {
        int d = me->hp - s.hp;
        proto("arcade", "Energie %d -> %d von %d", s.hp, me->hp, me->max);
        if (d < 0) { s.dmg -= d; s.dmgAt = now; if (S.HealthTone && me->hp >= 0) arcade_tone_hurt(); }
        else if (me->hp > 0) {
            if (s.hp > 0 && !S.EaseHealth) { if (S.HealthTone) arcade_tone_heal(); if (S.HealthSay) sp_sayf(0, T("hp"), p); }
            s.hpStep = p > 75 ? 100 : p > 50 ? 75 : p > 25 ? 50 : 25; s.downSaid = 0;
        }
        s.hp = me->hp;
    }
    if (s.dmg && now - s.dmgAt > 700) {
        int st = p > 75 ? 100 : p > 50 ? 75 : p > 25 ? 50 : 25;
        s.dmg = 0;
        if (me->hp > 0 && (S.HealthSay == 2 || (S.HealthSay == 1 && st < s.hpStep))) sp_sayf(0, T("hp"), p);
        s.hpStep = st;
    }
    if (me->hp <= 0 && !s.downSaid && me->max > 0 && phase_playing(s.phase)) { s.downSaid = 1; sp_say(T("defeated")); }
    if (S.LowHealth && !quiet && me->hp > 0 && p < 30 && (int)(now - s.heartAt) >= 0) { arcade_tone_heart(); s.heartAt = now + 1600; }
    if (me->silver != s.silver) {
        int d = me->silver - s.silver;
        s.silver = me->silver;
        if (d > 0) { s.silverAcc += d; s.silverAt = now; if (S.ReadPickups && !S.EaseSilver) arcade_tone_pick(); }
        else if (S.ReadPickups && !S.EaseSilver) sp_sayf(0, T(G == TOD ? "money_left" : "silver_left"), me->silver);
    }
    if (G == TOD && s.silverAcc && now - s.silverAt > 300 && s.tookAt && now - s.tookAt < 1500) { if (S.ReadPickups && !S.EaseSilver) sp_sayf(0, T("took"), s.took); s.silverAcc = 0; s.tookAt = 0; }
    if (s.silverAcc && now - s.silverAt > 700) { if (s.silverAcc >= 5 && S.ReadPickups && !S.EaseSilver) sp_sayf(0, T(G == TOD ? "money_got" : "silver_got"), s.silverAcc, me->silver); s.silverAcc = 0; }
    if (me->level != s.level) { if (me->level == s.level + 1 && S.HealthSay) sp_say_level(me->level); s.level = me->level; }
}

/* Tower of Doom: message of the game about something picked up */
static int g_todPop;
static void tod_popup(void) {
    int c = r16(0xFF14C8), t = r16(0xFF14CE), item = r16(0xFF14CA);
    int key = t ? c * 0x10000 + item : 0;
    if (key == g_todPop) return;
    g_todPop = key;
    if (!key) return;
    proto("arcade", "Einblendung: %x, %x, %x, Zeit %d", c, item, r16(0xFF14CC), t);
    if ((c & 0x100) && S.ReadPickups && r8(0xFF14CC) == s.me && tod_thing(item) && item > 3) {
        static int hints;
        arcade_tone_pick(); s.popAt = now ? now : 1; sp_sayf(0, T("took"), tod_thing(item));
        if (((item >= 22 && item <= 28) || (item >= 41 && item <= 44)) && hints < 2) { hints++; sp_sayf(0, T("took_use"), controls_button(2), controls_button(1)); }
    }
}

/* ------------------------------------------------------------------ walls and the edge of the picture */
static void walls(const Player* me, int quiet) {
    int dx = 0, dz = 0;
    if (pad_down(XI_DPAD_RIGHT) || IN.lx > 18000 || key_down(0x27)) dx = 1;
    else if (pad_down(XI_DPAD_LEFT) || IN.lx < -18000 || key_down(0x25)) dx = -1;
    if (pad_down(XI_DPAD_UP) || IN.ly > 18000 || key_down(0x26)) dz = 1;
    else if (pad_down(XI_DPAD_DOWN) || IN.ly < -18000 || key_down(0x28)) dz = -1;
    if (IN.btn & 0xF300 || IN.lt > 60 || IN.rt > 60) s.actAt = now;
    /* which way is "further back"? learned from up/down on the stick */
    if (dz && me->free && me->h == 0 && now - s.actAt > 600 && me->z != s.lastZ && iabs(me->z - s.lastZ) < 8) {
        s.zVotes += ((me->z - s.lastZ) > 0) == (dz > 0) ? 1 : -1;
        s.zVotes = clampi(s.zVotes, -60, 60);
        if (s.zVotes < -20 && s.zSign > 0) { s.zSign = -1; proto("arcade", "Tiefe: kleinere Werte sind weiter hinten"); }
        if (s.zVotes > 20 && s.zSign < 0) { s.zSign = 1; proto("arcade", "Tiefe: groessere Werte sind weiter hinten"); }
    }
    s.lastZ = me->z;
    if (quiet || !S.WallTone || (!dx && !dz) || me->x != s.wx || me->z != s.wz || now - s.actAt < 700) { s.wx = me->x; s.wz = me->z; s.wallSince = now; return; }
    if (now - s.wallSince > 300 && now - s.wallAt > 700) { s.wallAt = now; arcade_tone_wall(dx, dz); }
}

/* ------------------------------------------------------------------ help the player asked for */
static int g_easeSaid;
static void ease(const Player* me) {
    int any = S.EaseHealth || S.EaseSilver || S.EaseTime;
    if (!any) { g_easeSaid = 0; return; }
    if (game_online()) { if (!g_easeSaid) { g_easeSaid = 1; logf_("Erleichterungen: online aus"); } return; }
    if (!s.playing) { s.todClock = 0; return; }
    if (S.EaseHealth && me->free && me->hp > 0 && me->hp < me->max) w16(me->a + (G == SOM ? 0x62 : 0x50), me->max);
    if (S.EaseSilver && me->silver < 9999) { u32 a = me->a + (G == SOM ? 0x114 : 0x84); w16(a, 0); w16(a + 2, 0x9999); }
    if (S.EaseTime && G == TOD) {
        int t = r16(A5 + 0x68);
        if (t > s.todClock) s.todClock = t;
        else if (t < s.todClock && s.todClock - t < 200) w16(A5 + 0x68, s.todClock);
        else s.todClock = t;
    }
}

/* ------------------------------------------------------------------ protocol for the development */
static void snapshot(SB* b, const Player* me) {
    Foe f[28]; Thing t[56];
    int n = read_foes(f, 28), i;
    sb_addf(b, "Phase %x Szene %d Ich %d,%d,%d Blick %d Energie %d/%d frei %d", s.phase, s.scene, me->x, me->h, me->z, me->face, me->hp, me->max, me->free);
    if (G == SOM) sb_addf(b, " Zustand %x/%x/%x", r8(me->a + 4), r8(me->a + 5), r8(me->a + 6)); else sb_addf(b, " Zustand %x Uhr %d", r16(me->a + 4), r16(A5 + 0x68));
    for (i = 0; i < n; i++) sb_addf(b, " | %s%s#%d %d,%d,%d %d/%d", f[i].boss ? "B:" : "", nm(f[i].n, 0), f[i].slot, f[i].x, f[i].h, f[i].z, f[i].hp, f[i].max);
    n = read_things(t, 56);
    for (i = 0; i < n; i++) {
        sb_addf(b, " | %s#%d(%d.%d) %d,%d,%d", t[i].name, t[i].id, t[i].kind, t[i].var, t[i].x, t[i].h, t[i].z);
        if (t[i].box) { u32 q = (G == SOM ? A5 + 0x6EDE : A5 + 0x67C8) + 0x80 * (t[i].id - 64); sb_addf(b, " z%x/%x/%x/%x", r8(q + 4), r8(q + 5), r8(q + 0x60), r8(q + 0x61)); }
    }
    if (G == SOM) for (i = 0; i < 32; i++) { u32 a = A5 + 0x4A9E + 0x50 * i; if (r8(a) && r8(a + 2) == 7) sb_addf(b, " | Ausgang#%d v%d z%x/%x %d,%d", i, r8(a + 3), r8(a + 4), r8(a + 5), s16(a + 8), s16(a + 0x10)); }
}

/* ------------------------------------------------------------------ status on demand */
static int load(int game) {
    B = game_ram(); G = game;
    if (!B || !mem_readable(B, 0x400000)) return 0;
    V = game_vram();
    now = tick_ms();
    return 1;
}
void arcade_status(int game) {
    char o[700], t[200];
    Player me;
    Foe f[28];
    int n, i, best = -1, bd = 0, key, q;
    if (!load(game)) { sp_sayf(1, T("status_game"), game_name(game)); return; }
    if (s.me < 0) { sp_sayf(1, T("status_game"), game_name(game)); sp_queue(T("status_noplayers")); return; }
    read_player(s.me, &me);
    fmt(o, sizeof o, T("st_hp"), pct(me.hp, me.max), me.hp, me.max);
    if (G == SOM) fmt(t, sizeof t, "%s.", PICK(CLS_SOM[me.cls])); else fmt(t, sizeof t, T("st_who"), PICK(CLS_TOD[me.cls]), me.level);
    str_cat(o, sizeof o, " "); str_cat(o, sizeof o, t);
    inv_name(&me, t, 100, &key, &q);
    if (t[0]) { char u[160]; if (q >= 0 && q != 0xFF) fmt(u, sizeof u, T("st_inv_n"), t, q); else fmt(u, sizeof u, T("st_inv"), t); str_cat(o, sizeof o, " "); str_cat(o, sizeof o, u); }
    fmt(t, sizeof t, T(G == TOD ? "st_money" : "st_silver"), me.silver); str_cat(o, sizeof o, " "); str_cat(o, sizeof o, t);
    if (G == TOD && r8(A5 + 0x5C) > 0 && r8(A5 + 0x5C) < 10) { fmt(t, sizeof t, T("st_keys"), r8(A5 + 0x5C)); str_cat(o, sizeof o, " "); str_cat(o, sizeof o, t); }
    n = read_foes(f, 28);
    for (i = 0; i < n; i++) { int d = iabs(f[i].x - me.x) + 2 * iabs(f[i].z - me.z); if (best < 0 || d < bd) { best = i; bd = d; } }
    if (best < 0) { str_cat(o, sizeof o, " "); str_cat(o, sizeof o, T("st_nofoe")); }
    else {
        char pl[120], u[240];
        place_text(f[best].x - me.x, f[best].z - me.z, f[best].h, pl, sizeof pl);
        fmt(u, sizeof u, T(n == 1 ? "st_foe1" : "st_foes"), n, nm(f[best].n, 0), pl, pct(f[best].hp, f[best].max));
        str_cat(o, sizeof o, " "); str_cat(o, sizeof o, u);
    }
    sp_say(o);
}
void arcade_surround(int game) {
    SB b;
    Player me;
    Foe f[28];
    Thing t[56];
    int n, m, i, k, cnt = 0;
    u32 used = 0;
    if (!load(game) || s.me < 0) { sp_say(T("status_noplayers")); return; }
    read_player(s.me, &me);
    sb_init(&b);
    n = read_foes(f, 28);
    for (k = 0; k < 6 && k < n; k++) {
        int best = -1, bd = 0; char pl[120];
        for (i = 0; i < n; i++) { int d = iabs(f[i].x - me.x) + 2 * iabs(f[i].z - me.z); if (!(used & (1u << i)) && (best < 0 || d < bd)) { best = i; bd = d; } }
        used |= 1u << best;
        place_text(f[best].x - me.x, f[best].z - me.z, f[best].h, pl, sizeof pl);
        sb_addf(&b, "%s%s %s. ", f[best].boss ? "Boss " : "", nm(f[best].n, 0), pl); cnt++;
    }
    m = read_things(t, 56);
    for (i = 0, k = 0; i < m && k < 6; i++) {
        char pl[120];
        if (iabs(t[i].x - me.x) > 330) continue;
        place_text(t[i].x - me.x, t[i].z - me.z, 0, pl, sizeof pl);
        sb_addf(&b, "%s %s. ", t[i].name, pl); cnt++; k++;
    }
    if (!cnt) sb_add(&b, T("around_none"));
    sp_say(b.p);
    sb_free(&b);
}
void arcade_marker(SB* b) {
    Player me;
    int i;
    if (!load(game_active_index())) return;
    if (s.me >= 0) { read_player(s.me, &me); snapshot(b, &me); sb_add(b, "\r\n"); }
    if (G == TOD) { int n = screen_lines(); for (i = 0; i < n; i++) sb_addf(b, " [%d,%d] %s\r\n", g_ln[i].row, g_ln[i].col, g_ln[i].t); }
    else for (i = 0; i < 32; i++) { u32 a = A5 + 0x4A9E + 0x50 * i; if (r8(a)) sb_addf(b, " SET#%d Art %d.%d Zustand %x/%x Text %x bei %d,%d\r\n", i, r8(a + 2), r8(a + 3), r8(a + 4), r8(a + 5), r32(a + 0x24), s16(a + 8), s16(a + 0x10)); }
}
int arcade_frame(void) {   /* picture counter of the running game, to see whether it stands still */
    u8* b = game_running() == 1 ? game_ram() : 0;
    { u32 c = game_active_index() == SOM ? A5 + 0x6E : A5 + 0x68; return b ? (b[c] << 8) | b[c + 1] : -1; }
}
void arcade_repeat_dialog(void) {
    if (load(game_active_index()) && G == TOD && s.sub == 0x402) { sp_say(s.sel >= 0 && s.sel < 4 ? PICK(CLS_TOD[s.sel]) : T("sel_none")); return; }
    if (B && G == TOD && s.phase == 8 && s.nmOn == 1 && s.nmCell < 60) {
        char t[60]; nm_char(NM_CELL[s.nmCell], t, sizeof t);
        sp_say(s.nmCell == 0x38 ? T("nm_del") : s.nmCell == 0x3A ? T("nm_end") : t);
        return;
    }
    if (G == TOD ? g_scrText[0] : g_dialog[0]) sp_say(G == TOD ? g_scrText : g_dialog); else sp_say(T("no_dialog"));
}

/* ------------------------------------------------------------------ tick */
void arcade_tick(int game) {
    Player me;
    Foe f[28];
    int ph, sc, n, quiet, m;
    if (!load(game)) return;
    ph = cur_phase(); sc = cur_scene();
    if (ph != s.phase || sc != s.scene) {
        proto("arcade", "%s Phase %x -> %x, Szene %d -> %d", G == SOM ? "som" : "tod", s.phase, ph, s.scene, sc);
        if (G == SOM && sc >= 69 && sc <= 82 && sc != s.scene) sp_queue(T("shop"));
        if (sc != s.scene) { s.foeAny = 0; s.clearAt = 0; s.doneN = 0; s.nearId = -1; memset(s.foeHp, 0, sizeof s.foeHp); s.todClock = 0; }
        s.phase = ph; s.scene = sc;
    }
    s.playing = phase_playing(ph);
    s.dialog = 0;
    if (G == SOM) { som_texts(); som_choice(); if (S.VerboseLog) tod_texts(); } else { tod_choice(); if (!s.dialog && s.playing) g_choiceRaw[0] = 0; tod_texts(); }
    m = find_me();
    if (m != s.me) { s.me = m; s.meSeen = 0; s.invInit = 0; proto("arcade", "Eigener Spieler: %d", m + 1); }
    if (G == TOD) tod_select();
    if (m < 0) {
        if (s.wasIn && s.playing) { s.wasIn = 0; s.out = 1; sp_say(T("continue_now")); }
        return;
    }
    read_player(m, &me);
    if (me.hp > 0 && s.playing) {
        s.wasIn = 1;
        if (s.out) { s.out = 0; sp_queue(T("back_in")); }
    }
    if (me.max <= 0 || me.max > 2000) return;
    quiet = !s.playing || s.dialog || !me.free || me.hp <= 0 || gfx_paused() || controls_needed();
    if (s.playing && !s.started && me.free && !gfx_paused()) { s.started = 1; controls_first_play(); }
    ease(&me);
    own_values(&me, quiet);
    inventory(&me);
    if (G == TOD) { tod_popup(); tod_sign(&me); }
    if (!s.playing) { s.foeNewAt = 0; s.lastN = 0; return; }
    if (G == TOD) picked(&me);
    n = read_foes(f, 28);
    enemies(&me, f, n, quiet);
    shots(&me, quiet);
    things(&me, f, n, quiet);
    walls(&me, quiet);
    if (S.VerboseLog && now - s.logAt > 1000) { SB b; s.logAt = now; sb_init(&b); snapshot(&b, &me); if (b.len > 3800) b.p[3800] = 0; proto("arcade", "%s", b.p); sb_free(&b); }
}
