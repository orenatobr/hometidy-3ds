#include "sortkey.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define KEY_TMP_MAX 512

static int is_word(unsigned char c) { return isalnum(c) || c == '_' || c >= 0x80; }

/* Replace each "(...)" and "[...]" with one space. An unclosed bracket stays as is. */
static size_t drop_tags(const char *s, char *out)
{
    size_t n = 0;
    while (*s && n < KEY_TMP_MAX - 1) {
        char close = *s == '(' ? ')' : *s == '[' ? ']' : 0;
        const char *end = close ? strchr(s + 1, close) : NULL;
        if (end) {
            out[n++] = ' ';
            s = end + 1;
        } else {
            out[n++] = *s++;
        }
    }
    out[n] = '\0';
    return n;
}

/* Remove every ",\s*the\b" (case insensitive). */
static size_t drop_tail_article(char *s, size_t len)
{
    size_t w = 0;
    for (size_t r = 0; r < len;) {
        if (s[r] == ',') {
            size_t k = r + 1;
            while (k < len && isspace((unsigned char)s[k])) k++;
            if (k + 3 <= len && strncasecmp(s + k, "the", 3) == 0 && (k + 3 == len || !is_word((unsigned char)s[k + 3]))) {
                r = k + 3;
                continue;
            }
        }
        s[w++] = s[r++];
    }
    s[w] = '\0';
    return w;
}

/* Nintendo 64 games that belong to a series. Alphabetical order puts "Turok 2" before "Turok:
 * Dinosaur Hunter" and "Majora's Mask" before "Ocarina of Time", so these are filed under the
 * series name and ordered by North American release (YYYYMM) instead. Only the relative order
 * inside a series is used. A needle matches whole words of the normalized title; a leading '='
 * means the whole title. The first match wins, so longer needles come first. Titles not listed
 * here keep their plain key. Needles follow the names HOME shows, which it cuts at 32 bytes
 * ("The Legend of Zelda - Ocarina of"), and keep the GBA and 3DS games of a series (Grunty's
 * Revenge, Ocarina of Time 3D) out of the N64 entries. */
typedef struct {
    const char *needle;
    const char *series;
    const char *release;
} N64Entry;

static const N64Entry N64_SERIES[] = {
    {"=banjo kazooie", "banjo", "199806"},
    {"banjo tooie", "banjo", "200011"},
    {"=castlevania", "castlevania", "199901"},
    {"castlevania legacy of darkness", "castlevania", "199911"},
    {"legend of zelda ocarina of", "legend of zelda", "199811"},
    {"legend of zelda majora", "legend of zelda", "200010"},
    {"pokemon snap", "pok mon", "199906"},
    {"pok mon snap", "pok mon", "199906"},
    {"pokemon stadium 2", "pok mon", "200103"},
    {"pok mon stadium 2", "pok mon", "200103"},
    {"pokemon stadium", "pok mon", "200002"},
    {"pok mon stadium", "pok mon", "200002"},
    {"=turok", "turok", "199702"},
    {"dinosaur hunter", "turok", "199702"},
    {"turok 2", "turok", "199812"},
    {"rage wars", "turok", "199903"},
    {"turok 3", "turok", "200011"},
};

/* True when @p needle occurs in @p key on word boundaries (or equals it, for "=needle"). */
static int matches(const char *key, const char *needle)
{
    if (*needle == '=') return strcmp(key, needle + 1) == 0;
    size_t len = strlen(needle);
    for (const char *p = strstr(key, needle); p; p = strstr(p + 1, needle)) {
        if ((p == key || p[-1] == ' ') && (p[len] == '\0' || p[len] == ' ')) return 1;
    }
    return 0;
}

/* Rewrite @p key as "<series> <release> <key>" when it is a listed N64 title. The release is a
 * digit run, which sk_compare orders by value and before any text. */
static void file_under_series(char *key, size_t cap)
{
    for (size_t i = 0; i < sizeof N64_SERIES / sizeof N64_SERIES[0]; i++) {
        const N64Entry *e = &N64_SERIES[i];
        if (!matches(key, e->needle)) continue;
        char out[KEY_TMP_MAX];
        int n = snprintf(out, sizeof out, "%s %s %s", e->series, e->release, key);
        if (n < 0) return;
        snprintf(key, cap, "%s", out);
        return;
    }
}

void sk_normalize(const char *title, char *out, size_t cap)
{
    char tmp[KEY_TMP_MAX];
    size_t len = drop_tail_article(tmp, drop_tags(title, tmp));

    char *p = tmp;
    while (len && isspace((unsigned char)*p)) { p++; len--; }
    if (len >= 4 && strncasecmp(p, "the", 3) == 0 && isspace((unsigned char)p[3])) p += 3;

    size_t n = 0;
    int pending_space = 0;
    for (; *p && n + 2 < cap; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 0x80 && isalnum(c)) {
            if (pending_space && n) out[n++] = ' ';
            pending_space = 0;
            out[n++] = (char)tolower(c);
        } else {
            pending_space = 1;
        }
    }
    out[n] = '\0';
    file_under_series(out, cap);
}

static int is_digit(char c) { return c >= '0' && c <= '9'; }

/* Compare two digit runs by value without overflow. */
static int cmp_digits(const char *a, size_t la, const char *b, size_t lb)
{
    while (la > 1 && *a == '0') { a++; la--; }
    while (lb > 1 && *b == '0') { b++; lb--; }
    if (la != lb) return la < lb ? -1 : 1;
    int c = memcmp(a, b, la);
    return (c > 0) - (c < 0);
}

int sk_compare(const char *a, const char *b)
{
    while (*a || *b) {
        if (!*a) return -1;
        if (!*b) return 1;
        int da = is_digit(*a), db = is_digit(*b);
        if (da != db) return da ? -1 : 1; /* a number sorts before text */
        const char *ea = a, *eb = b;
        while (*ea && is_digit(*ea) == da) ea++;
        while (*eb && is_digit(*eb) == db) eb++;
        int c;
        if (da) {
            c = cmp_digits(a, (size_t)(ea - a), b, (size_t)(eb - b));
        } else {
            size_t la = (size_t)(ea - a), lb = (size_t)(eb - b);
            c = memcmp(a, b, la < lb ? la : lb);
            if (!c && la != lb) c = la < lb ? -1 : 1;
            c = (c > 0) - (c < 0);
        }
        if (c) return c;
        a = ea;
        b = eb;
    }
    return 0;
}

int sk_order(const char *name_a, const char *key_a, const char *name_b, const char *key_b)
{
    int c = sk_compare(key_a, key_b);
    if (c) return c;
    for (; *name_a && *name_b; name_a++, name_b++) {
        int x = tolower((unsigned char)*name_a), y = tolower((unsigned char)*name_b);
        if (x != y) return x < y ? -1 : 1;
    }
    return (*name_a != 0) - (*name_b != 0);
}
