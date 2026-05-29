#include <stdio.h>
#include <string.h>

#include "phx_qc_validity.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static phx_civil_date_t D(int y, int m, int d) {
    phx_civil_date_t r = { (int16_t)y, (uint8_t)m, (uint8_t)d };
    return r;
}
static bool same(phx_civil_date_t a, phx_civil_date_t b) {
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

static void test_date_primitives(void) {
    expect_true(phx_is_leap_year(2024), "2024 leap");
    expect_true(!phx_is_leap_year(2025), "2025 not leap");
    expect_true(phx_is_leap_year(2000), "2000 leap");
    expect_true(!phx_is_leap_year(1900), "1900 not leap");

    expect_true(phx_civil_date_valid(D(2024, 2, 29)), "2024-02-29 valid");
    expect_true(!phx_civil_date_valid(D(2025, 2, 29)), "2025-02-29 invalid");
    expect_true(!phx_civil_date_valid(D(2026, 13, 1)), "month 13 invalid");
    expect_true(!phx_civil_date_valid(D(0, 0, 0)), "unset date invalid");

    expect_true(phx_days_from_civil(D(1970, 1, 1)) == 0, "epoch day 0");
    expect_true(phx_days_from_civil(D(2000, 1, 1)) == 10957, "2000-01-01 day number");
    expect_true(phx_days_from_civil(D(1970, 1, 2)) - phx_days_from_civil(D(1970, 1, 1)) == 1,
                "one day apart");
}

static void test_pass_extends_one_year(void) {
    phx_civil_date_t vu = phx_qc_validity_record(D(0, 0, 0), D(2026, 5, 29), true);
    expect_true(same(vu, D(2027, 5, 29)), "pass -> valid_until = qc + 1 year");
}

static void test_fail_keeps_previous(void) {
    phx_civil_date_t prev = D(2027, 5, 29);
    phx_civil_date_t vu = phx_qc_validity_record(prev, D(2026, 6, 1), false);
    expect_true(same(vu, prev), "fail -> valid_until unchanged");
    /* invalid qc_date also must not extend */
    vu = phx_qc_validity_record(prev, D(0, 0, 0), true);
    expect_true(same(vu, prev), "invalid qc date -> unchanged");
}

static void test_leap_year_rollover(void) {
    expect_true(same(phx_civil_add_one_year(D(2024, 2, 29)), D(2025, 2, 28)),
                "2024-02-29 + 1y -> 2025-02-28");
    phx_civil_date_t vu = phx_qc_validity_record(D(0, 0, 0), D(2024, 2, 29), true);
    expect_true(same(vu, D(2025, 2, 28)), "leap QC extends to Feb 28");
    /* a non-Feb-29 date keeps its day */
    expect_true(same(phx_civil_add_one_year(D(2026, 5, 29)), D(2027, 5, 29)),
                "normal date keeps day");
}

static void test_expired_detection(void) {
    phx_qc_validity_t v = phx_qc_validity_evaluate(D(2024, 1, 1), D(2025, 1, 1),
                                                   D(2026, 5, 29), PHX_QC_SOURCE_FACTORY, 30);
    expect_true(v.status == PHX_QC_VALIDITY_EXPIRED, "past valid_until -> EXPIRED");
    expect_true(v.days_remaining < 0, "negative days remaining");
}

static void test_expiring_soon_threshold(void) {
    /* today 2026-05-29, valid_until 2026-06-20 = 22 days */
    phx_qc_validity_t v = phx_qc_validity_evaluate(D(2025, 6, 20), D(2026, 6, 20),
                                                   D(2026, 5, 29), PHX_QC_SOURCE_PERIODIC, 30);
    expect_true(v.status == PHX_QC_VALIDITY_EXPIRING_SOON, "<=30 days -> EXPIRING_SOON");
    expect_true(v.days_remaining == 22, "22 days remaining");

    /* well in the future -> VALID */
    v = phx_qc_validity_evaluate(D(2026, 5, 29), D(2027, 5, 29),
                                 D(2026, 5, 29), PHX_QC_SOURCE_FACTORY, 30);
    expect_true(v.status == PHX_QC_VALIDITY_VALID, "365 days -> VALID");
    expect_true(v.days_remaining == 365, "365 days remaining");

    /* exactly on the threshold boundary still counts as expiring soon */
    v = phx_qc_validity_evaluate(D(2025, 1, 1), D(2026, 6, 28),
                                 D(2026, 5, 29), PHX_QC_SOURCE_FACTORY, 30);
    expect_true(v.days_remaining == 30 && v.status == PHX_QC_VALIDITY_EXPIRING_SOON,
                "exactly 30 days -> EXPIRING_SOON");
}

static void test_unknown_rtc(void) {
    /* today invalid (RTC unset) -> UNKNOWN, never silent PASS */
    phx_qc_validity_t v = phx_qc_validity_evaluate(D(2026, 5, 29), D(2027, 5, 29),
                                                   D(0, 0, 0), PHX_QC_SOURCE_FACTORY, 30);
    expect_true(v.status == PHX_QC_VALIDITY_UNKNOWN, "unknown RTC -> UNKNOWN");

    /* no QC on record (valid_until unset) but RTC known -> EXPIRED */
    v = phx_qc_validity_evaluate(D(0, 0, 0), D(0, 0, 0), D(2026, 5, 29),
                                 PHX_QC_SOURCE_NONE, 30);
    expect_true(v.status == PHX_QC_VALIDITY_EXPIRED, "no QC on record -> EXPIRED");
}

static void test_json_no_patient_data(void) {
    phx_qc_validity_t v = phx_qc_validity_evaluate(D(2026, 5, 29), D(2027, 5, 29),
                                                   D(2026, 5, 29), PHX_QC_SOURCE_FACTORY, 30);
    char buf[256];
    int n = phx_qc_validity_to_json(&v, buf, (int)sizeof(buf));
    expect_true(n > 0, "json wrote bytes");
    expect_true(strstr(buf, "\"validUntil\":\"2027-05-29\"") != NULL, "json has validUntil");
    expect_true(strstr(buf, "\"status\":\"valid\"") != NULL, "json has status");
    expect_true(strstr(buf, "\"daysRemaining\":365") != NULL, "json has daysRemaining");
    expect_true(strstr(buf, "\"source\":\"factory_qc\"") != NULL, "json has source");
    expect_true(strstr(buf, "patient") == NULL && strstr(buf, "birth") == NULL &&
                strstr(buf, "Patient") == NULL, "json has NO patient data");
}

static void test_date_str(void) {
    char b[16];
    phx_civil_date_str(D(2027, 5, 9), b, (int)sizeof(b));
    expect_true(strcmp(b, "2027-05-09") == 0, "date str zero-padded");
    phx_civil_date_str(D(0, 0, 0), b, (int)sizeof(b));
    expect_true(b[0] == '\0', "unset date -> empty string");
}

int main(void) {
    test_date_primitives();
    test_pass_extends_one_year();
    test_fail_keeps_previous();
    test_leap_year_rollover();
    test_expired_detection();
    test_expiring_soon_threshold();
    test_unknown_rtc();
    test_json_no_patient_data();
    test_date_str();
    if (failures) {
        fprintf(stderr, "%d qc_validity test(s) failed\n", failures);
        return 1;
    }
    puts("qc_validity tests passed");
    return 0;
}
