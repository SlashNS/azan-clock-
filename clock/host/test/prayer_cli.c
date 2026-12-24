// reads "method hanafi high lat lon y m d" lines, prints six epochs, qibla, hijri
#include <stdio.h>
#include <string.h>
#include "prayer.h"
int main(void) {
    char id[16]; int han, hl, y, m, d; prayer_config_t c = {0};
    while (scanf("%15s %d %d %lf %lf %d %d %d", id, &han, &hl, &c.lat, &c.lon, &y, &m, &d) == 8) {
        c.method = prayer_method_find(id); c.hanafi = han; c.high_lat = hl; time_t t[6]; bool ok = prayer_times(&c, y, m, d, t); hijri_t h = hijri_from_date(y, m, d, 0);
        printf("%d", ok); for (int i = 0; i < 6; i++) printf(" %lld", ok ? (long long)t[i] : 0LL); printf(" %.6f %d-%d-%d\n", qibla_bearing(c.lat, c.lon), h.year, h.month, h.day);
    }
}
