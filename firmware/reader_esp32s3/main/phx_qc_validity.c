/*
 * Polaris One — QC validity policy (clean-room, C-142). See phx_qc_validity.h.
 */

#include "phx_qc_validity.h"

#include <stdio.h>

bool phx_is_leap_year(int16_t year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static uint8_t days_in_month(int16_t year, uint8_t month) {
    static const uint8_t dim[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
    if (month < 1 || month > 12) return 0;
    if (month == 2 && phx_is_leap_year(year)) return 29;
    return dim[month - 1];
}

bool phx_civil_date_valid(phx_civil_date_t d) {
    if (d.year < 1970 || d.year > 9999) return false;
    if (d.month < 1 || d.month > 12) return false;
    uint8_t dim = days_in_month(d.year, d.month);
    return d.day >= 1 && d.day <= dim;
}

/* Howard Hinnant's days_from_civil (public domain). Days since 1970-01-01. */
int64_t phx_days_from_civil(phx_civil_date_t d) {
    int year = d.year;
    unsigned m = d.month;
    unsigned day = d.day;
    year -= (m <= 2);
    int64_t era = (year >= 0 ? year : year - 399) / 400;
    unsigned yoe = (unsigned)(year - era * 400);                 /* [0, 399] */
    unsigned doy = (153u * (m + (m > 2 ? -3u : 9u)) + 2u) / 5u + day - 1u; /* [0, 365] */
    unsigned doe = yoe * 365u + yoe / 4u - yoe / 100u + doy;     /* [0, 146096] */
    return era * 146097 + (int64_t)doe - 719468;
}

phx_civil_date_t phx_civil_add_one_year(phx_civil_date_t d) {
    phx_civil_date_t r = d;
    r.year = (int16_t)(d.year + 1);
    /* the only date that does not survive +1 year is Feb 29 in a leap year */
    if (d.month == 2 && d.day == 29 && !phx_is_leap_year(r.year)) {
        r.day = 28;
    }
    return r;
}

phx_civil_date_t phx_qc_validity_record(phx_civil_date_t prev_valid_until,
                                        phx_civil_date_t qc_date,
                                        bool qc_passed) {
    if (qc_passed && phx_civil_date_valid(qc_date)) {
        return phx_civil_add_one_year(qc_date);
    }
    return prev_valid_until;   /* a failed/invalid QC never extends validity */
}

phx_qc_validity_t phx_qc_validity_evaluate(phx_civil_date_t qc_date,
                                           phx_civil_date_t valid_until,
                                           phx_civil_date_t today,
                                           phx_qc_source_t source,
                                           int32_t expiring_threshold_days) {
    phx_qc_validity_t v;
    v.qc_date = qc_date;
    v.valid_until = valid_until;
    v.source = source;
    v.days_remaining = 0;
    v.status = PHX_QC_VALIDITY_UNKNOWN;

    int32_t threshold = (expiring_threshold_days > 0)
                            ? expiring_threshold_days
                            : PHX_QC_VALIDITY_EXPIRING_DAYS_DEFAULT;

    if (!phx_civil_date_valid(today)) {
        v.status = PHX_QC_VALIDITY_UNKNOWN;   /* RTC unknown -> never a silent PASS */
        return v;
    }
    if (!phx_civil_date_valid(valid_until)) {
        v.status = PHX_QC_VALIDITY_EXPIRED;   /* no QC on record -> must run QC */
        return v;
    }

    int64_t rem = phx_days_from_civil(valid_until) - phx_days_from_civil(today);
    if (rem < -2147483647LL) rem = -2147483647LL;
    if (rem >  2147483647LL) rem =  2147483647LL;
    v.days_remaining = (int32_t)rem;

    if (rem < 0) {
        v.status = PHX_QC_VALIDITY_EXPIRED;
    } else if (rem <= threshold) {
        v.status = PHX_QC_VALIDITY_EXPIRING_SOON;
    } else {
        v.status = PHX_QC_VALIDITY_VALID;
    }
    return v;
}

void phx_civil_date_str(phx_civil_date_t d, char *buf, int cap) {
    if (!buf || cap <= 0) return;
    if (!phx_civil_date_valid(d)) { buf[0] = '\0'; return; }
    snprintf(buf, cap, "%04d-%02u-%02u", (int)d.year, (unsigned)d.month, (unsigned)d.day);
}

int phx_qc_validity_to_json(const phx_qc_validity_t *v, char *buf, int cap) {
    if (!v || !buf || cap <= 0) return -1;
    char qc[16], vu[16];
    phx_civil_date_str(v->qc_date, qc, (int)sizeof(qc));
    phx_civil_date_str(v->valid_until, vu, (int)sizeof(vu));
    int n = snprintf(buf, cap,
                     "{\"qcDate\":\"%s\",\"validUntil\":\"%s\",\"status\":\"%s\","
                     "\"daysRemaining\":%d,\"source\":\"%s\"}",
                     qc, vu,
                     phx_qc_validity_status_str(v->status),
                     (int)v->days_remaining,
                     phx_qc_source_str(v->source));
    if (n < 0 || n >= cap) { buf[cap - 1] = '\0'; return -1; }
    return n;
}

const char *phx_qc_validity_status_str(phx_qc_validity_status_t s) {
    switch (s) {
        case PHX_QC_VALIDITY_VALID:         return "valid";
        case PHX_QC_VALIDITY_EXPIRING_SOON: return "expiring_soon";
        case PHX_QC_VALIDITY_EXPIRED:       return "expired";
        default:                            return "unknown";
    }
}

const char *phx_qc_source_str(phx_qc_source_t s) {
    switch (s) {
        case PHX_QC_SOURCE_FACTORY:  return "factory_qc";
        case PHX_QC_SOURCE_PERIODIC: return "periodic_qc";
        case PHX_QC_SOURCE_SERVICE:  return "service_qc";
        default:                     return "none";
    }
}
