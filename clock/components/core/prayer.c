#include "prayer.h"
#include <math.h>
#include <string.h>
#include "hijri_table.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define RAD(d) ((d) * M_PI / 180.0)
#define DEG(r) ((r) * 180.0 / M_PI)

// Angles published by each authority. The adj column holds the safety minutes they add.
const prayer_method_t PRAYER_METHODS[] = {
    {"isna",     "ISNA (North America)",            15,   15,   0,   0,   {0, 0, 1, 0, 0, 0}, false},
    {"mwl",      "Muslim World League",             18,   17,   0,   0,   {0, 0, 1, 0, 0, 0}, false},
    {"makkah",   "Umm al-Qura, Makkah",             18.5, 0,    90,  0,   {0, 0, 0, 0, 0, 0}, false},
    {"egypt",    "Egyptian Survey Authority",       19.5, 17.5, 0,   0,   {0, 0, 1, 0, 0, 0}, false},
    {"karachi",  "University of Karachi",           18,   18,   0,   0,   {0, 0, 1, 0, 0, 0}, false},
    {"moon",     "Moonsighting Committee",          18,   18,   0,   0,   {0, 0, 5, 0, 3, 0}, false},
    {"dubai",    "Dubai",                           18.2, 18.2, 0,   0,   {0, -3, 3, 3, 3, 0}, false},
    {"kuwait",   "Kuwait",                          18,   17.5, 0,   0,   {0, 0, 0, 0, 0, 0}, false},
    {"qatar",    "Qatar",                           18,   0,    90,  0,   {0, 0, 0, 0, 0, 0}, false},
    {"turkey",   "Diyanet, Turkey",                 18,   17,   0,   0,   {0, -7, 5, 4, 7, 0}, false},
    {"singapore","MUIS, Singapore",                 20,   18,   0,   0,   {0, 0, 1, 0, 0, 0}, true},
    {"malaysia", "JAKIM, Malaysia",                 20,   18,   0,   0,   {0, 0, 1, 0, 0, 0}, true},
    {"indonesia","Kemenag, Indonesia",              20,   18,   0,   0,   {2, -2, 2, 2, 2, 2}, false},
    {"france",   "Muslims of France (UOIF)",        12,   12,   0,   0,   {0, 0, 1, 0, 0, 0}, false},
    {"morocco",  "Morocco",                         19,   17,   0,   0,   {0, 0, 5, 0, 5, 0}, false},
    {"algeria",  "Algeria",                         18,   17,   0,   0,   {0, 0, 1, 0, 3, 0}, false},
    {"tunisia",  "Tunisia",                         18,   18,   0,   0,   {0, 0, 1, 0, 0, 0}, false},
    {"russia",   "Spiritual Board of Russia",       16,   15,   0,   0,   {0, 0, 1, 0, 0, 0}, false},
    {"tehran",   "Institute of Geophysics, Tehran", 17.7, 14,   0,   4.5, {0, 0, 0, 0, 0, 0}, false},
    {"jafari",   "Shia Ithna-Ashari, Qum",          16,   14,   0,   4,   {0, 0, 0, 0, 0, 0}, false},
    {"custom",   "My own angles",                   18,   17,   0,   0,   {0, 0, 0, 0, 0, 0}, false},
};
const int PRAYER_METHOD_COUNT = sizeof PRAYER_METHODS / sizeof *PRAYER_METHODS;
int prayer_method_find(const char *id) {
    for (int i = 0; i < PRAYER_METHOD_COUNT; i++) if (!strcmp(PRAYER_METHODS[i].id, id)) return i;
    return -1;
}

// ---- calendar ----
int32_t days_from_civil(int y, int m, int d) {
    y -= m <= 2;
    const int32_t era = (y >= 0 ? y : y - 399) / 400;
    const uint32_t yoe = (uint32_t)(y - era * 400), doy = (153u * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097 + (int32_t)(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}
void civil_from_days(int32_t z, int *y, int *m, int *d) {
    z += 719468;
    const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
    const uint32_t doe = (uint32_t)(z - era * 146097), yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1); *m = (int)(mp < 10 ? mp + 3 : mp - 9); *y = (int)yoe + era * 400 + (*m <= 2);
}

// ---- where the sun is (Meeus, Astronomical Algorithms) ----
static double unwind(double a) { return a - 360.0 * floor(a / 360.0); }
static double shift180(double a) { return a >= -180 && a <= 180 ? a : a - 360.0 * round(a / 360.0); }
static double to_scale(double v, double max) { return v - max * floor(v / max); }

typedef struct { double decl, ra, sidereal; } sun_t;
static sun_t sun_at(double jd) {
    double T = (jd - 2451545.0) / 36525.0;
    double L0 = unwind(280.4664567 + 36000.76983 * T + 0.0003032 * T * T);
    double Lp = unwind(218.3165 + 481267.8813 * T);
    double Om = unwind(125.04452 - 1934.136261 * T + 0.0020708 * T * T + T * T * T / 450000);
    double M = unwind(357.52911 + 35999.05029 * T - 0.0001537 * T * T), Mr = RAD(M);
    double C = (1.914602 - 0.004817 * T - 0.000014 * T * T) * sin(Mr) + (0.019993 - 0.000101 * T) * sin(2 * Mr) + 0.000289 * sin(3 * Mr);
    double O = 125.04 - 1934.136 * T, lam = RAD(unwind(L0 + C - 0.00569 - 0.00478 * sin(RAD(O))));
    double JD = T * 36525 + 2451545.0;
    double th0 = unwind(280.46061837 + 360.98564736629 * (JD - 2451545) + 0.000387933 * T * T - T * T * T / 38710000);
    double dpsi = (-17.2 / 3600) * sin(RAD(Om)) - (1.32 / 3600) * sin(2 * RAD(L0)) - (0.23 / 3600) * sin(2 * RAD(Lp)) + (0.21 / 3600) * sin(2 * RAD(Om));
    double deps = (9.2 / 3600) * cos(RAD(Om)) + (0.57 / 3600) * cos(2 * RAD(L0)) + (0.10 / 3600) * cos(2 * RAD(Lp)) - (0.09 / 3600) * cos(2 * RAD(Om));
    double e0 = 23.439291 - 0.013004167 * T - 0.0000001639 * T * T + 0.0000005036 * T * T * T, ea = RAD(e0 + 0.00256 * cos(RAD(O)));
    sun_t s = { DEG(asin(sin(ea) * sin(lam))), unwind(DEG(atan2(cos(ea) * sin(lam), cos(lam)))), th0 + dpsi * 3600 * cos(RAD(e0 + deps)) / 3600 };
    return s;
}
static double interp(double y2, double y1, double y3, double n) { double a = y2 - y1, b = y3 - y2; return y2 + (n / 2) * (a + b + n * (b - a)); }
static double interp_ang(double y2, double y1, double y3, double n) { double a = unwind(y2 - y1), b = unwind(y3 - y2); return y2 + (n / 2) * (a + b + n * (b - a)); }
typedef struct { sun_t p, s, n; double lat, lon, m0, transit; } day_t;
static day_t day_at(double jd, double lat, double lon) {
    day_t d = { sun_at(jd - 1), sun_at(jd), sun_at(jd + 1), lat, lon, 0, 0 };
    double Lw = -lon; d.m0 = to_scale((d.s.ra + Lw - d.s.sidereal) / 360, 1);
    double want = (12 - lon / 15) / 24;  // near the date line, stay on the same calendar day
    if (d.m0 - want > 0.5) d.m0 -= 1; else if (want - d.m0 > 0.5) d.m0 += 1;
    double th = unwind(d.s.sidereal + 360.985647 * d.m0), a = unwind(interp_ang(d.s.ra, d.p.ra, d.n.ra, d.m0)), H = shift180(th - Lw - a);
    d.transit = (d.m0 + H / -360) * 24; return d;
}
// Hour (UTC, can run past 24) when the sun is h0 degrees up. NaN if it never is.
static double hour_angle(const day_t *d, double h0, bool after) {
    double Lw = -d->lon, H0 = DEG(acos((sin(RAD(h0)) - sin(RAD(d->lat)) * sin(RAD(d->s.decl))) / (cos(RAD(d->lat)) * cos(RAD(d->s.decl)))));
    double m = after ? d->m0 + H0 / 360 : d->m0 - H0 / 360, th = unwind(d->s.sidereal + 360.985647 * m);
    double a = unwind(interp_ang(d->s.ra, d->p.ra, d->n.ra, m)), dl = interp(d->s.decl, d->p.decl, d->n.decl, m), H = th - Lw - a;
    double h = DEG(asin(sin(RAD(d->lat)) * sin(RAD(dl)) + cos(RAD(d->lat)) * cos(RAD(dl)) * cos(RAD(H))));
    return (m + (h - h0) / (360 * cos(RAD(dl)) * cos(RAD(d->lat)) * sin(RAD(H)))) * 24;
}

// Moonsighting Committee: twilight follows latitude and season
static double season(int dyy, double a, double b, double c, double d) {
    if (dyy < 91) return a + (b - a) / 91.0 * dyy;
    if (dyy < 137) return b + (c - b) / 46.0 * (dyy - 91);
    if (dyy < 183) return c + (d - c) / 46.0 * (dyy - 137);
    if (dyy < 229) return d + (c - d) / 46.0 * (dyy - 183);
    if (dyy < 275) return c + (b - c) / 46.0 * (dyy - 229);
    return b + (a - b) / 91.0 * (dyy - 275);
}
static int days_since_solstice(int doy, int year, double lat) {
    int leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0, n = 366 - !leap, r;
    if (lat >= 0) { r = doy + 10; if (r >= n) r -= n; } else { r = doy - (leap ? 173 : 172); if (r < 0) r += n; }
    return r;
}

bool prayer_times(const prayer_config_t *c, int year, int month, int day, time_t out[P_COUNT]) {
    if (!(fabs(c->lat) <= 90) || !(fabs(c->lon) <= 180) || c->method < 0 || c->method >= PRAYER_METHOD_COUNT || year < 2000 || year > 2099) return false;
    prayer_method_t m = PRAYER_METHODS[c->method];
    if (!strcmp(m.id, "custom")) { m.fajr = c->fajr_angle; m.isha = c->isha_angle; m.isha_min = c->isha_min; }
    int32_t dn = days_from_civil(year, month, day); double jd = dn + 2440587.5, lat = c->lat;
    day_t d, t; double rise, set, rise2, asr;
    for (;;) {  // where the sun never rises or sets today, use the nearest latitude where it does
        d = day_at(jd, lat, c->lon); t = day_at(jd + 1, lat, c->lon);
        rise = hour_angle(&d, -50.0 / 60, false); set = hour_angle(&d, -50.0 / 60, true); rise2 = hour_angle(&t, -50.0 / 60, false);
        double tg = fabs(lat - d.s.decl), inv = (c->hanafi ? 2 : 1) + tan(RAD(tg)); asr = hour_angle(&d, DEG(atan(1 / inv)), true);
        if (!isnan(rise) && !isnan(set) && !isnan(rise2) && !isnan(asr)) break;
        if (fabs(lat) <= 50) return false;
        lat -= lat > 0 ? 0.5 : -0.5;
    }
    double night = rise2 + 24 - set, pf = 0.5, pi = 0.5;
    if (c->high_lat == HL_SEVENTH) pf = pi = 1.0 / 7; else if (c->high_lat == HL_ANGLE) { pf = m.fajr / 60; pi = m.isha / 60; }
    bool moon = !strcmp(m.id, "moon"); int32_t jan1 = days_from_civil(year, 1, 1); int dyy = days_since_solstice(dn - jan1 + 1, year, lat); double al = fabs(lat);
    double fajr = hour_angle(&d, -m.fajr, false), safe = rise - pf * night;
    if (moon) { if (lat >= 55) fajr = rise - night / 7; safe = rise - round(60 * season(dyy, 75 + 28.65 / 55 * al, 75 + 19.44 / 55 * al, 75 + 32.74 / 55 * al, 75 + 48.1 / 55 * al)) / 3600; }
    if (isnan(fajr) || safe > fajr) fajr = safe;
    double isha;
    if (m.isha_min > 0) {
        int im = m.isha_min;  // Umm al-Qura gives 30 more minutes in Ramadan
        if (!strcmp(m.id, "makkah") && hijri_from_date(year, month, day, c->hijri_adj).month == 9) im = 120;
        isha = set + im / 60.0;
    } else {
        isha = hour_angle(&d, -m.isha, true); safe = set + pi * night;
        if (moon) { if (lat >= 55) isha = set + night / 7; safe = set + round(60 * season(dyy, 75 + 25.6 / 55 * al, 75 + 2.05 / 55 * al, 75 - 9.21 / 55 * al, 75 + 6.14 / 55 * al)) / 3600; }
        if (isnan(isha) || safe < isha) isha = safe;
    }
    double mag = set;
    if (m.maghrib > 0) { double q = hour_angle(&d, -m.maghrib, true); if (!isnan(q) && q > set && isha > q) mag = q; }
    double h[P_COUNT] = { fajr, rise, d.transit, asr, mag, isha };
    for (int i = 0; i < P_COUNT; i++) {
        double s = floor(h[i] * 3600 + 1e-6);  // whole seconds first, then whole minutes
        double mi = m.round_up ? ceil(s / 60) : floor(s / 60 + 0.5);
        out[i] = (time_t)dn * 86400 + (time_t)((mi + m.adj[i] + c->adj[i]) * 60);
    }
    return true;
}

double qibla_bearing(double lat, double lon) {
    const double KA = 21.4225241, KO = 39.8261818;
    double t1 = sin(RAD(KO) - RAD(lon)), t2 = cos(RAD(lat)) * tan(RAD(KA)), t3 = sin(RAD(lat)) * cos(RAD(KO) - RAD(lon));
    return unwind(DEG(atan2(t1, t2 - t3)));
}

// ---- Hijri, Umm al-Qura calendar ----
const char *const HIJRI_MONTHS[12] = {"Muharram", "Safar", "Rabi al-Awwal", "Rabi al-Thani", "Jumada al-Ula", "Jumada al-Akhirah",
    "Rajab", "Sha'ban", "Ramadan", "Shawwal", "Dhul-Qi'dah", "Dhul-Hijjah"};
hijri_t hijri_from_date(int year, int month, int day, int adjust) {
    int32_t n = days_from_civil(year, month, day) + adjust - HIJRI_FIRST_DAY;
    if (n >= 0) for (int y = 0; y < HIJRI_YEARS; y++) for (int m = 0; m < 12; m++) {
        int len = 29 + ((HIJRI_LONG[y] >> m) & 1);
        if (n < len) return (hijri_t){ HIJRI_FIRST_YEAR + y, m + 1, n + 1 };
        n -= len;
    }
    // outside the table: the arithmetic calendar, right to about a day
    int32_t k = days_from_civil(year, month, day) + adjust + 492149;  // days since 1 Muharram 1 AH, plus one
    int32_t y = (30 * k + 10646) / 10631, r = k - (354 * (y - 1) + (3 + 11 * y) / 30) - 1; int m = (int)ceil((r + 0.5) / 29.5); if (m < 1) m = 1; if (m > 12) m = 12;
    return (hijri_t){ y, m, r - (int)ceil(29.5 * (m - 1)) + 1 };
}
