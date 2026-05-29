#include "phx_i18n.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;

static void expect_true(int cond, const char *name) {
    if (!cond) {
        printf("FAIL: %s\n", name);
        failures++;
    }
}

static void expect_locale(const char *code, phx_locale_t expected, const char *name) {
    phx_locale_t got = phx_i18n_locale_from_code(code);
    if (got != expected) {
        printf("FAIL: %s got=%d expected=%d\n", name, (int)got, (int)expected);
        failures++;
    }
}

int main(void) {
    expect_true(strstr(phx_i18n_supported_locales_csv(), "zh") != NULL,
                "supported locales include Chinese");
    expect_true(strstr(phx_i18n_supported_locales_csv(), "ar") != NULL,
                "supported locales include Arabic");

    expect_locale("de-DE", PHX_LOCALE_DE, "German region code");
    expect_locale("pt-BR", PHX_LOCALE_PT, "Portuguese region code");
    expect_locale("zh-CN", PHX_LOCALE_ZH, "Chinese region code");
    expect_locale("ar-SA", PHX_LOCALE_AR, "Arabic region code");
    expect_locale("XX", PHX_LOCALE_EN, "unknown fallback");
    expect_locale(NULL, PHX_LOCALE_EN, "null fallback");

    expect_true(phx_i18n_locale_is_rtl(PHX_LOCALE_AR), "Arabic RTL");
    expect_true(!phx_i18n_locale_is_rtl(PHX_LOCALE_EN), "English LTR");

    for (int l = 0; l < PHX_LOCALE_COUNT; ++l) {
        phx_i18n_set_locale((phx_locale_t)l);
        expect_true(phx_i18n_get_locale() == (phx_locale_t)l, "set/get locale");
        expect_true(phx_i18n_locale_str((phx_locale_t)l)[0] != 0, "locale code non-empty");
        for (int id = 0; id < PHX_STR_COUNT; ++id) {
            const char *s = phx_i18n_get((phx_str_id_t)id);
            if (!s || s[0] == 0) {
                printf("FAIL: empty string locale=%d id=%d\n", l, id);
                failures++;
            }
        }
    }

    phx_i18n_set_locale(PHX_LOCALE_DE);
    phx_i18n_set_locale(PHX_LOCALE_COUNT);
    expect_true(phx_i18n_get_locale() == PHX_LOCALE_DE, "invalid enum ignored");

    if (failures == 0) {
        printf("i18n tests passed\n");
    }
    return failures ? 1 : 0;
}
