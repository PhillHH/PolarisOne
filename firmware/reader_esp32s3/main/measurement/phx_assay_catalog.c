/*
 * Phoenix assay catalog — clean-room registry.
 *
 * Assay names + LOINC codes from publicly available sources
 * (loinc.org). For five assays (CRP, HbA1c, 25-OH Vitamin D,
 * Ferritin, D-Dimer) the test-line 5PL coefficients have been
 * populated from PolarisDX in-house validation runs supplied to the
 * project by the manufacturer. All other assays retain placeholder
 * coefficients that must be replaced with Phoenix clinical calibration
 * values before any patient use.
 */

#include "phx_assay_catalog.h"

#include <string.h>

#define PLACEHOLDER_5PL { .a = 100.0f, .b = 1.0f, .c = 5.0f, .d = 5.0f, .g = 1.0f }

/* PolarisDX in-house validation runs (source: vendor-supplied
 * Calibration_Curves_Rohdaten dataset, 2025-03-07 to 2025-03-11). */
#define CRP_TEST_5PL      { .a =  375.505074f, .b = -2.576048f, .c =  63.844591f, .d =  -11.669494f, .g = 0.273990f }
#define HBA1C_TEST_5PL    { .a = 1446.332353f, .b = -1.125886f, .c =   3.066114f, .d =   19.279525f, .g = 10.0f }
#define VITD_TEST_5PL     { .a =   -8.176674f, .b =  3.023575f, .c =  58.230896f, .d =  156.633100f, .g = 10.0f }
#define FERR_TEST_5PL     { .a =  182.901215f, .b = -20.469025f, .c = 225.261624f, .d =    2.560438f, .g = 0.1f }
#define DDIMER_TEST_5PL   { .a =  396.973135f, .b = -0.557198f, .c =   0.157471f, .d =    1.099913f, .g = 10.0f }

static const phx_assay_default_t s_catalog[] = {
    { "CRP",       "C-Reactive Protein",                "1988-5",    "mg/L",
      PHX_ASSAY_FAMILY_INFLAMMATION, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      600, 0.5f, 200.0f, CRP_TEST_5PL },

    { "PCT",       "Procalcitonin",                     "33959-8",   "ng/mL",
      PHX_ASSAY_FAMILY_INFLAMMATION, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.05f, 100.0f, PLACEHOLDER_5PL },

    { "TROP-I",    "Troponin I",                        "10839-9",   "ng/mL",
      PHX_ASSAY_FAMILY_CARDIAC, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.01f, 50.0f, PLACEHOLDER_5PL },

    { "CKMB",      "Creatine Kinase-MB",                "13969-1",   "ng/mL",
      PHX_ASSAY_FAMILY_CARDIAC, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.5f, 500.0f, PLACEHOLDER_5PL },

    { "NT-PROBNP", "N-terminal pro-BNP",                "33762-6",   "pg/mL",
      PHX_ASSAY_FAMILY_CARDIAC, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 50.0f, 35000.0f, PLACEHOLDER_5PL },

    { "D-DIMER",   "D-Dimer",                           "48065-7",   "ng/mL",
      PHX_ASSAY_FAMILY_CARDIAC, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      600, 50.0f, 10000.0f, DDIMER_TEST_5PL },

    { "TSH",       "Thyroid Stimulating Hormone",       "11580-8",   "uIU/mL",
      PHX_ASSAY_FAMILY_HORMONE, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.01f, 100.0f, PLACEHOLDER_5PL },

    { "FT4",       "Free Thyroxine",                    "3024-7",    "ng/dL",
      PHX_ASSAY_FAMILY_HORMONE, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.1f, 10.0f, PLACEHOLDER_5PL },

    { "HCG",       "Human Chorionic Gonadotropin",      "19080-1",   "mIU/mL",
      PHX_ASSAY_FAMILY_FERTILITY, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      600, 1.0f, 1000000.0f, PLACEHOLDER_5PL },

    { "FSH",       "Follicle Stimulating Hormone",      "15067-2",   "mIU/mL",
      PHX_ASSAY_FAMILY_FERTILITY, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.1f, 200.0f, PLACEHOLDER_5PL },

    { "LH",        "Luteinizing Hormone",               "10501-5",   "mIU/mL",
      PHX_ASSAY_FAMILY_FERTILITY, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.1f, 200.0f, PLACEHOLDER_5PL },

    { "PSA",       "Prostate Specific Antigen",         "10886-0",   "ng/mL",
      PHX_ASSAY_FAMILY_TUMOR_MARKER, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.05f, 100.0f, PLACEHOLDER_5PL },

    { "F-PSA",     "Free PSA",                          "10866-2",   "ng/mL",
      PHX_ASSAY_FAMILY_TUMOR_MARKER, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.05f, 50.0f, PLACEHOLDER_5PL },

    { "CA125",     "Cancer Antigen 125",                "10334-1",   "U/mL",
      PHX_ASSAY_FAMILY_TUMOR_MARKER, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 1.0f, 1000.0f, PLACEHOLDER_5PL },

    { "CA15-3",    "Cancer Antigen 15-3",               "6875-9",    "U/mL",
      PHX_ASSAY_FAMILY_TUMOR_MARKER, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 1.0f, 500.0f, PLACEHOLDER_5PL },

    { "CA19-9",    "Cancer Antigen 19-9",               "24108-3",   "U/mL",
      PHX_ASSAY_FAMILY_TUMOR_MARKER, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 1.0f, 1000.0f, PLACEHOLDER_5PL },

    { "CEA",       "Carcinoembryonic Antigen",          "2039-6",    "ng/mL",
      PHX_ASSAY_FAMILY_TUMOR_MARKER, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 0.5f, 100.0f, PLACEHOLDER_5PL },

    { "AFP",       "Alpha Fetoprotein",                 "1834-1",    "ng/mL",
      PHX_ASSAY_FAMILY_TUMOR_MARKER, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 1.0f, 1000.0f, PLACEHOLDER_5PL },

    { "FERR",      "Ferritin",                          "2276-4",    "ng/mL",
      PHX_ASSAY_FAMILY_METABOLIC, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 1.0f, 2000.0f, FERR_TEST_5PL },

    { "VITD",      "Vitamin D 25-OH",                   "62292-8",   "ng/mL",
      PHX_ASSAY_FAMILY_VITAMIN, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 5.0f, 150.0f, VITD_TEST_5PL },

    { "HBA1C",     "Hemoglobin A1c",                    "4548-4",    "%",
      PHX_ASSAY_FAMILY_DIABETES, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      600, 4.0f, 15.0f, HBA1C_TEST_5PL },

    { "IGE",       "Immunoglobulin E",                  "19113-0",   "IU/mL",
      PHX_ASSAY_FAMILY_INFLAMMATION, PHX_ASSAY_INTENT_QUANTITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL_RATIO_5PL,
      900, 5.0f, 5000.0f, PLACEHOLDER_5PL },

    { "FOB",       "Fecal Occult Blood",                "27396-1",   "qual",
      PHX_ASSAY_FAMILY_GI, PHX_ASSAY_INTENT_QUALITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL,
      600, 0.0f, 1.0f, PLACEHOLDER_5PL },

    { "HPYL",      "H. pylori Antibody",                "31201-7",   "qual",
      PHX_ASSAY_FAMILY_INFECTIOUS, PHX_ASSAY_INTENT_QUALITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL,
      900, 0.0f, 1.0f, PLACEHOLDER_5PL },

    { "DENGUE-NS1","Dengue NS1 Antigen",                "91064-6",   "qual",
      PHX_ASSAY_FAMILY_INFECTIOUS, PHX_ASSAY_INTENT_QUALITATIVE,
      PHX_SIGNAL_TEST_DIV_CTRL,
      900, 0.0f, 1.0f, PLACEHOLDER_5PL },
};

#define PHX_ASSAY_CATALOG_LEN (sizeof(s_catalog) / sizeof(s_catalog[0]))

const phx_assay_default_t *phx_assay_lookup_by_code(const char *code) {
    if (!code) return NULL;
    for (size_t i = 0; i < PHX_ASSAY_CATALOG_LEN; ++i) {
        if (strncmp(s_catalog[i].code, code, PHX_ASSAY_CODE_MAX_LEN) == 0) {
            return &s_catalog[i];
        }
    }
    return NULL;
}

const phx_assay_default_t *phx_assay_by_index(uint16_t i) {
    if (i >= PHX_ASSAY_CATALOG_LEN) return NULL;
    return &s_catalog[i];
}

uint16_t phx_assay_count(void) { return (uint16_t)PHX_ASSAY_CATALOG_LEN; }

const char *phx_assay_family_str(phx_assay_family_t f) {
    switch (f) {
        case PHX_ASSAY_FAMILY_INFLAMMATION:   return "inflammation";
        case PHX_ASSAY_FAMILY_CARDIAC:        return "cardiac";
        case PHX_ASSAY_FAMILY_HORMONE:        return "hormone";
        case PHX_ASSAY_FAMILY_TUMOR_MARKER:   return "tumor_marker";
        case PHX_ASSAY_FAMILY_INFECTIOUS:     return "infectious";
        case PHX_ASSAY_FAMILY_METABOLIC:      return "metabolic";
        case PHX_ASSAY_FAMILY_VITAMIN:        return "vitamin";
        case PHX_ASSAY_FAMILY_FERTILITY:      return "fertility";
        case PHX_ASSAY_FAMILY_DIABETES:       return "diabetes";
        case PHX_ASSAY_FAMILY_GI:             return "gi";
        default:                              return "other";
    }
}

const char *phx_assay_intent_str(phx_assay_intent_t i) {
    switch (i) {
        case PHX_ASSAY_INTENT_QUANTITATIVE:      return "quantitative";
        case PHX_ASSAY_INTENT_SEMI_QUANTITATIVE: return "semi_quantitative";
        case PHX_ASSAY_INTENT_QUALITATIVE:       return "qualitative";
        default:                                 return "unknown";
    }
}
