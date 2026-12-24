/* Host tests for the HomeTidy core. Build and run with `make test`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "icon.h"
#include "layout.h"
#include "smdh.h"
#include "sortkey.h"
#include "store.h"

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
    if (failures) { printf("%d check(s) failed\n", failures); return 1; }
    puts("all tests passed");
    return 0;
}
