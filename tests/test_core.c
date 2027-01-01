/* Host tests for the HomeTidy core. Build and run with `make test`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "icon.h"
#include "layout.h"
#include "smdh.h"
#include "sortkey.h"
#include "store.h"
#include "ntp.h"
#include "plan.h"
#include "tz.h"
#include "tz_golden.h"

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

enum { L_TITLES = 0x8, L_POS = 0xD9A, L_FOLDER_IDX = 0x106A, L_FOLDER_POS = 0x11DC, L_FOLDER_NAMES = 0x1560 };
enum { S_TITLES = 0x8, S_POS = 0xCB0, S_FOLDER_IDX = 0xF80 };

static void put64(uint8_t *p, uint64_t v) { for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i)); }

static void blank(uint8_t *lau, uint8_t *sav)
{
    memset(lau, 0, LAUNCHER_SIZE);
    memset(sav, 0, SAVEDATA_SIZE);
    memset(lau + L_TITLES, 0xFF, 8 * LAYOUT_SLOTS);
    memset(lau + L_POS, 0xFF, 2 * LAYOUT_SLOTS);
    memset(lau + L_FOLDER_IDX, 0xFF, LAYOUT_SLOTS);
    memset(lau + L_FOLDER_POS, 0xFF, 2 * LAYOUT_FOLDERS);
    memset(sav + S_TITLES, 0xFF, 8 * LAYOUT_SLOTS);
    memset(sav + S_POS, 0xFF, 2 * LAYOUT_SLOTS);
    memset(sav + S_FOLDER_IDX, 0xFF, LAYOUT_SLOTS);
    lau[2] = 120; /* cell of the game card: out of the way unless a test moves it */
}

static void set_title(uint8_t *sav, int slot, uint64_t tid, int pos, int folder)
{
    put64(sav + S_TITLES + 8 * slot, tid);
    wr16(sav + S_POS + 2 * slot, (int16_t)pos);
    sav[S_FOLDER_IDX + slot] = (uint8_t)folder;
}

static void set_ltitle(uint8_t *lau, int slot, uint64_t tid, int pos)
{
    put64(lau + L_TITLES + 8 * slot, tid);
    wr16(lau + L_POS + 2 * slot, (int16_t)pos);
}

static void set_folder(uint8_t *lau, int idx, const char *name, int pos)
{
    wr16(lau + L_FOLDER_POS + 2 * idx, (int16_t)pos);
    for (int i = 0; name[i]; i++) lau[L_FOLDER_NAMES + FOLDER_NAME_BYTES * idx + 2 * i] = (uint8_t)name[i];
}

static int pos_of(const uint8_t *sav, int slot) { return rd16s(sav + S_POS + 2 * slot); }

static void test_sortkey(void)
{
    char a[96], b[96];
    sk_normalize("Legend of Zelda, The - Minish Cap", a, sizeof a);
    sk_normalize("The Legend of Zelda - Minish Cap", b, sizeof b);
    CHECK(strcmp(a, b) == 0);
    sk_normalize("Final Fantasy IV (Europe) [En,Fr]", a, sizeof a);
    CHECK(strcmp(a, "final fantasy iv") == 0);
    sk_normalize("Pok\xC3\xA9mon: Black 2!", a, sizeof a);
    CHECK(strcmp(a, "pok mon black 2") == 0);
    CHECK(sk_compare("mega man zero", "mega man zero 2") < 0);
    CHECK(sk_compare("mega man zero 2", "mega man zero 10") < 0);
    CHECK(sk_compare("mega man zero 02", "mega man zero 2") == 0);
    CHECK(sk_compare("2 fast", "abc") < 0); /* numbers before text */
    CHECK(sk_order("Game (EU)", "game", "Game (US)", "game") < 0); /* tie: title decides */
}

typedef struct { char name[96]; char key[96]; } Titled;

static int cmp_titled(const void *a, const void *b)
{
    const Titled *x = a, *y = b;
    return sk_order(x->name, x->key, y->name, y->key);
}

/* Sort `names` (given in any order) and check they come out as `expect`. */
static void check_order(const char *const *names, const char *const *expect, size_t n)
{
    Titled t[64];
    for (size_t i = 0; i < n; i++) {
        snprintf(t[i].name, sizeof t[i].name, "%s", names[i]);
        sk_normalize(t[i].name, t[i].key, sizeof t[i].key);
    }
    qsort(t, n, sizeof t[0], cmp_titled);
    for (size_t i = 0; i < n; i++) {
        if (strcmp(t[i].name, expect[i]) != 0) {
            printf("FAIL order[%zu]: got '%s', want '%s'\n", i, t[i].name, expect[i]);
            failures++;
        }
    }
}

/* Nintendo 64 titles: A to Z by series, then release date inside a series. */
static void test_n64_release_order(void)
{
    /* The 30 No-Intro names in ~/Downloads, in the order they are expected to appear on HOME. */
    static const char *const expect[] = {
        "Banjo-Kazooie (USA) (Rev 1)", "Banjo-Tooie (USA)", "Bomberman 64 (USA)",
        "Castlevania (USA) (Rev 2)", "Castlevania - Legacy of Darkness (USA)",
        "Conker's Bad Fur Day (USA)", "Diddy Kong Racing (USA) (En,Fr) (Rev 1)", "Donkey Kong 64 (USA)",
        "Earthworm Jim 3D (USA)", "F-Zero X (USA)", "GoldenEye 007 (USA)", "Jet Force Gemini (USA)",
        "Killer Instinct Gold (USA) (Rev 2)", "Kirby 64 - The Crystal Shards (USA)",
        "Legend of Zelda, The - Ocarina of Time (USA) (Rev 2)", "Legend of Zelda, The - Majora's Mask (USA)",
        "Mario Kart 64 (USA)", "Mischief Makers (USA) (Rev 1)",
        "Ogre Battle 64 - Person of Lordly Caliber (USA) (Rev 1)", "Paper Mario (USA)",
        "Pokemon Snap (USA)", "Pokemon Stadium (USA) (Rev 2)", "Pokemon Stadium 2 (USA)",
        "Star Fox 64 (USA) (Rev 1)", "Super Mario 64 (USA)",
        "Turok - Dinosaur Hunter (USA) (Rev 2)", "Turok 2 - Seeds of Evil (USA) (Rev 1)",
        "Turok - Rage Wars (USA) (Rev 1)", "Turok 3 - Shadow of Oblivion (USA)", "Yoshi's Story (USA) (En,Ja)",
    };
    enum { N = sizeof expect / sizeof expect[0] };
    const char *rev[N];
    for (size_t i = 0; i < N; i++) rev[i] = expect[N - 1 - i]; /* worst case input order */
    check_order(rev, expect, N);

    /* HOME shows the cleaner names of the injects, with accents and "The" in front. */
    static const char *const home_in[] = {
        "Turok 3: Shadow of Oblivion", "The Legend of Zelda: Majora's Mask", "Pok\xC3\xA9mon Stadium 2",
        "Turok: Dinosaur Hunter", "The Legend of Zelda: Ocarina of Time", "Pok\xC3\xA9mon Snap", "Turok 2: Seeds of Evil",
        "Pok\xC3\xA9mon Stadium", "Turok: Rage Wars",
    };
    static const char *const home_out[] = {
        "The Legend of Zelda: Ocarina of Time", "The Legend of Zelda: Majora's Mask", "Pok\xC3\xA9mon Snap",
        "Pok\xC3\xA9mon Stadium", "Pok\xC3\xA9mon Stadium 2", "Turok: Dinosaur Hunter", "Turok 2: Seeds of Evil",
        "Turok: Rage Wars", "Turok 3: Shadow of Oblivion",
    };
    check_order(home_in, home_out, 9);

    /* Names exactly as HOME shows them on a real console (names.txt): HOME cuts them at 32 bytes,
     * and the GBA and 3DS games of the same series are installed next to the N64 ones. */
    static const char *const real_in[] = {
        "Castlevania: Harmony of Dissonance", "The Legend of Zelda: Oracle of Ages", "Majora's Mask 3D",
        "The Legend of Zelda - Majora's M", "Banjo-Kazooie: Grunty's Revenge", "Banjo-Tooie",
        "Castlevania - Legacy of Darkness", "The Legend of Zelda - Ocarina of", "The Legend of Zelda",
        "Castlevania: Aria of Sorrow", "Banjo-Kazooie", "Ocarina of Time 3D", "Castlevania",
        "The Legend of Zelda: The Minish Cap",
    };
    static const char *const real_out[] = {
        "Banjo-Kazooie", "Banjo-Tooie", "Banjo-Kazooie: Grunty's Revenge",
        "Castlevania", "Castlevania - Legacy of Darkness", "Castlevania: Aria of Sorrow",
        "Castlevania: Harmony of Dissonance", "The Legend of Zelda", "The Legend of Zelda - Ocarina of",
        "The Legend of Zelda - Majora's M", "The Legend of Zelda: Oracle of Ages",
        "The Legend of Zelda: The Minish Cap", "Majora's Mask 3D", "Ocarina of Time 3D",
    };
    check_order(real_in, real_out, 14);

    /* A series stays alphabetical against other games, and unknown titles are untouched. */
    static const char *const mixed_in[] = { "Turok Evolution", "Zelda II", "Turok 2: Seeds of Evil", "Another Game", "Zzz" };
    static const char *const mixed_out[] = { "Another Game", "Turok 2: Seeds of Evil", "Turok Evolution", "Zelda II", "Zzz" };
    check_order(mixed_in, mixed_out, 5);

    /* Titles outside the table keep the plain key. */
    char k[96];
    sk_normalize("Pok\xC3\xA9mon: Black 2!", k, sizeof k);
    CHECK(strcmp(k, "pok mon black 2") == 0);
}

static void test_smdh_title(void)
{
    static uint8_t smdh[SMDH_SIZE];
    memcpy(smdh, "SMDH", 4);
    const char *jp = "J\0a\0p\0a\0n\0\0";
    memcpy(smdh + 8, jp, 10); /* only the Japanese slot is filled */
    char out[96];
    CHECK(smdh_title(smdh, out, sizeof out) && strcmp(out, "Japan") == 0);
    const char *en = "H\0i\0 \0 \0t\0h\0e\0r\0e\0\0";
    memcpy(smdh + 8 + 0x200, en, 18); /* English wins and spaces collapse */
    CHECK(smdh_title(smdh, out, sizeof out) && strcmp(out, "Hi there") == 0);
}

static void test_layout(void)
{
    static uint8_t lau[LAUNCHER_SIZE], sav[SAVEDATA_SIZE], lau0[LAUNCHER_SIZE], sav0[SAVEDATA_SIZE];
    static NameDB db;
    blank(lau, sav);
    namedb_set(&db, 0x1001, "Zebra Game");
    namedb_set(&db, 0x1002, "Alpha Game");
    namedb_set(&db, 0x1003, "The Beta Game");
    namedb_set(&db, 0x2001, "Zed");
    namedb_set(&db, 0x2002, "Ann");
    set_title(sav, 1, 0x1001, 3, -1); /* loose, out of order */
    set_title(sav, 2, 0x1002, 5, -1);
    set_title(sav, 3, 0x1003, 4, -1);
    set_title(sav, 4, 0x00040010ull << 32 | 0x5, 6, -1); /* system app: stays in front */
    set_title(sav, 5, 0x9999, 7, -1); /* unknown name */
    set_title(sav, 6, 0x2001, 4, 0); /* inside folder 0, with a gap */
    set_title(sav, 7, 0x2002, 9, 0);
    set_folder(lau, 0, "Zeta", 8);
    set_folder(lau, 1, "Alpha", 9);
    set_title(sav, 8, 0x1001 + 100, 0, 1); /* unnamed title in folder "Alpha" */
    namedb_set(&db, 0x1001 + 100, "Inside");
    memcpy(lau0, lau, sizeof lau);
    memcpy(sav0, sav, sizeof sav);

    CHECK(layout_sort(lau, LAUNCHER_SIZE, sav, SAVEDATA_SIZE, &db) == LAYOUT_OK);
    /* top level positions were 3..9 (cells 0 to 2 empty): the empty cells are closed */
    CHECK(pos_of(sav, 4) == 0);  /* system app */
    CHECK(pos_of(sav, 5) == 1);  /* unknown */
    CHECK(pos_of(sav, 2) == 2);  /* Alpha Game */
    CHECK(pos_of(sav, 3) == 3);  /* The Beta Game */
    CHECK(pos_of(sav, 1) == 4);  /* Zebra Game */
    CHECK(rd16s(lau + L_FOLDER_POS + 2) == 5); /* Alpha folder */
    CHECK(rd16s(lau + L_FOLDER_POS) == 6);     /* Zeta folder */
    CHECK(pos_of(sav, 7) == 0 && pos_of(sav, 6) == 1); /* Ann, Zed packed from 0 */

    /* only position bytes may change */
    for (size_t i = 0; i < SAVEDATA_SIZE; i++)
        if (sav[i] != sav0[i]) CHECK(i >= S_POS && i < S_POS + 2 * LAYOUT_SLOTS);
    for (size_t i = 0; i < LAUNCHER_SIZE; i++)
        if (lau[i] != lau0[i]) CHECK((i >= L_POS && i < L_POS + 2 * LAYOUT_SLOTS) || (i >= L_FOLDER_POS && i < L_FOLDER_POS + 2 * LAYOUT_FOLDERS));

    /* running twice changes nothing */
    static uint8_t lau1[LAUNCHER_SIZE], sav1[SAVEDATA_SIZE];
    memcpy(lau1, lau, sizeof lau);
    memcpy(sav1, sav, sizeof sav);
    CHECK(layout_sort(lau, LAUNCHER_SIZE, sav, SAVEDATA_SIZE, &db) == LAYOUT_OK);
    CHECK(memcmp(lau, lau1, sizeof lau) == 0 && memcmp(sav, sav1, sizeof sav) == 0);

    static LayoutRow rows[64];
    size_t n = layout_rows(lau, sav, lau0, sav0, &db, rows, 64);
    CHECK(n >= 9 && strcmp(rows[2].label, "Alpha Game") == 0 && rows[2].moved); /* 5 -> 2 */
    CHECK(strcmp(rows[3].label, "The Beta Game") == 0 && rows[3].moved); /* 4 -> 3 */
    CHECK(layout_unnamed_count(lau, sav, &db) == 1);
    CHECK(layout_has_title(lau, sav, 0x1002) && !layout_has_title(lau, sav, 0x4242));
    CHECK(layout_folder_of(lau, sav, 0x1002) == -1 && layout_folder_of(lau, sav, 0x2001) == 0 && layout_folder_of(lau, sav, 0x4242) == -1);

    size_t first, last;
    CHECK(layout_diff_span(lau0, lau, LAUNCHER_SIZE, &first, &last) && first <= last);
    CHECK(!layout_diff_span(lau, lau, LAUNCHER_SIZE, &first, &last));
}

/* Empty cells between titles are closed, and the cell of the game card is never taken. The layout
 * has the shape of a real console: the card value is a cell (1), not the index of an entry, so
 * the entry at index 1 is a normal app (Activity Log) and cell 1 stays free. */
static void test_layout_gaps(void)
{
    static uint8_t lau[LAUNCHER_SIZE], sav[SAVEDATA_SIZE];
    static NameDB db;
    blank(lau, sav);
    lau[2] = 1; /* the game card sits in cell 1 */
    namedb_set(&db, 0x0004001000022000ull, "System Settings");
    namedb_set(&db, 0x0004001000022100ull, "Download Play");
    namedb_set(&db, 0x0004001000022200ull, "Activity Log");
    namedb_set(&db, 0x1001, "Zed");
    namedb_set(&db, 0x1002, "Ann");
    set_ltitle(lau, 0, 0x0004001000022000ull, 0);
    set_ltitle(lau, 1, 0x0004001000022200ull, 2); /* index 1, but not the card */
    set_ltitle(lau, 2, 0x0004001000022100ull, 3);
    set_title(sav, 0, 0x1001, 13, -1);
    set_title(sav, 1, 0x1002, 14, -1);
    set_title(sav, 2, 0x00040010ull << 32 | 0x23000, 30, -1); /* far away system app, last by title id */
    set_folder(lau, 0, "Zz", 15);

    CHECK(layout_sort(lau, LAUNCHER_SIZE, sav, SAVEDATA_SIZE, &db) == LAYOUT_OK);
    CHECK(rd16s(lau + L_POS) == 0);      /* System Settings */
    CHECK(rd16s(lau + L_POS + 2 * 2) == 2); /* Download Play comes before Activity Log, cell 1 skipped */
    CHECK(rd16s(lau + L_POS + 2) == 3);  /* Activity Log */
    CHECK(pos_of(sav, 2) == 4);          /* unnamed system app by title id */
    CHECK(pos_of(sav, 1) == 5 && pos_of(sav, 0) == 6); /* Ann, Zed */
    CHECK(rd16s(lau + L_FOLDER_POS) == 7);
    CHECK(lau[2] == 1); /* the card value is kept */

    static uint8_t lau1[LAUNCHER_SIZE], sav1[SAVEDATA_SIZE];
    memcpy(lau1, lau, sizeof lau);
    memcpy(sav1, sav, sizeof sav);
    CHECK(layout_sort(lau, LAUNCHER_SIZE, sav, SAVEDATA_SIZE, &db) == LAYOUT_OK);
    CHECK(memcmp(lau, lau1, sizeof lau) == 0 && memcmp(sav, sav1, sizeof sav) == 0);
}

static void test_layout_rejects(void)
{
    static uint8_t lau[LAUNCHER_SIZE], sav[SAVEDATA_SIZE];
    static NameDB db;
    blank(lau, sav);
    CHECK(layout_sort(lau, LAUNCHER_SIZE - 1, sav, SAVEDATA_SIZE, &db) == LAYOUT_BAD_SIZE);
    CHECK(layout_sort(lau, LAUNCHER_SIZE, sav, SAVEDATA_SIZE + 1, &db) == LAYOUT_BAD_SIZE);
}

static void test_icon(void)
{
    static uint8_t smdh[SMDH_SIZE], orig[SMDH_SIZE];
    memcpy(smdh, "SMDH", 4);
    for (size_t i = SMDH_ICON_SMALL; i < SMDH_SIZE; i += 2) { smdh[i] = 0x34; smdh[i + 1] = 0x12; } /* flat gray-blue */
    memcpy(orig, smdh, sizeof smdh);
    CHECK(!icon_is_marked(smdh));
    icon_mark(smdh);
    CHECK(icon_is_marked(smdh));
    static uint8_t again[SMDH_SIZE];
    memcpy(again, smdh, sizeof smdh);
    icon_mark(again);
    CHECK(memcmp(again, smdh, sizeof smdh) == 0); /* idempotent */
    CHECK(memcmp(smdh, orig, SMDH_ICON_SMALL) == 0); /* titles and header untouched */
    int changed = 0;
    for (size_t i = SMDH_ICON_LARGE; i < SMDH_SIZE; i++) changed += smdh[i] != orig[i];
    CHECK(changed > 100 && changed < 2 * 18 * 18 + 1); /* only the 18x18 badge box changed */
    uint8_t rgb[3];
    icon_pixel(smdh + SMDH_ICON_LARGE, 48, 0, 0, rgb); /* far corner is not touched */
    CHECK(rgb[0] == ((0x1234 >> 11) << 3 | (0x1234 >> 11) >> 2));
}


/* ---- Store with failure injection -------------------------------------------------- */

typedef struct {
    uint8_t launcher[LAUNCHER_SIZE], save[SAVEDATA_SIZE], cached[SMDH_SIZE * 3];
    int writes;          /* write calls so far */
    int fail_write_at;   /* fail this write call (1 based), 0 = never */
    int fail_commit_launcher;
    int drop_writes_to;  /* silently ignore writes to this file (+1), 0 = none */
} Fake;

static uint8_t *fake_buf(Fake *f, StoreFile k) { return k == STORE_LAUNCHER ? f->launcher : k == STORE_SAVEDATA ? f->save : f->cached; }

static int fake_read(void *c, StoreFile k, uint64_t off, uint8_t *buf, size_t len) { memcpy(buf, fake_buf(c, k) + off, len); return 0; }

static int fake_write(void *c, StoreFile k, uint64_t off, const uint8_t *buf, size_t len)
{
    Fake *f = c;
    if (++f->writes == f->fail_write_at) return 0x77;
    if (f->drop_writes_to == (int)k + 1) return 0;
    memcpy(fake_buf(f, k) + off, buf, len);
    return 0;
}

static int fake_commit(void *c, StoreFile k) { return k == STORE_LAUNCHER && ((Fake *)c)->fail_commit_launcher ? 0x66 : 0; }

static void test_store_layout(void)
{
    static Fake f;
    static uint8_t to_l[LAUNCHER_SIZE], to_s[SAVEDATA_SIZE];
    Store st = {&f, fake_read, fake_write, fake_commit};
    int err = 0;

    for (size_t i = 0; i < LAUNCHER_SIZE; i++) f.launcher[i] = (uint8_t)(i * 7);
    for (size_t i = 0; i < SAVEDATA_SIZE; i++) f.save[i] = (uint8_t)(i * 5);
    memcpy(to_l, f.launcher, sizeof to_l);
    memcpy(to_s, f.save, sizeof to_s);
    to_l[100] ^= 0xFF; to_l[300] ^= 0x0F; /* Launcher changes */
    to_s[50] ^= 0xFF;                      /* SaveData changes */
    static uint8_t orig_l[LAUNCHER_SIZE], orig_s[SAVEDATA_SIZE];
    memcpy(orig_l, f.launcher, sizeof orig_l);
    memcpy(orig_s, f.save, sizeof orig_s);

    /* a clean write lands and is read back */
    CHECK(store_apply_layout(&st, orig_l, orig_s, to_l, to_s, &err) == STORE_OK);
    CHECK(memcmp(f.launcher, to_l, sizeof to_l) == 0 && memcmp(f.save, to_s, sizeof to_s) == 0);
    CHECK(f.writes == 2); /* one span per file, nothing else */

    /* an unchanged layout writes nothing */
    f.writes = 0;
    CHECK(store_apply_layout(&st, to_l, to_s, to_l, to_s, &err) == STORE_OK && f.writes == 0);

    /* Launcher write fails after SaveData was written: SaveData must be put back */
    memcpy(f.launcher, orig_l, sizeof orig_l); memcpy(f.save, orig_s, sizeof orig_s);
    f.writes = 0; f.fail_write_at = 2;
    CHECK(store_apply_layout(&st, orig_l, orig_s, to_l, to_s, &err) == STORE_WRITE_FAILED && err == 0x77);
    CHECK(memcmp(f.launcher, orig_l, sizeof orig_l) == 0 && memcmp(f.save, orig_s, sizeof orig_s) == 0);

    /* Launcher commit fails: both files go back */
    f.writes = 0; f.fail_write_at = 0; f.fail_commit_launcher = 1;
    CHECK(store_apply_layout(&st, orig_l, orig_s, to_l, to_s, &err) == STORE_WRITE_FAILED && err == 0x66);
    CHECK(memcmp(f.launcher, orig_l, sizeof orig_l) == 0 && memcmp(f.save, orig_s, sizeof orig_s) == 0);

    /* the console accepts the write but does not keep it: verify catches it */
    f.fail_commit_launcher = 0; f.drop_writes_to = STORE_SAVEDATA + 1;
    CHECK(store_apply_layout(&st, orig_l, orig_s, to_l, to_s, &err) == STORE_VERIFY_FAILED);
    CHECK(memcmp(f.launcher, orig_l, sizeof orig_l) == 0 && memcmp(f.save, orig_s, sizeof orig_s) == 0);
}

static void test_store_icons(void)
{
    static Fake f;
    Store st = {&f, fake_read, fake_write, fake_commit};
    uint8_t old[SMDH_ICONS_LEN], fresh[SMDH_ICONS_LEN];
    memset(old, 0x11, sizeof old);
    memset(fresh, 0x22, sizeof fresh);
    memset(f.cached, 0xAA, sizeof f.cached);
    memcpy(f.cached + SMDH_SIZE + SMDH_ICON_SMALL, old, sizeof old);
    int err = 0;

    CHECK(store_set_icons(&st, 1, old, fresh, &err) == STORE_OK);
    CHECK(memcmp(f.cached + SMDH_SIZE + SMDH_ICON_SMALL, fresh, sizeof fresh) == 0);
    CHECK(f.cached[SMDH_SIZE] == 0xAA && f.cached[SMDH_SIZE + SMDH_ICON_SMALL - 1] == 0xAA); /* header untouched */
    CHECK(f.cached[2 * SMDH_SIZE] == 0xAA); /* next entry untouched */

    f.writes = 0; f.fail_write_at = 1;
    CHECK(store_set_icons(&st, 1, fresh, old, &err) == STORE_WRITE_FAILED && err == 0x77);

    f.fail_write_at = 0; f.drop_writes_to = STORE_CACHED + 1;
    CHECK(store_set_icons(&st, 1, fresh, old, &err) == STORE_VERIFY_FAILED);
}

/* ---- time zones -------------------------------------------------------------------------- */

static int64_t utc(int y, int mo, int d, int h, int mi, int s)
{
    struct tm t = {.tm_year = y - 1900, .tm_mon = mo - 1, .tm_mday = d, .tm_hour = h, .tm_min = mi, .tm_sec = s};
    return (int64_t)timegm(&t);
}

static int off_of(unsigned country, unsigned cand, int64_t t, bool *dst)
{
    const TzCountry *c = tz_country(country);
    return c ? tz_offset_min(tz_zone(c, cand), t, dst) : -9999;
}

static void test_tz_transitions(void)
{
    bool dst;
    /* EU: last Sunday of March / October at 01:00 UTC (Germany, id 78) */
    CHECK(off_of(78, 0, utc(2026, 3, 29, 0, 59, 59), &dst) == 60 && !dst);
    CHECK(off_of(78, 0, utc(2026, 3, 29, 1, 0, 0), &dst) == 120 && dst);
    CHECK(off_of(78, 0, utc(2026, 10, 25, 0, 59, 59), &dst) == 120 && dst);
    CHECK(off_of(78, 0, utc(2026, 10, 25, 1, 0, 0), &dst) == 60 && !dst);
    /* US Eastern: 2nd Sunday of March at 02:00 EST, 1st Sunday of November at 02:00 EDT */
    CHECK(off_of(49, 0, utc(2026, 3, 8, 6, 59, 59), &dst) == -300 && !dst);
    CHECK(off_of(49, 0, utc(2026, 3, 8, 7, 0, 0), &dst) == -240 && dst);
    CHECK(off_of(49, 0, utc(2026, 11, 1, 5, 59, 59), &dst) == -240 && dst);
    CHECK(off_of(49, 0, utc(2026, 11, 1, 6, 0, 0), &dst) == -300 && !dst);
    /* Southern hemisphere: Sydney is on daylight time across New Year */
    CHECK(off_of(65, 0, utc(2026, 1, 15, 0, 0, 0), &dst) == 660 && dst);
    CHECK(off_of(65, 0, utc(2026, 7, 15, 0, 0, 0), &dst) == 600 && !dst);
    CHECK(off_of(65, 0, utc(2026, 12, 31, 23, 59, 59), &dst) == 660 && dst);
    CHECK(off_of(65, 0, utc(2027, 1, 1, 0, 0, 0), &dst) == 660 && dst);
    /* No daylight saving: Japan, Brazil (abolished 2019), Mexico (2022), Paraguay (permanent since 2024) */
    CHECK(off_of(1, 0, utc(2026, 1, 15, 0, 0, 0), &dst) == 540 && !dst);
    CHECK(off_of(1, 0, utc(2026, 7, 15, 0, 0, 0), &dst) == 540 && !dst);
    CHECK(off_of(16, 0, utc(2026, 1, 15, 0, 0, 0), &dst) == -180 && !dst);
    CHECK(off_of(36, 0, utc(2026, 7, 15, 0, 0, 0), &dst) == -360 && !dst);
    CHECK(off_of(41, 0, utc(2026, 1, 15, 0, 0, 0), &dst) == -180 && !dst);
    /* Half-hour zones: India; Adelaide and Newfoundland also move by an hour */
    CHECK(off_of(169, 0, utc(2026, 7, 15, 0, 0, 0), &dst) == 330);
    CHECK(off_of(65, 1, utc(2026, 1, 15, 0, 0, 0), &dst) == 630 && dst);
    CHECK(off_of(65, 1, utc(2026, 7, 15, 0, 0, 0), &dst) == 570 && !dst);
    CHECK(off_of(18, 2, utc(2026, 1, 15, 0, 0, 0), &dst) == -210 && !dst);
    CHECK(off_of(18, 2, utc(2026, 7, 15, 0, 0, 0), &dst) == -150 && dst);
    /* Egypt brought daylight saving back in 2023 */
    CHECK(off_of(170, 0, utc(2026, 7, 15, 0, 0, 0), &dst) == 180 && dst);
    CHECK(off_of(170, 0, utc(2026, 1, 15, 0, 0, 0), &dst) == 120 && !dst);
    /* Unknown country codes, and a candidate past the end, fall back safely */
    CHECK(tz_country(0) == NULL && tz_country(2) == NULL && tz_country(255) == NULL);
    CHECK(tz_zone(tz_country(1), 5) == tz_zone(tz_country(1), 0));
}

/* Every country and candidate against the IANA offsets for 2026-2036: all the transitions,
 * to the second, and a sample per day in between so an extra or missing one shows up. */
static void test_tz_golden(void)
{
    size_t n = sizeof GOLD / sizeof *GOLD, checked = 0;
    for (size_t i = 0; i < n;) {
        size_t j = i;
        while (j < n && GOLD[j].country == GOLD[i].country && GOLD[j].cand == GOLD[i].cand) j++;
        const TzCountry *c = tz_country(GOLD[i].country);
        if (!c || GOLD[i].cand >= c->n) { printf("no zone for country %u cand %u\n", GOLD[i].country, GOLD[i].cand); failures++; i = j; continue; }
        const TzZone *z = tz_zone(c, GOLD[i].cand);
        for (size_t k = i; k < j; k++) {
            CHECK(tz_offset_min(z, GOLD[k].utc_s, NULL) == GOLD[k].off_min);
            if (k > i) CHECK(tz_offset_min(z, GOLD[k].utc_s - 1, NULL) == GOLD[k - 1].off_min);
            checked++;
        }
        size_t k = i;
        for (long long t = GOLD_START; t < GOLD_END; t += 86400 + 7 * 60) { /* drifting time of day */
            while (k + 1 < j && GOLD[k + 1].utc_s <= t) k++;
            if (tz_offset_min(z, t, NULL) != GOLD[k].off_min) {
                printf("%s (%s) at %lld: got %d want %d\n", c->iso, z->name, t, tz_offset_min(z, t, NULL), GOLD[k].off_min);
                failures++;
                break;
            }
        }
        i = j;
    }
    CHECK(checked > 200);
    /* every country in the table is covered by the golden data, with the same number of candidates */
    for (size_t a = 0; a < tz_country_count(); a++) {
        const TzCountry *c = tz_country_at(a);
        unsigned seen = 0;
        for (size_t i = 0; i < n; i++)
            if (GOLD[i].country == c->id && GOLD[i].cand + 1 > seen) seen = GOLD[i].cand + 1;
        if (seen != c->n) { printf("country %s: %u candidates, golden has %u\n", c->iso, c->n, seen); failures++; }
    }
}

/* Build CFG block 0x000B0002: 16 UTF-16 names of 0x80 bytes. Characters above 0x7F are taken as Latin-1. */
static void put_state(uint8_t *blk, int lang, const char *utf8_latin1)
{
    uint8_t *p = blk + lang * 0x80;
    for (size_t i = 0; utf8_latin1[i] && i < 63; i++) { p[2 * i] = (uint8_t)utf8_latin1[i]; p[2 * i + 1] = 0; }
}

static int zone_of(unsigned country, int lang, const char *name)
{
    static uint8_t blk[0x800];
    memset(blk, 0, sizeof blk);
    if (name) put_state(blk, lang, name);
    return tz_zone_of_state(tz_country(country), blk, sizeof blk);
}

static void test_tz_states(void)
{
    CHECK(zone_of(49, 1, "California") == 4 && zone_of(49, 1, "CALIFORNIA") == 4);
    CHECK(zone_of(49, 1, "New York") == 0 && zone_of(49, 1, "West Virginia") == 0 && zone_of(49, 1, "North Carolina") == 0);
    CHECK(zone_of(49, 1, "Washington, D.C.") == 0 && zone_of(49, 1, "Washington DC") == 0 && zone_of(49, 1, "Washington") == 4);
    CHECK(zone_of(49, 1, "Arkansas") == 1 && zone_of(49, 1, "Arizona") == 3 && zone_of(49, 1, "Hawaii") == 6);
    CHECK(zone_of(49, 1, "Texas") == -1 && zone_of(49, 1, "Florida") == -1 && zone_of(49, 1, "Indiana") == -1); /* split states */
    CHECK(zone_of(49, 1, NULL) == -1 && zone_of(49, 1, "Nowhere") == -1);
    CHECK(zone_of(18, 0, "Ontario") == 0 && zone_of(18, 0, "Saskatchewan") == 4 && zone_of(18, 0, "Yukon") == -1);
    CHECK(zone_of(65, 1, "Queensland") == 2 && zone_of(65, 1, "Western Australia") == 4 && zone_of(65, 1, "South Australia") == 1);
    CHECK(zone_of(16, 9, "Acre") == 2 && zone_of(16, 9, "Mato Grosso do Sul") == 1 && zone_of(16, 9, "Bahia") == 0);
    CHECK(zone_of(36, 5, "Baja California Sur") == 2 && zone_of(36, 5, "Baja California") == 3 && zone_of(36, 5, "Jalisco") == 0);
    CHECK(zone_of(105, 5, "Las Palmas") == 1 && zone_of(105, 5, "Madrid") == 0 && zone_of(105, 5, NULL) == -1);
    CHECK(zone_of(98, 9, "Azores") == 1 && zone_of(98, 9, "A\xE7ores") == 1 && zone_of(98, 9, "Lisboa") == 0);
    CHECK(zone_of(20, 5, "Magallanes") == 1 && zone_of(20, 5, "Valpara\xED" "so") == 0);
    /* a country with the same zone everywhere, or with no rule for it, says nothing */
    CHECK(zone_of(100, 1, "Moscow") == -1 && zone_of(152, 1, "Bali") == -1);
    /* the name can sit in any language entry */
    CHECK(zone_of(49, 15, "Oregon") == 4);
}

/* ---- NTP --------------------------------------------------------------------------------- */

static void put_ts(uint8_t *p, int64_t unix_ms)
{
    int64_t sec = unix_ms / 1000 + 2208988800LL;
    uint32_t frac = (uint32_t)(((uint64_t)(unix_ms % 1000) << 32) / 1000);
    for (int i = 0; i < 4; i++) { p[i] = (uint8_t)(sec >> (24 - 8 * i)); p[4 + i] = (uint8_t)(frac >> (24 - 8 * i)); }
}

static void make_reply(uint8_t *p, uint64_t nonce, int64_t t2_ms, int64_t t3_ms)
{
    memset(p, 0, NTP_PKT_LEN);
    p[0] = 0x24; /* LI 0, VN 4, mode 4 */
    p[1] = 2;
    for (int i = 0; i < 8; i++) p[24 + i] = (uint8_t)(nonce >> (56 - 8 * i));
    put_ts(p + 32, t2_ms);
    put_ts(p + 40, t3_ms);
}

static void test_ntp(void)
{
    const uint64_t nonce = 0x1122334455667788ULL;
    const int64_t T = 1781524800000LL; /* 2026-06-15T12:00:00Z */
    uint8_t req[NTP_PKT_LEN], rep[NTP_PKT_LEN];
    NtpSample s;

    ntp_request(req, nonce);
    CHECK(req[0] == 0x23 && req[1] == 0 && req[40] == 0x11 && req[47] == 0x88);
    for (int i = 2; i < 40; i++) CHECK(req[i] == 0);

    /* 40 ms round trip, 1 ms inside the server: 39 ms of network, the reply left the server 19 ms ago */
    make_reply(rep, nonce, T, T + 1);
    CHECK(ntp_reply(rep, sizeof rep, nonce, 40, &s) == NTP_OK);
    CHECK(s.delay_ms == 39 && s.stratum == 2 && s.utc_ms >= T + 1 + 19 && s.utc_ms <= T + 1 + 20);

    /* each way a reply is refused */
    CHECK(ntp_reply(rep, 47, nonce, 40, &s) == NTP_SHORT);
    CHECK(ntp_reply(rep, sizeof rep, nonce + 1, 40, &s) == NTP_ORIGIN);
    CHECK(ntp_reply(rep, sizeof rep, 0, 40, &s) == NTP_ORIGIN);
    uint8_t bad[NTP_PKT_LEN];
    memcpy(bad, rep, sizeof bad); bad[0] = 0x23;
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_MODE); /* our own request echoed back */
    memcpy(bad, rep, sizeof bad); bad[0] = 0x2C;                  /* VN 5 */
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_MODE);
    memcpy(bad, rep, sizeof bad); bad[0] = 0xE4;                  /* LI 3: clock not synchronized */
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_UNSYNC);
    memcpy(bad, rep, sizeof bad); bad[1] = 0;                     /* Kiss-o'-Death */
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_KOD);
    memcpy(bad, rep, sizeof bad); bad[1] = 16;
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_UNSYNC);
    memcpy(bad, rep, sizeof bad); memset(bad + 40, 0, 8);
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_TIME);
    make_reply(bad, nonce, T + 5, T); /* transmitted before it received */
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_TIME);
    make_reply(bad, nonce, 1000, 1001); /* 1970 */
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_TIME);
    make_reply(bad, nonce, 4200000000000LL, 4200000000001LL); /* 2103 */
    CHECK(ntp_reply(bad, sizeof bad, nonce, 40, &s) == NTP_TIME);
    CHECK(ntp_reply(rep, sizeof rep, nonce, NTP_MAX_DELAY_MS + 2, &s) == NTP_DELAY);
    CHECK(ntp_reply(rep, sizeof rep, nonce, -5, &s) == NTP_DELAY);
    CHECK(ntp_reply(rep, sizeof rep, nonce, 0, &s) == NTP_OK && s.delay_ms == 0); /* granularity: 1 ms inside, 0 measured */

    /* the 32-bit seconds wrap in 2036: a date in 2040 must not come out as 1904 */
    make_reply(rep, nonce, 2208988800000LL, 2208988800000LL + 1);
    CHECK(ntp_reply(rep, sizeof rep, nonce, 10, &s) == NTP_OK && s.utc_ms > 2208988800000LL);

    CHECK(ntp_plausible(T) && !ntp_plausible(0) && !ntp_plausible(1735689599999LL) && ntp_plausible(1735689600000LL));
    CHECK(!ntp_plausible(4102444800000LL));
}

static void test_ntp_agree(void)
{
    /* samples taken at different local times: what must agree is "UTC minus local clock" */
    NtpSample a = {.utc_ms = 2000000100000LL, .at_ms = 100, .delay_ms = 50, .peer = 1};
    NtpSample b = {.utc_ms = 2000000100500LL, .at_ms = 200, .delay_ms = 20, .peer = 2}; /* same clock, 400 ms apart */
    NtpSample liar = {.utc_ms = 2000000099900LL + 300 + 3600000, .at_ms = 300, .delay_ms = 1, .peer = 3};
    NtpSample v[3];

    v[0] = a;
    CHECK(ntp_agree(v, 1) == NULL); /* one server confirms nothing */
    v[1] = liar;
    CHECK(ntp_agree(v, 2) == NULL); /* two that disagree */
    v[1] = b;
    CHECK(ntp_agree(v, 2) == &v[1]); /* two that agree: the one with the smaller delay */
    v[1] = liar; v[2] = b;
    CHECK(ntp_agree(v, 3) == &v[2]); /* a liar with a great delay does not win */
    NtpSample w[4] = {a, b, liar, liar};
    w[3].utc_ms += 7200000;
    w[3].peer = 4;
    CHECK(ntp_agree(w, 4) == NULL); /* 2 of 4 is not a majority */

    /* two names that lead to the same server are one vote, and an unknown address never adds one */
    NtpSample twin = b;
    twin.peer = a.peer;
    NtpSample pair[2] = {a, twin};
    CHECK(ntp_agree(pair, 2) == NULL);
    twin.peer = 0;
    pair[1] = twin; pair[0].peer = 0;
    CHECK(ntp_agree(pair, 2) == NULL);
    NtpSample trio[3] = {a, twin, b};
    trio[1].peer = a.peer; /* a and its twin, plus b: two real servers agree */
    CHECK(ntp_agree(trio, 3) != NULL);
}

static void test_plan(void)
{
    const TzZone *ny = tz_zone(tz_country(49), 0);
    const int64_t MIN = 60000, u0 = utc(2026, 3, 8, 6, 0, 0) * 1000; /* 01:00 EST, an hour before the switch */
    PlanAnchor a = {.utc_ms = u0, .tick_ms = 1000000, .console_ms = u0 - 300 * MIN}; /* console shows local time, right */
    Plan p;

    p = plan_console(&a, ny, a.tick_ms + 10 * MIN, a.console_ms + 10 * MIN, true);
    CHECK(!p.set && p.diff_ms == 0);

    /* daylight saving starts at 07:00 UTC: the console, still on EST, is an hour behind and gets set forward */
    p = plan_console(&a, ny, a.tick_ms + 70 * MIN, a.console_ms + 70 * MIN, true);
    CHECK(p.set && p.diff_ms == -60 * MIN && p.target_ms == u0 + 70 * MIN - 240 * MIN);

    /* auto-set off or zone not chosen: the gap is reported and nothing is written */
    p = plan_console(&a, ny, a.tick_ms + 70 * MIN, a.console_ms + 70 * MIN, false);
    CHECK(!p.set && p.diff_ms == -60 * MIN);

    /* a gap under two seconds is left alone; 2 s is fixed */
    p = plan_console(&a, ny, a.tick_ms + MIN, a.console_ms + MIN + 1999, true);
    CHECK(!p.set);
    p = plan_console(&a, ny, a.tick_ms + MIN, a.console_ms + MIN + 2000, true);
    CHECK(p.set && p.diff_ms == 2000);

    /* sleep mode: the tick stood still for an hour while the console clock ran on */
    CHECK(plan_anchor_ok(&a, a.tick_ms + MIN, a.console_ms + MIN));
    CHECK(!plan_anchor_ok(&a, a.tick_ms + 1000, a.console_ms + 60 * MIN));
    p = plan_console(&a, ny, a.tick_ms + 1000, a.console_ms + 60 * MIN, true);
    CHECK(!p.set);
    /* somebody set the console clock by hand */
    CHECK(!plan_anchor_ok(&a, a.tick_ms + MIN, a.console_ms + MIN + 3600000));
    CHECK(plan_anchor_ok(&a, a.tick_ms + MIN, a.console_ms + MIN + 2999));
    CHECK(!plan_anchor_ok(&a, a.tick_ms + MIN, a.console_ms + MIN + 3000));

    /* too old, or a tick that went backwards */
    CHECK(plan_anchor_ok(&a, a.tick_ms + 11 * 60 * MIN, a.console_ms + 11 * 60 * MIN));
    CHECK(!plan_anchor_ok(&a, a.tick_ms + 12 * 60 * MIN, a.console_ms + 12 * 60 * MIN));
    CHECK(!plan_anchor_ok(&a, a.tick_ms - 1, a.console_ms - 1));
    p = plan_console(&a, ny, a.tick_ms + 13 * 60 * MIN, a.console_ms + 13 * 60 * MIN - 3600000, true);
    CHECK(!p.set);

    /* a reading from an implausible year never sets anything, however far off the console is */
    PlanAnchor old = {.utc_ms = 1000000000000LL, .tick_ms = 0, .console_ms = 0};
    p = plan_console(&old, ny, 1000, 1000, true);
    CHECK(!p.set);

    /* the background service: a heartbeat of the last 2.5 minutes means it runs; one from the future
     * (console clock set back) or none at all does not. Console up for a long time: UP. */
    const int64_t UP = 1000LL * 60 * MIN;
    CHECK(!plan_heartbeat_fresh(1000000, 1000000 + 10 * 60 * MIN, UP));
    CHECK(plan_heartbeat_fresh(1000000, 1000000 + 60000, UP));
    CHECK(plan_heartbeat_fresh(1000000, 1000000 + 149999, UP) && !plan_heartbeat_fresh(1000000, 1000000 + 150000, UP));
    CHECK(plan_heartbeat_fresh(1000000, 1000000 - 2999, UP) && !plan_heartbeat_fresh(1000000, 1000000 - 3000, UP));
    CHECK(!plan_heartbeat_fresh(0, 1000, UP));
    /* a heartbeat older than this boot is the last boot's service, gone with it: seen on the console, where a
     * reboot 90 s after a shutdown made the launcher think the service was still running and skip it */
    CHECK(!plan_heartbeat_fresh(1000000, 1000000 + 90000, 20000)); /* written 90 s ago, console up 20 s */
    CHECK(plan_heartbeat_fresh(1000000, 1000000 + 10000, 20000));  /* written 10 s ago, console up 20 s */
    CHECK(plan_heartbeat_fresh(1000000, 1000000 + 22999, 20000) && !plan_heartbeat_fresh(1000000, 1000000 + 23000, 20000));

    /* Tokyo has no daylight saving: no set from 2026-01 to 2026-07 on a steady clock */
    const TzZone *jp = tz_zone(tz_country(1), 0);
    PlanAnchor j = {.utc_ms = utc(2026, 1, 1, 0, 0, 0) * 1000, .tick_ms = 0, .console_ms = utc(2026, 1, 1, 9, 0, 0) * 1000};
    for (int h = 0; h < 11; h++) {
        p = plan_console(&j, jp, h * 60 * MIN, j.console_ms + h * 60 * MIN, true);
        CHECK(!p.set && p.diff_ms == 0);
    }
}

int main(void)
{
    test_sortkey();
    test_n64_release_order();
    test_smdh_title();
    test_layout();
    test_layout_gaps();
    test_layout_rejects();
    test_icon();
    test_store_layout();
    test_store_icons();
    test_tz_transitions();
    test_tz_golden();
    test_tz_states();
    test_ntp();
    test_ntp_agree();
    test_plan();
    if (failures) { printf("%d check(s) failed\n", failures); return 1; }
    puts("all tests passed");
    return 0;
}
