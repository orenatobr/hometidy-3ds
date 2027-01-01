#include "tz.h"

#include <string.h>

/* Every zone a 3DS country can land in. Zones that behave the same share a representative
 * name; names that differ only by city exist so a multi-zone country lists real places.
 * The rules below are the ones in force since 2023 (tests/tz_golden.h checks them against
 * the IANA database for 2026-2036). ponytail: rules are code, not data, so a country that
 * changes its daylight saving needs a release. Add a tzdata reader if that ever bites.
 */
enum {
    Z_UTC, Z_LONDON, Z_AZORES, Z_PARIS, Z_CANARY, Z_ATHENS, Z_LAGOS, Z_MAPUTO, Z_CAIRO, Z_MOSCOW, Z_DUBAI, Z_KOLKATA,
    Z_BANGKOK, Z_JAKARTA, Z_MAKASSAR, Z_JAYAPURA, Z_SHANGHAI, Z_TOKYO,
    Z_SYDNEY, Z_BRISBANE, Z_ADELAIDE, Z_DARWIN, Z_PERTH, Z_AUCKLAND,
    Z_AST, Z_SAO_PAULO, Z_MANAUS, Z_RIO_BRANCO, Z_NORONHA,
    Z_NEW_YORK, Z_CHICAGO, Z_DENVER, Z_PHOENIX, Z_LOS_ANGELES, Z_ANCHORAGE, Z_HONOLULU,
    Z_TORONTO, Z_HALIFAX, Z_ST_JOHNS, Z_WINNIPEG, Z_REGINA, Z_EDMONTON, Z_VANCOUVER,
    Z_MEXICO_CITY, Z_CANCUN, Z_HERMOSILLO, Z_TIJUANA, Z_PANAMA,
    Z_SANTIAGO, Z_PUNTA_ARENAS, Z_EASTER,
    Z_KALININGRAD, Z_SAMARA, Z_YEKATERINBURG, Z_OMSK, Z_KRASNOYARSK, Z_IRKUTSK, Z_YAKUTSK, Z_VLADIVOSTOK, Z_MAGADAN,
    Z_KAMCHATKA,
};

static const TzZone ZONES[] = {
    [Z_UTC] = {"Africa/Abidjan", 0, RULE_NONE},
    [Z_LONDON] = {"Europe/London", 0, RULE_EU},
    [Z_AZORES] = {"Atlantic/Azores", -60, RULE_EU},
    [Z_PARIS] = {"Europe/Paris", 60, RULE_EU},
    [Z_CANARY] = {"Atlantic/Canary", 0, RULE_EU},
    [Z_ATHENS] = {"Europe/Athens", 120, RULE_EU},
    [Z_LAGOS] = {"Africa/Lagos", 60, RULE_NONE},
    [Z_MAPUTO] = {"Africa/Maputo", 120, RULE_NONE},
    [Z_CAIRO] = {"Africa/Cairo", 120, RULE_EG},
    [Z_MOSCOW] = {"Europe/Moscow", 180, RULE_NONE},
    [Z_DUBAI] = {"Asia/Dubai", 240, RULE_NONE},
    [Z_KOLKATA] = {"Asia/Kolkata", 330, RULE_NONE},
    [Z_BANGKOK] = {"Asia/Bangkok", 420, RULE_NONE},
    [Z_JAKARTA] = {"Asia/Jakarta", 420, RULE_NONE},
    [Z_MAKASSAR] = {"Asia/Makassar", 480, RULE_NONE},
    [Z_JAYAPURA] = {"Asia/Jayapura", 540, RULE_NONE},
    [Z_SHANGHAI] = {"Asia/Shanghai", 480, RULE_NONE},
    [Z_TOKYO] = {"Asia/Tokyo", 540, RULE_NONE},
    [Z_SYDNEY] = {"Australia/Sydney", 600, RULE_AU},
    [Z_BRISBANE] = {"Australia/Brisbane", 600, RULE_NONE},
    [Z_ADELAIDE] = {"Australia/Adelaide", 570, RULE_AU},
    [Z_DARWIN] = {"Australia/Darwin", 570, RULE_NONE},
    [Z_PERTH] = {"Australia/Perth", 480, RULE_NONE},
    [Z_AUCKLAND] = {"Pacific/Auckland", 720, RULE_NZ},
    [Z_AST] = {"America/Puerto_Rico", -240, RULE_NONE},
    [Z_SAO_PAULO] = {"America/Sao_Paulo", -180, RULE_NONE},
    [Z_MANAUS] = {"America/Manaus", -240, RULE_NONE},
    [Z_RIO_BRANCO] = {"America/Rio_Branco", -300, RULE_NONE},
    [Z_NORONHA] = {"America/Noronha", -120, RULE_NONE},
    [Z_NEW_YORK] = {"America/New_York", -300, RULE_US},
    [Z_CHICAGO] = {"America/Chicago", -360, RULE_US},
    [Z_DENVER] = {"America/Denver", -420, RULE_US},
    [Z_PHOENIX] = {"America/Phoenix", -420, RULE_NONE},
    [Z_LOS_ANGELES] = {"America/Los_Angeles", -480, RULE_US},
    [Z_ANCHORAGE] = {"America/Anchorage", -540, RULE_US},
    [Z_HONOLULU] = {"Pacific/Honolulu", -600, RULE_NONE},
    [Z_TORONTO] = {"America/Toronto", -300, RULE_US},
    [Z_HALIFAX] = {"America/Halifax", -240, RULE_US},
    [Z_ST_JOHNS] = {"America/St_Johns", -210, RULE_US},
    [Z_WINNIPEG] = {"America/Winnipeg", -360, RULE_CA26},
    [Z_REGINA] = {"America/Regina", -360, RULE_NONE},
    [Z_EDMONTON] = {"America/Edmonton", -420, RULE_CA26},
    [Z_VANCOUVER] = {"America/Vancouver", -480, RULE_CA26},
    [Z_MEXICO_CITY] = {"America/Mexico_City", -360, RULE_NONE},
    [Z_CANCUN] = {"America/Cancun", -300, RULE_NONE},
    [Z_HERMOSILLO] = {"America/Hermosillo", -420, RULE_NONE},
    [Z_TIJUANA] = {"America/Tijuana", -480, RULE_US},
    [Z_PANAMA] = {"America/Panama", -300, RULE_NONE},
    [Z_SANTIAGO] = {"America/Santiago", -240, RULE_CL},
    [Z_PUNTA_ARENAS] = {"America/Punta_Arenas", -180, RULE_NONE},
    [Z_EASTER] = {"Pacific/Easter", -360, RULE_CL},
    [Z_KALININGRAD] = {"Europe/Kaliningrad", 120, RULE_NONE},
    [Z_SAMARA] = {"Europe/Samara", 240, RULE_NONE},
    [Z_YEKATERINBURG] = {"Asia/Yekaterinburg", 300, RULE_NONE},
    [Z_OMSK] = {"Asia/Omsk", 360, RULE_NONE},
    [Z_KRASNOYARSK] = {"Asia/Krasnoyarsk", 420, RULE_NONE},
    [Z_IRKUTSK] = {"Asia/Irkutsk", 480, RULE_NONE},
    [Z_YAKUTSK] = {"Asia/Yakutsk", 540, RULE_NONE},
    [Z_VLADIVOSTOK] = {"Asia/Vladivostok", 600, RULE_NONE},
    [Z_MAGADAN] = {"Asia/Magadan", 660, RULE_NONE},
    [Z_KAMCHATKA] = {"Asia/Kamchatka", 720, RULE_NONE},
};

/* Country codes and order from https://www.3dbrew.org/wiki/Country_Code_List. The first zone of a
 * country is its default. */
#define C(id, iso, ...) {id, iso, (uint8_t)sizeof((const uint8_t[]){__VA_ARGS__}), {__VA_ARGS__}}
static const TzCountry COUNTRIES[] = {
    C(1, "JP", Z_TOKYO),
    C(8, "AI", Z_AST), C(9, "AG", Z_AST), C(10, "AR", Z_SAO_PAULO), C(11, "AW", Z_AST), C(12, "BS", Z_NEW_YORK),
    C(13, "BB", Z_AST), C(14, "BZ", Z_MEXICO_CITY), C(15, "BO", Z_AST),
    C(16, "BR", Z_SAO_PAULO, Z_MANAUS, Z_RIO_BRANCO, Z_NORONHA),
    C(17, "VG", Z_AST),
    C(18, "CA", Z_TORONTO, Z_HALIFAX, Z_ST_JOHNS, Z_WINNIPEG, Z_REGINA, Z_EDMONTON, Z_VANCOUVER),
    C(19, "KY", Z_PANAMA),
    C(20, "CL", Z_SANTIAGO, Z_PUNTA_ARENAS, Z_EASTER),
    C(21, "CO", Z_PANAMA), C(22, "CR", Z_MEXICO_CITY), C(23, "DM", Z_AST), C(24, "DO", Z_AST), C(25, "EC", Z_PANAMA),
    C(26, "SV", Z_MEXICO_CITY), C(27, "GF", Z_SAO_PAULO), C(28, "GD", Z_AST), C(29, "GP", Z_AST),
    C(30, "GT", Z_MEXICO_CITY), C(31, "GY", Z_AST), C(32, "HT", Z_NEW_YORK), C(33, "HN", Z_MEXICO_CITY),
    C(34, "JM", Z_PANAMA), C(35, "MQ", Z_AST),
    C(36, "MX", Z_MEXICO_CITY, Z_CANCUN, Z_HERMOSILLO, Z_TIJUANA),
    C(37, "MS", Z_AST), C(38, "AN", Z_AST), C(39, "NI", Z_MEXICO_CITY), C(40, "PA", Z_PANAMA), C(41, "PY", Z_SAO_PAULO),
    C(42, "PE", Z_PANAMA), C(43, "KN", Z_AST), C(44, "LC", Z_AST), C(45, "VC", Z_AST), C(46, "SR", Z_SAO_PAULO),
    C(47, "TT", Z_AST), C(48, "TC", Z_NEW_YORK),
    C(49, "US", Z_NEW_YORK, Z_CHICAGO, Z_DENVER, Z_PHOENIX, Z_LOS_ANGELES, Z_ANCHORAGE, Z_HONOLULU),
    C(50, "UY", Z_SAO_PAULO), C(51, "VI", Z_AST), C(52, "VE", Z_AST),
    C(64, "AL", Z_PARIS), C(65, "AU", Z_SYDNEY, Z_ADELAIDE, Z_BRISBANE, Z_DARWIN, Z_PERTH), C(66, "AT", Z_PARIS),
    C(67, "BE", Z_PARIS), C(68, "BA", Z_PARIS), C(69, "BW", Z_MAPUTO), C(70, "BG", Z_ATHENS), C(71, "HR", Z_PARIS),
    C(72, "CY", Z_ATHENS), C(73, "CZ", Z_PARIS), C(74, "DK", Z_PARIS), C(75, "EE", Z_ATHENS), C(76, "FI", Z_ATHENS),
    C(77, "FR", Z_PARIS), C(78, "DE", Z_PARIS), C(79, "GR", Z_ATHENS), C(80, "HU", Z_PARIS), C(81, "IS", Z_UTC),
    C(82, "IE", Z_LONDON), C(83, "IT", Z_PARIS), C(84, "LV", Z_ATHENS), C(85, "LS", Z_MAPUTO), C(86, "LI", Z_PARIS),
    C(87, "LT", Z_ATHENS), C(88, "LU", Z_PARIS), C(89, "MK", Z_PARIS), C(90, "MT", Z_PARIS), C(91, "ME", Z_PARIS),
    C(92, "MZ", Z_MAPUTO), C(93, "NA", Z_MAPUTO), C(94, "NL", Z_PARIS), C(95, "NZ", Z_AUCKLAND), C(96, "NO", Z_PARIS),
    C(97, "PL", Z_PARIS), C(98, "PT", Z_LONDON, Z_AZORES), C(99, "RO", Z_ATHENS),
    C(100, "RU", Z_MOSCOW, Z_KALININGRAD, Z_SAMARA, Z_YEKATERINBURG, Z_OMSK, Z_KRASNOYARSK, Z_IRKUTSK, Z_YAKUTSK,
      Z_VLADIVOSTOK, Z_MAGADAN, Z_KAMCHATKA),
    C(101, "RS", Z_PARIS), C(102, "SK", Z_PARIS), C(103, "SI", Z_PARIS), C(104, "ZA", Z_MAPUTO),
    C(105, "ES", Z_PARIS, Z_CANARY), C(106, "SZ", Z_MAPUTO), C(107, "SE", Z_PARIS), C(108, "CH", Z_PARIS),
    C(109, "TR", Z_MOSCOW), C(110, "GB", Z_LONDON), C(111, "ZM", Z_MAPUTO), C(112, "ZW", Z_MAPUTO),
    C(113, "AZ", Z_DUBAI), C(114, "MR", Z_UTC), C(115, "ML", Z_UTC), C(116, "NE", Z_LAGOS), C(117, "TD", Z_LAGOS),
    C(118, "SD", Z_MAPUTO), C(119, "ER", Z_MOSCOW), C(120, "DJ", Z_MOSCOW), C(121, "SO", Z_MOSCOW),
    C(122, "AD", Z_PARIS), C(123, "GI", Z_PARIS), C(124, "GG", Z_LONDON), C(125, "IM", Z_LONDON),
    C(126, "JE", Z_LONDON), C(127, "MC", Z_PARIS),
    C(128, "TW", Z_SHANGHAI), C(136, "KR", Z_TOKYO), C(144, "HK", Z_SHANGHAI), C(145, "MO", Z_SHANGHAI),
    C(152, "ID", Z_JAKARTA, Z_MAKASSAR, Z_JAYAPURA), C(153, "SG", Z_SHANGHAI), C(154, "TH", Z_BANGKOK),
    C(155, "PH", Z_SHANGHAI), C(156, "MY", Z_SHANGHAI), C(160, "CN", Z_SHANGHAI),
    C(168, "AE", Z_DUBAI), C(169, "IN", Z_KOLKATA), C(170, "EG", Z_CAIRO), C(171, "OM", Z_DUBAI),
    C(172, "QA", Z_MOSCOW), C(173, "KW", Z_MOSCOW), C(174, "SA", Z_MOSCOW), C(175, "SY", Z_MOSCOW),
    C(176, "BH", Z_MOSCOW), C(177, "JO", Z_MOSCOW),
    C(184, "SM", Z_PARIS), C(185, "VA", Z_PARIS), C(186, "BM", Z_HALIFAX),
};
#undef C

enum { SUN = 0, THU = 4, FRI = 5 };

static int64_t floor_div(int64_t a, int64_t b) { return a / b - (a % b < 0); }

/* Days since 1970-01-01 of a civil date (proleptic Gregorian). */
static int64_t days_from_civil(int64_t y, int m, int d)
{
    y -= m <= 2;
    int64_t era = floor_div(y, 400), yoe = y - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

static int year_of_days(int64_t z)
{
    z += 719468;
    int64_t era = floor_div(z, 146097), doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int64_t mp = (5 * doy + 2) / 153;
    return (int)(yoe + era * 400 + (mp >= 10));
}

static int weekday(int64_t days) { return (int)(((days + 4) % 7 + 7) % 7); }

/* First date on or after y-m-d that falls on weekday @p dow, as days since 1970. */
static int64_t on_or_after(int y, int m, int d, int dow)
{
    int64_t base = days_from_civil(y, m, d);
    return base + (dow - weekday(base) + 7) % 7;
}

static int64_t last_dow(int y, int m, int dow)
{
    int64_t last = (m == 12 ? days_from_civil(y + 1, 1, 1) : days_from_civil(y, m + 1, 1)) - 1;
    return last - (weekday(last) - dow + 7) % 7;
}

/* Is daylight saving in effect at UTC second @p t? Every boundary is worked out in UTC. */
static bool dst_active(const TzZone *z, int64_t t)
{
    if (z->rule == RULE_NONE) return false;
    const int64_t std = z->std_min * 60LL, H = 3600, D = 86400;
    int y = year_of_days(floor_div(t + std, D));
    int64_t s, e;
    bool south = false;
    switch (z->rule) {
    case RULE_EU: /* last Sunday of March to last Sunday of October, 01:00 UTC */
        s = last_dow(y, 3, SUN) * D + H;
        e = last_dow(y, 10, SUN) * D + H;
        break;
    case RULE_CA26:
    case RULE_US: /* 2nd Sunday of March, 02:00 standard, to 1st Sunday of November, 02:00 daylight */
        s = on_or_after(y, 3, 8, SUN) * D + 2 * H - std;
        e = on_or_after(y, 11, 1, SUN) * D + 2 * H - (std + H);
        break;
    case RULE_EG: /* last Friday of April, 00:00, to last Thursday of October, 24:00 */
        s = last_dow(y, 4, FRI) * D - std;
        e = (last_dow(y, 10, THU) + 1) * D - (std + H);
        break;
    case RULE_AU: /* 1st Sunday of October to 1st Sunday of April, 02:00 standard */
        south = true;
        s = on_or_after(y, 10, 1, SUN) * D + 2 * H - std;
        e = on_or_after(y, 4, 1, SUN) * D + 2 * H - std;
        break;
    case RULE_NZ: /* last Sunday of September to 1st Sunday of April, 02:00 standard */
        south = true;
        s = last_dow(y, 9, SUN) * D + 2 * H - std;
        e = on_or_after(y, 4, 1, SUN) * D + 2 * H - std;
        break;
    case RULE_CL: /* 1st Sunday on or after Sep 2, 04:00 UTC, to 1st Sunday on or after Apr 2, 03:00 UTC */
        south = true;
        s = on_or_after(y, 9, 2, SUN) * D + 4 * H;
        e = on_or_after(y, 4, 2, SUN) * D + 3 * H;
        break;
    default: return false;
    }
    return south ? (t < e || t >= s) : (t >= s && t < e);
}

int tz_offset_min(const TzZone *z, int64_t utc_s, bool *dst)
{
    if (z->rule == RULE_CA26 && utc_s >= days_from_civil(2026, 11, 1) * 86400 + 7200 - (z->std_min + 60) * 60LL) {
        if (dst) *dst = false; /* the zone stays on what used to be its daylight time */
        return z->std_min + 60;
    }
    bool on = dst_active(z, utc_s);
    if (dst) *dst = on;
    return z->std_min + (on ? 60 : 0);
}

size_t tz_country_count(void) { return sizeof COUNTRIES / sizeof *COUNTRIES; }
const TzCountry *tz_country_at(size_t i) { return i < tz_country_count() ? &COUNTRIES[i] : NULL; }

const TzCountry *tz_country(unsigned id)
{
    for (size_t i = 0; i < tz_country_count(); i++)
        if (COUNTRIES[i].id == id) return &COUNTRIES[i];
    return NULL;
}

const TzZone *tz_zone(const TzCountry *c, unsigned i) { return &ZONES[c->zone[i < c->n ? i : 0]]; }

/* State names, lower case, ASCII only (anything else is read as '?'). The first match in the
 * table wins. Only states that lie (all but a few thousand people) inside one zone are listed;
 * zone numbers are the candidate order in COUNTRIES. */
typedef struct {
    uint8_t country;
    const char *key;
    uint8_t zone;
} StateRule;

static const StateRule STATE_RULES[] = {
    /* US: 0 Eastern, 1 Central, 2 Mountain, 3 Arizona, 4 Pacific, 5 Alaska, 6 Hawaii. Washington, D.C. before Washington. */
    {49, "d.c.", 0}, {49, "washington dc", 0}, {49, "columbia", 0}, {49, "connecticut", 0}, {49, "delaware", 0},
    {49, "georgia", 0}, {49, "maine", 0}, {49, "maryland", 0}, {49, "massachusetts", 0}, {49, "michigan", 0},
    {49, "new hampshire", 0}, {49, "new jersey", 0}, {49, "new york", 0}, {49, "carolina", 0}, {49, "ohio", 0},
    {49, "pennsylvania", 0}, {49, "rhode island", 0}, {49, "vermont", 0}, {49, "virginia", 0},
    {49, "alabama", 1}, {49, "arkansas", 1}, {49, "illinois", 1}, {49, "iowa", 1}, {49, "kansas", 1},
    {49, "louisiana", 1}, {49, "minnesota", 1}, {49, "mississippi", 1}, {49, "missouri", 1}, {49, "oklahoma", 1},
    {49, "wisconsin", 1},
    {49, "colorado", 2}, {49, "montana", 2}, {49, "new mexico", 2}, {49, "utah", 2}, {49, "wyoming", 2},
    {49, "arizona", 3},
    {49, "california", 4}, {49, "nevada", 4}, {49, "oregon", 4}, {49, "washington", 4},
    {49, "alaska", 5}, {49, "hawaii", 6},
    /* Canada: 0 Toronto, 1 Halifax, 2 St. John's, 3 Winnipeg, 4 Regina, 5 Edmonton, 6 Vancouver */
    {18, "ontario", 0}, {18, "quebec", 0}, {18, "qu?bec", 0}, {18, "nova scotia", 1}, {18, "new brunswick", 1},
    {18, "prince edward", 1}, {18, "newfoundland", 2}, {18, "manitoba", 3}, {18, "saskatchewan", 4},
    {18, "alberta", 5}, {18, "british columbia", 6},
    /* Australia: 0 Sydney, 1 Adelaide, 2 Brisbane, 3 Darwin, 4 Perth */
    {65, "new south wales", 0}, {65, "victoria", 0}, {65, "tasmania", 0}, {65, "capital territory", 0},
    {65, "south australia", 1}, {65, "queensland", 2}, {65, "northern territory", 3}, {65, "western australia", 4},
    /* Brazil: 1 Manaus, 2 Rio Branco; any other state is Brasilia time */
    {16, "amazonas", 1}, {16, "mato grosso", 1}, {16, "rond", 1}, {16, "roraima", 1}, {16, "acre", 2},
    /* Mexico: 1 Cancun, 2 Hermosillo, 3 Tijuana ("baja california sur" must come first) */
    {36, "quintana roo", 1}, {36, "sonora", 2}, {36, "sinaloa", 2}, {36, "nayarit", 2},
    {36, "baja california sur", 2}, {36, "baja california", 3},
    /* Chile: 1 Punta Arenas */
    {20, "magallanes", 1},
    /* Spain: 1 Canary Islands. Portugal: 1 Azores */
    {105, "canar", 1}, {105, "palmas", 1}, {105, "tenerife", 1},
    {98, "azores", 1}, {98, "acores", 1}, {98, "a?ores", 1},
};

static bool mainland_default(unsigned country)
{
    return country == 105 || country == 98 || country == 16 || country == 36 || country == 20;
}

int tz_zone_of_state(const TzCountry *c, const uint8_t *blk, size_t len)
{
    bool named = false;
    for (size_t e = 0; (e + 1) * 0x80 <= len; e++) {
        char s[65];
        size_t i = 0;
        for (; i < 64; i++) {
            unsigned u = blk[e * 0x80 + 2 * i] | (unsigned)blk[e * 0x80 + 2 * i + 1] << 8;
            if (!u) break;
            s[i] = u < 128 ? (char)(u >= 'A' && u <= 'Z' ? u + 32 : u) : '?';
        }
        s[i] = '\0';
        named |= i > 0;
        for (size_t r = 0; i && r < sizeof STATE_RULES / sizeof *STATE_RULES; r++)
            if (STATE_RULES[r].country == c->id && STATE_RULES[r].zone < c->n && strstr(s, STATE_RULES[r].key))
                return STATE_RULES[r].zone;
    }
    return named && mainland_default(c->id) ? 0 : -1;
}
