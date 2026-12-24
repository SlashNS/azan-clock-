// Prayer times, Qibla and Hijri date. Plain C, no hardware.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#ifdef __cplusplus
extern "C" {
#endif

enum { P_FAJR, P_SUNRISE, P_DHUHR, P_ASR, P_MAGHRIB, P_ISHA, P_COUNT };

typedef struct {
    const char *id, *name;                    // short id for the settings, plain name for people
    double fajr, isha;                        // sun angles below the horizon
    int isha_min;                             // minutes after Maghrib instead of an angle
    double maghrib;                           // sun angle, 0 = sunset
    int8_t adj[P_COUNT];                      // minutes the authority adds
    bool round_up;
} prayer_method_t;

extern const prayer_method_t PRAYER_METHODS[];
extern const int PRAYER_METHOD_COUNT;
int prayer_method_find(const char *id);       // -1 if unknown

enum { HL_MIDDLE, HL_SEVENTH, HL_ANGLE };     // rule for far north and south nights

typedef struct {
    double lat, lon;
    int method;                               // index into PRAYER_METHODS
    double fajr_angle, isha_angle;            // used by the "custom" method
    int isha_min;
    bool hanafi;                              // later Asr
    int high_lat;
    int adj[P_COUNT];                         // the user's own minutes
    int hijri_adj;                            // days
} prayer_config_t;

// Times for one civil date, as UTC epoch seconds. False if the place or date makes no sense.
bool prayer_times(const prayer_config_t *c, int year, int month, int day, time_t out[P_COUNT]);

double qibla_bearing(double lat, double lon); // degrees from true north

typedef struct { int year, month, day; } hijri_t;
hijri_t hijri_from_date(int year, int month, int day, int adjust);
extern const char *const HIJRI_MONTHS[12];

int32_t days_from_civil(int y, int m, int d); // days since 1970-01-01
void civil_from_days(int32_t z, int *y, int *m, int *d);
#ifdef __cplusplus
}
#endif
