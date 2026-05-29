#include <stdio.h>
#include <string.h>

#include "phx_result_order.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

/* Two strips: strip0 = 1 control + 2 assays, strip1 = 1 control + 1 assay. */
static phx_result_layout_t two_strip_layout(void) {
    phx_result_layout_t l = {0};
    l.strip_count = 2;
    l.strips[0].control_count = 1; l.strips[0].assay_count = 2;
    l.strips[1].control_count = 1; l.strips[1].assay_count = 1;
    return l;
}

static void test_counts(void) {
    phx_result_layout_t l = two_strip_layout();
    expect_true(phx_result_total_controls(&l) == 2, "total controls = 2");
    expect_true(phx_result_total_assays(&l) == 3, "total assays = 3");
    expect_true(phx_result_expected_count(&l) == 5, "expected count = controls + assays = 5");
    expect_true(phx_result_expected_count(NULL) == 0, "NULL -> 0");
}

static void test_canonical_order(void) {
    phx_result_layout_t l = two_strip_layout();
    phx_result_slot_t slots[PHX_RESULT_MAX_ITEMS];
    uint16_t n = phx_result_order_build(&l, slots, PHX_RESULT_MAX_ITEMS);
    expect_true(n == 5, "build returns 5 slots");

    /* Expected canonical sequence:
     * [0] s0 control0, [1] s0 test0, [2] s0 test1,
     * [3] s1 control0, [4] s1 test0   — controls FIRST per strip. */
    expect_true(slots[0].strip_index == 0 && slots[0].kind == PHX_RESULT_KIND_CONTROL,
                "slot0 = strip0 control");
    expect_true(slots[1].strip_index == 0 && slots[1].kind == PHX_RESULT_KIND_TEST &&
                slots[1].marker_index == 0, "slot1 = strip0 test0");
    expect_true(slots[2].strip_index == 0 && slots[2].kind == PHX_RESULT_KIND_TEST &&
                slots[2].marker_index == 1, "slot2 = strip0 test1");
    expect_true(slots[3].strip_index == 1 && slots[3].kind == PHX_RESULT_KIND_CONTROL,
                "slot3 = strip1 control");
    expect_true(slots[4].strip_index == 1 && slots[4].kind == PHX_RESULT_KIND_TEST,
                "slot4 = strip1 test0");

    /* Within each strip, every control index must precede every test index. */
    for (uint16_t i = 1; i < n; ++i) {
        if (slots[i].strip_index == slots[i - 1].strip_index) {
            int prev_ctrl = (slots[i - 1].kind == PHX_RESULT_KIND_CONTROL);
            int cur_test  = (slots[i].kind == PHX_RESULT_KIND_TEST);
            int bad = (slots[i - 1].kind == PHX_RESULT_KIND_TEST &&
                       slots[i].kind == PHX_RESULT_KIND_CONTROL);
            (void)prev_ctrl; (void)cur_test;
            expect_true(!bad, "no control after a test within a strip");
        } else {
            expect_true(slots[i].strip_index > slots[i - 1].strip_index,
                        "strips appear in ascending order");
        }
    }
}

static void test_order_build_guards(void) {
    phx_result_layout_t l = two_strip_layout();
    phx_result_slot_t small[3];
    expect_true(phx_result_order_build(&l, small, 3) == 0, "capacity overflow -> 0");
    expect_true(phx_result_order_build(NULL, small, 3) == 0, "NULL layout -> 0");
}

static void test_validate(void) {
    phx_result_layout_t l = two_strip_layout();   /* expected 5 */
    bool ctrl_ok[2]  = { true, true };
    bool test_ok[3]  = { true, true, true };

    expect_true(phx_result_validate(&l, 5, ctrl_ok, test_ok) == PHX_RESULT_ORDER_OK,
                "good run -> OK");

    expect_true(phx_result_validate(&l, 4, ctrl_ok, test_ok) == PHX_RESULT_ORDER_COUNT_MISMATCH,
                "wrong count -> COUNT_MISMATCH");

    bool ctrl_bad[2] = { true, false };
    expect_true(phx_result_validate(&l, 5, ctrl_bad, test_ok) == PHX_RESULT_ORDER_CONTROL_INVALID,
                "invalid control -> CONTROL_INVALID");

    bool test_missing[3] = { true, false, true };
    expect_true(phx_result_validate(&l, 5, ctrl_ok, test_missing) == PHX_RESULT_ORDER_TEST_MISSING,
                "missing test -> TEST_MISSING");

    /* NULL check arrays skip those checks (count still enforced). */
    expect_true(phx_result_validate(&l, 5, NULL, NULL) == PHX_RESULT_ORDER_OK,
                "NULL check arrays -> count-only OK");

    phx_result_layout_t empty = {0};
    expect_true(phx_result_validate(&empty, 0, NULL, NULL) == PHX_RESULT_ORDER_BAD_INPUT,
                "empty layout -> BAD_INPUT");
}

static void test_strings(void) {
    expect_true(strcmp(phx_result_order_status_str(PHX_RESULT_ORDER_OK), "ok") == 0, "str ok");
    expect_true(strcmp(phx_result_order_status_str(PHX_RESULT_ORDER_COUNT_MISMATCH),
                       "count_mismatch") == 0, "str count_mismatch");
}

int main(void) {
    test_counts();
    test_canonical_order();
    test_order_build_guards();
    test_validate();
    test_strings();
    if (failures) {
        fprintf(stderr, "%d result_order test(s) failed\n", failures);
        return 1;
    }
    puts("result_order tests passed");
    return 0;
}
