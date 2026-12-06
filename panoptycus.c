/*
 * PANOPTYCUS (ASCII / bare-metal edition)
 * ======================================================================
 * Idle-RPG-Manager im Stil von "Panoptyca" -- neu gedacht fuer Geraete
 * mit einer seriellen Schnittstelle (UART / USB-CDC / Terminal).
 *
 *  - eine einzige Quelldatei, keine Dateien zur Laufzeit, kein Speichern
 *  - alle Einstellungen werden beim Kompilieren eingebettet (CFG_* unten,
 *    ueberschreibbar mit -DCFG_NAME=wert)
 *  - Ausgabe ausschliesslich als ASCII-Art + ANSI/VT100-Escape-Sequenzen
 *    ueber stdout, Eingabe ueber stdin
 *  - Terminalgroesse wird per Escape-Sequenz (Cursor-Position-Report)
 *    abgefragt und laufend neu geprueft -> alles skaliert dynamisch
 *  - Kern ohne libc-Abhaengigkeit (eigene Zahlenformatierung, kein float,
 *    kein libm). Nur die kleine HAL am Ende der Plattformschicht ist
 *    plattformabhaengig (POSIX oder Raspberry-Pi-Pico-SDK).
 *
 * Speicher (Richtwerte, siehe "make size"):
 *    Bildpuffer : 2 * MAX_COLS * MAX_ROWS * 2 Byte   (320x100 -> 128 KB)
 *    Spielstand : ~70 KB bei 16 Helden (NHERO), ~10 KB bei 2 Helden
 *    ROM        : ~40 KB (Cortex-M33, -Os)
 *  Fuer kleine Chips: -DMAX_COLS=200 -DMAX_ROWS=60 -DNHERO=4
 *
 * Lizenz: GPL-3.0-or-later (wie das Original von Ronny Barthmann)
 */

#if !defined(TARGET_RP2350) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

typedef int64_t  i64;
typedef uint64_t u64;
typedef uint32_t u32;
typedef int16_t  i16;
typedef int8_t   i8;
typedef uint16_t u16;
typedef uint8_t  u8;

/* ====================================================================== */
/* Einstellungen (zur Kompilierzeit)                                      */
/* ====================================================================== */
#ifndef MAX_COLS
#define MAX_COLS 320            /* groesste unterstuetzte Terminalbreite   */
#endif
#ifndef MAX_ROWS
#define MAX_ROWS 100            /* groesste unterstuetzte Terminalhoehe    */
#endif
#ifndef NHERO
#define NHERO 16                /* Heldenplaetze (1..16), = max. Karten    */
#endif
#define MIN_COLS 100            /* kleinste sinnvolle Terminalgroesse      */
#define MIN_ROWS 32
#define DEF_COLS 132            /* Annahme, falls das Terminal schweigt    */
#define DEF_ROWS 43

#ifndef CFG_START_GOLD
#define CFG_START_GOLD 150
#endif
#ifndef CFG_START_MATERIAL
#define CFG_START_MATERIAL 20
#endif
#ifndef CFG_HERO_SLOTS_START
#define CFG_HERO_SLOTS_START 4
#endif
#ifndef CFG_HERO_SLOTS_MAX
#define CFG_HERO_SLOTS_MAX 16
#endif
#ifndef CFG_GAMESPEED_PCT
#define CFG_GAMESPEED_PCT 100   /* Spielgeschwindigkeit in %                */
#endif
#ifndef CFG_COLOR
#define CFG_COLOR 1             /* 256-Farben-ANSI (0 = monochrom)          */
#endif
#ifndef CFG_FLOATTEXT
#define CFG_FLOATTEXT 1         /* Schadenszahlen                           */
#endif
#ifndef CFG_POWER_BASE
#define CFG_POWER_BASE 5        /* PowerCurve = base * 10^(exp*lvl/100)     */
#endif
#ifndef CFG_POWER_EXP_X1000
#define CFG_POWER_EXP_X1000 5699
#endif
#ifndef CFG_MON_HP_FACTOR
#define CFG_MON_HP_FACTOR 6
#endif
#ifndef CFG_MON_ATK_PCT
#define CFG_MON_ATK_PCT 50      /* Monster-Angriff = 0.5 * PowerCurve       */
#endif
#ifndef CFG_MON_ARMOR_FACTOR
#define CFG_MON_ARMOR_FACTOR 4
#endif
#ifndef CFG_GOLD_PCT
#define CFG_GOLD_PCT 60         /* Gold pro Kill = 0.6 * PowerCurve         */
#endif
#ifndef CFG_BONUS_FIRST
#define CFG_BONUS_FIRST 60
#endif
#ifndef CFG_BONUS_REPEAT
#define CFG_BONUS_REPEAT 15
#endif
#ifndef CFG_HERO_XP_BASE
#define CFG_HERO_XP_BASE 100
#endif
#ifndef CFG_HERO_XP_GROWTH_X100
#define CFG_HERO_XP_GROWTH_X100 10   /* 0.1  je Level (Exponent)            */
#endif
#ifndef CFG_HERO_XP_CURVE_X10
#define CFG_HERO_XP_CURVE_X10 33     /* 3.3 * (lvl/100)^2                   */
#endif
#ifndef CFG_KILL_XP_BASE
#define CFG_KILL_XP_BASE 4
#endif
#ifndef CFG_KILL_XP_GROWTH_X100
#define CFG_KILL_XP_GROWTH_X100 10
#endif
#ifndef CFG_PLAYER_XP_BASE
#define CFG_PLAYER_XP_BASE 300
#endif
#ifndef CFG_PLAYER_XP_GROWTH_X100
#define CFG_PLAYER_XP_GROWTH_X100 15
#endif
#ifndef CFG_HERO_HP_BASE
#define CFG_HERO_HP_BASE 150
#endif
#ifndef CFG_HERO_HP_GROWTH_X10
#define CFG_HERO_HP_GROWTH_X10 46
#endif
#ifndef CFG_HERO_MANA_BASE
#define CFG_HERO_MANA_BASE 100
#endif
#ifndef CFG_HERO_MANA_GROWTH_X10
#define CFG_HERO_MANA_GROWTH_X10 12
#endif
#ifndef CFG_HERO_ATK_BASE
#define CFG_HERO_ATK_BASE 3
#endif
#ifndef CFG_HERO_ATK_GROWTH_X10
#define CFG_HERO_ATK_GROWTH_X10 30
#endif
#ifndef CFG_AGGRO_HERO
#define CFG_AGGRO_HERO 720
#endif
#ifndef CFG_AGGRO_MON
#define CFG_AGGRO_MON 900
#endif
#ifndef CFG_AGGRO_BOSS
#define CFG_AGGRO_BOSS 1200
#endif
#ifndef CFG_RETREAT_PCT
#define CFG_RETREAT_PCT 22
#endif
#ifndef CFG_RESUME_PCT
#define CFG_RESUME_PCT 60
#endif
#ifndef CFG_PARTY_HP_PCT
#define CFG_PARTY_HP_PCT 160
#endif
#ifndef CFG_DEATH_SECONDS
#define CFG_DEATH_SECONDS 300
#endif
#ifndef CFG_RESTOCK_SECONDS
#define CFG_RESTOCK_SECONDS 600
#endif
#ifndef CFG_CHEST_BASE
#define CFG_CHEST_BASE 10
#endif
#ifndef CFG_CHEST_ITEM_PCT
#define CFG_CHEST_ITEM_PCT 10
#endif
#ifndef CFG_WINGS_DEN
#define CFG_WINGS_DEN 400
#endif
#ifndef CFG_SKIP_CHANCE
#define CFG_SKIP_CHANCE 20
#endif
#ifndef CFG_SELL_PCT
#define CFG_SELL_PCT 35
#endif
#ifndef CFG_CRAFT_PCT
#define CFG_CRAFT_PCT 50
#endif
#ifndef CFG_UPG_PCT
#define CFG_UPG_PCT 50
#endif
#ifndef CFG_UPG_GROWTH_PCT
#define CFG_UPG_GROWTH_PCT 135
#endif
#ifndef CFG_SHOP_FACTOR
#define CFG_SHOP_FACTOR 40
#endif

/* Spiel-Takt: 20 Ticks/s (= 3 Frames des Originals bei 60 FPS) */
#define TICK_MS   50
#define TPS       20
#define NMON      80            /* Monster pro Karte                        */
#define NINV      168
#define NSTAGE    60
#define NFX       48
#define NFLT      64
#define NLOG      40
#define LOGW      90
#define NTIER     6
#define NCLASS    7
#define NSKILL    42
#define HERO_RAD  30
#define PX_COL    32            /* Welt-Pixel pro Terminalspalte            */
#define PX_ROW    64            /* Welt-Pixel pro Terminalzeile             */

/* ====================================================================== */
/* kleine Helfer                                                          */
/* ====================================================================== */
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int iabs(int a) { return a < 0 ? -a : a; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static i64 i64max(i64 a, i64 b) { return a > b ? a : b; }
static i64 i64min(i64 a, i64 b) { return a < b ? a : b; }
static int fdiv(int a, int b) { int q = a / b; if ((a % b) && ((a < 0) != (b < 0))) q--; return q; }

static void zero(void *p, size_t n) { u8 *d = (u8 *)p; while (n--) *d++ = 0; }

static u32 rng_s = 2463534242u;
static u32 rnd32(void) { rng_s ^= rng_s << 13; rng_s ^= rng_s >> 17; rng_s ^= rng_s << 5; return rng_s; }
static int rnd(int n) { return n > 0 ? (int)(rnd32() % (u32)n) : 0; }

static u32 isqrt64(u64 v) {
    u64 r = 0, b = 1ULL << 62;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return (u32)r;
}
static int dist2(int dx, int dy) { return (int)isqrt64((u64)((i64)dx * dx + (i64)dy * dy)); }

/* 10^(e/100) als ganze Zahl (e = 0..1700), ohne libm */
static const u32 P10T[21] = {
    65536,73533,82505,92572,103868,116541,130762,146717,164619,184706,207243,232531,260904,292739,328458,368536,413504,463959,520571,584090,655360
};
/* mul * 10^(e/1000)  (e in Tausendstel-Dekaden, 0..17000) */
static i64 pmul(i64 mul, int e) {
    static const i64 PW[4] = { 1, 10, 100, 1000 };
    if (e < 0) e = 0;
    if (e > 17000) e = 17000;
    int w = e / 1000, f = e % 1000, k = f / 50, r = f % 50;
    i64 fm = P10T[k] + ((i64)(P10T[k + 1] - P10T[k]) * r) / 50;
    i64 v = (fm * mul * 1000) >> 16;            /* Wert * 1000 */
    if (w >= 3) { int ww = w - 3; while (ww--) v *= 10; return v; }
    return (v + PW[3 - w] / 2) / PW[3 - w];
}
/* 1000 * log10(v) (abgerundet) */
static int L10(i64 v) {
    int lo = 0, hi = 17000;
    while (lo < hi) { int m = (lo + hi + 1) / 2; if (pmul(1, m) <= v) lo = m; else hi = m - 1; }
    return lo;
}

/* sin/cos: 256 Einheiten = voller Kreis, Ergebnis * 1024 */
static const i16 SINQ[65] = {
    0, 25, 50, 75, 100, 125, 150, 175, 199, 224, 248, 273, 297, 321, 345, 369, 392, 415, 438, 461, 483, 505, 527, 549, 570,
    591, 612, 632, 652, 672, 691, 710, 728, 746, 764, 781, 797, 814, 829, 844, 859, 873, 887, 900, 912, 924, 935, 946, 956,
    965, 974, 982, 989, 996, 1001, 1006, 1011, 1015, 1018, 1021, 1022, 1023, 1024, 1024, 1024
};
static int isin(int a) {
    a &= 255;
    if (a <= 64) return SINQ[a];
    if (a <= 128) return SINQ[128 - a];
    if (a <= 192) return -SINQ[a - 128];
    return -SINQ[256 - a];
}
static int icos(int a) { return isin(a + 64); }
/* cos fuer Grad 0..180 (x1024) */
static const i16 COSD[19] = { 1024, 1020, 1008, 989, 962, 928, 887, 839, 784, 724, 658, 587, 512, 433, 350, 265, 178, 89, 0 };
static int cosd(int deg) {
    if (deg < 0) deg = -deg;
    if (deg > 180) deg = 180;
    int neg = 0;
    if (deg > 90) { deg = 180 - deg; neg = 1; }
    int k = deg / 5, r = deg % 5;
    int v = COSD[k] + ((COSD[k + 1 - (k == 18)] - COSD[k]) * r) / 5;
    return neg ? -v : v;
}

/* ---- kleines printf: %s %d %D(i64) %N(kompakt) %P(x/100) %c %%, Breite/-/0/.n ---- */
static int fnum(char *b, i64 v) {
    char t[24]; int n = 0, p = 0;
    if (v < 0) v = 0;
    if (v < 1000) {
        if (v == 0) t[n++] = '0';
        while (v > 0) { t[n++] = (char)('0' + v % 10); v /= 10; }
        while (n) b[p++] = t[--n];
        b[p] = 0; return p;
    }
    {
        static const char U[] = "KMBTQ"; i64 d = 1000; int k = 0;
        while (k < 4 && v >= d * 1000) { d *= 1000; k++; }
        i64 whole = v / d, frac = (v % d) * 100 / d;
        if (k == 0) frac /= 10;
        if (whole == 0) t[n++] = '0';
        while (whole > 0) { t[n++] = (char)('0' + whole % 10); whole /= 10; }
        while (n) b[p++] = t[--n];
        b[p++] = '.';
        if (k == 0) b[p++] = (char)('0' + frac);
        else { b[p++] = (char)('0' + frac / 10); b[p++] = (char)('0' + frac % 10); }
        b[p++] = U[k]; b[p] = 0; return p;
    }
}
static int fmt(char *d, int n, const char *f, ...) {
    va_list ap; int p = 0;
    va_start(ap, f);
#define PUT(c) do { if (p < n - 1) d[p] = (c); p++; } while (0)
    while (*f) {
        if (*f != '%') { PUT(*f++); continue; }
        f++;
        int left = 0, zero_ = 0, w = 0, prec = -1;
        for (;; f++) { if (*f == '-') left = 1; else if (*f == '0') zero_ = 1; else break; }
        while (*f >= '0' && *f <= '9') w = w * 10 + (*f++ - '0');
        if (*f == '.') { f++; prec = 0; while (*f >= '0' && *f <= '9') prec = prec * 10 + (*f++ - '0'); }
        char t[32]; const char *s = t; int len = 0; char c = *f++;
        if (c == 's') { s = va_arg(ap, const char *); if (!s) s = "?"; while (s[len] && (prec < 0 || len < prec)) len++; }
        else if (c == 'c') { t[0] = (char)va_arg(ap, int); len = 1; }
        else if (c == 'd' || c == 'D' || c == 'N' || c == 'P') {
            i64 v = (c == 'd') ? (i64)va_arg(ap, int) : va_arg(ap, i64);
            if (c == 'N') len = fnum(t, v);
            else {
                char r[24]; int k = 0, neg = v < 0; u64 u = neg ? (u64)(-v) : (u64)v;
                if (c == 'P') {
                    u64 fr = u % 100; u /= 100;
                    char q[24]; int m = 0;
                    if (u == 0) q[m++] = '0';
                    while (u) { q[m++] = (char)('0' + u % 10); u /= 10; }
                    if (neg) t[len++] = '-';
                    while (m) t[len++] = q[--m];
                    t[len++] = '.'; t[len++] = (char)('0' + fr / 10); t[len++] = (char)('0' + fr % 10);
                } else {
                    if (u == 0) r[k++] = '0';
                    while (u) { r[k++] = (char)('0' + u % 10); u /= 10; }
                    if (neg) t[len++] = '-';
                    while (k) t[len++] = r[--k];
                }
            }
        } else if (c == '%') { t[0] = '%'; len = 1; }
        else { t[0] = c; len = 1; }
        int pad = w > len ? w - len : 0;
        if (!left) while (pad--) PUT(zero_ && c != 's' ? '0' : ' ');
        for (int i = 0; i < len; i++) PUT(s[i]);
        if (left) while (pad--) PUT(' ');
        if (!c) break;
    }
    if (n > 0) d[p < n ? p : n - 1] = 0;
    va_end(ap);
#undef PUT
    return p;
}
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }

/* ====================================================================== */
/* Spieldaten                                                             */
/* ====================================================================== */
enum { CL_KNIGHT, CL_MAGE, CL_ARCHER, CL_WARRIOR, CL_ASSASSIN, CL_SHAMAN, CL_PRIEST };
enum { TR_NORMAL, TR_MAGIC, TR_RARE, TR_UNIQUE, TR_BOSS, TR_LEGEND };
enum { CAT_NONE, CAT_WEAPON, CAT_OFFHAND, CAT_HELM, CAT_CHEST, CAT_GLOVES, CAT_BOOTS, CAT_BAG,
       CAT_NECK, CAT_RING, CAT_POTION, CAT_WINGS, CAT_MATERIAL, CAT_COUNT };
enum { EQ_WEAPON, EQ_OFF, EQ_HELM, EQ_CHEST, EQ_GLOVES, EQ_BOOTS, EQ_BAG, EQ_NECK, EQ_RING1, EQ_RING2,
       EQ_POT1, EQ_POT2, EQ_POT3, EQ_WINGS, EQ_COUNT };
enum { POT_HEAL, POT_MANA, POT_SPEED, POT_ARMOR, POT_AS, POT_COUNT };
enum { MAT_ORE, MAT_WOOD, MAT_LEATHER, MAT_ESSENCE, MAT_COUNT };
enum { BF_SPEED, BF_ARMOR, BF_ATTACK, BF_AS };
enum { ST_NONE, ST_FAN, ST_CIRCLE, ST_NOVA, ST_CONE, ST_DASH, ST_CHAIN, ST_HEAL, ST_BUFF, ST_POISON, ST_RAIN, ST_CHANNEL };
enum { MT_DEMON, MT_SLIME, MT_BAT, MT_BRUTE, MT_SPITTER, MT_COUNT };
enum { RL_NORMAL, RL_MINI, RL_BOSS };
enum { RUN_PLAY, RUN_CLEAR, RUN_LOST };

typedef struct {
    const char *name;
    u8 nslot, first, slotLv[7];
    int chestDen;
    int effect, wings, bag, chestArmor;
    u16 potEff[5]; u8 potSec, potCost, potRefill, craftBase, craftStep, craftSimple, craftPotion;
    i64 valueMul, matValue;
    int monHp, monAtk10, monXp10, monGold100, monSize100, monSpawn, chestRolls;
    int shopUnlock, stockBase, stockVar, stockMax;
} Tier;

static const Tier TIERS[NTIER] = {
    { "Normal",     7, 0,  {0, 1, 5, 10, 15, 20, 25}, 10,      3,  10,    3,   1,  {10, 15, 10, 10, 10},   6, 25, 3, 5, 3, 4, 3, 1,     2,     1, 10,   10,   50,    100,  0,    1,  0,  30, 20, 100 },
    { "Magisch",    5, 7,  {20, 25, 35, 45, 50},       100,    6,  30,    10,  3,  {20, 30, 20, 25, 20},   8, 20, 3, 4, 2, 3, 3, 8,     14,    2, 12,   25,  125,  100, 1000,  2,  8,  6,  5,  30 },
    { "Selten",     5, 12, {40, 50, 60, 70, 80},       1000,   12, 60,    30,  10, {35, 50, 35, 50, 35},   10, 16, 4, 3, 2, 3, 2, 64,    98,    4, 15,   60,  300,  100,  200,  3,  20, 3,  3,  10 },
    { "Einzigartig",5, 17, {60, 70, 80, 90, 100},      10000,  25, 110,   100, 30, {55, 70, 50, 100, 60},  12, 12, 4, 2, 1, 2, 2, 512,   686,   8, 20,   150, 750,  115,   50,  5,  40, 1,  2,  3 },
    { "Boss",       1, 22, {80},                       100000, 50, 190,   300, 100,{80, 90, 75, 175, 90},  15, 8,  5, 2, 0, 2, 2, 4096,  4802,  7, 16,   400, 2000, 115,   0,   10, 60, 0,  2,  2 },
    { "Legendaer",  1, 23, {100},                      1000000,100,300,   1000,300,{100,100,100,300,150},  20, 5,  6, 1, 0, 1, 1, 32768, 33614, 64, 50,  2000,10000,115,   5,   30, 100,0,  2,  2 },
};

typedef struct { const char *name; char glyph; u8 fg; int hp100, mana100, atk100, move, range, interval, ranged; const char *desc; } Cls;
static const Cls CLS[NCLASS] = {
    { "Ritter",       'K', 7,  150, 60,  100, 9,  90,  36, 0, "Schwer gepanzerter Frontkaempfer. Haelt viel aus." },
    { "Magier",       'M', 9,  70,  200, 125, 9,  520, 45, 1, "Arkane Fernkaempfer. Viel Mana, wenig Leben." },
    { "Bogenschuetze",'A', 4,  85,  100, 110, 11, 560, 30, 1, "Schneller Fernkaempfer mit vielen Pfeilen." },
    { "Krieger",      'W', 6,  130, 60,  120, 9,  100, 55, 0, "Wuchtige Flaechenschlaege. Langsam, aber verheerend." },
    { "Assassine",    'S', 3,  85,  90,  90,  13, 70,  18, 0, "Blitzschneller Nahkaempfer, Krits und Gift." },
    { "Schamane",     'H', 15, 100, 150, 105, 9,  450, 42, 1, "Blitze, Gift und Heilung ueber Zeit." },
    { "Priester",     'P', 13, 110, 180, 85,  9,  420, 48, 1, "Heiler und Lichtmagier." },
};
static const char *const NOUN[NCLASS] = { "Schwert", "Stab", "Bogen", "Axt", "Dolch", "Totem", "Zepter" };
static const char *const OFFN[NCLASS] = { "Schild", "Foliant", "Koecher", "Zweitaxt", "Zweitdolch", "Fetisch", "Reliquie" };
static const char *const PREFIX[24] = {
    "Rost", "Holz", "Kupfer", "Bronze", "Eisen", "Stahl", "Silber", "Runen", "Sturm", "Mond", "Frost", "Flammen",
    "Daemmer", "Wolfs", "Koenigs", "Himmels", "Drachen", "Sonnen", "Phantom", "Seelen", "Welten", "Abgrund", "Titanen", "Ewigkeits"
};
static const char *const APART[4] = { "Helm", "Panzer", "Handschuhe", "Stiefel" };
static const char *const CATN[CAT_COUNT] = { "-", "Waffe", "Sekundaerwaffe", "Helm", "Brustpanzer", "Handschuhe", "Stiefel", "Tragetasche", "Halskette", "Ring", "Trank", "Fluegel", "Material" };
static const char *const MATN[MAT_COUNT] = { "Erz", "Holz", "Leder", "Essenz" };
static const char *const POTN[POT_COUNT] = { "Heiltrank", "Manatrank", "Tempotrank", "Ruestungstrank", "Angriffstempo-Trank" };
static const char *const RINGN[4] = { "Kriegerring", "Assassinenring", "Elementarring", "Lebensring" };
static const char *const NECKN[4] = { "Kriegerkette", "Assassinenkette", "Elementarkette", "Lebenskette" };
static const char *const EQN[EQ_COUNT] = { "Waffe", "Sekundaer", "Helm", "Brust", "Handschuhe", "Stiefel", "Tasche", "Halskette", "Ring 1", "Ring 2", "Trank 1", "Trank 2", "Trank 3", "Fluegel" };
static const char *const MONN[MT_COUNT] = { "Daemon", "Schleim", "Fledermaus", "Unhold", "Spucker" };
static const char TCOL[NTIER] = { 1, 7, 5, 6, 3, 10 };   /* Farbindex je Stufe */

/* Staerke-Tabelle (Ritter-Referenz) x100: 24 Slots x Item-Level 0..21, aus Strength.ods */
static const u32 STRTAB[24][22] = {
  {500,600,707,816,936,1060,1199,1344,1508,1680,1875,2080,2312,2574,2869,3220,3696,4312,5083,6024,7275,8866},
  {1500,1600,1717,1836,1976,2120,2289,2464,2668,2880,3125,3380,3672,4004,4379,4830,5456,6272,7293,8534,10185,15345},
  {2500,2600,2727,2856,3016,3180,3379,3584,3828,4080,5000,5330,5712,6149,6644,8050,8976,10192,11713,13554,20079,26939},
  {3500,3600,3737,3876,4056,4240,4469,4704,4988,5280,6250,6630,7072,7579,8154,9660,10736,12152,13923,16064,22989,30349},
  {4500,4600,4747,4896,5096,5300,5559,5824,6148,6480,7500,7930,8432,9009,9664,11270,12496,14112,16133,18574,25899,33759},
  {5500,5600,5757,5916,6136,6360,6649,6944,7308,7680,8750,9230,9792,10439,11174,12880,14256,16072,18343,21084,28809,37169},
  {6500,6600,6767,6936,7176,7420,7739,8064,8468,8880,10000,10530,11152,11869,12684,14490,16016,18032,20553,23594,31719,40579},
  {25000,26000,27270,28560,30160,32330,34880,37520,40600,43800,50000,55250,61200,67925,75500,96600,111408,130536,154700,188250,232800,306900},
  {35000,36000,37370,38760,40560,42930,45780,48720,52200,55800,62500,68250,74800,82225,90600,112700,129008,150136,176800,213350,261900,341000},
  {45000,46000,47470,48960,50960,53530,56680,59920,63800,67800,75000,81250,88400,96525,105700,128800,146608,169736,198900,238450,291000,375100},
  {55000,56000,57570,59160,61360,64130,67580,71120,75400,79800,87500,94250,102000,110825,120800,144900,164208,189336,221000,263550,320100,409200},
  {65000,66000,67670,69360,71760,74730,78480,82320,87000,91800,100000,107250,115600,125125,135900,161000,181808,208936,243100,288650,349200,443300},
  {250000,260000,272700,285600,301600,323300,348800,375200,406000,438000,500000,552500,612000,679250,755000,966000,1114608,1306536,1547000,1882500,2328000,3069000},
  {350000,360000,373700,387600,405600,429300,457800,487200,522000,558000,625000,682500,748000,822250,906000,1127000,1290608,1502536,1768000,2133500,2619000,3410000},
  {450000,460000,474700,489600,509600,535300,566800,599200,638000,678000,750000,812500,884000,965250,1057000,1288000,1466608,1698536,1989000,2384500,2910000,3751000},
  {550000,560000,575700,591600,613600,641300,675800,711200,754000,798000,875000,942500,1020000,1108250,1208000,1449000,1642608,1894536,2210000,2635500,3201000,4092000},
  {650000,660000,676700,693600,717600,747300,784800,823200,870000,918000,1000000,1072500,1156000,1251250,1359000,1610000,1818608,2090536,2431000,2886500,3492000,4433000},
  {2500000,2600000,2727000,2856000,3016000,3233000,3488000,3752000,4060000,4380000,5000000,5525000,6120000,6792500,7550000,9660000,11146608,13066536,15470000,18825000,23280000,30690000},
  {3500000,3600000,3737000,3876000,4056000,4293000,4578000,4872000,5220000,5580000,6250000,6825000,7480000,8222500,9060000,11270000,12906608,15026536,17680000,21335000,26190000,34100000},
  {4500000,4600000,4747000,4896000,5096000,5353000,5668000,5992000,6380000,6780000,7500000,8125000,8840000,9652500,10570000,12880000,14666608,16986536,19890000,23845000,29100000,37510000},
  {5500000,5600000,5757000,5916000,6136000,6413000,6758000,7112000,7540000,7980000,8750000,9425000,10200000,11082500,12080000,14490000,16426608,18946536,22100000,26355000,32010000,40920000},
  {6500000,6600000,6767000,6936000,7176000,7473000,7848000,8232000,8700000,9180000,10000000,10725000,11560000,12512500,13590000,16100000,18186608,20906536,24310000,28865000,34920000,44330000},
  {25000000,26000000,27270000,28560000,30160000,32330000,34880000,37520000,40600000,43800000,50000000,55250000,61200000,67925000,75500000,96600000,111466608,130666536,154700000,188250000,232800000,306900000},
  {250000000,260000000,272700000,285600000,301600000,318000000,327001090,336002240,348003480,360004800,375017500,390020800,408024480,429028600,453033220,483075670,528100320,588131320,663170170,753218370,873340470,1023739970}
};

typedef struct {
    const char *name; u8 unlock, type; u16 cd; u8 n; u16 dur; u8 buff, mana; u16 mult10, radius, angle, speed; u8 pct;
} Skill;
#define SK(nm, ul, ty, cd, n, dur, bf, mana, mult, rad, ang, spd, pct) { nm, ul, ty, cd, n, dur, bf, mana, mult, rad, ang, spd, pct }
static const Skill SKILLS[NSKILL] = {
    /* Ritter */
    SK("Schildhieb", 1, ST_CONE, 90, 0, 0, 0, 4, 20, 160, 110, 0, 0),
    SK("Wirbelwind", 5, ST_NOVA, 150, 0, 0, 0, 8, 18, 190, 360, 0, 0),
    SK("Sturmangriff", 12, ST_DASH, 240, 0, 0, 0, 10, 25, 400, 0, 0, 0),
    SK("Eiserne Haut", 20, ST_BUFF, 900, 0, 480, BF_ARMOR, 12, 0, 0, 0, 0, 100),
    SK("Kriegsruf", 35, ST_BUFF, 1200, 0, 600, BF_ATTACK, 15, 0, 0, 0, 0, 50),
    SK("Erdbeben", 55, ST_NOVA, 600, 0, 0, 0, 25, 40, 340, 360, 0, 0),
    /* Magier */
    SK("Arkansalve", 1, ST_FAN, 30, 5, 0, 0, 10, 8, 0, 40, 10, 0),
    SK("Arkanring", 5, ST_CIRCLE, 60, 36, 0, 0, 30, 6, 0, 360, 10, 0),
    SK("Arkanstrom", 12, ST_CHANNEL, 120, 20, 60, 0, 15, 5, 0, 20, 10, 0),
    SK("Schrotflinte", 20, ST_FAN, 90, 49, 0, 0, 40, 5, 0, 48, 10, 0),
    SK("Blitzkette", 35, ST_CHAIN, 180, 6, 0, 0, 20, 30, 450, 0, 0, 0),
    SK("Meteorregen", 55, ST_RAIN, 480, 12, 0, 0, 40, 40, 450, 0, 0, 0),
    /* Bogenschuetze */
    SK("Pfeilfaecher", 1, ST_FAN, 30, 5, 0, 0, 8, 8, 0, 40, 20, 0),
    SK("Pfeilkreis", 5, ST_CIRCLE, 60, 36, 0, 0, 25, 6, 0, 360, 20, 0),
    SK("Pfeilhagel", 12, ST_CHANNEL, 120, 20, 60, 0, 15, 5, 0, 20, 20, 0),
    SK("Schrotpfeil", 20, ST_FAN, 90, 49, 0, 0, 40, 5, 0, 48, 20, 0),
    SK("Giftpfeile", 35, ST_FAN, 150, 3, 0, 0, 15, 10, 0, 16, 18, 60),
    SK("Pfeilregen", 55, ST_RAIN, 480, 14, 0, 0, 40, 35, 480, 0, 0, 0),
    /* Krieger */
    SK("Wuchtschlag", 1, ST_CONE, 100, 0, 0, 0, 5, 25, 180, 140, 0, 0),
    SK("Kreissaege", 5, ST_NOVA, 150, 0, 0, 0, 8, 20, 210, 360, 0, 0),
    SK("Axtwurf", 12, ST_FAN, 120, 1, 0, 0, 8, 35, 0, 0, 16, 0),
    SK("Berserker", 20, ST_BUFF, 900, 0, 600, BF_ATTACK, 12, 0, 0, 0, 0, 80),
    SK("Bodenstampfer", 35, ST_NOVA, 400, 0, 0, 0, 20, 40, 320, 360, 0, 0),
    SK("Blutrausch", 55, ST_BUFF, 1200, 0, 480, BF_AS, 20, 0, 0, 0, 0, 100),
    /* Assassine */
    SK("Dolchfaecher", 1, ST_FAN, 40, 5, 0, 0, 6, 9, 0, 30, 22, 0),
    SK("Schattenschritt", 5, ST_DASH, 150, 0, 0, 0, 8, 25, 340, 0, 0, 0),
    SK("Giftnebel", 12, ST_POISON, 300, 0, 90, 0, 12, 10, 240, 360, 0, 0),
    SK("Klingentanz", 20, ST_NOVA, 90, 0, 0, 0, 6, 25, 130, 360, 0, 0),
    SK("Rauchbombe", 35, ST_BUFF, 600, 0, 400, BF_SPEED, 8, 0, 0, 0, 0, 60),
    SK("Todesstoss", 55, ST_CHAIN, 240, 1, 0, 0, 15, 80, 160, 0, 0, 0),
    /* Schamane */
    SK("Blitzschlag", 1, ST_CHAIN, 80, 3, 0, 0, 6, 15, 500, 0, 0, 0),
    SK("Giftwolke", 5, ST_POISON, 240, 0, 120, 0, 12, 10, 270, 360, 0, 0),
    SK("Donnerruf", 12, ST_RAIN, 300, 8, 0, 0, 20, 25, 420, 0, 0, 0),
    SK("Geisterheilung", 20, ST_HEAL, 600, 0, 0, 0, 15, 0, 0, 0, 0, 25),
    SK("Sturmgeist", 35, ST_BUFF, 900, 0, 500, BF_AS, 15, 0, 0, 0, 0, 50),
    SK("Gewitter", 55, ST_RAIN, 600, 20, 0, 0, 40, 25, 620, 0, 0, 0),
    /* Priester */
    SK("Heiliger Strahl", 1, ST_FAN, 45, 3, 0, 0, 6, 12, 0, 20, 14, 0),
    SK("Heilung", 5, ST_HEAL, 420, 0, 0, 0, 12, 0, 0, 0, 0, 35),
    SK("Laeuterung", 12, ST_NOVA, 180, 0, 0, 0, 12, 25, 260, 360, 0, 0),
    SK("Segen", 20, ST_BUFF, 900, 0, 600, BF_ARMOR, 12, 0, 0, 0, 0, 80),
    SK("Himmelslicht", 35, ST_RAIN, 420, 6, 0, 0, 25, 35, 420, 0, 0, 0),
    SK("Goettlicher Zorn", 55, ST_NOVA, 600, 0, 0, 0, 35, 60, 420, 360, 0, 0),
};
#define SKILL_ID(cls, i) ((cls) * 6 + (i))

/* Monstertypen: hp/atk in Zehnteln, speed in 0.1 px/Frame, Radius in px */
typedef struct { u8 hp10, atk10, speed10, radius, ranged; } MonT;
static const MonT MONT[MT_COUNT] = { {10, 10, 22, 32, 0}, {16, 7, 12, 34, 0}, {5, 8, 42, 24, 0}, {22, 15, 16, 46, 0}, {8, 10, 18, 30, 1} };

/* Kartenvorlagen (Koordinaten in Pixeln wie im Original) */
typedef struct { u8 kind, role; i16 a[6]; } Spawn;       /* kind: 0 Punkt, 1 Linie, 2 Raster */
typedef struct { i16 x, y; } Pt;
typedef struct { i16 sx, sy; u8 nsp, nwp; const Spawn *sp; const Pt *wp; } Tmpl;

static const Spawn SP1[] = { {0, RL_BOSS, {6800, 4500}}, {0, 0, {4500, 6000}}, {0, 0, {4700, 6000}}, {0, 0, {4500, 5200}}, {0, 0, {4700, 5200}}, {0, 0, {5200, 4200}}, {0, 0, {5200, 4500}} };
static const Pt WP1[] = { {4600, 6800}, {4600, 4500}, {6800, 4500} };
static const Spawn SP2[] = { {0, RL_BOSS, {7500, 5900}}, {2, 0, {6000, 5800, 7500, 7300, 300, 300}} };
static const Pt WP2[] = { {7500, 7300}, {6100, 6000}, {7500, 5900} };
static const Spawn SP3[] = { {0, RL_BOSS, {7400, 1950}}, {1, 0, {5200, 3050, 6700, 3050, 50, 0}} };
static const Pt WP3[] = { {2200, 5300}, {3500, 5300}, {3500, 3100}, {6700, 3000}, {6700, 2000}, {7400, 1950} };
static const Spawn SP4[] = { {0, RL_BOSS, {5900, 900}}, {0, RL_MINI, {5700, 2000}}, {2, 0, {2000, 700, 2400, 1000, 400, 150}}, {2, 0, {4000, 700, 4500, 1000, 500, 150}},
                             {2, 0, {2000, 1850, 2400, 2150, 400, 150}}, {2, 0, {4000, 1850, 4500, 2150, 500, 150}} };
static const Pt WP4[] = { {1100, 2000}, {5700, 2000}, {1100, 2000}, {1100, 900}, {5900, 900} };
static const Spawn SP5[] = { {0, RL_BOSS, {11600, 17400}}, {0, RL_MINI, {13500, 13000}}, {0, RL_MINI, {15800, 13000}},
    {0, 0, {15844, 13068}}, {0, 0, {15764, 13028}}, {0, 0, {14892, 13032}}, {0, 0, {14812, 12992}}, {0, 0, {14368, 13144}}, {0, 0, {14288, 13104}},
    {0, 0, {13492, 12980}}, {0, 0, {13412, 12940}}, {0, 0, {13504, 15128}}, {0, 0, {13424, 15088}}, {0, 0, {13396, 15436}}, {0, 0, {13316, 15396}},
    {0, 0, {11984, 15496}}, {0, 0, {11904, 15456}}, {0, 0, {11648, 15764}}, {0, 0, {11568, 15724}} };
static const Pt WP5[] = { {16000, 15500}, {15836, 15236}, {15844, 15272}, {15804, 13048}, {15308, 13016}, {14852, 13012}, {14464, 13024}, {14328, 13124}, {13876, 13120},
    {13452, 12960}, {13472, 14400}, {13464, 15108}, {13356, 15416}, {13164, 15488}, {11944, 15476}, {11740, 15532}, {11608, 15744}, {11596, 16824}, {11600, 17400} };
#define TM(sx, sy, S, W) { sx, sy, (u8)ARR_(S), (u8)ARR_(W), S, W }
#define ARR_(a) ((int)(sizeof(a) / sizeof((a)[0])))
static const Tmpl TMPL[5] = { TM(1020, 6900, SP1, WP1), TM(6150, 7300, SP2, WP2), TM(2200, 3000, SP3, WP3), TM(1100, 5500, SP4, WP4), TM(16000, 17500, SP5, WP5) };

/* Kapitel / Tempel / Ruinen */
static const char *const CHAPN[10] = { "Grenzland", "Dunkelwald", "Sumpf der Vergessenen", "Aschewueste", "Frostgipfel", "Kristallhoehlen", "Verlorene Stadt", "Vulkanschmiede", "Schattenreich", "Der Abgrund" };
static const char *const TEMPN[5] = { "Tempel des Eisens", "Tempel des Feuers", "Tempel des Sturms", "Tempel der Schatten", "Tempel des Himmels" };
static const char *const RUINN[5] = { "Ruinen I", "Ruinen II", "Ruinen III", "Ruinen IV", "Ruinen V" };
static const u8 TEMPLV[5] = { 5, 25, 45, 65, 85 }, RUINLV[5] = { 10, 30, 50, 70, 90 };
/* Hintergrund-Zeichen je Kapitel: 4 Zeichen, Farbe, Dichte (von 32) */
static const char *const BGG[10] = { "',.`", "TtY^", "~,\"-", ".:'`", "*.'+", "^v<>", "#=|+", "^.:*", ".:`'", ":;.\"" };
static const u8 BGC[10] = { 15, 15, 16, 12, 8, 11, 2, 3, 9, 2 };

typedef struct { u8 kind, chapter, index, level, tmpl, party; int hp100, atk100, xp100; i16 req; } Stage;
enum { SK_STORY, SK_TEMPLE, SK_RUINS };

/* ====================================================================== */
/* Plattformschicht (HAL): 6 Funktionen, sonst nichts                      */
/* ====================================================================== */
static volatile int hal_quit = 0;       /* gesetzt bei SIGINT/SIGTERM/Strg-C */
static volatile int hal_winch = 0;      /* Terminal koennte sich veraendert haben */

#if defined(TARGET_RP2350)
/* ---- Raspberry Pi Pico 2 (W): stdio ueber USB-CDC oder UART ---- */
#include "pico/stdlib.h"
#if LIB_PICO_STDIO_USB
#include "pico/stdio_usb.h"
#endif
static u32 hal_ms(void) { return to_ms_since_boot(get_absolute_time()); }
static void hal_write(const char *s, int n) { stdio_put_string(s, n, false, false); stdio_flush(); }
static int hal_getc(void) { int c = getchar_timeout_us(0); return c < 0 ? -1 : (c & 255); }
static void hal_wait(int ms) { if (ms > 0) sleep_us((uint64_t)ms * 1000u); }
static int hal_connected(void) {
#if LIB_PICO_STDIO_USB
    return stdio_usb_connected();
#else
    return 1;
#endif
}
static void hal_init(void) {
    stdio_init_all();
    while (!hal_connected()) sleep_ms(100);     /* warten, bis ein Terminal verbunden ist */
    sleep_ms(300);
    rng_s ^= time_us_32() | 1u;
}
static void hal_done(void) { }

/* ---- Flash-Ring: Bereich HINTER dem Programm bis zum Ende des Flashs ---- */
#include "hardware/flash.h"
#include "pico/flash.h"
extern char __flash_binary_end;
static u32 fl_ring_start(void) { return ((u32)(uintptr_t)&__flash_binary_end - XIP_BASE + FLASH_SECTOR_SIZE - 1u) & ~(u32)(FLASH_SECTOR_SIZE - 1u); }
static u32 fl_ring_end(void) { return PICO_FLASH_SIZE_BYTES; }
static void fl_read(u32 off, void *dst, u32 n) { const u8 *s = (const u8 *)(XIP_BASE + off); u8 *d = (u8 *)dst; while (n--) *d++ = *s++; }
typedef struct { u32 off, len; const u8 *data; } FlJob;
/* Laeuft mit deaktivierten Interrupts und angehaltenem zweiten Kern; muss komplett im RAM liegen,
 * da waehrend Erase/Program kein Code aus dem Flash ausgefuehrt werden kann. */
static void __no_inline_not_in_flash_func(fl_job)(void *p) {
    FlJob *j = (FlJob *)p;
    flash_range_erase(j->off, (j->len + FLASH_SECTOR_SIZE - 1u) & ~(u32)(FLASH_SECTOR_SIZE - 1u));
    flash_range_program(j->off, j->data, j->len);
}
/* off: Vielfaches von 4096, len: Vielfaches von 256. flash_safe_execute() sperrt IRQs und pausiert Core 1. */
static int fl_write(u32 off, const u8 *data, u32 len) {
    FlJob j; j.off = off; j.len = len; j.data = data;
    return flash_safe_execute(fl_job, &j, 2000) == PICO_OK;
}
#define SV_BACKEND "Flash (QSPI)"
#else
/* ---- POSIX (Linux & Co.): termios + poll ---- */
#include <unistd.h>
#include <termios.h>
#include <poll.h>
#include <time.h>
#include <signal.h>
#include <errno.h>
static struct termios t_old;
static int t_saved;
static void on_sig(int s) { if (s == SIGWINCH) hal_winch = 1; else hal_quit = 1; }
static u32 hal_ms(void) { struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts); return (u32)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u); }
static void hal_write(const char *s, int n) {
    while (n > 0) {
        ssize_t w = write(1, s, (size_t)n);
        if (w < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN) { struct pollfd p = { 1, POLLOUT, 0 }; poll(&p, 1, 50); continue; }
            return;
        }
        s += w; n -= (int)w;
    }
}
static int hal_getc(void) { unsigned char c; ssize_t r = read(0, &c, 1); return r == 1 ? c : -1; }
static void hal_wait(int ms) { struct pollfd p = { 0, POLLIN, 0 }; if (ms > 0) poll(&p, 1, ms); }
static void hal_init(void) {
    struct sigaction sa;
    zero(&sa, sizeof sa);
    sa.sa_handler = on_sig;
    sigaction(SIGINT, &sa, 0); sigaction(SIGTERM, &sa, 0); sigaction(SIGHUP, &sa, 0); sigaction(SIGWINCH, &sa, 0);
    if (tcgetattr(0, &t_old) == 0) {
        struct termios t = t_old;
        t.c_iflag &= ~(tcflag_t)(BRKINT | ICRNL | INPCK | ISTRIP | IXON | INLCR | IGNCR);
        t.c_oflag &= ~(tcflag_t)OPOST;
        t.c_cflag |= CS8;
        t.c_lflag &= ~(tcflag_t)(ECHO | ICANON | IEXTEN | ISIG);
        t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
        tcsetattr(0, TCSANOW, &t);
        t_saved = 1;
    }
    rng_s ^= (u32)getpid() * 2654435761u ^ hal_ms();
}
static void hal_done(void) { if (t_saved) tcsetattr(0, TCSANOW, &t_old); }

/* ---- "Flash" als 4-MB-Datei: Verhalten wie echter NOR-Flash (Erase -> 0xFF, Program = AND) ---- */
#include <fcntl.h>
#include <sys/stat.h>
#ifndef SAVE_FILE
#define SAVE_FILE "panoptycus-flash.bin"
#endif
#ifndef SIM_FLASH_BYTES
#define SIM_FLASH_BYTES (4u * 1024u * 1024u)
#endif
#ifndef SIM_PROGRAM_BYTES
#define SIM_PROGRAM_BYTES 131072u       /* simulierter Programmbereich am Anfang (wird nie beschrieben) */
#endif
#define SV_BACKEND "Datei " SAVE_FILE
static int fl_fd = -1;
static u32 fl_ring_start(void) { return (SIM_PROGRAM_BYTES + 4095u) & ~4095u; }
static u32 fl_ring_end(void) { return SIM_FLASH_BYTES; }
static void fl_read(u32 off, void *dst, u32 n) {
    u8 *d = (u8 *)dst; ssize_t r = -1;
    if (fl_fd < 0) fl_fd = open(SAVE_FILE, O_RDONLY);
    if (fl_fd >= 0) r = pread(fl_fd, d, n, (off_t)off);
    for (u32 i = r < 0 ? 0 : (u32)r; i < n; i++) d[i] = 0xFF;     /* Datei fehlt/zu kurz = leerer Flash */
}
static int fl_write(u32 off, const u8 *data, u32 len) {
    if (fl_fd >= 0) { close(fl_fd); fl_fd = -1; }
    int fd = open(SAVE_FILE, O_RDWR | O_CREAT, 0644);              /* wird beim ersten Schreibzugriff angelegt */
    if (fd < 0) return 0;
    u8 blk[256]; struct stat st; int ok = 1;
    for (int i = 0; i < 256; i++) blk[i] = 0xFF;
    if (fstat(fd, &st) != 0) ok = 0;
    for (u32 p = ok ? (u32)st.st_size : 0; ok && p < SIM_FLASH_BYTES; p += 256) if (pwrite(fd, blk, 256, (off_t)p) != 256) ok = 0;
    if (off + len > SIM_FLASH_BYTES || (off & 4095u) || (len & 255u)) ok = 0;
    for (u32 e = 0; ok && e < ((len + 4095u) & ~4095u); e += 256) if (pwrite(fd, blk, 256, (off_t)(off + e)) != 256) ok = 0;   /* Sektoren loeschen */
    for (u32 p = 0; ok && p < len; p += 256) {                      /* Seiten programmieren: Bits koennen nur 1->0 */
        u8 old[256];
        if (pread(fd, old, 256, (off_t)(off + p)) != 256) { ok = 0; break; }
        for (int i = 0; i < 256; i++) old[i] &= data[p + (u32)i];
        if (pwrite(fd, old, 256, (off_t)(off + p)) != 256) ok = 0;
    }
    if (ok) fsync(fd);
    close(fd);
    return ok;
}
#endif

/* ====================================================================== */
/* Terminal-Ausgabe: Bildpuffer, Differenz-Ausgabe, Farben                 */
/* ====================================================================== */
static char ob[4096];
static int on_;
static void oflush(void) { if (on_) { hal_write(ob, on_); on_ = 0; } }
static void oc(char c) { if (on_ >= (int)sizeof ob) oflush(); ob[on_++] = c; }
static void os(const char *s) { while (*s) oc(*s++); }
static void onum(int v) { char t[12]; int n = 0; if (v <= 0) { oc('0'); return; } while (v) { t[n++] = (char)('0' + v % 10); v /= 10; } while (n) oc(t[--n]); }

static int tr_ = 0, tc_ = 0, t_known = 0, t_changed = 0;   /* vom Terminal gemeldete Groesse */
static int W = DEF_COLS, H = DEF_ROWS;                     /* effektive Zeichenflaeche       */
static int use_color = CFG_COLOR;

/* Attribut: Bits 0-6 Zeichen, 7-11 Vordergrund (32), 12-15 Hintergrund (16) */
#define AT(f, b) ((u16)(((f) << 7) | ((b) << 12)))
enum { F_DEF, F_GRY, F_DGY, F_RED, F_GRN, F_YEL, F_ORN, F_BLU, F_LBL, F_MAG, F_PNK, F_CYN, F_BRN, F_WHT, F_DRD, F_DGN, F_OLV, F_TEAL };
enum { B_DEF, B_PAN, B_DRD, B_DGN, B_NAV, B_SEL, B_GRY, B_BRN, B_BAR, B_YEL };
static const u8 FGP[18] = { 0, 250, 241, 203, 46, 220, 208, 39, 117, 207, 218, 51, 137, 231, 124, 34, 100, 30 };
static const u8 BGP[10] = { 0, 235, 52, 22, 17, 24, 238, 94, 237, 58 };

static u16 fb[MAX_ROWS * MAX_COLS], pfb[MAX_ROWS * MAX_COLS];

static void pc(int x, int y, char c, u16 a) {
    if ((unsigned)x < (unsigned)W && (unsigned)y < (unsigned)H) fb[y * MAX_COLS + x] = (u16)(((u8)c & 127) | (a & 0xFF80));
}
static int pt(int x, int y, u16 a, const char *s, int maxw) {
    int n = 0;
    if (maxw < 0) maxw = 9999;
    while (*s && n < maxw) { pc(x + n, y, *s, a); n++; s++; }
    return n;
}
static void pfill(int x, int y, int w, int h, char c, u16 a) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pc(x + i, y + j, c, a);
}
static void pclear(u16 a) { pfill(0, 0, W, H, ' ', a); }
#define PF(x, y, a, maxw, ...) do { char _t[160]; fmt(_t, sizeof _t, __VA_ARGS__); pt((x), (y), (a), _t, (maxw)); } while (0)

/* Rahmen mit optionalem Titel */
static void pbox(int x, int y, int w, int h, u16 a, const char *title) {
    if (w < 2 || h < 2) return;
    for (int i = 1; i < w - 1; i++) { pc(x + i, y, '-', a); pc(x + i, y + h - 1, '-', a); }
    for (int j = 1; j < h - 1; j++) { pc(x, y + j, '|', a); pc(x + w - 1, y + j, '|', a); }
    pc(x, y, '+', a); pc(x + w - 1, y, '+', a); pc(x, y + h - 1, '+', a); pc(x + w - 1, y + h - 1, '+', a);
    if (title && w > 6) { pc(x + 2, y, ' ', a); int n = pt(x + 3, y, AT(F_WHT, 0), title, w - 7); pc(x + 3 + n, y, ' ', a); }
}
/* Balken [####----] : frac in Promille */
static void pbar(int x, int y, int w, int frac, int fg, int bgfg) {
    if (w < 3) return;
    int inner = w - 2, f = clampi(frac, 0, 1000) * inner / 1000;
    if (frac > 0 && f == 0) f = 1;
    pc(x, y, '[', AT(F_GRY, 0)); pc(x + w - 1, y, ']', AT(F_GRY, 0));
    for (int i = 0; i < inner; i++) pc(x + 1 + i, y, i < f ? '#' : '-', i < f ? AT(fg, 0) : AT(bgfg, 0));
}

static int cx_ = -1, cy_ = -1;
static u16 ca_ = 0xFFFF;
static int rev_ = 0;
static void sgr(u16 a) {
    a &= 0xFF80;
    if (a == ca_) return;
    int fg = (a >> 7) & 31, bg = (a >> 12) & 15;
    int ofg = ca_ == 0xFFFF ? -1 : (ca_ >> 7) & 31, obg = ca_ == 0xFFFF ? -1 : (ca_ >> 12) & 15;
    if (use_color) {
        if (fg != ofg) { if (fg == 0) os("\x1b[39m"); else { os("\x1b[38;5;"); onum(FGP[fg < 18 ? fg : 0]); oc('m'); } }
        if (bg != obg) { if (bg == 0) os("\x1b[49m"); else { os("\x1b[48;5;"); onum(BGP[bg < 10 ? bg : 0]); oc('m'); } }
    } else {
        int r = bg != 0;
        if (r != rev_) { os(r ? "\x1b[7m" : "\x1b[27m"); rev_ = r; }
    }
    ca_ = a;
}
static void emit(u16 v) {
    char c = (char)(v & 127);
    sgr(v);
    oc(c < 32 ? ' ' : c);
}
static void present(int full) {
    if (full) {
        os("\x1b[0m\x1b[2J");
        for (int i = 0; i < MAX_ROWS * MAX_COLS; i++) pfb[i] = 0xFFFF;
        ca_ = 0xFFFF; cx_ = cy_ = -1; rev_ = 0;
    }
    for (int y = 0; y < H; y++) {
        u16 *a = &fb[y * MAX_COLS], *b = &pfb[y * MAX_COLS];
        for (int x = 0; x < W; x++) {
            if (a[x] == b[x]) continue;
            if (cy_ == y && cx_ <= x && x - cx_ <= 6) { while (cx_ < x) { emit(a[cx_]); b[cx_] = a[cx_]; cx_++; } }
            else { os("\x1b["); onum(y + 1); oc(';'); onum(x + 1); oc('H'); cx_ = x; cy_ = y; }
            emit(a[x]); b[x] = a[x]; cx_++;
        }
    }
    oflush();
}
static void term_init(void) {
    os("\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[?2048h\x1b[0m\x1b[2J");
    oflush();
}
static void term_done(void) {
    os("\x1b[?2048l\x1b[0m\x1b[?7h\x1b[?25h\x1b[?1049l");
    oflush();
}
/* Terminalgroesse abfragen: Cursor ganz nach rechts unten, Position melden lassen */
static void term_query(void) { os("\x1b" "7\x1b[9999;9999H\x1b[6n\x1b" "8"); oflush(); }

/* ====================================================================== */
/* Terminal-Eingabe: Tasten + Groessenmeldungen                            */
/* ====================================================================== */
enum { K_NONE = 0, K_TAB = 9, K_ENTER = 13, K_ESC = 27, K_QUIT = 3, K_BS = 127,
       K_UP = 1000, K_DOWN, K_LEFT, K_RIGHT, K_PGUP, K_PGDN, K_HOME, K_END, K_BTAB, K_DEL, K_F1 };
static int kst = 0, kp[6], knp, kpend = -1;
static u32 kt0;
static void set_size(int r, int c) {
    if (r >= 4 && c >= 8 && r <= 2000 && c <= 2000) {
        if (r != tr_ || c != tc_) { tr_ = r; tc_ = c; t_changed = 1; }
        t_known = 1;
    }
}
static int kget(void) { if (kpend >= 0) { int c = kpend; kpend = -1; return c; } return hal_getc(); }
static int key_poll(u32 now) {
    for (;;) {
        if (kst == 1 && now - kt0 > 40) { kst = 0; return K_ESC; }
        int c = kget();
        if (c < 0) return 0;
        if (kst == 0) {
            if (c == 27) { kst = 1; kt0 = now; continue; }
            if (c == '\n') return K_ENTER;
            if (c == 8) return K_BS;
            return c;
        }
        if (kst == 1) {
            if (c == '[') { kst = 2; knp = 0; zero(kp, sizeof kp); continue; }
            if (c == 'O') { kst = 3; continue; }
            kst = 0; kpend = c; return K_ESC;
        }
        if (kst == 3) {
            kst = 0;
            switch (c) { case 'A': return K_UP; case 'B': return K_DOWN; case 'C': return K_RIGHT; case 'D': return K_LEFT; case 'H': return K_HOME; case 'F': return K_END; case 'P': return K_F1; }
            continue;
        }
        /* CSI */
        if (c >= '0' && c <= '9') { if (knp < 6) kp[knp] = kp[knp] * 10 + (c - '0'); continue; }
        if (c == ';') { if (knp < 5) knp++; continue; }
        if (c == '?' || c == '<' || c == '>' || c == '=' || c == ' ') continue;
        kst = 0;
        switch (c) {
        case 'A': return K_UP; case 'B': return K_DOWN; case 'C': return K_RIGHT; case 'D': return K_LEFT;
        case 'H': return K_HOME; case 'F': return K_END; case 'Z': return K_BTAB;
        case '~': switch (kp[0]) { case 1: case 7: return K_HOME; case 4: case 8: return K_END; case 3: return K_DEL; case 5: return K_PGUP; case 6: return K_PGDN; case 11: return K_F1; } break;
        case 'R': if (knp >= 1) set_size(kp[0], kp[1]); break;
        case 't': if (kp[0] == 8 && knp >= 2) set_size(kp[1], kp[2]); else if (kp[0] == 48 && knp >= 2) set_size(kp[1], kp[2]); break;
        }
    }
}

/* ====================================================================== */
/* Spielzustand                                                           */
/* ====================================================================== */
typedef struct { u8 cat, tier, kind, idx, level; u16 count; } Item;
typedef struct {
    i64 hp, hpMax, atk, pdps;
    i16 x, y;
    u8 alive, type, tier, role, level, flash, cdA, cdS, cdX, pois, wT, wA, awake;
    i8 last;
} Mon;
typedef struct {
    int used, cls, level, inst, stage, autop, retreat, autoNext, partner, focus, wp, resync, manual, atkCd, chan, chanSkill, chanT;
    int mvx, mvy, x, y, fx, fy, msx, crit, as100, manaRegP, hpRegP, heal, block, cap, chestMask;
    i64 xp, hp, hpMax, mana, manaMax, atk, def, hpAcc, manaAcc;
    int skSlot[4], skCd[4], buffT[4], buffP[4];
    int chest[NTIER], chestLv[NTIER];
    long kills;
    char name[16];
    Item eq[EQ_COUNT];
} Hero;
typedef struct { u8 used, stage, nh, state; u8 hid[2]; int timer, next; int bx0, by0, bx1, by1; Mon mon[NMON]; } Inst;
typedef struct { u8 used, kind, life, ch, col, inst; i16 x, y, x2, y2, r; } Fx;
typedef struct { u8 life, inst, col; i16 x, y; i64 v; } Flt;
typedef struct { Item mats[2]; int nm; i64 gold; } Recipe;
typedef struct { i64 atk, def, atkPct, crit, asPct, msPct, manaPct, manaReg, hpPct, hpReg, cap, block, heal; } Stats;

static Item inv[NINV];
static u8 cleared[NSTAGE];
static i64 gold, pxp;
static int plevel;
static long totalKills;
static u16 shopStock[NTIER][MAT_COUNT];
static int shopTimer;
static Hero heroes[NHERO];
static Inst insts[NHERO];
static Stage STG[NSTAGE];
static Fx fxs[NFX];
static Flt flts[NFLT];
static char logbuf[NLOG][LOGW];
static u8 logc[NLOG];
static int logn;
static u32 watch_mask;
static u32 sim_ticks;
static int opt_float = CFG_FLOATTEXT;
static i16 TB[5][4];

static void logadd(int col, const char *s) {
    int i = logn % NLOG, n = 0;
    while (s[n] && n < LOGW - 1) { logbuf[i][n] = s[n]; n++; }
    logbuf[i][n] = 0; logc[i] = (u8)col; logn++;
}
#define LOG(col, ...) do { char _b[LOGW]; fmt(_b, sizeof _b, __VA_ARGS__); logadd((col), _b); } while (0)

static void add_fx(int in, int kind, int x, int y, int x2, int y2, int r, int life, int col, int ch) {
    if (!(watch_mask & (1u << in))) return;
    for (int i = 0; i < NFX; i++) if (!fxs[i].used) {
        Fx *f = &fxs[i]; f->used = 1; f->kind = (u8)kind; f->life = (u8)life; f->ch = (u8)ch; f->col = (u8)col; f->inst = (u8)in;
        f->x = (i16)x; f->y = (i16)y; f->x2 = (i16)x2; f->y2 = (i16)y2; f->r = (i16)r; return;
    }
}
static void add_float(int in, int x, int y, i64 v, int col) {
    if (!opt_float || !(watch_mask & (1u << in))) return;
    for (int i = 0; i < NFLT; i++) if (!flts[i].life) {
        Flt *f = &flts[i]; f->life = 14; f->inst = (u8)in; f->col = (u8)col; f->x = (i16)x; f->y = (i16)y; f->v = v; return;
    }
}

/* ====================================================================== */
/* Balancing (logarithmische Kurven, reine Ganzzahlen)                    */
/* ====================================================================== */
static i64 powercurve(int l) { return pmul(CFG_POWER_BASE, l * CFG_POWER_EXP_X1000 / 100); }
static i64 xp_need(int l)  { return pmul(CFG_HERO_XP_BASE, CFG_HERO_XP_GROWTH_X100 * 10 * l + CFG_HERO_XP_CURVE_X10 * l * l / 100); }
static i64 xp_kill(int l)  { return pmul(CFG_KILL_XP_BASE, CFG_KILL_XP_GROWTH_X100 * 10 * l); }
static i64 pxp_need(int l) { return pmul(CFG_PLAYER_XP_BASE, CFG_PLAYER_XP_GROWTH_X100 * 10 * l); }
static i64 gold_kill(int l) { return powercurve(l) * CFG_GOLD_PCT / 100; }
static i64 armor_k(int l)  { return powercurve(l) * CFG_MON_ARMOR_FACTOR; }
static i64 hbase_hp(int c, int l)   { return pmul((i64)CFG_HERO_HP_BASE * CLS[c].hp100, CFG_HERO_HP_GROWTH_X10 * l) / 100; }
static i64 hbase_mana(int c, int l) { return pmul((i64)CFG_HERO_MANA_BASE * CLS[c].mana100, CFG_HERO_MANA_GROWTH_X10 * l) / 100; }
static i64 hbase_atk(int c, int l)  { return pmul((i64)CFG_HERO_ATK_BASE * CLS[c].atk100, CFG_HERO_ATK_GROWTH_X10 * l) / 100; }
static int hero_slots(void) {
    int lo = clampi(CFG_HERO_SLOTS_START, 1, NHERO), hi = clampi(CFG_HERO_SLOTS_MAX, lo, NHERO);
    return clampi(lo + plevel * (hi - lo) / 100, lo, hi);
}

/* ====================================================================== */
/* Items                                                                   */
/* ====================================================================== */
static Item mk(int cat, int tier, int kind, int idx) {
    Item it; zero(&it, sizeof it);
    it.cat = (u8)cat; it.tier = (u8)tier; it.kind = (u8)kind; it.idx = (u8)idx; it.count = cat == CAT_POTION ? 100 : 1;
    return it;
}
static Item mkmat(int tier, int kind, int count) { Item it = mk(CAT_MATERIAL, tier, kind, 0); it.count = (u16)count; return it; }
static int is_gear(int c) { return c == CAT_WEAPON || (c >= CAT_HELM && c <= CAT_BOOTS); }
static int slot_of(const Item *it) { const Tier *T = &TIERS[it->tier]; return T->first + imin(it->idx, T->nslot - 1); }
static int req_level(const Item *it) {
    if (is_gear(it->cat)) return TIERS[it->tier].slotLv[imin(it->idx, TIERS[it->tier].nslot - 1)];
    if (it->cat == CAT_OFFHAND) return TIERS[it->tier].slotLv[0];
    return it->cat ? 1 : 0;
}
static int can_level(const Item *it) {
    switch (it->cat) { case CAT_WEAPON: case CAT_OFFHAND: case CAT_HELM: case CAT_CHEST: case CAT_GLOVES: case CAT_BOOTS: case CAT_RING: case CAT_NECK: return it->level < 20; }
    return 0;
}
static int craftable(const Item *it) { return is_gear(it->cat) || it->cat == CAT_OFFHAND || it->cat == CAT_BAG || it->cat == CAT_POTION; }
static i64 tab(int slot, int lv) { return STRTAB[slot][clampi(lv, 0, 21)]; }       /* x100 */
static i64 item_power100(const Item *it) {
    if (it->cat == CAT_WEAPON) return tab(slot_of(it), it->level) * CLS[it->kind % NCLASS].atk100 / 100;
    if (is_gear(it->cat)) return tab(slot_of(it), it->level);
    if (it->cat == CAT_OFFHAND) return tab(TIERS[it->tier].first, it->level) * 35 / 100;
    return 0;
}
static int lognorm(i64 v) {
    static int lo = -1, hi = 0;
    if (lo < 0) { lo = L10(STRTAB[0][0]); hi = L10(STRTAB[23][21]); }
    return clampi((L10(v) - lo) * 1000 / (hi - lo), 0, 1000);
}
static void item_stats(Stats *s, const Item *it) {
    const Tier *T = &TIERS[it->tier];
    i64 pct = (i64)T->effect * (100 + 6 * it->level);           /* Prozent x100 */
    switch (it->cat) {
    case CAT_WEAPON: s->atk += item_power100(it); break;
    case CAT_OFFHAND:
        s->def += item_power100(it);
        switch (it->kind) {
        case CL_KNIGHT: s->block += i64min(pct * 30 / 100, 3000); break;
        case CL_WARRIOR: s->atkPct += pct * 50 / 100; break;
        case CL_MAGE: s->manaPct += pct; break;
        case CL_ARCHER: s->asPct += pct * 40 / 100; break;
        case CL_ASSASSIN: s->crit += pct * 20 / 100; break;
        case CL_SHAMAN: s->manaReg += pct; break;
        case CL_PRIEST: s->heal += pct; break;
        }
        break;
    case CAT_HELM: case CAT_CHEST: case CAT_GLOVES: case CAT_BOOTS: {
        static const u8 W8[4] = { 30, 50, 15, 15 };
        i64 str = item_power100(it); int n = lognorm(str);
        s->def += str * W8[it->cat - CAT_HELM] / 100;
        if (it->cat == CAT_HELM) s->crit += 4000LL * n / 1000;
        if (it->cat == CAT_CHEST) s->cap += (i64)T->chestArmor * 100;
        if (it->cat == CAT_GLOVES) s->asPct += 10000LL * n / 1000;
        if (it->cat == CAT_BOOTS) s->msPct += 6000LL * n / 1000;
        break; }
    case CAT_BAG: s->cap += (i64)T->bag * 100; break;
    case CAT_RING: case CAT_NECK: {
        i64 p = pct * (it->cat == CAT_NECK ? 2 : 1);
        switch (it->kind) {
        case 0: s->atkPct += p; s->crit += p * 20 / 100; break;
        case 1: s->crit += p * 25 / 100; s->asPct += p * 50 / 100; break;
        case 2: s->manaPct += p * 150 / 100; s->manaReg += p; break;
        case 3: s->hpPct += p * 150 / 100; s->hpReg += p * 5 / 100; break;
        }
        break; }
    case CAT_WINGS: s->msPct += (i64)T->wings * 100; break;
    }
}
static i64 base_value(const Item *it) {
    const Tier *T = &TIERS[it->tier]; i64 b = 5 * T->valueMul;
    switch (it->cat) {
    case CAT_WEAPON: case CAT_HELM: case CAT_CHEST: case CAT_GLOVES: case CAT_BOOTS: return b * (100 + 30 * it->idx) / 100;
    case CAT_OFFHAND: return b * 150 / 100;
    case CAT_BAG: return b * 120 / 100;
    case CAT_RING: return b * 3;
    case CAT_NECK: return b * 6;
    case CAT_WINGS: return b * 20;
    case CAT_POTION: return b * 80 / 100;
    case CAT_MATERIAL: return T->matValue;
    }
    return 0;
}
static i64 sell_value(const Item *it) {
    if (!it->cat) return 0;
    i64 v;
    if (it->cat == CAT_MATERIAL) v = base_value(it) * CFG_SELL_PCT / 100 * (it->count ? it->count : 1);
    else v = base_value(it) * (100 + 40 * it->level) / 100 * CFG_SELL_PCT / 100;
    return v < 1 ? 1 : v;
}
static const u8 CMAT[NCLASS][2] = { {MAT_ORE, MAT_LEATHER}, {MAT_WOOD, MAT_ESSENCE}, {MAT_WOOD, MAT_LEATHER}, {MAT_ORE, MAT_WOOD}, {MAT_LEATHER, MAT_ORE}, {MAT_ESSENCE, MAT_LEATHER}, {MAT_ORE, MAT_ESSENCE} };
static void rc_add(Recipe *r, int tier, int kind, int n) { r->mats[r->nm++] = mkmat(tier, kind, n < 1 ? 1 : n); }
static int recipe(const Item *t, Recipe *r) {
    zero(r, sizeof *r);
    if (!craftable(t)) return 0;
    const Tier *T = &TIERS[t->tier]; int n = T->craftBase + T->craftStep * t->idx; Item b = *t; b.level = 0;
    switch (t->cat) {
    case CAT_WEAPON: rc_add(r, t->tier, CMAT[t->kind % NCLASS][0], n); rc_add(r, t->tier, CMAT[t->kind % NCLASS][1], (n + 1) / 2); break;
    case CAT_OFFHAND: n = T->craftSimple; rc_add(r, t->tier, CMAT[t->kind % NCLASS][0], n); rc_add(r, t->tier, CMAT[t->kind % NCLASS][1], (n + 1) / 2); break;
    case CAT_HELM: rc_add(r, t->tier, MAT_ORE, n); rc_add(r, t->tier, MAT_LEATHER, (n + 1) / 2); break;
    case CAT_CHEST: rc_add(r, t->tier, MAT_LEATHER, n); rc_add(r, t->tier, MAT_ORE, (n + 1) / 2); break;
    case CAT_GLOVES: rc_add(r, t->tier, MAT_LEATHER, n); rc_add(r, t->tier, MAT_WOOD, (n + 1) / 2); break;
    case CAT_BOOTS: rc_add(r, t->tier, MAT_WOOD, n); rc_add(r, t->tier, MAT_LEATHER, (n + 1) / 2); break;
    case CAT_BAG: n = T->craftSimple; rc_add(r, t->tier, MAT_LEATHER, n); rc_add(r, t->tier, MAT_WOOD, (n + 1) / 2); break;
    case CAT_POTION: { static const u8 sec[POT_COUNT] = { MAT_WOOD, MAT_ORE, MAT_LEATHER, MAT_ORE, MAT_WOOD };
        n = T->craftPotion; rc_add(r, t->tier, MAT_ESSENCE, n); rc_add(r, t->tier, sec[t->kind % POT_COUNT], (n + 1) / 2); break; }
    }
    r->gold = base_value(&b) * CFG_CRAFT_PCT / 100;
    return 1;
}
static int upgrade_recipe(const Item *it, Recipe *r) {
    zero(r, sizeof *r);
    if (!can_level(it)) return 0;
    Item b = *it; b.level = 0; int mat;
    switch (it->cat) {
    case CAT_WEAPON: case CAT_OFFHAND: mat = CMAT[it->kind % NCLASS][0]; break;
    case CAT_HELM: mat = MAT_ORE; break;
    case CAT_CHEST: case CAT_GLOVES: mat = MAT_LEATHER; break;
    case CAT_BOOTS: mat = MAT_WOOD; break;
    default: mat = MAT_ESSENCE;
    }
    rc_add(r, it->tier, mat, 1 + it->level / 2);
    i64 g = base_value(&b) * CFG_UPG_PCT / 100;
    for (int i = 0; i < it->level; i++) g = g * CFG_UPG_GROWTH_PCT / 100;
    r->gold = g;
    return 1;
}
static int item_levelup(Item *it) {
    if (!can_level(it)) return it->level;
    if (it->level == 19 && rnd(100) < CFG_SKIP_CHANCE) it->level = 21; else it->level++;
    return it->level;
}
static void item_name(const Item *it, char *b, int n) {
    switch (it->cat) {
    case CAT_WEAPON: fmt(b, n, "%s-%s", PREFIX[slot_of(it) % 24], NOUN[it->kind % NCLASS]); break;
    case CAT_HELM: case CAT_CHEST: case CAT_GLOVES: case CAT_BOOTS: fmt(b, n, "%s-%s", PREFIX[slot_of(it) % 24], APART[it->cat - CAT_HELM]); break;
    case CAT_OFFHAND: fmt(b, n, "%s", OFFN[it->kind % NCLASS]); break;
    case CAT_BAG: fmt(b, n, "Tragetasche"); break;
    case CAT_RING: fmt(b, n, "%s", RINGN[it->kind & 3]); break;
    case CAT_NECK: fmt(b, n, "%s", NECKN[it->kind & 3]); break;
    case CAT_POTION: fmt(b, n, "%s", POTN[it->kind % POT_COUNT]); break;
    case CAT_WINGS: fmt(b, n, "Fluegel"); break;
    case CAT_MATERIAL: fmt(b, n, "%s", MATN[it->kind % MAT_COUNT]); break;
    default: fmt(b, n, "-");
    }
}
/* Beschreibungszeilen (je 48 Zeichen) */
static int item_describe(const Item *it, char L[][56], int max) {
    int c = 0; Stats s; zero(&s, sizeof s);
    if (!it->cat) return 0;
#define LN(...) do { if (c < max) fmt(L[c++], 56, __VA_ARGS__); } while (0)
    LN("%s - %s", CATN[it->cat], TIERS[it->tier].name);
    if (it->cat == CAT_WEAPON || it->cat == CAT_OFFHAND) LN("Klasse: %s", CLS[it->kind % NCLASS].name);
    if (req_level(it) > 1 && it->cat != CAT_MATERIAL) LN("Benoetigt Helden-Level %d", req_level(it));
    if (can_level(it) || it->level) LN("Item-Level %d / 20", it->level);
    if (it->cat == CAT_MATERIAL) { LN("Anzahl: %d", it->count); return c; }
    if (it->cat == CAT_POTION) {
        static const char *const PD[POT_COUNT] = { "Heilt %d%% Leben", "Gibt %d%% Mana", "+%d%% Lauftempo", "+%d%% Ruestung", "+%d%% Angriffstempo" };
        char t[40]; fmt(t, sizeof t, PD[it->kind % POT_COUNT], TIERS[it->tier].potEff[it->kind % POT_COUNT]);
        LN("%s", t);
        if (it->kind >= POT_SPEED) LN("Dauer %d s", TIERS[it->tier].potSec);
        LN("Ladung %d%%  (%d%% je Schluck, +%d%% je Kill)", it->count, TIERS[it->tier].potCost, TIERS[it->tier].potRefill);
        return c;
    }
    item_stats(&s, it);
    if (s.atk) LN("Angriff      +%P", s.atk);
    if (s.def) LN("Ruestung     +%P", s.def);
    if (s.atkPct) LN("Angriff      +%P%%", s.atkPct);
    if (s.crit) LN("Krit-Chance  +%P%%", s.crit);
    if (s.asPct) LN("Angr.-Tempo  +%P%%", s.asPct);
    if (s.msPct) LN("Lauftempo    +%P%%", s.msPct);
    if (s.manaPct) LN("Max-Mana     +%P%%", s.manaPct);
    if (s.manaReg) LN("Mana-Regen   +%P%%", s.manaReg);
    if (s.hpPct) LN("Max-Leben    +%P%%", s.hpPct);
    if (s.hpReg) LN("Leben-Regen  +%P%%/s", s.hpReg);
    if (s.cap) LN("Kisten-Platz +%P", s.cap);
    if (s.block) LN("Schadensred. +%P%%", s.block);
    if (s.heal) LN("Heilkraft    +%P%%", s.heal);
#undef LN
    return c;
}

/* ---- Inventar ---- */
static int inv_add(const Item *it) {
    if (it->cat == CAT_MATERIAL) {
        for (int i = 0; i < NINV; i++) if (inv[i].cat == CAT_MATERIAL && inv[i].tier == it->tier && inv[i].kind == it->kind) {
            int c = inv[i].count + it->count; inv[i].count = (u16)(c > 65000 ? 65000 : c); return 1;
        }
    }
    for (int i = 0; i < NINV; i++) if (!inv[i].cat) { inv[i] = *it; return 1; }
    return 0;
}
static int inv_free(void) { int n = 0; for (int i = 0; i < NINV; i++) if (!inv[i].cat) n++; return n; }
static int inv_mat(int tier, int kind) {
    for (int i = 0; i < NINV; i++) if (inv[i].cat == CAT_MATERIAL && inv[i].tier == tier && inv[i].kind == kind) return inv[i].count;
    return 0;
}
static void inv_take(int tier, int kind, int n) {
    for (int i = 0; i < NINV; i++) if (inv[i].cat == CAT_MATERIAL && inv[i].tier == tier && inv[i].kind == kind) {
        if (inv[i].count <= n) zero(&inv[i], sizeof inv[i]); else inv[i].count = (u16)(inv[i].count - n);
        return;
    }
}
static int affordable(const Recipe *r) {
    if (gold < r->gold) return 0;
    for (int i = 0; i < r->nm; i++) if (inv_mat(r->mats[i].tier, r->mats[i].kind) < r->mats[i].count) return 0;
    return 1;
}
static void pay(const Recipe *r) { gold -= r->gold; for (int i = 0; i < r->nm; i++) inv_take(r->mats[i].tier, r->mats[i].kind, r->mats[i].count); }
static int inv_key(const Item *a) { return a->cat ? (int)a->cat * 100000 - (int)a->tier * 10000 + (int)a->idx * 100 - (int)a->level : 99999999; }
static void inv_sort(void) {
    for (int i = 1; i < NINV; i++) { Item t = inv[i]; int k = inv_key(&t), j = i - 1; while (j >= 0 && inv_key(&inv[j]) > k) { inv[j + 1] = inv[j]; j--; } inv[j + 1] = t; }
}

/* ---- Kisten-Loot ---- */
static int eligible(int tier, int lvl, int *out) {
    int c = 0; for (int i = 0; i < TIERS[tier].nslot; i++) if (TIERS[tier].slotLv[i] <= lvl) out[c++] = i; return c;
}
static Item chest_loot(int tier, int lvl) {
    Item it;
    if (rnd(CFG_WINGS_DEN) == 0) return mk(CAT_WINGS, tier, 0, 0);
    if (rnd(100) < CFG_CHEST_ITEM_PCT) {
        static const u8 W[10] = { 8, 8, 8, 8, 8, 8, 4, 8, 2, 1 };
        static const u8 CT[10] = { CAT_WEAPON, CAT_OFFHAND, CAT_HELM, CAT_CHEST, CAT_GLOVES, CAT_BOOTS, CAT_BAG, CAT_POTION, CAT_RING, CAT_NECK };
        for (int tries = 0; tries < 8; tries++) {
            int r = rnd(63), k = 0, sl[7], n;
            while (k < 9 && r >= W[k]) { r -= W[k]; k++; }
            int cat = CT[k];
            switch (cat) {
            case CAT_WEAPON: n = eligible(tier, lvl, sl); if (!n) continue; return mk(cat, tier, rnd(NCLASS), sl[rnd(n)]);
            case CAT_HELM: case CAT_CHEST: case CAT_GLOVES: case CAT_BOOTS: n = eligible(tier, lvl, sl); if (!n) continue; return mk(cat, tier, 0, sl[rnd(n)]);
            case CAT_OFFHAND: if (TIERS[tier].slotLv[0] > lvl) continue; return mk(cat, tier, rnd(NCLASS), 0);
            case CAT_POTION: return mk(cat, tier, rnd(POT_COUNT), 0);
            case CAT_BAG: return mk(cat, tier, 0, 0);
            default: return mk(cat, tier, rnd(4), 0);
            }
        }
    }
    it = mkmat(tier, rnd(MAT_COUNT), 1 + rnd(tier >= TR_BOSS ? 1 : 3));
    return it;
}

/* ====================================================================== */
/* Stages                                                                  */
/* ====================================================================== */
static void stages_init(void) {
    int n = 0;
    for (int c = 0; c < 10; c++) for (int m = 0; m < 5; m++) {
        Stage *s = &STG[n]; int lo = c * 10 + 1, hi = c * 10 + 10, party = c >= 5 ? 2 : 1;
        s->kind = SK_STORY; s->chapter = (u8)c; s->index = (u8)m; s->level = (u8)(lo + ((hi - lo) * m * 2 + 4) / 8); s->tmpl = (u8)m; s->party = (u8)party;
        s->hp100 = party > 1 ? CFG_PARTY_HP_PCT : 100; s->atk100 = 100; s->xp100 = 100; s->req = (i16)(n - 1); n++;
    }
    for (int k = 0; k < 10; k++) {
        int ruins = k >= 5, i = k % 5, party = i >= 2 ? 2 : 1, after = ruins ? (i + 1) * 2 : i * 2 + 1;
        Stage *s = &STG[n]; s->kind = ruins ? SK_RUINS : SK_TEMPLE; s->chapter = (u8)i; s->index = 0;
        s->level = ruins ? RUINLV[i] : TEMPLV[i]; s->tmpl = 4; s->party = (u8)party;
        s->hp100 = (ruins ? 60 : 600) * (party > 1 ? CFG_PARTY_HP_PCT : 100) / 100; s->atk100 = ruins ? 500 : 50; s->xp100 = 160;
        s->req = (i16)((after - 1) * 5 + 4); n++;
    }
}
static void stage_name(int s, char *b, int n) {
    const Stage *S = &STG[s];
    if (S->kind == SK_STORY) fmt(b, n, "%d-%d %s", S->chapter + 1, S->index + 1, CHAPN[S->chapter]);
    else fmt(b, n, "%s", S->kind == SK_TEMPLE ? TEMPN[S->chapter] : RUINN[S->chapter]);
}
static int stage_unlocked(int s) { return s >= 0 && s < NSTAGE && (STG[s].req < 0 || cleared[STG[s].req]); }
static void bounds_init(void) {
    for (int t = 0; t < 5; t++) {
        const Tmpl *T = &TMPL[t]; int x0 = T->sx, y0 = T->sy, x1 = T->sx, y1 = T->sy;
#define EXT(px, py) do { int _x = (px), _y = (py); if (_x < x0) x0 = _x; if (_x > x1) x1 = _x; if (_y < y0) y0 = _y; if (_y > y1) y1 = _y; } while (0)
        for (int i = 0; i < T->nwp; i++) EXT(T->wp[i].x, T->wp[i].y);
        for (int i = 0; i < T->nsp; i++) { const Spawn *s = &T->sp[i]; EXT(s->a[0], s->a[1]); if (s->kind) EXT(s->a[2], s->a[3]); }
#undef EXT
        TB[t][0] = (i16)(x0 - 700); TB[t][1] = (i16)(y0 - 500); TB[t][2] = (i16)(x1 + 700); TB[t][3] = (i16)(y1 + 500);
        if (TB[t][0] < 0) TB[t][0] = 0;
        if (TB[t][1] < 0) TB[t][1] = 0;
    }
}

/* ====================================================================== */
/* Helden                                                                  */
/* ====================================================================== */
static int hero_count(void) { int n = 0; for (int i = 0; i < NHERO; i++) if (heroes[i].used) n++; return n; }
static int first_hero(void) { for (int i = 0; i < NHERO; i++) if (heroes[i].used) return i; return -1; }
static int next_hero(int h, int dir) {
    for (int i = 1; i <= NHERO; i++) { int k = ((h + dir * i) % NHERO + NHERO) % NHERO; if (heroes[k].used) return k; }
    return h;
}
static void hero_recalc(int hi) {
    Hero *H = &heroes[hi]; Stats s; zero(&s, sizeof s);
    for (int i = 0; i < EQ_COUNT; i++) if ((i < EQ_POT1 || i > EQ_POT3) && H->eq[i].cat) item_stats(&s, &H->eq[i]);
    i64 hr = H->hpMax > 0 ? H->hp * 1000 / H->hpMax : 1000, mr = H->manaMax > 0 ? H->mana * 1000 / H->manaMax : 1000;
    H->hpMax = hbase_hp(H->cls, H->level) * (10000 + s.hpPct) / 10000;
    H->manaMax = hbase_mana(H->cls, H->level) * (10000 + s.manaPct) / 10000;
    H->hp = H->hpMax * hr / 1000; H->mana = H->manaMax * mr / 1000;
    H->atk = (hbase_atk(H->cls, H->level) + s.atk / 100) * (10000 + s.atkPct) / 10000;
    H->def = s.def / 100;
    H->crit = (int)i64min(500 + s.crit, 8000);
    H->as100 = (int)(100 + s.asPct / 100);
    H->msx = (int)(CLS[H->cls].move * (10000 + s.msPct) / 100);
    H->manaRegP = (int)s.manaReg; H->hpRegP = (int)s.hpReg; H->heal = (int)s.heal; H->block = (int)i64min(s.block, 6000);
    H->cap = CFG_CHEST_BASE + (int)((s.cap + 50) / 100);
}
static int skill_ok(const Hero *H, int id) { return id >= 0 && id < NSKILL && id / 6 == H->cls && H->level >= SKILLS[id].unlock; }
static void auto_skills(int hi) {
    Hero *H = &heroes[hi];
    for (int s = 0; s < 4; s++) if (H->skSlot[s] >= 0 && !skill_ok(H, H->skSlot[s])) H->skSlot[s] = -1;
    for (int s = 0; s < 4; s++) {
        if (H->skSlot[s] >= 0) continue;
        for (int i = 0; i < 6; i++) {
            int id = SKILL_ID(H->cls, i), used = 0;
            for (int k = 0; k < 4; k++) if (H->skSlot[k] == id) used = 1;
            if (!used && skill_ok(H, id)) { H->skSlot[s] = id; break; }
        }
    }
}
static void hero_gain_xp(int hi, i64 xp) {
    Hero *H = &heroes[hi];
    if (H->level >= 100) return;
    H->xp += xp;
    while (H->level < 100 && H->xp >= xp_need(H->level)) {
        H->xp -= xp_need(H->level); H->level++;
        hero_recalc(hi); H->hp = H->hpMax; H->mana = H->manaMax; auto_skills(hi);
        LOG(F_YEL, "%s erreicht Level %d!", H->name, H->level);
    }
    if (H->level >= 100) H->xp = 0;
}
static void player_gain_xp(i64 xp) {
    if (plevel >= 100) return;
    pxp += xp;
    while (plevel < 100 && pxp >= pxp_need(plevel)) {
        pxp -= pxp_need(plevel); plevel++;
        LOG(F_ORN, "Spieler-Level %d erreicht! (Heldenplaetze: %d)", plevel, hero_slots());
    }
}
static void hero_clear(int hi) {
    Hero *H = &heroes[hi]; zero(H, sizeof *H);
    H->stage = -1; H->inst = -1; H->focus = -1; H->partner = -1; H->fx = 1024;
    for (int i = 0; i < 4; i++) H->skSlot[i] = -1;
    H->hpMax = H->manaMax = 1; H->hp = H->mana = 1; H->autoNext = 1; H->autop = 1; H->chestMask = (1 << NTIER) - 1;
}
static int hero_create(int cls) {
    if (hero_count() >= hero_slots()) return -1;
    int h = -1;
    for (int i = 0; i < NHERO; i++) if (!heroes[i].used) { h = i; break; }
    if (h < 0) return -1;
    hero_clear(h);
    Hero *H = &heroes[h]; int n = 1;
    H->used = 1; H->cls = cls; H->level = 1;
    for (int i = 0; i < NHERO; i++) if (i != h && heroes[i].used && heroes[i].cls == cls) n++;
    fmt(H->name, sizeof H->name, "%s %d", CLS[cls].name, n);
    H->eq[EQ_WEAPON] = mk(CAT_WEAPON, TR_NORMAL, cls, 0);
    H->eq[EQ_POT1] = mk(CAT_POTION, TR_NORMAL, POT_HEAL, 0);
    H->eq[EQ_POT2] = mk(CAT_POTION, TR_NORMAL, POT_MANA, 0);
    auto_skills(h); hero_recalc(h); H->hp = H->hpMax; H->mana = H->manaMax;
    return h;
}
static int slot_accepts(int slot, const Item *it) {
    switch (slot) {
    case EQ_WEAPON: return it->cat == CAT_WEAPON;
    case EQ_OFF: return it->cat == CAT_OFFHAND;
    case EQ_HELM: return it->cat == CAT_HELM;
    case EQ_CHEST: return it->cat == CAT_CHEST;
    case EQ_GLOVES: return it->cat == CAT_GLOVES;
    case EQ_BOOTS: return it->cat == CAT_BOOTS;
    case EQ_BAG: return it->cat == CAT_BAG;
    case EQ_NECK: return it->cat == CAT_NECK;
    case EQ_RING1: case EQ_RING2: return it->cat == CAT_RING;
    case EQ_POT1: case EQ_POT2: case EQ_POT3: return it->cat == CAT_POTION;
    case EQ_WINGS: return it->cat == CAT_WINGS;
    }
    return 0;
}
static int slot_for(const Hero *H, const Item *it, int pref) {
    int lo, hi;
    switch (it->cat) {
    case CAT_WEAPON: return EQ_WEAPON; case CAT_OFFHAND: return EQ_OFF; case CAT_HELM: return EQ_HELM; case CAT_CHEST: return EQ_CHEST;
    case CAT_GLOVES: return EQ_GLOVES; case CAT_BOOTS: return EQ_BOOTS; case CAT_BAG: return EQ_BAG; case CAT_NECK: return EQ_NECK;
    case CAT_WINGS: return EQ_WINGS;
    case CAT_RING: lo = EQ_RING1; hi = EQ_RING2; break;
    case CAT_POTION: lo = EQ_POT1; hi = EQ_POT3; break;
    default: return -1;
    }
    if (pref >= lo && pref <= hi) return pref;
    for (int s = lo; s <= hi; s++) if (!H->eq[s].cat) return s;
    return lo;
}
static const char *equip_problem(const Hero *H, const Item *it) {
    if ((it->cat == CAT_WEAPON || it->cat == CAT_OFFHAND) && it->kind != H->cls) return "falsche Klasse";
    if (H->level < req_level(it)) return "Level zu niedrig";
    return 0;
}
static int hero_equip(int hi, int ii, int pref) {
    Hero *H = &heroes[hi]; Item it = inv[ii];
    int s = slot_for(H, &it, pref);
    if (s < 0 || equip_problem(H, &it)) return 0;
    Item old = H->eq[s]; H->eq[s] = it; inv[ii] = old;
    hero_recalc(hi);
    return 1;
}
static int hero_unequip(int hi, int s) {
    Hero *H = &heroes[hi];
    if (!H->eq[s].cat || !inv_add(&H->eq[s])) return 0;
    zero(&H->eq[s], sizeof(Item)); hero_recalc(hi); return 1;
}
static int chest_total(const Hero *H) { int n = 0; for (int t = 0; t < NTIER; t++) n += H->chest[t]; return n; }
static void add_chest(int hi, int tier, int lvl) {
    Hero *H = &heroes[hi];
    if (!(H->chestMask & (1 << tier)) || chest_total(H) >= H->cap) return;
    H->chest[tier]++; if (lvl > H->chestLv[tier]) H->chestLv[tier] = lvl;
}
static int collect_chests(int hi, int *items) {
    Hero *H = &heroes[hi]; int opened = 0, its = 0;
    for (int t = NTIER - 1; t >= 0; t--) {
        while (H->chest[t] > 0) {
            Item it = chest_loot(t, H->chestLv[t] > 0 ? H->chestLv[t] : 1);
            if (!inv_add(&it)) { if (items) *items = its; return opened; }
            if (it.cat != CAT_MATERIAL) its++;
            H->chest[t]--; opened++;
        }
        H->chestLv[t] = 0;
    }
    if (items) *items = its;
    return opened;
}
static void fill_potions(int hi, int all) {
    for (int s = EQ_POT1; s <= EQ_POT3; s++) {
        Item *p = &heroes[hi].eq[s]; if (p->cat != CAT_POTION) continue;
        int c = p->count + (all ? 100 : TIERS[p->tier].potRefill); p->count = (u16)(c > 100 ? 100 : c);
    }
}
static int buff_on(const Hero *H, int b) { return H->buffT[b] > 0; }
static int buff_pct(const Hero *H, int b) { return H->buffT[b] > 0 ? H->buffP[b] : 0; }
static void set_buff(Hero *H, int b, int pct, int ticks) {
    if (H->buffT[b] <= 0 || pct >= H->buffP[b] || ticks > H->buffT[b]) { H->buffP[b] = pct; H->buffT[b] = ticks; }
}
static int as_eff(const Hero *H) { return H->as100 * (100 + buff_pct(H, BF_AS)) / 100; }

/* ====================================================================== */
/* Karten-Instanzen: Monster erzeugen                                      */
/* ====================================================================== */
static int mrad(const Mon *m) {
    int r = MONT[m->type].radius * TIERS[m->tier].monSize100 / 100;
    return m->role == RL_BOSS ? r * 17 / 10 : (m->role == RL_MINI ? r * 13 / 10 : r);
}
static int mspd(const Mon *m) { int v = (MONT[m->type].speed10 * 3 + 5) / 10; return m->role == RL_BOSS ? v * 9 / 10 : v; }
static int pick_type(int lv, int role) {
    if (role != RL_NORMAL) return MT_BRUTE;
    int r = rnd(100);
    if (lv < 6) return r < 70 ? MT_DEMON : MT_SLIME;
    if (lv < 18) return r < 45 ? MT_DEMON : (r < 70 ? MT_SLIME : MT_BAT);
    if (lv < 35) return r < 30 ? MT_DEMON : (r < 50 ? MT_SLIME : (r < 75 ? MT_BAT : MT_SPITTER));
    return r < 20 ? MT_DEMON : (r < 35 ? MT_SLIME : (r < 55 ? MT_BAT : (r < 80 ? MT_SPITTER : MT_BRUTE)));
}
static void mon_init(Mon *m, const Stage *S, int type, int role, int x, int y) {
    int tier = TR_NORMAL;
    if (role == RL_BOSS) tier = TR_BOSS;
    else if (role == RL_MINI) tier = TR_RARE;
    else { int r = rnd(10000), acc = 0; for (int t = NTIER - 1; t > 0; t--) { acc += TIERS[t].monSpawn; if (r < acc) { tier = t; break; } } }
    zero(m, sizeof *m);
    m->alive = 1; m->type = (u8)type; m->tier = (u8)tier; m->role = (u8)role; m->level = S->level;
    m->x = (i16)x; m->y = (i16)y; m->last = -1;
    m->hp = m->hpMax = powercurve(S->level) * CFG_MON_HP_FACTOR * S->hp100 * MONT[type].hp10 * TIERS[tier].monHp / 1000;
    if (m->hp < 1) m->hp = m->hpMax = 1;
    m->atk = powercurve(S->level) * CFG_MON_ATK_PCT * S->atk100 * MONT[type].atk10 * TIERS[tier].monAtk10 / 1000000;
    if (m->atk < 1) m->atk = 1;
    m->cdA = (u8)((20 + rnd(30)) / 3); m->cdS = (u8)((60 + rnd(60)) / 3); m->cdX = (u8)((240 + rnd(120)) / 3);
}
static void spawn_monsters(int in) {
    Inst *I = &insts[in]; const Stage *S = &STG[I->stage]; const Tmpl *T = &TMPL[S->tmpl]; int n = 0;
    zero(I->mon, sizeof I->mon);
#define ADD(px, py, role) do { if (n < NMON) { mon_init(&I->mon[n++], S, pick_type(S->level, (role)), (role), (px), (py)); } } while (0)
    for (int i = 0; i < T->nsp; i++) {
        const Spawn *s = &T->sp[i]; int pos[NMON * 2], np = 0;
        if (s->kind == 0) { pos[0] = s->a[0]; pos[1] = s->a[1]; np = 1; }
        else if (s->kind == 1) {
            int dx = s->a[2] - s->a[0], dy = s->a[3] - s->a[1], len = dist2(dx, dy), step = s->a[4] > 0 ? s->a[4] : 50, cnt = len / step + 1;
            for (int k = 0; k < cnt && np < NMON; k++) { pos[np * 2] = s->a[0] + (len ? dx * k * step / len : 0); pos[np * 2 + 1] = s->a[1] + (len ? dy * k * step / len : 0); np++; }
        } else {
            for (int y = s->a[1]; y <= s->a[3]; y += s->a[5] > 0 ? s->a[5] : 100)
                for (int x = s->a[0]; x <= s->a[2]; x += s->a[4] > 0 ? s->a[4] : 100) if (np < NMON) { pos[np * 2] = x; pos[np * 2 + 1] = y; np++; }
        }
        for (int k = 0; k < np; k++) {
            int x = pos[k * 2], y = pos[k * 2 + 1];
            ADD(x, y, s->role);
            if (s->role == RL_NORMAL) {                      /* zusaetzliche Monster je Map-Level */
                int cnt = S->level / 100 + (rnd(100) < S->level % 100 ? 1 : 0);
                for (int e = 0; e < cnt; e++) ADD(x + rnd(121) - 60, y + rnd(121) - 60, RL_NORMAL);
            }
        }
    }
#undef ADD
}
static void leave_instance(int hi) {
    Hero *H = &heroes[hi];
    if (H->inst >= 0) {
        Inst *I = &insts[H->inst]; int n = 0;
        for (int k = 0; k < I->nh; k++) if (I->hid[k] != hi) I->hid[n++] = I->hid[k];
        I->nh = (u8)n;
        if (n == 0) I->used = 0; else heroes[I->hid[0]].partner = -1;
    }
    H->inst = -1; H->stage = -1; H->partner = -1; H->focus = -1;
}
static void place_hero(int hi, int slot, const Tmpl *T) {
    Hero *H = &heroes[hi];
    H->x = T->sx + slot * 90; H->y = T->sy + (slot ? 60 : 0); H->fx = 0; H->fy = -1024;
    H->hp = H->hpMax; H->mana = H->manaMax; H->wp = 0; H->retreat = 0; H->focus = -1; H->manual = 0; H->resync = 0;
    H->chan = 0; H->atkCd = 0; H->mvx = H->mvy = 0;
    for (int i = 0; i < 4; i++) { H->skCd[i] = 0; H->buffT[i] = 0; }
    fill_potions(hi, 1);
}
static void restart_instance(int in) {
    Inst *I = &insts[in]; const Tmpl *T = &TMPL[STG[I->stage].tmpl];
    spawn_monsters(in);
    for (int k = 0; k < I->nh; k++) place_hero(I->hid[k], k, T);
    I->state = RUN_PLAY; I->timer = 0; I->next = -1;
    I->bx0 = TB[STG[I->stage].tmpl][0]; I->by0 = TB[STG[I->stage].tmpl][1]; I->bx1 = TB[STG[I->stage].tmpl][2]; I->by1 = TB[STG[I->stage].tmpl][3];
}
static int start_stage(int ha, int stage, int hb) {
    if (!stage_unlocked(stage) || !heroes[ha].used) return 0;
    if (hb >= 0 && (hb == ha || !heroes[hb].used || STG[stage].party < 2)) hb = -1;
    leave_instance(ha); if (hb >= 0) leave_instance(hb);
    int in = -1;
    for (int i = 0; i < NHERO; i++) if (!insts[i].used) { in = i; break; }
    if (in < 0) return 0;
    Inst *I = &insts[in]; zero(I, sizeof *I);
    I->used = 1; I->stage = (u8)stage; I->next = -1;
    I->hid[I->nh++] = (u8)ha; if (hb >= 0) I->hid[I->nh++] = (u8)hb;
    for (int k = 0; k < I->nh; k++) { Hero *H = &heroes[I->hid[k]]; H->inst = in; H->stage = stage; H->partner = I->nh == 2 ? I->hid[1 - k] : -1; }
    restart_instance(in);
    return 1;
}
static int alive_heroes(int in) { int n = 0; for (int k = 0; k < insts[in].nh; k++) if (heroes[insts[in].hid[k]].hp > 0) n++; return n; }

/* ====================================================================== */
/* Kampf                                                                   */
/* ====================================================================== */
static void stage_cleared(int in) {
    Inst *I = &insts[in]; const Stage *S = &STG[I->stage]; int first = !cleared[I->stage];
    char nm[48]; stage_name(I->stage, nm, sizeof nm);
    cleared[I->stage] = 1; I->state = RUN_CLEAR; I->timer = 80;
    gold += gold_kill(S->level) * (first ? CFG_BONUS_FIRST : CFG_BONUS_REPEAT);
    for (int k = 0; k < I->nh; k++) hero_gain_xp(I->hid[k], xp_kill(S->level) * (first ? 40 : 10) * S->xp100 / 100);
    player_gain_xp(xp_kill(S->level) * (first ? 40 : 10));
    LOG(F_GRN, "Karte %s geschafft%s!", nm, first ? " (erstmals)" : "");
    int next = I->stage + 1;
    if (next < 50 && STG[next].kind == SK_STORY && stage_unlocked(next) && STG[next].party >= I->nh) {
        int all = 1; for (int k = 0; k < I->nh; k++) if (!heroes[I->hid[k]].autoNext) all = 0;
        if (all) I->next = next;
    }
}
static void mon_dies(int in, int mi) {
    Inst *I = &insts[in]; Mon *m = &I->mon[mi];
    if (!m->alive) return;
    m->alive = 0; m->hp = 0;
    const Stage *S = &STG[I->stage]; const Tier *T = &TIERS[m->tier];
    i64 xp = xp_kill(m->level) * T->monXp10 / 10 * S->xp100 / 100;
    for (int k = 0; k < I->nh; k++) {
        int h = I->hid[k]; if (heroes[h].hp <= 0) continue;
        hero_gain_xp(h, xp); heroes[h].kills++; fill_potions(h, 0);
    }
    player_gain_xp(xp); totalKills++;
    gold += gold_kill(m->level) * T->monGold100 / 100;
    int owner = m->last >= 0 ? m->last : I->hid[0];
    if (heroes[owner].hp <= 0) owner = I->hid[0];
    for (int r = 0; r < T->chestRolls; r++) for (int t = 0; t < NTIER; t++) if (rnd32() % (u32)TIERS[t].chestDen == 0) add_chest(owner, t, S->level);
    add_fx(in, 2, m->x, m->y, 0, 0, mrad(m), 6, F_WHT, '*');
    if (m->tier >= TR_UNIQUE && m->role == RL_NORMAL) LOG(F_ORN, "Ein %s-Monster (%s) wurde besiegt!", T->name, MONN[m->type]);
    if (m->role == RL_BOSS && I->state == RUN_PLAY) stage_cleared(in);
}
static void dmg_mon(int in, int mi, i64 dmg, int owner, int crit) {
    Mon *m = &insts[in].mon[mi];
    if (!m->alive || dmg <= 0) return;
    m->hp -= dmg; m->flash = 2;
    if (owner >= 0) m->last = (i8)owner;
    add_float(in, m->x + rnd(5) * PX_COL - 2 * PX_COL, m->y - mrad(m), dmg, crit ? F_YEL : F_WHT);
    if (m->hp <= 0) mon_dies(in, mi);
}
static void hero_hurt(int hi, i64 raw, int mlevel) {
    Hero *H = &heroes[hi];
    if (H->hp <= 0 || raw <= 0) return;
    i64 def = H->def * (100 + buff_pct(H, BF_ARMOR)) / 100, k = armor_k(mlevel);
    i64 d = raw * k / (k + def) * (10000 - H->block) / 10000;
    if (d < 1) d = 1;
    H->hp -= d;
    add_float(H->inst, H->x + rnd(3) * PX_COL, H->y - 60, d, F_RED);
    if (H->hp <= 0) { H->hp = 0; H->chan = 0; }
}
static i64 roll_dmg(const Hero *H, int mult10, int *crit) {
    i64 d = H->atk * mult10 / 10;
    d = d * (100 + buff_pct(H, BF_ATTACK)) / 100 * (90 + rnd(21)) / 100;
    *crit = rnd(10000) < H->crit;
    if (*crit) d = d * (H->cls == CL_ASSASSIN ? 25 : 20) / 10;
    return d < 1 ? 1 : d;
}
static void heal_hero(int hi, i64 pct100) {          /* pct100: Promille-Prozent (x100) vom Max-Leben */
    Hero *H = &heroes[hi];
    for (int k = 0; k < 2; k++) {
        int t = k == 0 ? hi : H->partner; if (t < 0 || heroes[t].hp <= 0) continue;
        Hero *T = &heroes[t]; i64 a = T->hpMax * pct100 / 10000 * (10000 + H->heal) / 10000;
        T->hp += a; if (T->hp > T->hpMax) T->hp = T->hpMax;
        add_float(H->inst, T->x, T->y - 90, a, F_GRN);
    }
}
static int nearest_mon(const Inst *I, int x, int y, int maxd, int *outd) {
    int best = -1; i64 bd = (i64)maxd * maxd + 1;
    for (int i = 0; i < NMON; i++) {
        const Mon *m = &I->mon[i]; if (!m->alive) continue;
        i64 dx = m->x - x, dy = m->y - y, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    if (best >= 0 && outd) *outd = dist2(I->mon[best].x - x, I->mon[best].y - y);
    return best;
}
static int count_near(const Inst *I, int x, int y, int r) {
    int n = 0; i64 rr = (i64)r * r;
    for (int i = 0; i < NMON; i++) if (I->mon[i].alive) { i64 dx = I->mon[i].x - x, dy = I->mon[i].y - y; if (dx * dx + dy * dy <= rr) n++; }
    return n;
}
/* Treffer in Kegel/Kreis um den Helden. maxT=1: nur das naechste Ziel. Rueckgabe: Anzahl Treffer */
static int area_hit(int hi, int radius, int arc, int maxT, int mult10, i64 pdps, int pticks) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst]; int hits = 0, only = -1, crit;
    if (maxT == 1) { int d; only = nearest_mon(I, H->x, H->y, radius + 80, &d); if (only < 0 || d - mrad(&I->mon[only]) > radius) return 0; }
    for (int i = 0; i < NMON; i++) {
        Mon *m = &I->mon[i]; if (!m->alive || (only >= 0 && i != only)) continue;
        int dx = m->x - H->x, dy = m->y - H->y, d = dist2(dx, dy);
        if (d - mrad(m) > radius) continue;
        if (arc < 360 && d > 0 && maxT != 1) { i64 dot = (i64)dx * H->fx + (i64)dy * H->fy; if (dot < (i64)cosd(arc / 2) * d) continue; }
        i64 dm = roll_dmg(H, mult10, &crit);
        if (pticks > 0) { m->pois = (u8)clampi(pticks, 0, 255); m->pdps = pdps; }
        dmg_mon(H->inst, i, dm, hi, crit); hits++;
    }
    return hits;
}
static void basic_attack(int hi, int mi) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst];
    if (H->hp <= 0 || H->atkCd > 0 || H->chan) return;
    int range = CLS[H->cls].range, crit, in = H->inst;
    H->atkCd = imax(2, CLS[H->cls].interval / 3 * 100 / as_eff(H));
    Mon *m = &I->mon[mi];
    switch (H->cls) {
    case CL_KNIGHT: area_hit(hi, range, 110, 99, 10, 0, 0); add_fx(in, 3, H->x, H->y, H->x + H->fx * range / 1024, H->y + H->fy * range / 1024, 0, 3, F_WHT, '/'); break;
    case CL_WARRIOR: area_hit(hi, range + 10, 360, 99, 10, 0, 0); add_fx(in, 0, H->x, H->y, 0, 0, range + 10, 3, F_ORN, 'o'); break;
    case CL_ASSASSIN: area_hit(hi, range, 140, 1, 10, 0, 0); add_fx(in, 3, H->x, H->y, m->x, m->y, 0, 2, F_LBL, '/'); break;
    case CL_ARCHER: { i64 d = roll_dmg(H, 10, &crit); add_fx(in, 1, H->x, H->y, m->x, m->y, 0, 2, F_GRN, '-'); dmg_mon(in, mi, d, hi, crit); break; }
    case CL_MAGE: { i64 d; if (H->mana >= 1) { H->mana -= 1; d = roll_dmg(H, 10, &crit); } else d = roll_dmg(H, 4, &crit);
        add_fx(in, 1, H->x, H->y, m->x, m->y, 0, 2, F_MAG, '*'); dmg_mon(in, mi, d, hi, crit); break; }
    case CL_PRIEST: { i64 d = roll_dmg(H, 10, &crit); add_fx(in, 1, H->x, H->y, m->x, m->y, 0, 2, F_YEL, '+'); dmg_mon(in, mi, d, hi, crit); heal_hero(hi, 80); break; }
    case CL_SHAMAN: {
        int hit[3] = { -1, -1, -1 }, px = H->x, py = H->y;
        for (int n = 0; n < 3; n++) {
            int t = n == 0 ? mi : -1;
            if (n > 0) { int bd = 230; for (int i = 0; i < NMON; i++) { if (!I->mon[i].alive || i == hit[0] || i == hit[1]) continue; int d = dist2(I->mon[i].x - px, I->mon[i].y - py); if (d < bd) { bd = d; t = i; } } }
            if (t < 0 || !I->mon[t].alive) break;
            hit[n] = t; i64 d = roll_dmg(H, n == 0 ? 10 : 6, &crit);
            add_fx(in, 1, px, py, I->mon[t].x, I->mon[t].y, 0, 3, F_CYN, '~'); px = I->mon[t].x; py = I->mon[t].y;
            dmg_mon(in, t, d, hi, crit);
        }
        break; }
    }
}
static int fan_cone(int hi, const Skill *sk, int n, int arc, int range, int mult10, i64 pdps, int pierce) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst]; int cnt = 0, crit;
    for (int i = 0; i < NMON; i++) {
        Mon *m = &I->mon[i]; if (!m->alive) continue;
        int dx = m->x - H->x, dy = m->y - H->y, d = dist2(dx, dy), r = mrad(m);
        if (d - r > range) continue;
        if (arc < 360 && d > 0) { i64 dot = (i64)dx * H->fx + (i64)dy * H->fy; if (dot < (i64)cosd(arc / 2 + (pierce ? 4 : 0)) * d) continue; }
        int pellets = pierce ? 1 : clampi(n * 115 * r / (imax(d, 1) * imax(arc, 4)), 1, n);
        i64 dm = roll_dmg(H, mult10, &crit) * pellets;
        if (pdps > 0) { m->pois = 60; m->pdps = pdps; }
        dmg_mon(H->inst, i, dm, hi, crit); cnt++;
        if (pierce && cnt >= 5) break;
    }
    (void)sk;
    return cnt;
}
static int use_skill(int hi, int slot) {
    Hero *H = &heroes[hi];
    if (slot < 0 || slot > 3 || H->hp <= 0 || H->inst < 0 || H->chan) return 0;
    int id = H->skSlot[slot];
    if (!skill_ok(H, id) || H->skCd[slot] > 0) return 0;
    const Skill *sk = &SKILLS[id]; i64 cost = i64max(1, H->manaMax * sk->mana / 100);
    if (H->mana < cost) return 0;
    Inst *I = &insts[H->inst]; int in = H->inst, crit, ok = 1;
    H->mana -= cost;
    H->skCd[slot] = sk->cd / 3 * 100 / (100 + (H->as100 - 100) / 2);
    switch (sk->type) {
    case ST_FAN: {
        i64 pd = sk->pct ? H->atk * sk->pct / 100 : 0; int rg = sk->speed * 80;
        fan_cone(hi, sk, sk->n, sk->n == 1 ? 8 : sk->angle, rg, sk->mult10, pd, sk->n == 1);
        add_fx(in, 3, H->x, H->y, H->x + H->fx * imin(rg, 700) / 1024, H->y + H->fy * imin(rg, 700) / 1024, 0, 4, F_YEL, '=');
        break; }
    case ST_CIRCLE: fan_cone(hi, sk, sk->n, 360, sk->speed * 80, sk->mult10, 0, 0); add_fx(in, 0, H->x, H->y, 0, 0, imin(sk->speed * 80, 700), 6, F_LBL, '*'); break;
    case ST_NOVA: area_hit(hi, sk->radius, 360, 99, sk->mult10, 0, 0); add_fx(in, 0, H->x, H->y, 0, 0, sk->radius, 8, F_WHT, 'o'); break;
    case ST_CONE: area_hit(hi, sk->radius, sk->angle, 99, sk->mult10, 0, 0); add_fx(in, 3, H->x, H->y, H->x + H->fx * sk->radius / 1024, H->y + H->fy * sk->radius / 1024, 0, 5, F_YEL, '/'); break;
    case ST_POISON: area_hit(hi, sk->radius, 360, 99, sk->mult10 * 3 / 10, H->atk * sk->mult10 / 10, sk->dur / 3); add_fx(in, 0, H->x, H->y, 0, 0, sk->radius, 10, F_GRN, ':'); break;
    case ST_DASH: {
        int sx = H->x, sy = H->y; u8 hit[NMON]; zero(hit, sizeof hit);
        for (int t = 0; t < sk->radius; t += 20) {
            int nx = H->x + H->fx * 20 / 1024, ny = H->y + H->fy * 20 / 1024;
            if (nx < I->bx0 || nx > I->bx1 || ny < I->by0 || ny > I->by1) break;
            H->x = nx; H->y = ny;
            for (int i = 0; i < NMON; i++) { Mon *m = &I->mon[i]; if (!m->alive || hit[i]) continue;
                if (dist2(H->x - m->x, H->y - m->y) < mrad(m) + 50) { hit[i] = 1; dmg_mon(in, i, roll_dmg(H, sk->mult10, &crit), hi, crit); } }
        }
        add_fx(in, 1, sx, sy, H->x, H->y, 0, 5, F_WHT, '>');
        break; }
    case ST_CHAIN: {
        int hit[8], nh = 0, px = H->x, py = H->y;
        for (int n = 0; n < sk->n && n < 8; n++) {
            int t = -1, bd = sk->radius;
            for (int i = 0; i < NMON; i++) { if (!I->mon[i].alive) continue; int u = 0; for (int k = 0; k < nh; k++) if (hit[k] == i) u = 1; if (u) continue;
                int d = dist2(I->mon[i].x - px, I->mon[i].y - py); if (d < bd) { bd = d; t = i; } }
            if (t < 0) break;
            hit[nh++] = t; add_fx(in, 1, px, py, I->mon[t].x, I->mon[t].y, 0, 5, F_LBL, '~'); px = I->mon[t].x; py = I->mon[t].y;
            dmg_mon(in, t, roll_dmg(H, sk->mult10, &crit), hi, crit);
        }
        if (!nh) { H->mana += cost; H->skCd[slot] = 0; ok = 0; }
        break; }
    case ST_HEAL: heal_hero(hi, (i64)sk->pct * 100); add_fx(in, 2, H->x, H->y, 0, 0, 80, 8, F_GRN, '+'); break;
    case ST_BUFF: set_buff(H, sk->buff, sk->pct, sk->dur / 3); add_fx(in, 0, H->x, H->y, 0, 0, 120, 8, F_YEL, '^'); break;
    case ST_RAIN:
        for (int n = 0; n < sk->n; n++) {
            int tx, ty, t = -1;
            for (int tries = 0; tries < 12; tries++) { int c = rnd(NMON); if (I->mon[c].alive && dist2(H->x - I->mon[c].x, H->y - I->mon[c].y) < sk->radius) { t = c; break; } }
            if (t >= 0) { tx = I->mon[t].x; ty = I->mon[t].y; }
            else { tx = H->x + (rnd(2 * sk->radius + 1) - sk->radius) * 7 / 10; ty = H->y + (rnd(2 * sk->radius + 1) - sk->radius) * 7 / 10; }
            add_fx(in, 0, tx, ty, 0, 0, 90, 5 + n % 6, F_ORN, '*');
            for (int i = 0; i < NMON; i++) { Mon *m = &I->mon[i]; if (!m->alive || dist2(tx - m->x, ty - m->y) > 90 + mrad(m) / 2) continue; dmg_mon(in, i, roll_dmg(H, sk->mult10, &crit), hi, crit); }
        }
        break;
    case ST_CHANNEL: H->chan = 1; H->chanSkill = id; H->chanT = 0; break;
    }
    return ok;
}
static void channel_update(int hi) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst];
    if (!H->chan) return;
    const Skill *sk = &SKILLS[H->chanSkill]; int dur = sk->dur / 3, every = dur / (sk->n > 0 ? sk->n : 1); if (every < 1) every = 1;
    if (H->hp <= 0) { H->chan = 0; return; }
    if (H->chanT % every == 0) {
        int d, crit = 0, t = nearest_mon(I, H->x, H->y, sk->speed * 80, &d);
        if (t >= 0) { add_fx(H->inst, 1, H->x, H->y, I->mon[t].x, I->mon[t].y, 0, 1, F_MAG, '.'); dmg_mon(H->inst, t, roll_dmg(H, sk->mult10, &crit), hi, crit); }
    }
    if (++H->chanT >= dur) { H->chan = 0; H->chanT = 0; }
}
static int use_potion(int hi, int slot) {
    Hero *H = &heroes[hi]; Item *p = &H->eq[EQ_POT1 + slot];
    if (H->hp <= 0 || p->cat != CAT_POTION) return 0;
    const Tier *T = &TIERS[p->tier]; int cost = T->potCost, e = T->potEff[p->kind % POT_COUNT];
    if (p->count < cost) return 0;
    switch (p->kind) {
    case POT_HEAL: { if (H->hp >= H->hpMax) return 0; i64 a = H->hpMax * e / 100 * (10000 + H->heal) / 10000; H->hp = i64min(H->hpMax, H->hp + a); add_float(H->inst, H->x, H->y - 90, a, F_GRN); break; }
    case POT_MANA: if (H->mana >= H->manaMax) return 0; H->mana = i64min(H->manaMax, H->mana + H->manaMax * e / 100); break;
    case POT_SPEED: if (buff_on(H, BF_SPEED)) return 0; set_buff(H, BF_SPEED, e, T->potSec * TPS); break;
    case POT_ARMOR: if (buff_on(H, BF_ARMOR)) return 0; set_buff(H, BF_ARMOR, e, T->potSec * TPS); break;
    case POT_AS: if (buff_on(H, BF_AS)) return 0; set_buff(H, BF_AS, e, T->potSec * TPS); break;
    }
    p->count = (u16)(p->count - cost);
    add_fx(H->inst, 2, H->x, H->y, 0, 0, 90, 6, p->kind == POT_MANA ? F_BLU : F_GRN, '+');
    return 1;
}
static int pot_slot(const Hero *H, int kind) {
    for (int s = 0; s < 3; s++) { const Item *p = &H->eq[EQ_POT1 + s]; if (p->cat == CAT_POTION && p->kind == kind && p->count >= TIERS[p->tier].potCost) return s; }
    return -1;
}

/* ---- Bewegung ---- */
static int hero_speed(const Hero *H) { return H->msx * 3 / 100 * (100 + buff_pct(H, BF_SPEED)) / 100; }
static int hero_step(int hi, int tx, int ty) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst];
    int dx = tx - H->x, dy = ty - H->y, d = dist2(dx, dy);
    if (d < 2) return 0;
    int sp = hero_speed(H), st = d < sp ? d : sp;
    H->x = clampi(H->x + dx * st / d, I->bx0, I->bx1); H->y = clampi(H->y + dy * st / d, I->by0, I->by1);
    return 1;
}
static void face_to(Hero *H, int tx, int ty) {
    int dx = tx - H->x, dy = ty - H->y, d = dist2(dx, dy);
    if (d > 0) { H->fx = dx * 1024 / d; H->fy = dy * 1024 / d; }
}
static void ai_potions(int hi, int nNear, int boss) {
    Hero *H = &heroes[hi]; int s;
    if (H->hp * 2 < H->hpMax && (s = pot_slot(H, POT_HEAL)) >= 0) use_potion(hi, s);
    if (H->mana * 4 < H->manaMax && (s = pot_slot(H, POT_MANA)) >= 0) use_potion(hi, s);
    if (nNear >= 3 || boss) {
        if ((s = pot_slot(H, POT_ARMOR)) >= 0) use_potion(hi, s);
        if ((s = pot_slot(H, POT_AS)) >= 0) use_potion(hi, s);
    }
    if (nNear >= 1 && H->hp * 10 < H->hpMax * 7 && (s = pot_slot(H, POT_SPEED)) >= 0) use_potion(hi, s);
}
static void ai_skills(int hi, int tgt, int tdist) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst];
    if (H->chan) return;
    for (int slot = 0; slot < 4; slot++) {
        int id = H->skSlot[slot];
        if (!skill_ok(H, id) || H->skCd[slot] > 0) continue;
        const Skill *sk = &SKILLS[id]; i64 cost = i64max(1, H->manaMax * sk->mana / 100), reserve = H->manaMax * 8 / 100;
        int use = 0, nR = tgt >= 0 ? count_near(I, H->x, H->y, sk->radius > 0 ? sk->radius * 9 / 10 : 300) : 0, boss = 0;
        if (tgt >= 0) boss = I->mon[tgt].role != RL_NORMAL || I->mon[tgt].tier >= TR_RARE;
        switch (sk->type) {
        case ST_HEAL: use = H->hp * 100 < H->hpMax * 55 && H->mana >= cost; break;
        case ST_BUFF: use = tgt >= 0 && !buff_on(H, sk->buff) && (nR >= 3 || boss) && tdist < 500; break;
        case ST_NOVA: case ST_CONE: case ST_POISON: use = tgt >= 0 && (nR >= 2 || (boss && tdist < sk->radius)); break;
        case ST_DASH: use = tgt >= 0 && tdist > 180 && tdist < sk->radius * 9 / 10 && H->hp * 10 > H->hpMax * 4; break;
        case ST_CHAIN: use = tgt >= 0 && tdist < sk->radius * 9 / 10; break;
        case ST_RAIN: use = tgt >= 0 && tdist < sk->radius && (nR >= 3 || boss); break;
        case ST_CIRCLE: use = tgt >= 0 && count_near(I, H->x, H->y, 500) >= 3; break;
        default: use = tgt >= 0 && tdist < 600;
        }
        if (use && (sk->type == ST_HEAL || H->mana >= cost + reserve)) { if (use_skill(hi, slot)) return; }
    }
}
static void hero_patrol(int hi) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst]; const Tmpl *T = &TMPL[STG[H->stage].tmpl];
    if (H->resync) {
        int best = 0, bd = 1 << 30;
        for (int i = 0; i < T->nwp; i++) { int d = dist2(H->x - T->wp[i].x, H->y - T->wp[i].y); if (d < bd) { bd = d; best = i; } }
        H->wp = best; H->resync = 0;
    }
    if (H->wp < T->nwp) {
        int wx = T->wp[H->wp].x, wy = T->wp[H->wp].y;
        if (dist2(H->x - wx, H->y - wy) < hero_speed(H) * 11 / 10 + 12) { H->wp++; return; }
        face_to(H, wx, wy); hero_step(hi, wx, wy); return;
    }
    int d, m = nearest_mon(I, H->x, H->y, 30000, &d);
    if (m >= 0) { face_to(H, I->mon[m].x, I->mon[m].y); hero_step(hi, I->mon[m].x, I->mon[m].y); }
}
static void hero_ai(int hi) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst];
    int range = CLS[H->cls].range, tgt = -1, td = 999999;
    if (H->focus >= 0 && I->mon[H->focus].alive) { tgt = H->focus; td = dist2(I->mon[tgt].x - H->x, I->mon[tgt].y - H->y); }
    else { H->focus = -1; tgt = nearest_mon(I, H->x, H->y, CFG_AGGRO_HERO, &td); }
    int nNear = count_near(I, H->x, H->y, 450), boss = 0;
    if (tgt >= 0) { Mon *m = &I->mon[tgt]; boss = (m->role != RL_NORMAL || m->tier >= TR_UNIQUE) && td < 700; face_to(H, m->x, m->y); }
    if (H->hp * 100 < H->hpMax * CFG_RETREAT_PCT && pot_slot(H, POT_HEAL) < 0 && nNear > 0) H->retreat = 1;
    if (H->hp * 100 > H->hpMax * CFG_RESUME_PCT || nNear == 0) H->retreat = 0;
    ai_potions(hi, nNear, boss);
    ai_skills(hi, tgt, td);
    if (tgt < 0) { hero_patrol(hi); return; }
    Mon *m = &I->mon[tgt]; int surface = td - mrad(m), ranged = CLS[H->cls].ranged, hold = ranged ? range * 7 / 10 : range * 8 / 10;
    if (H->retreat || (ranged && surface < range * 3 / 10)) hero_step(hi, H->x - H->fx * 100 / 1024, H->y - H->fy * 100 / 1024);
    else if (surface > hold) hero_step(hi, m->x, m->y);
    if (surface <= range) basic_attack(hi, tgt);
}
static void hero_manual(int hi) {
    Hero *H = &heroes[hi]; Inst *I = &insts[H->inst];
    H->resync = 1;
    if (H->mvx || H->mvy) { H->fx = H->mvx * 724; H->fy = H->mvy * 724; if (!H->mvx || !H->mvy) { H->fx *= 1414; H->fx /= 1000; H->fy *= 1414; H->fy /= 1000; } hero_step(hi, H->x + H->mvx * 200, H->y + H->mvy * 200); }
    int d, t = H->focus >= 0 && I->mon[H->focus].alive ? H->focus : nearest_mon(I, H->x, H->y, CLS[H->cls].range + 60, &d);
    if (t >= 0) {
        Mon *m = &I->mon[t]; int sd = dist2(m->x - H->x, m->y - H->y) - mrad(m);
        if (!(H->mvx || H->mvy)) face_to(H, m->x, m->y);
        if (H->focus >= 0 && sd > CLS[H->cls].range * 8 / 10 && !(H->mvx || H->mvy)) hero_step(hi, m->x, m->y);
        if (sd <= CLS[H->cls].range) basic_attack(hi, t);
    }
}
static void hero_update(int hi) {
    Hero *H = &heroes[hi];
    if (!H->used || H->stage < 0 || H->inst < 0) return;
    for (int s = 0; s < 4; s++) { if (H->skCd[s] > 0) H->skCd[s]--; if (H->buffT[s] > 0) H->buffT[s]--; }
    if (H->atkCd > 0) H->atkCd--;
    if (H->hp <= 0) return;
    if (H->hp < H->hpMax) { H->hpAcc += H->hpMax * (20 + H->hpRegP); H->hp = i64min(H->hpMax, H->hp + H->hpAcc / 200000); H->hpAcc %= 200000; }
    if (H->mana < H->manaMax) { H->manaAcc += H->manaMax * 150 / 100 * (10000 + H->manaRegP) / 10000; H->mana = i64min(H->manaMax, H->mana + H->manaAcc / 2000); H->manaAcc %= 2000; }
    channel_update(hi);
    if (insts[H->inst].state != RUN_PLAY) return;
    if (H->manual > 0) H->manual--; else { H->mvx = H->mvy = 0; }
    if (H->chan) return;
    if (H->autop && H->manual <= 0) hero_ai(hi); else hero_manual(hi);
}
static void mon_update(int in, int mi) {
    Inst *I = &insts[in]; Mon *m = &I->mon[mi]; const Stage *S = &STG[I->stage];
    if (!m->alive) return;
    if (m->cdA) m->cdA--;
    if (m->cdS) m->cdS--;
    if (m->cdX) m->cdX--;
    if (m->flash) m->flash--;
    if (m->pois) { m->pois--; m->hp -= m->pdps / TPS + ((int)(sim_ticks % TPS) < (int)(m->pdps % TPS) ? 1 : 0); if (m->hp <= 0) { mon_dies(in, mi); return; } }
    int hi = -1, d = 1 << 30;
    for (int k = 0; k < I->nh; k++) { Hero *H = &heroes[I->hid[k]]; if (H->hp <= 0) continue; int dd = dist2(H->x - m->x, H->y - m->y); if (dd < d) { d = dd; hi = I->hid[k]; } }
    m->awake = 0;
    if (hi < 0) return;
    Hero *H = &heroes[hi]; int sp = mspd(m), dx = H->x - m->x, dy = H->y - m->y;
    int aggro = m->role == RL_NORMAL ? CFG_AGGRO_MON : CFG_AGGRO_BOSS;
    if (d > aggro) {
        if (m->wT == 0 || --m->wT == 0) { m->wT = (u8)(20 + rnd(40)); m->wA = (u8)rnd(256); }
        if (m->wT > 13) { m->x = (i16)clampi(m->x + isin(m->wA + 64) * sp * 3 / 10 / 1024, I->bx0, I->bx1); m->y = (i16)clampi(m->y + isin(m->wA) * sp * 3 / 10 / 1024, I->by0, I->by1); }
        return;
    }
    m->awake = 1;
    int contact = mrad(m) + HERO_RAD + 6;
#define MOVE(ddx, ddy, spd) do { int _d = dist2((ddx), (ddy)); if (_d > 0) { m->x = (i16)clampi(m->x + (ddx) * (spd) / _d, I->bx0, I->bx1); m->y = (i16)clampi(m->y + (ddy) * (spd) / _d, I->by0, I->by1); } } while (0)
    switch (m->type) {
    case MT_SPITTER:
        if (d > 460) MOVE(dx, dy, sp); else if (d < 300) MOVE(-dx, -dy, sp * 8 / 10);
        if (d < 700 && !m->cdS) { hero_hurt(hi, m->atk * 7 / 10, S->level); m->cdS = 33; add_fx(in, 1, m->x, m->y, H->x, H->y, 0, 2, F_GRN, '.'); }
        break;
    case MT_BAT:
        if (d > contact * 9 / 10) { int w = isin((int)((sim_ticks * 2 + (u32)mi * 7) & 255)) * 55 / 1024; MOVE(dx + dy * w / 100, dy - dx * w / 100, sp); }
        if (d < contact && !m->cdA) { hero_hurt(hi, m->atk, S->level); m->cdA = 9; }
        break;
    default:
        if (d > contact * 9 / 10) MOVE(dx, dy, sp);
        if (d < contact && !m->cdA) { hero_hurt(hi, m->atk, S->level); m->cdA = m->type == MT_BRUTE ? 23 : 13; }
    }
#undef MOVE
    if (m->role != RL_NORMAL && !m->cdX && d < 900) {
        if (d < 700) hero_hurt(hi, m->atk / 2, S->level);
        add_fx(in, 0, m->x, m->y, 0, 0, mrad(m) * 2, 6, F_RED, 'o');
        m->cdX = m->role == RL_BOSS ? 100 : 140;
    }
}
static void separate(int in) {
    Inst *I = &insts[in]; u8 ids[NMON]; int n = 0;
    for (int i = 0; i < NMON; i++) if (I->mon[i].alive && I->mon[i].awake) ids[n++] = (u8)i;
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) {
        Mon *p = &I->mon[ids[a]], *q = &I->mon[ids[b]];
        int dx = q->x - p->x, dy = q->y - p->y, d = dist2(dx, dy), mn = (mrad(p) + mrad(q)) * 7 / 10;
        if (d >= mn) continue;
        if (d == 0) { dx = rnd(3) - 1; dy = 1; d = 1; }
        int push = (mn - d) / 2 + 1;
        p->x = (i16)clampi(p->x - dx * push / d, I->bx0, I->bx1); p->y = (i16)clampi(p->y - dy * push / d, I->by0, I->by1);
        q->x = (i16)clampi(q->x + dx * push / d, I->bx0, I->bx1); q->y = (i16)clampi(q->y + dy * push / d, I->by0, I->by1);
    }
}
static void inst_update(int in) {
    Inst *I = &insts[in];
    if (!I->used) return;
    if (I->state == RUN_PLAY) {
        for (int i = 0; i < NMON; i++) mon_update(in, i);
        separate(in);
        if (!alive_heroes(in)) {
            I->state = RUN_LOST; I->timer = CFG_DEATH_SECONDS * TPS + 1;
            for (int k = 0; k < I->nh; k++) {
                Hero *D = &heroes[I->hid[k]];
                LOG(F_RED, "%s ist gefallen!", D->name);
                if (D->autoNext) { D->autoNext = 0; LOG(F_YEL, "Auto-weiter fuer %s deaktiviert ([n] schaltet es wieder ein).", D->name); }
            }
        }
    } else if (--I->timer <= 0) {
        if (I->state == RUN_CLEAR && I->next >= 0) { int a = I->hid[0], b = I->nh > 1 ? I->hid[1] : -1, ns = I->next; start_stage(a, ns, b); }
        else restart_instance(in);
    }
}
static void shop_restock(void) {
    shopTimer = 0;
    for (int t = 0; t < NTIER; t++) for (int k = 0; k < MAT_COUNT; k++) {
        int v = shopStock[t][k] + TIERS[t].stockBase + (TIERS[t].stockVar > 0 ? rnd(TIERS[t].stockVar) : 0);
        shopStock[t][k] = (u16)clampi(v, 0, TIERS[t].stockMax);
    }
}
static void sim_tick(void) {
    sim_ticks++;
    for (int i = 0; i < NHERO; i++) hero_update(i);
    for (int i = 0; i < NHERO; i++) inst_update(i);
    for (int i = 0; i < NFX; i++) if (fxs[i].used && --fxs[i].life == 0) fxs[i].used = 0;
    for (int i = 0; i < NFLT; i++) if (flts[i].life) { flts[i].life--; if ((flts[i].life & 3) == 0) flts[i].y -= PX_ROW; }
    if (++shopTimer >= CFG_RESTOCK_SECONDS * TPS) shop_restock();
}
static void reset_state(void) {
    zero(inv, sizeof inv); zero(cleared, sizeof cleared); zero(shopStock, sizeof shopStock); zero(insts, sizeof insts); zero(fxs, sizeof fxs); zero(flts, sizeof flts);
    for (int i = 0; i < NHERO; i++) hero_clear(i);
    gold = 0; pxp = 0; plevel = 1; totalKills = 0; logn = 0; shopTimer = 0;
}
static void new_game(void) {
    reset_state();
    gold = CFG_START_GOLD;
    for (int k = 0; k < MAT_COUNT; k++) { Item m = mkmat(TR_NORMAL, k, CFG_START_MATERIAL); inv_add(&m); }
    shop_restock();
    int h = hero_create(CL_KNIGHT);
    if (h >= 0) start_stage(h, 0, -1);
    LOG(F_YEL, "Willkommen bei Panoptycus! Dein Ritter marschiert los. (? = Hilfe)");
}

/* ====================================================================== */
/* UI                                                                      */
/* ====================================================================== */
#ifndef CFG_FPS
#define CFG_FPS 10              /* Ausgabe-Frames pro Sekunde (UART: 3..5)   */
#endif
enum { SC_HERO, SC_GRID, SC_HEROES, SC_INV, SC_CRAFT, SC_SHOP, SC_MAPS, SC_SET, SC_N };
static const char *const SCN[SC_N] = { "Vollbild", "Raster", "Helden", "Inventar", "Handwerk", "Shop", "Karten", "Einstellungen" };
static const char TAG[NTIER] = { 'N', 'M', 'S', 'E', 'B', 'L' };
static const int SPEEDS[5] = { 25, 50, 100, 200, 400 }, FPSV[5] = { 2, 4, 5, 10, 20 };

static int scr = SC_HERO, last_menu = SC_HEROES, ah_ = 0, quit_ = 0, help_ = 0, confirm_ = 0, pick_ = 0, pickc_ = 0;
static int gspeed = CFG_GAMESPEED_PCT, fps_ = CFG_FPS, dirty = 1;
static int layout_[4] = { 0, -1, -1, -1 };
static char toast_[100]; static int toastT, toastC;
/* Cursor je Tab */
static int hcur, hpane, scur, pcur, ptop;
static int icur, itop, ccat, ccur, ctop, cclass, ckind, cpane;
static int scurS, mgrp, mpane, mcur, mhA, mhB = -1, setcur;
static int plist[NINV], pn;
static Item clist[NINV + EQ_COUNT]; static i16 cref[NINV + EQ_COUNT]; static int cn;
static int ilist[NINV], in_;

#define TOAST(col, ...) do { fmt(toast_, sizeof toast_, __VA_ARGS__); toastT = 3 * fps_; toastC = (col); dirty = 1; } while (0)

/* ====================================================================== */
/* Savegame: Ringpuffer im QSPI-Flash (RP2350) bzw. in einer 4-MB-Datei   */
/* ----------------------------------------------------------------------
 * Aufbau eines Savegames (beginnt immer an einer 4-KB-Sektorgrenze):
 *   u32 magic 'PNSV' | u32 sequence_id | u16 Laenge | u8 Typ | u8 Version | u32 CRC32
 *   danach <Laenge> Byte Nutzdaten.   CRC32 ueber die ersten 12 Header-Byte + Nutzdaten.
 *   Typ 1 = Spielstand, Typ 0 = "nicht speichern" (leeres Savegame, keine Spieldaten).
 * Die Savegames liegen lueckenlos hintereinander (jedes belegt 1..n Sektoren) im Bereich
 * HINTER dem Programmcode. Am Ende des Flashs geht es wieder vorn weiter (aeltestes
 * Savegame wird ueberschrieben). Beim Start gilt das gueltige Savegame mit der hoechsten
 * sequence_id: Typ 1 -> laden, Typ 0 -> Speichern ist aus, frisches Spiel.
 * Ohne ausdruecklich eingestelltes Intervall wird NIE in den Flash geschrieben.
 * ---------------------------------------------------------------------- */
#define FSEC 4096u
#define SV_MAGIC 0x56534E50u
#define SV_HDR 16u
#define SV_VER 1
#define SV_MAXLEN (128 + 1 + NINV * 8 + 1 + NHERO * 160)
#define SV_BUF (((SV_HDR + SV_MAXLEN) + 255u) & ~255u)
#ifndef CFG_SAVE_INTERVAL
#define CFG_SAVE_INTERVAL 0     /* Index in SV_SECS; 0 = deaktiviert (Standard) */
#endif
#define SV_N 9
static const u32 SV_SECS[SV_N] = { 0, 60, 300, 900, 1800, 3600, 21600, 43200, 86400 };
static const char *const SV_NAME[SV_N] = { "deaktiviert", "jede Minute", "alle 5 Minuten", "alle 15 Minuten", "alle 30 Minuten", "jede Stunde", "alle 6 Stunden", "alle 12 Stunden", "einmal pro Tag" };

static u8 sv_buf[SV_BUF];
static u32 sv_r0, sv_n, sv_seq, sv_next, sv_lastpos, sv_lastms;
static int sv_ok, sv_saves, sv_lasttype = -1, sv_interval = CFG_SAVE_INTERVAL;
static i64 sv_acc;

static void put32(u8 *b, u32 v) { b[0] = (u8)v; b[1] = (u8)(v >> 8); b[2] = (u8)(v >> 16); b[3] = (u8)(v >> 24); }
static u32 get32(const u8 *b) { return (u32)b[0] | (u32)b[1] << 8 | (u32)b[2] << 16 | (u32)b[3] << 24; }
static u32 crc32(const u8 *p, u32 n, u32 c) {
    c = ~c;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); }
    return ~c;
}

/* ---- Serialisierung (explizit, little endian, unabhaengig vom Struct-Layout) ---- */
typedef struct { u8 *p; u32 cap, n; int bad; } Wr;
typedef struct { const u8 *p; u32 n, i; int bad; } Rd;
static void w8(Wr *w, u32 v) { if (w->n < w->cap) w->p[w->n++] = (u8)v; else w->bad = 1; }
static void w16(Wr *w, u32 v) { w8(w, v); w8(w, v >> 8); }
static void w32(Wr *w, u32 v) { w16(w, v); w16(w, v >> 16); }
static void w64(Wr *w, u64 v) { w32(w, (u32)v); w32(w, (u32)(v >> 32)); }
static void wit(Wr *w, const Item *it) { w8(w, it->cat); w8(w, it->tier); w8(w, it->kind); w8(w, it->idx); w8(w, it->level); w16(w, it->count); }
static u32 r8(Rd *r) { if (r->i < r->n) return r->p[r->i++]; r->bad = 1; return 0; }
static u32 r16(Rd *r) { u32 a = r8(r); return a | r8(r) << 8; }
static u32 r32(Rd *r) { u32 a = r16(r); return a | r16(r) << 16; }
static u64 r64(Rd *r) { u64 a = r32(r); return a | (u64)r32(r) << 32; }
static Item rit(Rd *r) {
    Item it; zero(&it, sizeof it);
    it.cat = (u8)r8(r); it.tier = (u8)r8(r); it.kind = (u8)r8(r); it.idx = (u8)r8(r); it.level = (u8)r8(r); it.count = (u16)r16(r);
    if (it.cat >= CAT_COUNT || it.tier >= NTIER || it.level > 21) { r->bad = 1; zero(&it, sizeof it); }
    if (it.cat == CAT_POTION && it.count > 100) it.count = 100;
    return it;
}

static u32 sv_pack(u8 *buf, u32 cap) {
    Wr w; w.p = buf; w.cap = cap; w.n = 0; w.bad = 0;
    int si = 2, fi = 3, nh = 0, ni = 0;
    for (int i = 0; i < 5; i++) { if (SPEEDS[i] == gspeed) si = i; if (FPSV[i] == fps_) fi = i; }
    w8(&w, (u32)sv_interval); w8(&w, (u32)si); w8(&w, (u32)fi); w8(&w, (opt_float ? 1u : 0u) | (use_color ? 2u : 0u));
    w64(&w, (u64)gold); w8(&w, (u32)plevel); w64(&w, (u64)pxp); w32(&w, (u32)totalKills); w32(&w, (u32)shopTimer);
    for (int b = 0; b < 8; b++) { u32 v = 0; for (int k = 0; k < 8; k++) if (b * 8 + k < NSTAGE && cleared[b * 8 + k]) v |= 1u << k; w8(&w, v); }
    for (int t = 0; t < NTIER; t++) for (int k = 0; k < MAT_COUNT; k++) w16(&w, shopStock[t][k]);
    for (int c = 0; c < 4; c++) w8(&w, (u32)(layout_[c] + 1));
    w8(&w, (u32)(ah_ + 1));
    for (int i = 0; i < NINV; i++) if (inv[i].cat) ni++;
    w8(&w, (u32)ni);
    for (int i = 0; i < NINV; i++) if (inv[i].cat) { w8(&w, (u32)i); wit(&w, &inv[i]); }
    for (int i = 0; i < NHERO; i++) if (heroes[i].used) nh++;
    w8(&w, (u32)nh);
    for (int i = 0; i < NHERO; i++) {
        const Hero *H = &heroes[i]; if (!H->used) continue;
        w8(&w, (u32)i); w8(&w, (u32)H->cls); w8(&w, (u32)H->level);
        for (int k = 0; k < 16; k++) w8(&w, (u8)H->name[k]);
        w64(&w, (u64)H->xp);
        for (int s = 0; s < EQ_COUNT; s++) wit(&w, &H->eq[s]);
        for (int s = 0; s < 4; s++) w8(&w, (u32)(H->skSlot[s] + 1));
        w8(&w, (u32)H->autop); w8(&w, (u32)H->autoNext); w8(&w, (u32)H->chestMask);
        for (int t = 0; t < NTIER; t++) w16(&w, (u32)H->chest[t]);
        for (int t = 0; t < NTIER; t++) w8(&w, (u32)H->chestLv[t]);
        w32(&w, (u32)H->kills); w8(&w, (u32)(H->stage + 1)); w8(&w, (u32)(H->partner + 1));
    }
    return w.bad ? 0 : w.n;
}

static void reset_state(void);
static int sv_unpack(const u8 *buf, u32 len) {
    Rd r; r.p = buf; r.n = len; r.i = 0; r.bad = 0;
    int hs[NHERO], hpar[NHERO];
    reset_state();
    u32 iv = r8(&r), si = r8(&r), fi = r8(&r), fl = r8(&r);
    if (iv >= SV_N || si > 4 || fi > 4) return 0;
    sv_interval = (int)iv; gspeed = SPEEDS[si]; fps_ = FPSV[fi]; opt_float = (int)(fl & 1); use_color = (int)((fl >> 1) & 1);
    gold = (i64)r64(&r); plevel = (int)r8(&r); pxp = (i64)r64(&r); totalKills = (long)r32(&r); shopTimer = (int)r32(&r);
    if (plevel < 1 || plevel > 100 || gold < 0 || pxp < 0) return 0;
    for (int b = 0; b < 8; b++) { u32 v = r8(&r); for (int k = 0; k < 8; k++) if (b * 8 + k < NSTAGE) cleared[b * 8 + k] = (u8)((v >> k) & 1); }
    for (int t = 0; t < NTIER; t++) for (int k = 0; k < MAT_COUNT; k++) shopStock[t][k] = (u16)r16(&r);
    for (int c = 0; c < 4; c++) layout_[c] = (int)r8(&r) - 1;
    ah_ = (int)r8(&r) - 1;
    u32 ni = r8(&r);
    for (u32 i = 0; i < ni && !r.bad; i++) { u32 ix = r8(&r); Item it = rit(&r); if (ix >= NINV) return 0; inv[ix] = it; }
    u32 nh = r8(&r);
    for (int i = 0; i < NHERO; i++) { hs[i] = -1; hpar[i] = -1; }
    for (u32 n = 0; n < nh && !r.bad; n++) {
        u32 slot = r8(&r), cls = r8(&r), lv = r8(&r);
        char nm[16]; for (int k = 0; k < 16; k++) nm[k] = (char)r8(&r);
        nm[15] = 0;
        i64 xp = (i64)r64(&r); Item eq[EQ_COUNT]; int sk[4];
        for (int s = 0; s < EQ_COUNT; s++) eq[s] = rit(&r);
        for (int s = 0; s < 4; s++) sk[s] = (int)r8(&r) - 1;
        u32 ap = r8(&r), an = r8(&r), cm = r8(&r); int ch[NTIER], cl[NTIER];
        for (int t = 0; t < NTIER; t++) ch[t] = (int)r16(&r);
        for (int t = 0; t < NTIER; t++) cl[t] = (int)r8(&r);
        long kills = (long)r32(&r); int st = (int)r8(&r) - 1, pa = (int)r8(&r) - 1;
        if (r.bad || cls >= NCLASS || lv < 1 || lv > 100 || xp < 0) return 0;
        if (slot >= NHERO) continue;                       /* kleinere Heldenzahl in diesem Build */
        hero_clear((int)slot);
        Hero *H = &heroes[slot];
        H->used = 1; H->cls = (int)cls; H->level = (int)lv; H->xp = xp;
        for (int k = 0; k < 16; k++) H->name[k] = nm[k];
        for (int s = 0; s < EQ_COUNT; s++) H->eq[s] = eq[s];
        for (int s = 0; s < 4; s++) H->skSlot[s] = (sk[s] >= 0 && sk[s] < NSKILL) ? sk[s] : -1;
        H->autop = ap != 0; H->autoNext = an != 0; H->chestMask = (int)(cm & ((1u << NTIER) - 1));
        for (int t = 0; t < NTIER; t++) { H->chest[t] = ch[t]; H->chestLv[t] = cl[t]; }
        H->kills = kills; hs[slot] = st; hpar[slot] = pa;
    }
    if (r.bad) return 0;
    for (int i = 0; i < NHERO; i++) if (heroes[i].used) {
        Hero *H = &heroes[i];
        for (int s = 0; s < 4; s++) if (H->skSlot[s] >= 0 && !skill_ok(H, H->skSlot[s])) H->skSlot[s] = -1;
        hero_recalc(i); H->hp = H->hpMax; H->mana = H->manaMax;
    }
    for (int i = 0; i < NHERO; i++) {
        if (!heroes[i].used || hs[i] < 0 || heroes[i].inst >= 0) continue;
        int pa = hpar[i];
        if (pa <= i || pa >= NHERO || !heroes[pa].used || hs[pa] != hs[i]) pa = -1;
        if (!start_stage(i, hs[i], pa) && !start_stage(i, 0, -1)) heroes[i].inst = -1;
    }
    for (int c = 0; c < 4; c++) if (layout_[c] < 0 || layout_[c] >= NHERO || !heroes[layout_[c]].used) layout_[c] = -1;
    if (ah_ < 0 || ah_ >= NHERO || !heroes[ah_].used) ah_ = first_hero();
    return 1;
}

/* ---- Ring-Verwaltung ---- */
/* liest den Record im Sektor sec nach sv_buf und prueft ihn; Rueckgabe 1 = gueltig */
static int sv_hdr(u32 sec, u32 *seq, u32 *len, int *type) {
    u8 h[SV_HDR];
    fl_read(sv_r0 + sec * FSEC, h, SV_HDR);
    if (get32(h) != SV_MAGIC || h[11] != SV_VER) return 0;
    u32 l = (u32)h[8] | (u32)h[9] << 8, s = get32(h + 4);
    if (s == 0 || s == 0xFFFFFFFFu || SV_HDR + l > (sv_n - sec) * FSEC || SV_HDR + l > SV_BUF || h[10] > 1) return 0;
    *seq = s; *len = l; *type = h[10];
    return 1;
}
static int sv_verify(u32 sec, u32 len) {
    fl_read(sv_r0 + sec * FSEC, sv_buf, SV_HDR + len);
    u32 c = crc32(sv_buf, 12, 0);
    c = crc32(sv_buf + SV_HDR, len, c);
    return c == get32(sv_buf + 12);
}
static u32 sv_secs_for(u32 len) { return (SV_HDR + len + FSEC - 1) / FSEC; }
/* hoechste gueltige sequence_id suchen */
static int sv_find(u32 *osec, u32 *oseq, u32 *olen, int *otype) {
    u32 limit = 0xFFFFFFFFu;
    for (int attempt = 0; attempt < 16; attempt++) {
        u32 bs = 0, bq = 0, bl = 0; int bt = 0, have = 0;
        for (u32 s = 0; s < sv_n; s++) {
            u32 q, l; int t;
            if (sv_hdr(s, &q, &l, &t) && q < limit && q > bq) { bq = q; bs = s; bl = l; bt = t; have = 1; }
        }
        if (!have) return 0;
        if (sv_verify(bs, bl)) { *osec = bs; *oseq = bq; *olen = bl; *otype = bt; return 1; }
        limit = bq;                                         /* defekt (z.B. Stromausfall beim Schreiben) -> naechstaelteres */
    }
    return 0;
}
/* Typ 1 = Spielstand schreiben, Typ 0 = "nicht speichern"-Savegame. Rueckgabe 1 = ok */
static int sv_write(int type) {
    if (!sv_ok) return 0;
    u32 len = 0;
    if (type) { len = sv_pack(sv_buf + SV_HDR, SV_BUF - SV_HDR); if (!len) return 0; }
    u32 seq = sv_seq + 1, total = SV_HDR + len, pad = (total + 255u) & ~255u, nsec = sv_secs_for(len), pos = sv_next;
    put32(sv_buf, SV_MAGIC); put32(sv_buf + 4, seq);
    sv_buf[8] = (u8)len; sv_buf[9] = (u8)(len >> 8); sv_buf[10] = (u8)type; sv_buf[11] = SV_VER;
    put32(sv_buf + 12, crc32(sv_buf + SV_HDR, len, crc32(sv_buf, 12, 0)));
    for (u32 i = total; i < pad; i++) sv_buf[i] = 0xFF;
    if (pos + nsec > sv_n) pos = 0;                         /* Ende erreicht: vorn weitermachen */
    oflush();
    if (!fl_write(sv_r0 + pos * FSEC, sv_buf, pad)) return 0;
    sv_seq = seq; sv_next = pos + nsec; if (sv_next >= sv_n) sv_next = 0;
    sv_lastpos = pos; sv_lasttype = type; sv_lastms = hal_ms(); sv_saves++;
    return 1;
}
static void sv_boot(void) {
    sv_r0 = fl_ring_start();
    u32 end = fl_ring_end();
    sv_n = end > sv_r0 ? (end - sv_r0) / FSEC : 0;
    sv_ok = sv_n >= 2; sv_seq = 0; sv_next = 0;
    u32 sec = 0, seq = 0, len = 0; int type = 0;
    if (sv_ok && sv_find(&sec, &seq, &len, &type)) {
        sv_seq = seq; sv_next = sec + sv_secs_for(len); if (sv_next >= sv_n) sv_next = 0;
        sv_lastpos = sec; sv_lasttype = type;
        if (type == 0) { sv_interval = 0; new_game(); LOG(F_GRY, "Speichern ist deaktiviert - frisches Spiel."); return; }
        if (sv_unpack(sv_buf + SV_HDR, len)) { LOG(F_GRN, "Spielstand Nr. %D geladen.", (i64)seq); return; }
        sv_interval = 0; new_game(); LOG(F_RED, "Savegame unlesbar - frisches Spiel.");
        return;
    }
    new_game();
}
static void sv_tick(int dt_ms) {
    if (!sv_interval || dt_ms <= 0) return;
    sv_acc += dt_ms;
    if (sv_acc >= (i64)SV_SECS[sv_interval] * 1000) { sv_acc = 0; if (!sv_write(1)) LOG(F_RED, "Speichern fehlgeschlagen!"); }
}
static void apply_interval(int idx) {
    if (idx == sv_interval) return;
    if (idx && !sv_ok) { TOAST(F_RED, "Kein Flash-Bereich fuer Savegames verfuegbar"); return; }
    int old = sv_interval; sv_interval = idx; sv_acc = 0;
    if (!idx) {
        if (sv_write(0)) TOAST(F_YEL, "Speichern deaktiviert - Leer-Savegame geschrieben (Nr. %D)", (i64)sv_seq);
        else { sv_interval = old; TOAST(F_RED, "Leer-Savegame konnte nicht geschrieben werden"); }
    } else if (!old) {
        if (sv_write(1)) TOAST(F_GRN, "Speichern aktiv: %s (Savegame Nr. %D)", SV_NAME[idx], (i64)sv_seq);
        else { sv_interval = old; TOAST(F_RED, "Speichern fehlgeschlagen - bleibt deaktiviert"); }
    } else TOAST(F_YEL, "Speicherintervall: %s", SV_NAME[idx]);
}

static u16 A(int f) { return AT(f, 0); }
static int tcl(int t) { return TCOL[t]; }
static int cur_hero(void) { if (ah_ < 0 || ah_ >= NHERO || !heroes[ah_].used) ah_ = first_hero(); return ah_; }
static void item_label(const Item *it, char *b, int n) {
    char nm[40]; item_name(it, nm, sizeof nm);
    if (it->cat == CAT_MATERIAL) fmt(b, n, "[%c] %s x%d", TAG[it->tier], nm, it->count);
    else if (it->cat == CAT_POTION) fmt(b, n, "[%c] %s %d%%", TAG[it->tier], nm, it->count);
    else if (it->level) fmt(b, n, "[%c] %s +%d", TAG[it->tier], nm, it->level);
    else fmt(b, n, "[%c] %s", TAG[it->tier], nm);
}

/* ---- Clip-Rechteck fuer Arena-Zeichnen ---- */
static int clx0, cly0, clx1, cly1;
static void pcc(int x, int y, char c, u16 a) { if (x >= clx0 && x < clx1 && y >= cly0 && y < cly1) pc(x, y, c, a); }
static void ptc(int x, int y, u16 a, const char *s) { while (*s) { pcc(x, y, *s++, a); x++; } }
static void pline(int x0, int y0, int x1, int y1, char c, u16 a) {
    int dx = iabs(x1 - x0), dy = -iabs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy, n = 0;
    for (;;) {
        pcc(x0, y0, c, a);
        if ((x0 == x1 && y0 == y1) || ++n > 700) break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}

/* ---- Arena: Kartenausschnitt um den Helden ---- */
static const char *const FACE[MT_COUNT] = { "ovo", "u_u", "w^w", "#o#", ">o<" };
static const char GL[MT_COUNT] = { 'd', 's', 'b', 'B', 'x' };
static void draw_mon(const Mon *m, int sx, int sy) {
    int r = mrad(m), w = clampi(r * 2 / PX_COL, 1, 11), h = clampi(r * 2 / PX_ROW, 1, 5), f = tcl(m->tier);
    u16 a = m->flash ? AT(F_WHT, B_GRY) : A(f), ad = A(F_DGY);
    if (m->role == RL_BOSS) a |= 0; /* Boss: fett wird ueber Farbe gezeigt */
    if (w < 3 && h < 2) { pcc(sx, sy, GL[m->type], a); if (w == 2) pcc(sx + 1, sy, GL[m->type], a); return; }
    if (w < 3) w = 3;
    int x0 = sx - w / 2, y0 = sy - h / 2;
    if (h == 1) { pcc(x0, y0, '(', a); for (int i = 1; i < w - 1; i++) pcc(x0 + i, y0, i == w / 2 ? GL[m->type] : '*', a); pcc(x0 + w - 1, y0, ')', a); return; }
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
        char c; int edge = i == 0 || i == w - 1, top = j == 0, bot = j == h - 1;
        if (top) c = edge ? (i == 0 ? '/' : '\\') : (m->type == MT_BAT ? '^' : '_');
        else if (bot) c = edge ? (i == 0 ? '\\' : '/') : (m->type == MT_SLIME ? '~' : '"');
        else if (edge) c = '|';
        else if (j == (h - 1) / 2 + (h > 2 ? 0 : 1) && i >= w / 2 - 1 && i <= w / 2 + 1 && w >= 5) c = FACE[m->type][i - (w / 2 - 1)];
        else c = (m->role == RL_BOSS) ? ':' : ' ';
        pcc(x0 + i, y0 + j, c, c == ' ' || c == ':' ? ad : a);
    }
    if (m->role == RL_BOSS && w >= 5) { pcc(x0 + 1, y0 - 1, 'M', A(F_RED)); pcc(x0 + w - 2, y0 - 1, 'M', A(F_RED)); pcc(x0 + w / 2, y0 - 1, 'W', A(F_RED)); }
    if (h < 2 && w < 3) pcc(sx, sy, GL[m->type], a);
}
static void draw_hero_sprite(const Hero *H, int sx, int sy, int active) {
    u16 a = H->hp > 0 ? A(CLS[H->cls].fg == 7 ? F_WHT : (CLS[H->cls].fg == 9 ? F_LBL : (CLS[H->cls].fg == 4 ? F_GRN : (CLS[H->cls].fg == 6 ? F_ORN : (CLS[H->cls].fg == 3 ? F_RED : (CLS[H->cls].fg == 15 ? F_CYN : F_PNK)))))) : A(F_DGY);
    if (active) a = (u16)((a & 0x0FFF) | (B_PAN << 12));
    if (H->hp <= 0) { pcc(sx - 1, sy, '%', a); pcc(sx, sy, 'x', a); pcc(sx + 1, sy, '%', a); return; }
    pcc(sx, sy - 1, 'O', a);
    pcc(sx - 1, sy, '/', a); pcc(sx, sy, CLS[H->cls].glyph, a); pcc(sx + 1, sy, '\\', a);
    /* Blickrichtung */
    int dx = H->fx > 400 ? 1 : (H->fx < -400 ? -1 : 0), dy = H->fy > 700 ? 1 : (H->fy < -700 ? -1 : 0);
    if (dx || dy) pcc(sx + dx * 3, sy + dy * 2, dx && dy ? (dx == dy ? '\\' : '/') : (dx ? '-' : '|'), A(F_DGY));
}
static void draw_arena(int ax, int ay, int aw, int ah, int hi, int full) {
    Hero *H = &heroes[hi];
    clx0 = ax; cly0 = ay; clx1 = ax + aw; cly1 = ay + ah;
    if (aw < 6 || ah < 3) return;
    if (H->inst < 0 || !insts[H->inst].used) { pfill(ax, ay, aw, ah, ' ', 0); pt(ax + 2, ay + ah / 2, A(F_GRY), "Held im Lager - Karte waehlen (Menue > Karten)", aw - 4); return; }
    Inst *I = &insts[H->inst]; const Stage *S = &STG[I->stage];
    int mx = aw / 2, my = ah / 2, gx0 = fdiv(H->x, PX_COL) - mx, gy0 = fdiv(H->y, PX_ROW) - my;
    int bgc = BGC[S->kind == SK_STORY ? S->chapter : (S->kind == SK_TEMPLE ? 4 : 6) % 10], chap = S->kind == SK_STORY ? S->chapter : 3 + S->kind;
    const char *bg = BGG[chap % 10];
    int bx0 = fdiv(I->bx0, PX_COL) - gx0, bx1 = fdiv(I->bx1, PX_COL) - gx0, by0 = fdiv(I->by0, PX_ROW) - gy0, by1 = fdiv(I->by1, PX_ROW) - gy0;
    for (int j = 0; j < ah; j++) for (int i = 0; i < aw; i++) {
        char c = ' '; u16 a = 0;
        if (i < bx0 || i > bx1 || j < by0 || j > by1) { c = ' '; }
        else if (i == bx0 || i == bx1 || j == by0 || j == by1) { c = '#'; a = A(F_DGY); }
        else {
            u32 h = (u32)(gx0 + i) * 73856093u ^ (u32)(gy0 + j) * 19349663u ^ (u32)chap * 83492791u;
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            if ((h & 31) < 3) { c = bg[(h >> 5) & 3]; a = A(bgc == 15 ? F_DGN : (bgc == 16 ? F_OLV : (bgc == 12 ? F_BRN : (bgc == 8 ? F_LBL : (bgc == 11 ? F_TEAL : (bgc == 2 ? F_DRD : F_DGY)))))); }
        }
        pc(ax + i, ay + j, c, a);
    }
    /* Weg */
    const Tmpl *T = &TMPL[S->tmpl]; int px = fdiv(T->sx, PX_COL) - gx0 + ax, py = fdiv(T->sy, PX_ROW) - gy0 + ay;
    for (int i = 0; i < T->nwp; i++) {
        int qx = fdiv(T->wp[i].x, PX_COL) - gx0 + ax, qy = fdiv(T->wp[i].y, PX_ROW) - gy0 + ay;
        pline(px, py, qx, qy, '.', A(F_OLV)); px = qx; py = qy;
    }
    for (int i = 0; i < T->nwp; i++) pcc(fdiv(T->wp[i].x, PX_COL) - gx0 + ax, fdiv(T->wp[i].y, PX_ROW) - gy0 + ay, '+', A(F_OLV));
    pcc(fdiv(T->sx, PX_COL) - gx0 + ax, fdiv(T->sy, PX_ROW) - gy0 + ay, 'S', A(F_OLV));
    /* Monster */
    int alive = 0;
    for (int i = 0; i < NMON; i++) {
        const Mon *m = &I->mon[i]; if (!m->alive) continue; alive++;
        int sx = fdiv(m->x, PX_COL) - gx0 + ax, sy = fdiv(m->y, PX_ROW) - gy0 + ay;
        if (sx < ax - 8 || sx > ax + aw + 8 || sy < ay - 4 || sy > ay + ah + 4) continue;
        draw_mon(m, sx, sy);
        int w = clampi(mrad(m) * 2 / PX_COL, 3, 11);
        if (m->hp < m->hpMax || m->role != RL_NORMAL) {
            int hh = clampi(mrad(m) * 2 / PX_ROW, 1, 5), by = sy - hh / 2 - (m->role == RL_BOSS ? 2 : 1), f = (int)(m->hp * w / m->hpMax) + (m->hp > 0);
            for (int k = 0; k < w; k++) pcc(sx - w / 2 + k, by, k < f ? '=' : '-', A(k < f ? (m->role == RL_BOSS ? F_RED : F_GRN) : F_DGY));
        }
    }
    /* Helden */
    for (int k = 0; k < I->nh; k++) {
        const Hero *P = &heroes[I->hid[k]];
        int sx = fdiv(P->x, PX_COL) - gx0 + ax, sy = fdiv(P->y, PX_ROW) - gy0 + ay;
        draw_hero_sprite(P, sx, sy, I->hid[k] == hi);
        if (aw > 30) { int n = slen(P->name); ptc(sx - n / 2, sy - 3, A(F_GRY), P->name); }
        if (P->hp > 0) { int f = (int)(P->hp * 5 / P->hpMax) + 1; for (int q = 0; q < 5; q++) pcc(sx - 2 + q, sy + 2, q < f ? '=' : '-', A(q < f ? F_GRN : F_DGY)); }
    }
    /* Effekte */
    for (int i = 0; i < NFX; i++) {
        const Fx *f = &fxs[i]; if (!f->used || f->inst != H->inst) continue;
        int x0 = fdiv(f->x, PX_COL) - gx0 + ax, y0 = fdiv(f->y, PX_ROW) - gy0 + ay, x1 = fdiv(f->x2, PX_COL) - gx0 + ax, y1 = fdiv(f->y2, PX_ROW) - gy0 + ay;
        u16 a = A(f->col);
        if (f->kind == 0 || f->kind == 2) {
            int rx = f->r / PX_COL, ry = f->r / PX_ROW, steps = clampi(rx * 3, 12, 96);
            if (f->kind == 2) { pcc(x0, y0, f->ch, a); if (rx > 1) { pcc(x0 - 1, y0, f->ch, a); pcc(x0 + 1, y0, f->ch, a); pcc(x0, y0 - 1, f->ch, a); pcc(x0, y0 + 1, f->ch, a); } }
            else for (int s = 0; s < steps; s++) { int ang = s * 256 / steps; pcc(x0 + icos(ang) * rx / 1024, y0 + isin(ang) * ry / 1024, f->ch, a); }
        } else pline(x0, y0, x1, y1, (char)f->ch, a);
    }
    for (int i = 0; i < NFLT; i++) {
        const Flt *f = &flts[i]; if (!f->life || f->inst != H->inst) continue;
        char t[20]; fnum(t, f->v); ptc(fdiv(f->x, PX_COL) - gx0 + ax, fdiv(f->y, PX_ROW) - gy0 + ay, A(f->col), t);
    }
    /* Kopfzeile in der Arena */
    char nm[48]; stage_name(I->stage, nm, sizeof nm);
    clx0 = ax; cly0 = ay; clx1 = ax + aw; cly1 = ay + ah;
    char t[100]; fmt(t, sizeof t, " %s  Lv%d  Gegner:%d ", nm, S->level, alive);
    ptc(ax + 1, ay, AT(F_WHT, B_NAV), t);
    if (I->state == RUN_CLEAR) { const char *s = "*** KARTE GESCHAFFT ***"; ptc(ax + (aw - slen(s)) / 2, ay + ah / 2 - 3, AT(F_GRN, B_DGN), s); }
    if (I->state == RUN_LOST) {
        int w = (I->timer + TPS - 1) / TPS; char s[64]; fmt(s, sizeof s, " GEFALLEN - Neustart in %d:%02d ", w / 60, w % 60);
        ptc(ax + (aw - slen(s)) / 2, ay + ah / 2 - 3, AT(F_WHT, B_DRD), s);
        if (full) { const char *k = " [k] Wartezeit ueberspringen "; ptc(ax + (aw - slen(k)) / 2, ay + ah / 2 - 2, AT(F_WHT, B_DRD), k); }
    }
}

/* ---- Heldenpanel (Vollbild rechts) ---- */
static void panel_hero(int x, int y, int w, int h, int hi) {
    Hero *H = &heroes[hi];
    pbox(x, y, w, h, A(F_GRY), "Held");
    int ix = x + 2, iw = w - 4, yy = y + 1, ye = y + h - 1;
    char t[100], a[24], b[24];
#define ROW(...) do { if (yy >= ye) return; fmt(t, sizeof t, __VA_ARGS__); pt(ix, yy, cA, t, iw); yy++; } while (0)
#define GAP() do { yy++; } while (0)
    u16 cA = A(F_DEF);
    fmt(t, sizeof t, "%s  (%s)  Lv %d", H->name, CLS[H->cls].name, H->level); if (yy < ye) { pt(ix, yy++, A(F_WHT), t, iw); }
    if (yy < ye) {
        int pct = H->level >= 100 ? 1000 : (int)(H->xp * 1000 / xp_need(H->level));
        pt(ix, yy, cA, "EP  ", 4); pbar(ix + 4, yy, iw - 12, pct, F_YEL, F_DGY); PF(ix + iw - 7, yy, cA, 7, "%3d.%d%%", pct / 10, pct % 10); yy++;
    }
    if (H->inst >= 0 && insts[H->inst].used) { char nm[48]; stage_name(insts[H->inst].stage, nm, sizeof nm); ROW("Karte %s (Lv%d)", nm, STG[insts[H->inst].stage].level); }
    else ROW("Im Lager");
    GAP();
    fnum(a, H->hp); fnum(b, H->hpMax);
    if (yy < ye) { pt(ix, yy, cA, "HP  ", 4); pbar(ix + 4, yy, iw - 4 - 16, (int)(H->hp * 1000 / H->hpMax), F_GRN, F_DGY); PF(ix + iw - 15, yy, cA, 15, "%s/%s", a, b); yy++; }
    fnum(a, H->mana); fnum(b, H->manaMax);
    if (yy < ye) { pt(ix, yy, cA, "MP  ", 4); pbar(ix + 4, yy, iw - 4 - 16, (int)(H->mana * 1000 / H->manaMax), F_BLU, F_DGY); PF(ix + iw - 15, yy, cA, 15, "%s/%s", a, b); yy++; }
    GAP();
    { i64 atk = H->atk * (100 + buff_pct(H, BF_ATTACK)) / 100, def = H->def * (100 + buff_pct(H, BF_ARMOR)) / 100;
      ROW("Angriff %N   Ruestung %N", atk, def);
      ROW("Krit %P%%  Angr.Tempo %d%%  Lauf %d", (i64)H->crit, as_eff(H), hero_speed(H)); }
    ROW("Kills %D   Autopilot: %s%s", (i64)H->kills, H->autop ? "AN" : "AUS", H->retreat ? "  (Rueckzug)" : "");
    ROW("Auto-weiter (naechste Karte): %s  [n]", H->autoNext ? "AN" : "AUS");
    GAP();
    if (yy < ye) { pt(ix, yy++, A(F_ORN), "Faehigkeiten", iw); }
    for (int s = 0; s < 4; s++) {
        int id = H->skSlot[s];
        if (yy >= ye) return;
        if (id < 0) { PF(ix, yy, A(F_DGY), iw, "[%c] -", "qwer"[s]); yy++; continue; }
        const Skill *sk = &SKILLS[id]; i64 cost = i64max(1, H->manaMax * sk->mana / 100); int ready = H->skCd[s] <= 0 && H->mana >= cost;
        PF(ix, yy, A(ready ? F_GRN : F_GRY), iw, "[%c] %s", "qwer"[s], sk->name);
        int cdmax = imax(1, sk->cd / 3), bw = clampi(iw / 4, 8, 20);
        if (H->skCd[s] > 0) { pbar(ix + iw - bw, yy, bw, (cdmax - H->skCd[s]) * 1000 / cdmax, F_YEL, F_DGY); }
        else { fnum(a, cost); PF(ix + iw - 12, yy, A(H->mana >= cost ? F_LBL : F_RED), 12, "%12s", a); }
        yy++;
    }
    GAP();
    if (yy < ye) { pt(ix, yy++, A(F_ORN), "Traenke", iw); }
    for (int s = 0; s < 3; s++) {
        if (yy >= ye) return;
        const Item *p = &H->eq[EQ_POT1 + s];
        if (!p->cat) { PF(ix, yy, A(F_DGY), iw, "[%d] -", s + 1); yy++; continue; }
        char nm[40]; item_name(p, nm, sizeof nm);
        PF(ix, yy, A(p->count >= TIERS[p->tier].potCost ? tcl(p->tier) : F_DGY), iw, "[%d] %s", s + 1, nm);
        PF(ix + iw - 5, yy, cA, 5, "%4d%%", p->count); yy++;
    }
    { char bl[60]; int n = 0; static const char *const BN[4] = { "Lauf", "Rues", "Angr", "Tempo" };
      for (int k = 0; k < 4; k++) if (H->buffT[k] > 0) n += fmt(bl + n, (int)sizeof bl - n, "%s+%d%%(%ds) ", BN[k], H->buffP[k], H->buffT[k] / TPS);
      if (n && yy < ye) { bl[n] = 0; pt(ix, yy++, A(F_YEL), bl, iw); } }
    GAP();
    { int tot = chest_total(H); if (yy >= ye) return;
      PF(ix, yy, A(F_ORN), iw, "Kisten %d/%d", tot, H->cap); yy++;
      if (yy >= ye) return;
      int xx = ix; for (int k = 0; k < NTIER; k++) { PF(xx, yy, A(H->chestMask & (1 << k) ? tcl(k) : F_DGY), 8, "%c:%d", TAG[k], H->chest[k]); xx += 7; }
      yy++; }
    GAP();
    if (yy < ye) { pt(ix, yy++, A(F_ORN), "Ausruestung", iw); }
    for (int s = 0; s < EQ_COUNT; s++) {
        if (yy >= ye) return;
        char lb[48]; const Item *e = &H->eq[s];
        PF(ix, yy, A(F_DGY), 12, "%s", EQN[s]);
        if (!e->cat) pt(ix + 12, yy, A(F_DGY), "-", iw - 12); else { item_label(e, lb, sizeof lb); pt(ix + 12, yy, A(tcl(e->tier)), lb, iw - 12); }
        yy++;
    }
#undef ROW
#undef GAP
}

/* ---- Log ---- */
static void draw_log(int x, int y, int w, int h) {
    pbox(x, y, w, h, A(F_GRY), "Ereignisse");
    int n = imin(h - 2, imin(logn, NLOG));
    for (int i = 0; i < n; i++) { int k = (logn - n + i) % NLOG; pt(x + 2, y + 1 + i, A(logc[k]), logbuf[k], w - 4); }
}

/* ---- Kopfzeile / Fusszeile ---- */
static void draw_header(void) {
    pfill(0, 0, W, 3, ' ', AT(F_WHT, B_NAV));
    u16 hd = AT(F_WHT, B_NAV);
    pt(1, 0, AT(F_YEL, B_NAV), "PANOPTYCUS", -1);
    char a[24]; fnum(a, gold);
    char t[100]; int n = fmt(t, sizeof t, "Gold %s   Spieler Lv %d   Helden %d/%d", a, plevel, hero_count(), hero_slots());
    int xr = W - n - 2; pt(xr, 0, AT(F_YEL, B_NAV), t, -1);
    { int pct = plevel >= 100 ? 1000 : (int)(pxp * 1000 / pxp_need(plevel)); if (xr > 40) pbar(xr - 22, 0, 20, pct, F_ORN, F_DGY); }
    int x = 1;
    for (int s = 0; s < SC_N; s++) {
        char lb[32]; int ln = fmt(lb, sizeof lb, " %s ", SCN[s]);
        if (x + ln >= W) break;
        pt(x, 1, s == scr ? AT(F_WHT, B_SEL) : AT(F_GRY, B_NAV), lb, -1); x += ln + 1;
    }
    for (int i = 0; i < W; i++) pc(i, 2, '=', AT(F_DGY, 0));
    (void)hd;
}
static void draw_footer(const char *hint) {
    pfill(0, H - 1, W, 1, ' ', AT(F_GRY, B_NAV));
    if (toastT > 0) pt(1, H - 1, AT(toastC, B_NAV), toast_, W - 2); else pt(1, H - 1, AT(F_GRY, B_NAV), hint, W - 2);
    const char *r = "[?] Hilfe  [Tab] Ansicht";
    int n = slen(r);
    if (W > 90 && (toastT > 0 || slen(hint) < W - n - 4)) pt(W - n - 1, H - 1, AT(F_GRY, B_NAV), r, -1);
}

/* ---- Vollbild ---- */
static void screen_hero(void) {
    int hi = cur_hero();
    if (hi < 0) { pt(2, 5, A(F_YEL), "Kein Held vorhanden. Menue > Helden: neuen Helden anheuern.", -1); return; }
    int pw = clampi(W / 3, 44, 64), lh = clampi(H / 6, 5, 12), bh = H - 4;
    draw_arena(0, 3, W - pw, bh - lh, hi, 1);
    draw_log(0, 3 + bh - lh, W - pw, lh);
    panel_hero(W - pw, 3, pw, bh, hi);
    draw_footer("q w e r Skills  1-3 Traenke  Pfeile gehen  Space Ziel  a Autopilot  n Auto-weiter  f Kisten  , . Held  9 Raster");
}
/* ---- Raster ---- */
static void screen_grid(void) {
    int bh = H - 4 - 3, cw = W / 2, ch = bh / 2;
    for (int c = 0; c < 4; c++) {
        int x = (c & 1) * cw, y = 3 + (c >> 1) * ch, w = c & 1 ? W - cw : cw, h = c >> 1 ? bh - ch : ch, hi = layout_[c];
        if (hi >= 0 && !heroes[hi].used) layout_[c] = hi = -1;
        char tt[48];
        if (hi < 0) { pbox(x, y, w, h, A(F_DGY), "leer"); pt(x + 2, y + h / 2, A(F_DGY), "Held im Menue (Helden) mit [p] zuweisen", w - 4); continue; }
        Hero *H = &heroes[hi];
        fmt(tt, sizeof tt, "%d: %s Lv%d", c + 1, H->name, H->level);
        pbox(x, y, w, h, A(hi == ah_ ? F_YEL : F_GRY), tt);
        draw_arena(x + 1, y + 1, w - 2, h - 4, hi, 0);
        clx0 = 0; cly0 = 0; clx1 = 9999; cly1 = 9999;
        int bw = clampi((w - 6) / 2, 8, 40), by = y + h - 3;
        char a[24], b[24];
        fnum(a, H->hp); fnum(b, H->hpMax); pt(x + 2, by, A(F_DEF), "HP", 2); pbar(x + 5, by, bw, (int)(H->hp * 1000 / H->hpMax), F_GRN, F_DGY); PF(x + 6 + bw, by, A(F_DEF), 14, "%s/%s", a, b);
        fnum(a, H->mana); fnum(b, H->manaMax); pt(x + 2, by + 1, A(F_DEF), "MP", 2); pbar(x + 5, by + 1, bw, (int)(H->mana * 1000 / H->manaMax), F_BLU, F_DGY); PF(x + 6 + bw, by + 1, A(F_DEF), 14, "%s/%s", a, b);
        int tot = chest_total(H); PF(x + w - 16, by, A(F_ORN), 14, "Kisten %d/%d", tot, H->cap);
        PF(x + w - 16, by + 1, A(H->autop ? F_GRN : F_GRY), 14, "Auto %s W:%s", H->autop ? "AN" : "AUS", H->autoNext ? "AN" : "AUS");
    }
    int n = imin(2, logn);
    for (int i = 0; i < n; i++) { int k = (logn - n + i) % NLOG; pt(1, H - 3 + (2 - n) + i, A(logc[k]), logbuf[k], W - 2); }
    draw_footer("1-4 Held im Vollbild   y x c v b Held   g Kisten einsammeln   m Menue");
}

/* ---- Listen-Helfer ---- */
static void scroll_fix(int *top, int cur, int rows, int n) {
    if (cur < *top) *top = cur;
    if (cur >= *top + rows) *top = cur - rows + 1;
    if (*top > n - rows) *top = n - rows;
    if (*top < 0) *top = 0;
}
static void scrollbar(int x, int y, int h, int top, int rows, int n) {
    if (n <= rows || h < 3) return;
    int th = imax(1, h * rows / n), tp = (h - th) * top / imax(1, n - rows);
    for (int i = 0; i < h; i++) pc(x, y + i, i >= tp && i < tp + th ? '#' : ':', A(F_DGY));
}
static void rowbg(int x, int y, int w, int sel) { if (sel) pfill(x, y, w, 1, ' ', AT(F_DEF, B_SEL)); }
static void desc_box(int x, int y, int w, int h, const Item *it, const char *title) {
    pbox(x, y, w, h, A(F_GRY), title);
    if (!it->cat) { pt(x + 2, y + 1, A(F_DGY), "(leer)", w - 4); return; }
    char lb[60], L[14][56]; item_label(it, lb, sizeof lb);
    pt(x + 2, y + 1, A(tcl(it->tier)), lb, w - 4);
    int n = item_describe(it, L, 14);
    for (int i = 0; i < n && 2 + i < h - 1; i++) pt(x + 2, y + 2 + i, A(F_DEF), L[i], w - 4);
    char a[24]; fnum(a, sell_value(it));
    if (y + h - 2 > y + 2 + n) PF(x + 2, y + h - 2, A(F_YEL), w - 4, "Verkaufswert: %s Gold", a);
}
static void mats_box(int x, int y, int w) {
    pbox(x, y, w, 9, A(F_GRY), "Material");
    pt(x + 2, y + 1, A(F_DGY), "Stufe", 6); for (int k = 0; k < MAT_COUNT; k++) PF(x + 14 + k * 9, y + 1, A(F_DGY), 9, "%s", MATN[k]);
    for (int t = 0; t < NTIER; t++) { PF(x + 2, y + 2 + t, A(tcl(t)), 12, "%s", TIERS[t].name); for (int k = 0; k < MAT_COUNT; k++) PF(x + 14 + k * 9, y + 2 + t, A(F_DEF), 9, "%d", inv_mat(t, k)); }
}
static void menu_cursor_hero(void) {
    if (hcur < 0) hcur = 0;
    if (hcur >= hero_slots()) hcur = hero_slots() - 1;
}

/* ---- Tab: Helden ---- */
static void build_picker(int slot) {
    pn = 0; Hero *H = &heroes[hcur];
    for (int i = 0; i < NINV; i++) if (inv[i].cat && slot_accepts(slot, &inv[i])) plist[pn++] = i;
    (void)H;
}
static void screen_heroes(void) {
    menu_cursor_hero();
    int lw = clampi(W / 5, 26, 34), mw = clampi(W * 3 / 10, 38, 50), rw = W - lw - mw, bh = H - 4, ns = hero_slots();
    Hero *Hr = &heroes[hcur];
    pbox(0, 3, lw, bh, A(hpane == 0 ? F_YEL : F_GRY), "Helden");
    for (int i = 0; i < ns && i < bh - 2; i++) {
        int y = 4 + i; char t[60];
        rowbg(1, y, lw - 2, i == hcur);
        if (heroes[i].used) { fmt(t, sizeof t, "%2d %s Lv%d", i + 1, heroes[i].name, heroes[i].level); pt(2, y, A(heroes[i].hp > 0 ? F_DEF : F_RED), t, lw - 4); }
        else pt(2, y, A(F_DGY), "   + Held anheuern", lw - 4);
        for (int c = 0; c < 4; c++) if (layout_[c] == i) { pc(lw - 3, y, (char)('1' + c), A(F_YEL)); }
    }
    pbox(lw, 3, mw, bh, A(hpane == 1 ? F_YEL : F_GRY), "Ausruestung / Faehigkeiten");
    if (Hr->used) {
        for (int s = 0; s < EQ_COUNT + 4 && s < bh - 2; s++) {
            int y = 4 + s; char lb[48]; rowbg(lw + 1, y, mw - 2, hpane >= 1 && s == scur);
            if (s < EQ_COUNT) {
                PF(lw + 2, y, A(F_DGY), 12, "%s", EQN[s]);
                const Item *e = &Hr->eq[s];
                if (!e->cat) pt(lw + 14, y, A(F_DGY), "-", mw - 16); else { item_label(e, lb, sizeof lb); pt(lw + 14, y, A(tcl(e->tier)), lb, mw - 16); }
            } else {
                int id = Hr->skSlot[s - EQ_COUNT];
                PF(lw + 2, y, A(F_DGY), 12, "Skill %c", "qwer"[s - EQ_COUNT]);
                pt(lw + 14, y, A(id >= 0 ? F_CYN : F_DGY), id >= 0 ? SKILLS[id].name : "-", mw - 16);
            }
        }
    }
    int rx = lw + mw;
    if (hpane == 2) {
        int ph = (bh) / 2 + 2; if (ph > bh - 8) ph = bh - 8;
        pbox(rx, 3, rw, ph, A(F_YEL), "Inventar-Auswahl");
        int rows = ph - 2; scroll_fix(&ptop, pcur, rows, imax(pn, 1));
        if (!pn) pt(rx + 2, 4, A(F_DGY), "(nichts passendes im Inventar)", rw - 4);
        for (int i = 0; i < rows && ptop + i < pn; i++) {
            const Item *it = &inv[plist[ptop + i]]; char lb[48]; item_label(it, lb, sizeof lb);
            int bad = equip_problem(Hr, it) != 0; rowbg(rx + 1, 4 + i, rw - 2, ptop + i == pcur);
            pt(rx + 2, 4 + i, A(bad ? F_DGY : tcl(it->tier)), lb, rw - 4 - (bad ? 0 : 0));
        }
        scrollbar(rx + rw - 1, 4, rows, ptop, rows, pn);
        if (pn) { const Item *it = &inv[plist[pcur]]; desc_box(rx, 3 + ph, rw, bh - ph, it, equip_problem(Hr, it) ? equip_problem(Hr, it) : "Auswahl (Enter = anlegen)"); }
    } else {
        pbox(rx, 3, rw, bh, A(F_GRY), "Details");
        int y = 4, ix = rx + 2, iw = rw - 4;
        if (Hr->used) {
            if (hpane == 1 && scur < EQ_COUNT && Hr->eq[scur].cat) { desc_box(rx, 3, rw, bh, &Hr->eq[scur], EQN[scur]); }
            else if (hpane == 1 && scur >= EQ_COUNT) {
                int id = Hr->skSlot[scur - EQ_COUNT];
                if (id >= 0) { const Skill *sk = &SKILLS[id];
                    PF(ix, y++, A(F_CYN), iw, "%s", sk->name); PF(ix, y++, A(F_DEF), iw, "Mana: %d%% des Maximums", sk->mana);
                    PF(ix, y++, A(F_DEF), iw, "Abklingzeit: %d.%d s", sk->cd / 60, (sk->cd % 60) / 6); PF(ix, y++, A(F_DEF), iw, "Freigeschaltet ab Level %d", sk->unlock); y++;
                    PF(ix, y++, A(F_GRY), iw, "Enter: naechste Faehigkeit waehlen"); }
                y++; PF(ix, y++, A(F_ORN), iw, "Alle Faehigkeiten:");
                for (int i = 0; i < 6 && y < H - 3; i++) { const Skill *sk = &SKILLS[SKILL_ID(Hr->cls, i)]; PF(ix, y++, A(Hr->level >= sk->unlock ? F_DEF : F_DGY), iw, "Lv%3d  %s", sk->unlock, sk->name); }
            } else {
                PF(ix, y++, A(F_WHT), iw, "%s - %s", Hr->name, CLS[Hr->cls].name); PF(ix, y++, A(F_GRY), iw, "%s", CLS[Hr->cls].desc); y++;
                char a[24], b[24]; fnum(a, Hr->hpMax); fnum(b, Hr->manaMax);
                PF(ix, y++, A(F_DEF), iw, "Level %d    Max-Leben %s   Max-Mana %s", Hr->level, a, b);
                fnum(a, Hr->atk); fnum(b, Hr->def); PF(ix, y++, A(F_DEF), iw, "Angriff %s    Ruestung %s", a, b);
                PF(ix, y++, A(F_DEF), iw, "Krit %P%%   Angr.Tempo %d%%   Lauftempo %d", (i64)Hr->crit, Hr->as100, Hr->msx / 100);
                PF(ix, y++, A(F_DEF), iw, "Kistenplatz %d   Kills %D", Hr->cap, (i64)Hr->kills);
                PF(ix, y++, A(Hr->autoNext ? F_GRN : F_GRY), iw, "Auto-weiter (naechste Karte): %s", Hr->autoNext ? "AN" : "AUS"); y++;
                PF(ix, y++, A(F_GRY), iw, "Pfeile/Enter: Ausruestung bearbeiten");
                PF(ix, y++, A(F_GRY), iw, "a Autopilot   n Auto-weiter   f Kisten   p Raster");
                PF(ix, y++, A(F_GRY), iw, "x entlassen   u Slot leeren   t Kistenfilter");
            }
        } else { pt(ix, y++, A(F_GRY), "Freier Heldenplatz.", iw); pt(ix, y++, A(F_GRY), "Enter: neuen Helden anheuern.", iw); }
    }
    if (pick_) {
        int bw = imin(W - 8, 70), bh2 = NCLASS * 3 + 4, x = (W - bw) / 2, y = (H - bh2) / 2;
        pfill(x, y, bw, bh2, ' ', AT(F_DEF, B_PAN)); pbox(x, y, bw, bh2, AT(F_YEL, B_PAN), "Klasse waehlen");
        for (int c = 0; c < NCLASS; c++) {
            u16 a = c == pickc_ ? AT(F_WHT, B_SEL) : AT(F_DEF, B_PAN); pfill(x + 1, y + 1 + c * 3, bw - 2, 3, ' ', a);
            PF(x + 3, y + 1 + c * 3, a, bw - 6, "%s  %s", c == pickc_ ? ">" : " ", CLS[c].name);
            PF(x + 5, y + 2 + c * 3, c == pickc_ ? a : AT(F_GRY, B_PAN), bw - 8, "%s", CLS[c].desc);
        }
        pt(x + 3, y + bh2 - 2, AT(F_GRY, B_PAN), "Enter = anheuern   Esc = Abbruch", bw - 6);
    }
    draw_footer(hpane == 0 ? "Hoch/Runter Held  Enter bearbeiten  p Raster  a Autopilot  n Auto-weiter  f Kisten  x entlassen" :
                hpane == 1 ? "Hoch/Runter Slot   Enter aendern   u ablegen   Links/Esc zurueck" : "Hoch/Runter waehlen   Enter anlegen   Esc zurueck");
}

/* ---- Tab: Inventar ---- */
static void build_inv(void) { in_ = 0; for (int i = 0; i < NINV; i++) if (inv[i].cat) ilist[in_++] = i; if (icur >= in_) icur = imax(0, in_ - 1); }
static void screen_inv(void) {
    build_inv();
    int lw = W * 11 / 20, rw = W - lw, bh = H - 4, rows = bh - 2;
    char t[60]; fmt(t, sizeof t, "Inventar %d/%d", NINV - inv_free(), NINV);
    pbox(0, 3, lw, bh, A(F_YEL), t);
    scroll_fix(&itop, icur, rows, imax(in_, 1));
    for (int i = 0; i < rows && itop + i < in_; i++) {
        const Item *it = &inv[ilist[itop + i]]; char lb[48]; item_label(it, lb, sizeof lb);
        rowbg(1, 4 + i, lw - 2, itop + i == icur); pt(2, 4 + i, A(tcl(it->tier)), lb, lw - 16);
        if (it->cat != CAT_MATERIAL) { char a[24]; fnum(a, sell_value(it)); PF(lw - 14, 4 + i, A(F_YEL), 12, "%12s", a); }
    }
    if (!in_) pt(2, 4, A(F_DGY), "(leer) - Kisten einsammeln mit [g]", lw - 4);
    scrollbar(lw - 1, 4, rows, itop, rows, in_);
    int hi = cur_hero();
    if (in_) { const Item *it = &inv[ilist[icur]]; char tt[64];
        const char *pr = hi >= 0 ? equip_problem(&heroes[hi], it) : 0;
        fmt(tt, sizeof tt, "Details%s%s", hi >= 0 && slot_for(&heroes[hi], it, -1) >= 0 ? (pr ? " - " : "") : "", pr ? pr : "");
        desc_box(lw, 3, rw, bh - 9, it, tt);
    } else pbox(lw, 3, rw, bh - 9, A(F_GRY), "Details");
    mats_box(lw, 3 + bh - 9, rw);
    draw_footer("Hoch/Runter  Enter/e anlegen (Held: , .)  s verkaufen  S alle Material verk.  o sortieren  g Kisten");
    if (hi >= 0) { char a[48]; fmt(a, sizeof a, " Held: %s ", heroes[hi].name); pt(lw + rw - slen(a) - 2, 3, A(F_YEL), a, -1); }
}

/* ---- Tab: Handwerk ---- */
static const char *const CCN[9] = { "Waffe", "Sekundaerwaffe", "Helm", "Brustpanzer", "Handschuhe", "Stiefel", "Tragetasche", "Trank", "Verbessern" };
static const u8 CCC[8] = { CAT_WEAPON, CAT_OFFHAND, CAT_HELM, CAT_CHEST, CAT_GLOVES, CAT_BOOTS, CAT_BAG, CAT_POTION };
static void build_craft(void) {
    cn = 0;
    if (ccat < 8) {
        int cat = CCC[ccat];
        for (int t = 0; t < NTIER; t++) {
            if (cat == CAT_BAG || cat == CAT_OFFHAND || cat == CAT_POTION) { clist[cn] = mk(cat, t, cat == CAT_POTION ? ckind : cclass, 0); cref[cn++] = -1; }
            else for (int i = 0; i < TIERS[t].nslot; i++) { clist[cn] = mk(cat, t, cclass, i); cref[cn++] = -1; }
        }
    } else {
        for (int i = 0; i < NINV; i++) if (inv[i].cat && can_level(&inv[i])) { clist[cn] = inv[i]; cref[cn++] = (i16)i; }
        int hi = cur_hero();
        if (hi >= 0) for (int s = 0; s < EQ_COUNT; s++) if (heroes[hi].eq[s].cat && can_level(&heroes[hi].eq[s])) { clist[cn] = heroes[hi].eq[s]; cref[cn++] = (i16)(-2 - s); }
    }
    if (ccur >= cn) ccur = imax(0, cn - 1);
}
static void screen_craft(void) {
    build_craft();
    int cw = 24, mw = clampi(W * 2 / 5, 40, 64), rw = W - cw - mw, bh = H - 4, rows = bh - 2;
    pbox(0, 3, cw, bh, A(cpane == 0 ? F_YEL : F_GRY), "Kategorie");
    for (int i = 0; i < 9; i++) { rowbg(1, 4 + i, cw - 2, i == ccat); pt(2, 4 + i, A(F_DEF), CCN[i], cw - 4); }
    { int y = 4 + 10; u16 a = A(F_GRY);
      if (ccat == 0 || ccat == 1) PF(2, y, a, cw - 3, "c Klasse: %s", CLS[cclass].name);
      if (ccat == 7) PF(2, y, a, cw - 3, "c Trank: %s", POTN[ckind]);
      if (ccat == 8) { pt(2, y, a, "Wirkt auf Inventar und", cw - 3); pt(2, y + 1, a, "Ausruestung des Helden", cw - 3); } }
    pbox(cw, 3, mw, bh, A(cpane == 1 ? F_YEL : F_GRY), ccat == 8 ? "Verbessern" : "Herstellen");
    scroll_fix(&ctop, ccur, rows, imax(cn, 1));
    for (int i = 0; i < rows && ctop + i < cn; i++) {
        const Item *it = &clist[ctop + i]; Recipe r; int ok = ccat == 8 ? upgrade_recipe(it, &r) : recipe(it, &r);
        char lb[48]; item_label(it, lb, sizeof lb);
        int hi = cur_hero(), can = ok && affordable(&r), lvok = ccat == 8 || (hi >= 0 && heroes[hi].level >= req_level(it) && (it->cat != CAT_WEAPON && it->cat != CAT_OFFHAND ? 1 : 1));
        rowbg(cw + 1, 4 + i, mw - 2, ctop + i == ccur);
        pt(cw + 2, 4 + i, A(can ? tcl(it->tier) : F_DGY), lb, mw - 18);
        if (ccat != 8) PF(cw + mw - 15, 4 + i, A(F_GRY), 14, "ab Lv %d", req_level(it));
        else PF(cw + mw - 15, 4 + i, A(F_GRY), 14, "Lv %d -> %d", it->level, it->level + 1);
        (void)lvok;
    }
    scrollbar(cw + mw - 1, 4, rows, ctop, rows, cn);
    int rx = cw + mw;
    pbox(rx, 3, rw, bh, A(F_GRY), "Rezept");
    if (cn) {
        const Item *it = &clist[ccur]; Recipe r; int ok = ccat == 8 ? upgrade_recipe(it, &r) : recipe(it, &r); char lb[48]; item_label(it, lb, sizeof lb);
        int y = 4; pt(rx + 2, y++, A(tcl(it->tier)), lb, rw - 4); y++;
        if (ok) {
            char a[24]; fnum(a, r.gold);
            for (int k = 0; k < r.nm; k++) { int have = inv_mat(r.mats[k].tier, r.mats[k].kind); PF(rx + 2, y++, A(have >= r.mats[k].count ? F_GRN : F_RED), rw - 4, "%d x %s [%s]  (hast %d)", r.mats[k].count, MATN[r.mats[k].kind], TIERS[r.mats[k].tier].name, have); }
            PF(rx + 2, y++, A(gold >= r.gold ? F_GRN : F_RED), rw - 4, "%s Gold", a); y++;
            PF(rx + 2, y++, A(affordable(&r) ? F_YEL : F_DGY), rw - 4, "Enter: %s", ccat == 8 ? "verbessern" : "herstellen");
            if (ccat == 8 && it->level == 19) PF(rx + 2, y++, A(F_ORN), rw - 4, "%d%% Chance auf Sprung zu Level 21", CFG_SKIP_CHANCE);
            y++;
        }
        Item pv = *it; if (ccat == 8) item_levelup(&pv), pv.level = (u8)imin(it->level + 1, 20);
        char L[14][56]; int n = item_describe(&pv, L, 14);
        for (int i = 0; i < n && y < H - 2; i++) pt(rx + 2, y++, A(F_DEF), L[i], rw - 4);
    }
    draw_footer("Hoch/Runter  Links/Rechts Spalte  Enter herstellen/verbessern  c Klasse/Trank waehlen  , . Held");
}

/* ---- Tab: Shop ---- */
static i64 buy_price(int t, int k) { Item m = mkmat(t, k, 1); i64 p = sell_value(&m) * CFG_SHOP_FACTOR; for (int i = 0; i < t; i++) p *= 2; return p + 5; }
static void screen_shop(void) {
    int lw = W * 3 / 5, bh = H - 4;
    char a[24], t[80]; int rem = (CFG_RESTOCK_SECONDS * TPS - shopTimer) / TPS; fnum(a, gold);
    fmt(t, sizeof t, "Haendler  -  Gold %s  -  Nachschub in %d:%02d", a, rem / 60, rem % 60);
    pbox(0, 3, lw, bh, A(F_YEL), t);
    pt(2, 4, A(F_DGY), "Material                  Preis    Vorrat   Im Besitz", lw - 4);
    for (int i = 0; i < NTIER * MAT_COUNT && 5 + i < H - 2; i++) {
        int tr = i / MAT_COUNT, k = i % MAT_COUNT, unl = plevel >= TIERS[tr].shopUnlock; Item m = mkmat(tr, k, 1);
        rowbg(1, 5 + i, lw - 2, i == scurS);
        char lb[40]; fmt(lb, sizeof lb, "[%c] %s %s", TAG[tr], TIERS[tr].name, MATN[k]);
        pt(2, 5 + i, A(unl ? tcl(tr) : F_DGY), lb, 26);
        if (unl) { fnum(a, buy_price(tr, k)); PF(27, 5 + i, A(gold >= buy_price(tr, k) ? F_YEL : F_RED), 9, "%9s", a); PF(38, 5 + i, A(shopStock[tr][k] ? F_DEF : F_DGY), 6, "%6d", shopStock[tr][k]); PF(47, 5 + i, A(F_DEF), 8, "%8d", inv_mat(tr, k)); }
        else PF(27, 5 + i, A(F_DGY), 30, "ab Spieler-Level %d", TIERS[tr].shopUnlock);
        (void)m;
    }
    int rx = lw, rw = W - lw;
    pbox(rx, 3, rw, bh, A(F_GRY), "Verkauf / Hinweise");
    int tr = scurS / MAT_COUNT, k = scurS % MAT_COUNT, y = 4; Item m = mkmat(tr, k, 1); fnum(a, sell_value(&m));
    PF(rx + 2, y++, A(tcl(tr)), rw - 4, "%s %s", TIERS[tr].name, MATN[k]);
    PF(rx + 2, y++, A(F_DEF), rw - 4, "Verkaufswert: %s Gold je Stueck", a); y++;
    pt(rx + 2, y++, A(F_GRY), "Enter  1 kaufen", rw - 4); pt(rx + 2, y++, A(F_GRY), "b      10 kaufen", rw - 4);
    pt(rx + 2, y++, A(F_GRY), "v      1 verkaufen", rw - 4); pt(rx + 2, y++, A(F_GRY), "V      alle dieses Materials verkaufen", rw - 4); y++;
    pt(rx + 2, y++, A(F_GRY), "Der Haendler verkauft nur Material.", rw - 4);
    pt(rx + 2, y++, A(F_GRY), "Ausruestung gibt es nur aus Kisten", rw - 4);
    pt(rx + 2, y++, A(F_GRY), "oder aus dem Handwerk.", rw - 4);
    draw_footer("Hoch/Runter  Enter kaufen  b 10x kaufen  v verkaufen  V alle verkaufen");
}

/* ---- Tab: Karten ---- */
static int grp_first(int g) { return g < 10 ? g * 5 : 50 + (g - 10); }
static int grp_count(int g) { return g < 10 ? 5 : 1; }
static int grp_cleared(int g) { int c = 0; for (int i = 0; i < grp_count(g); i++) c += cleared[grp_first(g) + i]; return c; }
static void screen_maps(void) {
    int lw = 30, mw = clampi(W / 3, 34, 50), rw = W - lw - mw, bh = H - 4;
    pbox(0, 3, lw, bh, A(mpane == 0 ? F_YEL : F_GRY), "Kapitel");
    for (int g = 0; g < 20 && g < bh - 2; g++) {
        char t[48]; int f = grp_first(g), un = stage_unlocked(f);
        if (g < 10) fmt(t, sizeof t, "%2d %s", g + 1, CHAPN[g]); else fmt(t, sizeof t, "%s", g < 15 ? TEMPN[g - 10] : RUINN[g - 15]);
        rowbg(1, 4 + g, lw - 2, g == mgrp); pt(2, 4 + g, A(un ? F_DEF : F_DGY), t, lw - 10);
        PF(lw - 7, 4 + g, A(grp_cleared(g) == grp_count(g) ? F_GRN : F_GRY), 6, "%d/%d", grp_cleared(g), grp_count(g));
    }
    pbox(lw, 3, mw, bh, A(mpane == 1 ? F_YEL : F_GRY), "Karten");
    int n = grp_count(mgrp), f = grp_first(mgrp);
    for (int i = 0; i < n; i++) {
        char nm[48]; const Stage *S = &STG[f + i]; stage_name(f + i, nm, sizeof nm); int un = stage_unlocked(f + i);
        rowbg(lw + 1, 4 + i, mw - 2, mpane == 1 && i == mcur);
        pt(lw + 2, 4 + i, A(un ? (cleared[f + i] ? F_GRN : F_DEF) : F_DGY), nm, mw - 12);
        PF(lw + mw - 9, 4 + i, A(F_GRY), 8, "Lv %d", S->level);
    }
    int rx = lw + mw, y = 4; const Stage *S = &STG[f + clampi(mcur, 0, n - 1)]; char nm[48]; stage_name(f + clampi(mcur, 0, n - 1), nm, sizeof nm);
    pbox(rx, 3, rw, bh, A(F_GRY), "Details");
    PF(rx + 2, y++, A(F_WHT), rw - 4, "%s", nm);
    PF(rx + 2, y++, A(F_DEF), rw - 4, "Art: %s", S->kind == SK_STORY ? "Geschichte" : (S->kind == SK_TEMPLE ? "Tempel (zaehe Gegner)" : "Ruinen (starke Gegner)"));
    PF(rx + 2, y++, A(F_DEF), rw - 4, "Monster-Level: %d    Helden: %d", S->level, S->party);
    PF(rx + 2, y++, A(F_DEF), rw - 4, "Gegner-Leben %d%%  Angriff %d%%", S->hp100, S->atk100);
    int un = stage_unlocked(f + clampi(mcur, 0, n - 1));
    PF(rx + 2, y++, A(un ? F_GRN : F_RED), rw - 4, "%s%s", un ? "freigeschaltet" : "gesperrt", cleared[f + clampi(mcur, 0, n - 1)] ? ", geschafft" : ""); y++;
    mhA = heroes[mhA].used ? mhA : cur_hero();
    PF(rx + 2, y++, A(F_ORN), rw - 4, "Held A [a]: %s", mhA >= 0 ? heroes[mhA].name : "-");
    PF(rx + 2, y++, A(S->party > 1 ? F_ORN : F_DGY), rw - 4, "Held B [b]: %s", mhB >= 0 && heroes[mhB].used ? heroes[mhB].name : (S->party > 1 ? "-" : "(nur 1 Held)")); y++;
    pt(rx + 2, y++, A(F_GRY), "Enter: Karte starten", rw - 4);
    pt(rx + 2, y++, A(F_GRY), "(Tempel/Ruinen gibt es nach Kapiteln)", rw - 4);
    draw_footer("Hoch/Runter  Rechts/Enter Karte  Links zurueck  a Held A  b Held B  Enter starten");
}

/* ---- Tab: Einstellungen ---- */
static void screen_set(void) {
    int bh = H - 4, w = imin(W, 96);
    pbox(0, 3, w, bh, A(F_YEL), "Einstellungen");
    char t[100];
    for (int i = 0; i < 9; i++) {
        switch (i) {
        case 0: fmt(t, sizeof t, "Farben              : %s", use_color ? "256 Farben" : "monochrom"); break;
        case 1: fmt(t, sizeof t, "Schadenszahlen      : %s", opt_float ? "an" : "aus"); break;
        case 2: fmt(t, sizeof t, "Spielgeschwindigkeit: %d%%", gspeed); break;
        case 3: fmt(t, sizeof t, "Bildrate            : %d / s", fps_); break;
        case 4: fmt(t, sizeof t, "Spielstand speichern: %s", SV_NAME[sv_interval]); break;
        case 5: fmt(t, sizeof t, "Jetzt speichern"); break;
        case 6: fmt(t, sizeof t, "Terminal neu erkennen und neu zeichnen"); break;
        case 7: fmt(t, sizeof t, "Neues Spiel beginnen"); break;
        default: fmt(t, sizeof t, "Spiel beenden");
        }
        rowbg(1, 5 + i * 2, w - 2, i == setcur); pt(3, 5 + i * 2, A(i == 4 && sv_interval ? F_YEL : F_DEF), t, w - 6);
    }
    int y = 24;
    PF(3, y++, A(F_GRY), w - 6, "Terminal: %d x %d (Minimum %d x %d, Maximum %d x %d)   Zeichenflaeche %d x %d", tc_, tr_, MIN_COLS, MIN_ROWS, MAX_COLS, MAX_ROWS, W, H);
    if (sv_ok) PF(3, y++, A(F_GRY), w - 6, "Savegame-Ring: %s, %d Sektoren a 4 KB ab %d KB, naechster Slot %d", SV_BACKEND, (int)sv_n, (int)(sv_r0 / 1024), (int)sv_next);
    else PF(3, y++, A(F_RED), w - 6, "Savegame-Ring: kein Platz hinter dem Programm - Speichern nicht moeglich");
    if (sv_saves || sv_lasttype >= 0) {
        int ago = sv_saves ? (int)((hal_ms() - sv_lastms) / 1000u) : -1;
        if (ago >= 0) PF(3, y++, A(F_GRY), w - 6, "Letztes Savegame: Nr. %D (%s) in Slot %d, vor %d:%02d min, in dieser Sitzung %d x", (i64)sv_seq, sv_lasttype ? "Spielstand" : "Leer", (int)sv_lastpos, ago / 60, ago % 60, sv_saves);
        else PF(3, y++, A(F_GRY), w - 6, "Beim Start gefunden: Savegame Nr. %D (%s) in Slot %d", (i64)sv_seq, sv_lasttype ? "Spielstand" : "Leer", (int)sv_lastpos);
    } else pt(3, y++, A(F_GRY), "Noch kein Savegame vorhanden.", w - 6);
    y++;
    pt(3, y++, A(F_GRY), "Speichern deaktiviert = es wird NIE in den Flash geschrieben (schont den Flash).", w - 6);
    pt(3, y++, A(F_GRY), "Beim Abschalten auf 'deaktiviert' wird ein Leer-Savegame geschrieben: der naechste", w - 6);
    pt(3, y++, A(F_GRY), "Start laedt dann nichts und beginnt frisch, auch mit deaktiviertem Speichern.", w - 6);
    draw_footer("Hoch/Runter  Links/Rechts aendern  Enter ausfuehren / Intervall weiterschalten");
}

/* ---- Hilfe / Banner / Dialoge ---- */
static void draw_help(void) {
    static const char *const L[] = {
        "PANOPTYCUS - Tastenbelegung", "",
        "Ansichten      Tab / Shift-Tab wechseln    0 Vollbild   9 Raster   m Menue   1-6 Menue-Tabs (im Menue)",
        "Vollbild       q w e r Faehigkeiten   1 2 3 Traenke   Pfeiltasten laufen (Handsteuerung)   Space Ziel waehlen",
        "               a Autopilot   n Auto-weiter (naechste Karte)   f Kisten dieses Helden   g alle Kisten   t Kistenfilter",
        "               , . voriger/naechster Held   y x c v b Held 1-5   k Todes-Wartezeit ueberspringen",
        "Raster         1-4 Held im Vollbild oeffnen", "",
        "Menue          Pfeile + Enter, Esc = zurueck, Hinweise stehen in der letzten Zeile", "",
        "Das Spiel ist ein Idle-RPG: Helden laufen im Autopilot durch die Karten, besiegen Monster,",
        "sammeln Kisten, finden Ausruestung und werden staerker. Boss besiegen = Karte geschafft.",
        "Kisten oeffnen (g), Ausruestung anlegen (Menue > Helden/Inventar), Handwerk, Shop, neue Helden",
        "anheuern - alles geschieht ueber die Menues. Schliessen mit Q (Grossbuchstabe) oder Strg-C.", "",
        "                                  [ beliebige Taste = zurueck ]", 0
    };
    pclear(AT(F_DEF, B_PAN));
    int n = 0; while (L[n]) n++;
    int y0 = imax(1, (H - n) / 2);
    for (int i = 0; i < n; i++) pt(imax(2, (W - 110) / 2), y0 + i, AT(i == 0 ? F_YEL : F_DEF, B_PAN), L[i], W - 2);
}
static void draw_small(void) {
    pclear(AT(F_WHT, B_DRD));
    char l1[60], l2[60];
    fmt(l1, sizeof l1, "Mindestens %d x %d (Spalten x Zeilen)", MIN_COLS, MIN_ROWS);
    fmt(l2, sizeof l2, "Aktuell: %d x %d", tc_, tr_);
    const char *L[5] = { "TERMINAL ZU KLEIN", l1, l2, "Fenster vergroessern oder Schrift verkleinern.", "(Das Spiel laeuft im Hintergrund weiter.)" };
    int y0 = (H - 5) / 2;
    for (int i = 0; i < 5; i++) { int n = slen(L[i]); pt(imax(0, (W - n) / 2), y0 + i, AT(i == 0 ? F_YEL : F_WHT, B_DRD), L[i], W); }
}
static void draw_confirm(void) {
    const char *msg = confirm_ == 1 ? "Held wirklich entlassen?" : (confirm_ == 2 ? "Neues Spiel beginnen? Alles geht verloren." : "Spiel wirklich beenden?");
    int w = imax(slen(msg), 24) + 8, x = (W - w) / 2, y = H / 2 - 2;
    pfill(x, y, w, 5, ' ', AT(F_WHT, B_DRD)); pbox(x, y, w, 5, AT(F_WHT, B_DRD), "Bestaetigen");
    pt(x + 4, y + 2, AT(F_WHT, B_DRD), msg, w - 6); pt(x + 4, y + 3, AT(F_YEL, B_DRD), "[j] ja    [n] nein", w - 6);
}

static void draw_all(void) {
    pclear(0);
    draw_header();
    switch (scr) {
    case SC_HERO: screen_hero(); break;
    case SC_GRID: screen_grid(); break;
    case SC_HEROES: screen_heroes(); break;
    case SC_INV: screen_inv(); break;
    case SC_CRAFT: screen_craft(); break;
    case SC_SHOP: screen_shop(); break;
    case SC_MAPS: screen_maps(); break;
    default: screen_set();
    }
    if (confirm_) draw_confirm();
    if (help_) draw_help();
}

/* ====================================================================== */
/* Eingabe                                                                 */
/* ====================================================================== */
static void layout_add(int h) { for (int c = 0; c < 4; c++) if (layout_[c] == h) return; for (int c = 0; c < 4; c++) if (layout_[c] < 0) { layout_[c] = h; return; } }
static void layout_del(int h) { for (int c = 0; c < 4; c++) if (layout_[c] == h) layout_[c] = -1; }
static void do_new_game(void) {
    new_game(); scr = SC_HERO; ah_ = 0; hcur = 0; hpane = 0; for (int c = 0; c < 4; c++) layout_[c] = c ? -1 : 0;
    mhA = 0; mhB = -1; icur = itop = ccur = ctop = 0; dirty = 1;
    if (sv_interval) { sv_acc = 0; if (!sv_write(1)) TOAST(F_RED, "Speichern fehlgeschlagen"); }
}
static void collect_all(void) {
    int tot = 0, its = 0;
    for (int h = 0; h < NHERO; h++) if (heroes[h].used) { int it = 0; tot += collect_chests(h, &it); its += it; }
    if (tot) TOAST(F_GRN, "%d Kisten geoeffnet (%d Ausruestungsteile)", tot, its); else TOAST(F_GRY, "Keine Kisten zum Einsammeln (oder Inventar voll)");
}
static void chest_filter(Hero *H) {
    int lo = 0; while (lo < NTIER && !(H->chestMask & (1 << lo))) lo++;
    lo = (lo + 1) % NTIER; H->chestMask = ((1 << NTIER) - 1) & ~((1 << lo) - 1);
    TOAST(F_YEL, "%s sammelt Kisten ab Stufe %s", H->name, TIERS[lo].name);
}
static void dismiss(int h) {
    Hero *H = &heroes[h];
    if (hero_count() <= 1) { TOAST(F_RED, "Der letzte Held kann nicht entlassen werden"); return; }
    for (int s = 0; s < EQ_COUNT; s++) if (H->eq[s].cat && !hero_unequip(h, s)) { TOAST(F_RED, "Inventar voll - erst Platz schaffen"); return; }
    leave_instance(h); hero_clear(h); layout_del(h);
    if (ah_ == h) ah_ = first_hero();
    if (mhA == h) mhA = first_hero();
    if (mhB == h) mhB = -1;
    TOAST(F_YEL, "Held entlassen");
}
static void sel_hero(int h) { if (h >= 0 && h < NHERO && heroes[h].used) { ah_ = h; scr = SC_HERO; } }
static void cycle_skill(Hero *H, int s) {
    int cur = H->skSlot[s], start = cur >= 0 ? cur % 6 : -1;
    for (int i = 1; i <= 6; i++) {
        int id = SKILL_ID(H->cls, (start + i + 6) % 6), used = 0;
        for (int k = 0; k < 4; k++) if (H->skSlot[k] == id) used = 1;
        if (!used && skill_ok(H, id)) { H->skSlot[s] = id; return; }
    }
}
static void move_cur(int k, int *c, int n, int page) {
    if (k == K_UP) (*c)--; else if (k == K_DOWN) (*c)++; else if (k == K_PGUP) *c -= page; else if (k == K_PGDN) *c += page;
    else if (k == K_HOME) *c = 0; else if (k == K_END) *c = n - 1;
    *c = clampi(*c, 0, imax(0, n - 1));
}

static void hero_keys(int k) {
    int hi = cur_hero(); if (hi < 0) return;
    Hero *H = &heroes[hi];
    switch (k) {
    case 'q': use_skill(hi, 0); break; case 'w': use_skill(hi, 1); break; case 'e': use_skill(hi, 2); break; case 'r': use_skill(hi, 3); break;
    case '1': case '2': case '3': use_potion(hi, k - '1'); break;
    case 'a': H->autop = !H->autop; H->manual = 0; TOAST(F_YEL, "Autopilot %s", H->autop ? "an" : "aus"); break;
    case 'n': H->autoNext = !H->autoNext; TOAST(F_YEL, "Auto-weiter %s (%s)", H->autoNext ? "an" : "aus", H->autoNext ? "naechste Karte startet automatisch" : "Held bleibt auf der Karte"); break;
    case 'f': { int it = 0, n = collect_chests(hi, &it); TOAST(n ? F_GRN : F_GRY, "%s: %d Kisten geoeffnet (%d Ausruestung)", H->name, n, it); break; }
    case 't': chest_filter(H); break;
    case '.': ah_ = next_hero(hi, 1); break; case ',': ah_ = next_hero(hi, -1); break;
    case 'k': if (H->inst >= 0 && insts[H->inst].state == RUN_LOST) insts[H->inst].timer = 1; break;
    case ' ': if (H->focus >= 0) H->focus = -1; else if (H->inst >= 0) { int d; H->focus = nearest_mon(&insts[H->inst], H->x, H->y, 30000, &d); } break;
    case K_UP: H->mvx = 0; H->mvy = -1; H->manual = 12; H->focus = -1; break;
    case K_DOWN: H->mvx = 0; H->mvy = 1; H->manual = 12; H->focus = -1; break;
    case K_LEFT: H->mvx = -1; H->mvy = 0; H->manual = 12; H->focus = -1; break;
    case K_RIGHT: H->mvx = 1; H->mvy = 0; H->manual = 12; H->focus = -1; break;
    case K_ESC: scr = SC_GRID; break;
    }
}
static void grid_keys(int k) {
    if (k >= '1' && k <= '4') sel_hero(layout_[k - '1']);
    else if (k == K_ESC) scr = SC_HERO;
    else if (k == '.') ah_ = next_hero(cur_hero(), 1);
    else if (k == ',') ah_ = next_hero(cur_hero(), -1);
}
static void heroes_keys(int k) {
    int ns = hero_slots();
    if (pick_) {
        if (k == K_UP) pickc_ = (pickc_ + NCLASS - 1) % NCLASS; else if (k == K_DOWN) pickc_ = (pickc_ + 1) % NCLASS;
        else if (k == K_ENTER) {
            int h = hero_create(pickc_);
            if (h >= 0) { start_stage(h, 0, -1); layout_add(h); hcur = h; TOAST(F_GRN, "%s angeheuert", heroes[h].name); LOG(F_GRN, "%s hat sich dir angeschlossen.", heroes[h].name); }
            else TOAST(F_RED, "Kein freier Heldenplatz");
            pick_ = 0;
        } else if (k == K_ESC) pick_ = 0;
        return;
    }
    Hero *H = &heroes[hcur];
    if (hpane == 2) {
        if (k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDN) move_cur(k, &pcur, pn, 10);
        else if (k == K_ENTER && pn) {
            const char *pr = equip_problem(H, &inv[plist[pcur]]);
            if (pr) TOAST(F_RED, "Nicht moeglich: %s", pr); else { hero_equip(hcur, plist[pcur], scur); TOAST(F_GRN, "Angelegt"); hpane = 1; }
        } else if (k == K_ESC || k == K_LEFT) hpane = 1;
        return;
    }
    if (hpane == 1) {
        if (k == K_UP || k == K_DOWN) move_cur(k, &scur, EQ_COUNT + 4, 1);
        else if (k == K_ENTER) {
            if (scur < EQ_COUNT) { build_picker(scur); pcur = ptop = 0; hpane = 2; }
            else { cycle_skill(H, scur - EQ_COUNT); }
        } else if (k == 'u' && scur < EQ_COUNT) { if (hero_unequip(hcur, scur)) TOAST(F_YEL, "Ins Inventar gelegt"); else TOAST(F_RED, "Slot leer oder Inventar voll"); }
        else if (k == K_ESC || k == K_LEFT) hpane = 0;
        else if (k == 'a') { H->autop = !H->autop; }
        return;
    }
    if (k == K_UP || k == K_DOWN) { move_cur(k, &hcur, ns, 1); if (heroes[hcur].used) ah_ = hcur; }
    else if (k == K_ENTER || k == K_RIGHT) { if (H->used) { hpane = 1; scur = 0; } else { pick_ = 1; pickc_ = 0; } }
    else if (!H->used) return;
    else if (k == 'p') { int in = 0; for (int c = 0; c < 4; c++) if (layout_[c] == hcur) in = 1;
        if (in) { layout_del(hcur); TOAST(F_YEL, "Aus dem Raster genommen"); } else { layout_add(hcur); int ok = 0; for (int c = 0; c < 4; c++) if (layout_[c] == hcur) ok = 1; if (ok) TOAST(F_GRN, "Im Raster platziert"); else TOAST(F_RED, "Raster voll - erst einen Platz freigeben"); } }
    else if (k == 'a') { H->autop = !H->autop; TOAST(F_YEL, "Autopilot %s", H->autop ? "an" : "aus"); }
    else if (k == 'n') { H->autoNext = !H->autoNext; TOAST(F_YEL, "Auto-weiter %s", H->autoNext ? "an" : "aus"); }
    else if (k == 'f') { int it = 0, n = collect_chests(hcur, &it); TOAST(n ? F_GRN : F_GRY, "%d Kisten geoeffnet (%d Ausruestung)", n, it); }
    else if (k == 't') chest_filter(H);
    else if (k == 'x') confirm_ = 1;
}
static void inv_keys(int k) {
    build_inv();
    if (k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDN || k == K_HOME || k == K_END) move_cur(k, &icur, in_, 12);
    else if (k == '.') ah_ = next_hero(cur_hero(), 1); else if (k == ',') ah_ = next_hero(cur_hero(), -1);
    else if (k == 'o') { inv_sort(); TOAST(F_YEL, "Sortiert"); }
    else if (!in_) return;
    else if (k == K_ENTER || k == 'e') {
        int hi = cur_hero(), ix = ilist[icur]; if (hi < 0) return;
        const Item *it = &inv[ix]; const char *pr = slot_for(&heroes[hi], it, -1) < 0 ? "nicht ausruestbar" : equip_problem(&heroes[hi], it);
        if (pr) TOAST(F_RED, "Nicht moeglich: %s", pr); else { hero_equip(hi, ix, -1); TOAST(F_GRN, "%s ausgeruestet", heroes[hi].name); }
    } else if (k == 's' || k == 'S') {
        Item *it = &inv[ilist[icur]];
        if (it->cat == CAT_MATERIAL) {
            Item one = *it; one.count = 1; i64 v = sell_value(&one); int n = k == 'S' ? it->count : 1;
            gold += v * n; inv_take(it->tier, it->kind, n);
        } else if (k == 's') { gold += sell_value(it); zero(it, sizeof *it); }
        build_inv();
    }
}
static void craft_keys(int k) {
    build_craft();
    if (k == K_LEFT || k == K_ESC) { if (cpane == 1) cpane = 0; else if (k == K_ESC) scr = SC_HERO; return; }
    if (k == K_RIGHT) { cpane = 1; return; }
    if (k == 'c') { if (ccat <= 1) cclass = (cclass + 1) % NCLASS; else if (ccat == 7) ckind = (ckind + 1) % POT_COUNT; ccur = 0; return; }
    if (k == '.') { ah_ = next_hero(cur_hero(), 1); return; } if (k == ',') { ah_ = next_hero(cur_hero(), -1); return; }
    if (cpane == 0) {
        if (k == K_UP || k == K_DOWN) { move_cur(k, &ccat, 9, 1); ccur = ctop = 0; if (ccat <= 1) cclass = heroes[cur_hero() < 0 ? 0 : cur_hero()].cls; }
        else if (k == K_ENTER) cpane = 1;
        return;
    }
    if (k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDN) { move_cur(k, &ccur, cn, 10); return; }
    if (k != K_ENTER || !cn) return;
    Item it = clist[ccur]; Recipe r;
    if (ccat < 8) {
        if (!recipe(&it, &r)) return;
        if (!affordable(&r)) { TOAST(F_RED, "Nicht genug Material oder Gold"); return; }
        if (inv_free() < 1) { TOAST(F_RED, "Inventar voll"); return; }
        pay(&r); inv_add(&it); char lb[48]; item_label(&it, lb, sizeof lb); TOAST(F_GRN, "Hergestellt: %s", lb);
    } else {
        if (!upgrade_recipe(&it, &r)) return;
        if (!affordable(&r)) { TOAST(F_RED, "Nicht genug Material oder Gold"); return; }
        pay(&r);
        Item *tg = cref[ccur] >= 0 ? &inv[cref[ccur]] : &heroes[cur_hero()].eq[-2 - cref[ccur]];
        int nl = item_levelup(tg); if (cref[ccur] < 0) hero_recalc(cur_hero());
        TOAST(nl > it.level + 1 ? F_ORN : F_GRN, nl > it.level + 1 ? "SPRUNG! Item-Level %d" : "Verbessert auf Level %d", nl);
    }
}
static void shop_buy(int n) {
    int tr = scurS / MAT_COUNT, kd = scurS % MAT_COUNT, got = 0;
    if (plevel < TIERS[tr].shopUnlock) { TOAST(F_RED, "Erst ab Spieler-Level %d", TIERS[tr].shopUnlock); return; }
    for (int i = 0; i < n; i++) {
        i64 p = buy_price(tr, kd); Item m = mkmat(tr, kd, 1);
        if (!shopStock[tr][kd] || gold < p || !inv_add(&m)) break;
        gold -= p; shopStock[tr][kd]--; got++;
    }
    if (got) TOAST(F_GRN, "%d x %s gekauft", got, MATN[kd]); else TOAST(F_RED, "Kauf nicht moeglich (Gold, Vorrat oder Platz)");
}
static void shop_keys(int k) {
    if (k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDN || k == K_HOME || k == K_END) move_cur(k, &scurS, NTIER * MAT_COUNT, 6);
    else if (k == K_ENTER) shop_buy(1);
    else if (k == 'b') shop_buy(10);
    else if (k == 'v' || k == 'V') {
        int tr = scurS / MAT_COUNT, kd = scurS % MAT_COUNT, have = inv_mat(tr, kd), n = k == 'V' ? have : imin(1, have);
        Item one = mkmat(tr, kd, 1);
        if (n > 0) { gold += sell_value(&one) * n; inv_take(tr, kd, n); TOAST(F_YEL, "%d x %s verkauft", n, MATN[kd]); } else TOAST(F_RED, "Nichts zu verkaufen");
    }
}
static void maps_keys(int k) {
    int n = grp_count(mgrp), f = grp_first(mgrp);
    if (mpane == 0) {
        if (k == K_UP || k == K_DOWN || k == K_PGUP || k == K_PGDN) { move_cur(k, &mgrp, 20, 5); mcur = 0; }
        else if (k == K_RIGHT || k == K_ENTER) { mpane = 1; mcur = 0; }
        else if (k == K_ESC) scr = SC_HERO;
    } else {
        if (k == K_UP || k == K_DOWN) move_cur(k, &mcur, n, 1);
        else if (k == K_LEFT || k == K_ESC) mpane = 0;
        else if (k == K_ENTER) {
            int st = f + mcur;
            if (mhA < 0 || !heroes[mhA].used) mhA = cur_hero();
            if (!stage_unlocked(st)) TOAST(F_RED, "Karte noch gesperrt");
            else if (mhA >= 0) {
                int hb = STG[st].party > 1 && mhB >= 0 && heroes[mhB].used && mhB != mhA ? mhB : -1;
                if (start_stage(mhA, st, hb)) { ah_ = mhA; scr = SC_HERO; char nm[48]; stage_name(st, nm, sizeof nm); TOAST(F_GRN, "Karte gestartet: %s", nm); }
                else TOAST(F_RED, "Start nicht moeglich");
            }
        }
    }
    if (k == 'a') mhA = next_hero(mhA < 0 ? 0 : mhA, 1);
    if (k == 'b') { int q = mhB; do { q++; if (q >= NHERO) q = -1; } while (q >= 0 && (!heroes[q].used || q == mhA)); mhB = q; }
}
static void set_keys(int k) {
    if (k == K_UP || k == K_DOWN) { move_cur(k, &setcur, 9, 1); return; }
    int act = k == K_ENTER || k == K_RIGHT || k == K_LEFT, dir = k == K_LEFT ? -1 : 1;
    if (!act) return;
    switch (setcur) {
    case 0: use_color = !use_color; t_changed = 1; break;
    case 1: opt_float = !opt_float; break;
    case 2: { int i = 0; for (int j = 0; j < 5; j++) if (SPEEDS[j] == gspeed) i = j; i = clampi(i + dir, 0, 4); gspeed = SPEEDS[i]; break; }
    case 3: { int i = 0; for (int j = 0; j < 5; j++) if (FPSV[j] == fps_) i = j; i = clampi(i + dir, 0, 4); fps_ = FPSV[i]; break; }
    case 4: apply_interval((sv_interval + dir + SV_N) % SV_N); break;
    case 5: if (k == K_ENTER) {
            if (!sv_interval) TOAST(F_RED, "Speichern ist deaktiviert - erst ein Intervall waehlen");
            else if (sv_write(1)) { sv_acc = 0; TOAST(F_GRN, "Gespeichert (Nr. %D)", (i64)sv_seq); }
            else TOAST(F_RED, "Speichern fehlgeschlagen");
        } break;
    case 6: t_changed = 1; term_query(); break;
    case 7: if (k == K_ENTER) confirm_ = 2; break;
    case 8: if (k == K_ENTER) confirm_ = 3; break;
    }
}
static void handle_key(int k) {
    if (help_) { help_ = 0; return; }
    if (confirm_) {
        int c = confirm_; confirm_ = 0;
        if (k == 'j' || k == 'y' || k == 'z' || k == 'J' || k == 'Y') {
            if (c == 1) dismiss(hcur); else if (c == 2) do_new_game();
            else {
#ifdef TARGET_RP2350
                do_new_game();
#else
                quit_ = 1;
#endif
            }
        }
        return;
    }
    if (pick_ || hpane == 2) { if (scr == SC_HEROES) { heroes_keys(k); return; } }
    if (k == '?' ) { help_ = 1; return; }
    if (k == K_TAB) { scr = (scr + 1) % SC_N; pick_ = 0; return; }
    if (k == K_BTAB) { scr = (scr + SC_N - 1) % SC_N; pick_ = 0; return; }
    if (k == 'Q') { confirm_ = 3; return; }
    if (k == 'g') { collect_all(); return; }
    if (k == 'm') { scr = scr < SC_HEROES ? last_menu : SC_HERO; return; }
    if (k == '9') { scr = SC_GRID; return; }
    if (k == '0') { scr = SC_HERO; return; }
    if (scr >= SC_HEROES) {
        if (k >= '1' && k <= '6') { scr = SC_HEROES + (k - '1'); pick_ = 0; last_menu = scr; return; }
        last_menu = scr;
    } else {
        int hk = (k == 'y' || k == 'z') ? 0 : (k == 'x') ? 1 : (k == 'c') ? 2 : (k == 'v') ? 3 : (k == 'b') ? 4 : -1;
        if (hk >= 0) { int n = 0; for (int i = 0; i < NHERO; i++) if (heroes[i].used) { if (n == hk) { sel_hero(i); return; } n++; } return; }
    }
    switch (scr) {
    case SC_HERO: hero_keys(k); break;
    case SC_GRID: grid_keys(k); break;
    case SC_HEROES: heroes_keys(k); if (k == K_ESC && hpane == 0 && !pick_) scr = SC_HERO; break;
    case SC_INV: inv_keys(k); if (k == K_ESC) scr = SC_HERO; break;
    case SC_CRAFT: craft_keys(k); break;
    case SC_SHOP: shop_keys(k); if (k == K_ESC) scr = SC_HERO; break;
    case SC_MAPS: maps_keys(k); break;
    case SC_SET: set_keys(k); if (k == K_ESC) scr = SC_HERO; break;
    }
}

/* ====================================================================== */
/* Hauptschleife                                                           */
/* ====================================================================== */
typedef char assert_min_fits_[(MAX_COLS >= MIN_COLS && MAX_ROWS >= MIN_ROWS) ? 1 : -1];

static void apply_size(void) {
    if (t_known) { W = imin(tc_, MAX_COLS); H = imin(tr_, MAX_ROWS); } else { W = imin(DEF_COLS, MAX_COLS); H = imin(DEF_ROWS, MAX_ROWS); }
}
int main(void) {
    hal_init();
    stages_init(); bounds_init();
    term_init(); term_query();
    sv_boot();
    u32 last = hal_ms(), nextq = last + 1500, nextf = last;
    int acc = 0, full = 1;
    apply_size();
    while (!quit_ && !hal_quit) {
        u32 now = hal_ms();
        int k;
        while ((k = key_poll(now)) != 0) {
            if (k == K_QUIT) { quit_ = 1; break; }
            handle_key(k); nextf = now;
        }
        if (hal_winch) { hal_winch = 0; term_query(); }
        if ((int)(now - nextq) >= 0) { term_query(); nextq = now + (t_known ? 1000u : 2500u); }
        if (t_changed) { t_changed = 0; apply_size(); full = 1; nextf = now; }
        int dt = (int)(now - last); last = now; sv_tick(dt); if (dt > 400) dt = 400; if (dt < 0) dt = 0;
        acc += dt * gspeed / 100;
        watch_mask = 0;
        if (scr == SC_HERO) { int h = cur_hero(); if (h >= 0 && heroes[h].inst >= 0) watch_mask |= 1u << heroes[h].inst; }
        else if (scr == SC_GRID) for (int c = 0; c < 4; c++) if (layout_[c] >= 0 && heroes[layout_[c]].inst >= 0) watch_mask |= 1u << heroes[layout_[c]].inst;
        for (int n = 0; acc >= TICK_MS; n++) { acc -= TICK_MS; if (n < 6) sim_tick(); }
        if ((int)(now - nextf) >= 0) {
            nextf = now + 1000u / (u32)fps_;
            if (toastT > 0) toastT--;
            if (W < MIN_COLS || H < MIN_ROWS) draw_small(); else draw_all();
            present(full); full = 0;
        }
        u32 t2 = hal_ms(); int w = (int)(nextf - t2);
        hal_wait(clampi(w, 1, 10));
    }
#ifndef TARGET_RP2350
    if (sv_interval) sv_write(1);                           /* beim Beenden (nur Linux) noch einmal sichern */
#endif
    term_done(); hal_done();
    return 0;
}
