#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "phx_circular_menu.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static int activate_count;
static uint8_t last_activated_id;
static void on_select(uint8_t id, void *user) {
    (void)user;
    ++activate_count;
    last_activated_id = id;
}

static phx_cmenu_item_t mk(uint8_t id, bool enabled) {
    phx_cmenu_item_t it = {
        .id = id, .label = "x", .icon = -1, .enabled = enabled,
        .on_select = on_select, .user = NULL,
    };
    return it;
}

static void test_add_and_capacity(void) {
    phx_cmenu_t m;
    phx_cmenu_init(&m, 240, 240, 180);
    for (int i = 0; i < PHX_CMENU_MAX_ITEMS; ++i) {
        phx_cmenu_item_t it = mk((uint8_t)i, true);
        expect_true(phx_cmenu_add(&m, &it), "add within capacity");
    }
    phx_cmenu_item_t over = mk(99, true);
    expect_true(!phx_cmenu_add(&m, &over), "add past capacity rejected");
    expect_true(m.count == PHX_CMENU_MAX_ITEMS, "count maxed");
}

static void test_item_position_top_first(void) {
    phx_cmenu_t m;
    phx_cmenu_init(&m, 240, 240, 180);
    for (int i = 0; i < 4; ++i) { phx_cmenu_item_t it = mk((uint8_t)i, true); phx_cmenu_add(&m, &it); }

    /* Item 0 at 12 o'clock: same x as centre, y = cy - radius. */
    phx_cmenu_point_t p0 = phx_cmenu_item_position(&m, 0);
    expect_true(abs(p0.x - 240) <= 1, "item0 x at centre");
    expect_true(abs(p0.y - (240 - 180)) <= 1, "item0 y above centre");

    /* With 4 items: item 1 at 3 o'clock (right), item 2 bottom, item 3 left. */
    phx_cmenu_point_t p1 = phx_cmenu_item_position(&m, 1);
    expect_true(abs(p1.x - (240 + 180)) <= 1 && abs(p1.y - 240) <= 1, "item1 at 3 o'clock");
    phx_cmenu_point_t p2 = phx_cmenu_item_position(&m, 2);
    expect_true(abs(p2.x - 240) <= 1 && abs(p2.y - (240 + 180)) <= 1, "item2 at 6 o'clock");
    phx_cmenu_point_t p3 = phx_cmenu_item_position(&m, 3);
    expect_true(abs(p3.x - (240 - 180)) <= 1 && abs(p3.y - 240) <= 1, "item3 at 9 o'clock");
}

static void test_focus_navigation_skips_disabled(void) {
    phx_cmenu_t m;
    phx_cmenu_init(&m, 240, 240, 180);
    phx_cmenu_item_t a = mk(0, true), b = mk(1, false), c = mk(2, true);
    phx_cmenu_add(&m, &a); phx_cmenu_add(&m, &b); phx_cmenu_add(&m, &c);

    expect_true(m.focus == 0, "starts at 0");
    phx_cmenu_focus_next(&m);
    expect_true(m.focus == 2, "next skips disabled item 1 -> 2");
    phx_cmenu_focus_next(&m);
    expect_true(m.focus == 0, "next wraps 2 -> 0");
    phx_cmenu_focus_prev(&m);
    expect_true(m.focus == 2, "prev wraps 0 -> 2 (skipping 1)");
}

static void test_focus_set_respects_enabled(void) {
    phx_cmenu_t m;
    phx_cmenu_init(&m, 240, 240, 180);
    phx_cmenu_item_t a = mk(0, true), b = mk(1, false);
    phx_cmenu_add(&m, &a); phx_cmenu_add(&m, &b);
    expect_true(phx_cmenu_focus_set(&m, 0), "set to enabled ok");
    expect_true(!phx_cmenu_focus_set(&m, 1), "set to disabled rejected");
    expect_true(!phx_cmenu_focus_set(&m, 9), "set out of range rejected");
}

static void test_hit_test(void) {
    phx_cmenu_t m;
    phx_cmenu_init(&m, 240, 240, 180);
    for (int i = 0; i < 4; ++i) { phx_cmenu_item_t it = mk((uint8_t)i, true); phx_cmenu_add(&m, &it); }

    /* Touch right at item 1's centre (3 o'clock). */
    int idx = phx_cmenu_hit_test(&m, 240 + 180, 240, 40);
    expect_true(idx == 1, "hit-test finds item 1");
    /* Touch far from any item. */
    idx = phx_cmenu_hit_test(&m, 240, 240, 40);  /* centre, items are on the ring */
    expect_true(idx == -1, "hit-test centre misses (radius 40 < 180)");
}

static void test_activate_invokes_owned_callback(void) {
    phx_cmenu_t m;
    phx_cmenu_init(&m, 240, 240, 180);
    phx_cmenu_item_t a = mk(10, true), b = mk(20, false);
    phx_cmenu_add(&m, &a); phx_cmenu_add(&m, &b);

    activate_count = 0;
    expect_true(phx_cmenu_activate(&m), "activate focused enabled item");
    expect_true(activate_count == 1 && last_activated_id == 10, "callback fired with id");

    /* Disabled item must not fire. */
    expect_true(!phx_cmenu_activate_index(&m, 1), "disabled item not activated");
    expect_true(activate_count == 1, "no extra callback for disabled");
}

int main(void) {
    test_add_and_capacity();
    test_item_position_top_first();
    test_focus_navigation_skips_disabled();
    test_focus_set_respects_enabled();
    test_hit_test();
    test_activate_invokes_owned_callback();
    if (failures) {
        fprintf(stderr, "%d circular-menu test(s) failed\n", failures);
        return 1;
    }
    puts("circular-menu tests passed");
    return 0;
}
