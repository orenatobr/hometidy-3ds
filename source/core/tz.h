/** @file tz.h
 *  Time zones for the countries the 3DS offers in System Settings, with daylight saving.
 *
 *  The console only stores a country (config block 0x000B0000, byte 3), so that is the input.
 *  A country has one zone, or a short list when it spans several (US, CA, BR, RU...). The
 *  math is plain C with no libc time zone database, so it gives the same answer on the
 *  console, in CI and on a laptop.
 */
#ifndef HT_TZ_H
#define HT_TZ_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* RULE_CA26: the US rule until 2026-11-01, then daylight time for good (British Columbia, Alberta, Manitoba). */
typedef enum { RULE_NONE, RULE_EU, RULE_US, RULE_AU, RULE_NZ, RULE_CL, RULE_EG, RULE_CA26 } TzRule;

typedef struct {
    const char *name; /* representative IANA name, e.g. "Europe/Paris" */
    int16_t std_min;  /* offset from UTC outside daylight saving, in minutes */
    uint8_t rule;     /* TzRule */
} TzZone;

#define TZ_MAX_ZONES 11

typedef struct {
    uint8_t id;      /* 3DS country code (3dbrew "Country Code List") */
    char iso[3];     /* ISO 3166-1 alpha-2 */
    uint8_t n;       /* number of candidate zones, the first is the default */
    uint8_t zone[TZ_MAX_ZONES];
} TzCountry;

/** Country by 3DS country code, or NULL when the code is not in the list. */
const TzCountry *tz_country(unsigned id);

/** Number of countries and the i-th one (for tests). */
size_t tz_country_count(void);
const TzCountry *tz_country_at(size_t i);

/** Candidate @p i (< c->n) of a country. */
const TzZone *tz_zone(const TzCountry *c, unsigned i);

/** Zone of the state or province set on the console, or -1 when it does not settle the zone.
 *
 *  @p blk is CFG block 0x000B0002: 16 UTF-16 names of 0x80 bytes, one per language (not all
 *  filled). Every name is searched, so the console's language does not matter. For a country
 *  whose zones differ only on a few islands or border regions (ES, PT, BR, MX, CL), any other
 *  state means the default zone. Split states (Texas, Florida...) give -1: the user chooses. */
int tz_zone_of_state(const TzCountry *c, const uint8_t *blk, size_t len);

/** Offset from UTC in minutes at the UTC instant @p utc_s (Unix seconds); @p dst, if not NULL, says
 *  whether daylight saving is in effect. */
int tz_offset_min(const TzZone *z, int64_t utc_s, bool *dst);

#endif
