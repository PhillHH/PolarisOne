/* POSIX directory helpers need a feature macro under -std=c11 on glibc. */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "phx_bulk_store.h"

static int failures;
static void expect_true(int c, const char *name) {
    if (!c) { fprintf(stderr, "FAIL: %s\n", name); failures++; }
}

static void test_default_backend_is_ram(void) {
    phx_bulk_init();
    expect_true(phx_bulk_active_backend() == PHX_BULK_BACKEND_RAM, "default backend RAM");
    expect_true(strcmp(phx_bulk_backend_str(PHX_BULK_BACKEND_FAT), "fat") == 0, "backend str fat");
    expect_true(strcmp(phx_bulk_kind_dir(PHX_BULK_KIND_IMAGE), "img") == 0, "image dir name");
}

static void test_ram_round_trip(void) {
    phx_bulk_init();
    const char payload[] = "frame-bytes-123";
    size_t plen = sizeof(payload);

    expect_true(phx_bulk_write(PHX_BULK_KIND_IMAGE, "f1", payload, plen) == PHX_BULK_OK,
                "ram write ok");
    expect_true(phx_bulk_exists(PHX_BULK_KIND_IMAGE, "f1"), "ram exists");
    expect_true(phx_bulk_count(PHX_BULK_KIND_IMAGE) == 1, "ram count 1");
    /* a different kind with the same name is a different object */
    expect_true(phx_bulk_count(PHX_BULK_KIND_AUDIT) == 0, "other kind count 0");

    char buf[64];
    size_t got = 0;
    expect_true(phx_bulk_read(PHX_BULK_KIND_IMAGE, "f1", buf, sizeof(buf), &got) == PHX_BULK_OK,
                "ram read ok");
    expect_true(got == plen && memcmp(buf, payload, plen) == 0, "ram read content matches");

    /* too-small buffer reports the needed size and does not overflow */
    size_t need = 0;
    expect_true(phx_bulk_read(PHX_BULK_KIND_IMAGE, "f1", buf, 4, &need) == PHX_BULK_ERR_NOSPACE,
                "ram read small cap -> NOSPACE");
    expect_true(need == plen, "ram read reports needed size");

    expect_true(phx_bulk_read(PHX_BULK_KIND_IMAGE, "missing", buf, sizeof(buf), &got)
                == PHX_BULK_ERR_NOTFOUND, "ram read missing -> NOTFOUND");

    expect_true(phx_bulk_delete(PHX_BULK_KIND_IMAGE, "f1") == PHX_BULK_OK, "ram delete ok");
    expect_true(!phx_bulk_exists(PHX_BULK_KIND_IMAGE, "f1"), "ram gone after delete");
    expect_true(phx_bulk_delete(PHX_BULK_KIND_IMAGE, "f1") == PHX_BULK_ERR_NOTFOUND,
                "ram delete again -> NOTFOUND");
}

static void test_ram_capacity_and_free_space(void) {
    phx_bulk_init();
    uint64_t free0 = 0;
    expect_true(phx_bulk_free_space(&free0) == PHX_BULK_OK, "free_space ok");
    expect_true(free0 == (uint64_t)PHX_BULK_RAM_OBJECTS * PHX_BULK_RAM_OBJECT_BYTES,
                "empty free = objects * obj_bytes");

    char name[8];
    for (int i = 0; i < PHX_BULK_RAM_OBJECTS; ++i) {
        snprintf(name, sizeof(name), "o%d", i);
        expect_true(phx_bulk_write(PHX_BULK_KIND_LOG, name, "x", 1) == PHX_BULK_OK, "fill ram");
    }
    expect_true(phx_bulk_write(PHX_BULK_KIND_LOG, "over", "x", 1) == PHX_BULK_ERR_NOSPACE,
                "ram full -> NOSPACE");
    /* oversize single object */
    static uint8_t big[PHX_BULK_RAM_OBJECT_BYTES + 1];
    phx_bulk_init();
    expect_true(phx_bulk_write(PHX_BULK_KIND_IMAGE, "big", big, sizeof(big)) == PHX_BULK_ERR_NOSPACE,
                "oversize object -> NOSPACE");
}

static void test_param_guards(void) {
    phx_bulk_init();
    expect_true(phx_bulk_write(PHX_BULK_KIND_IMAGE, "a/b", "x", 1) == PHX_BULK_ERR_PARAM,
                "slash name rejected");
    expect_true(phx_bulk_write(PHX_BULK_KIND_IMAGE, "..", "x", 1) == PHX_BULK_ERR_PARAM,
                "dotdot rejected");
    expect_true(phx_bulk_write(PHX_BULK_KIND_IMAGE, "", "x", 1) == PHX_BULK_ERR_PARAM,
                "empty name rejected");
    expect_true(phx_bulk_write(PHX_BULK_KIND_COUNT, "x", "x", 1) == PHX_BULK_ERR_PARAM,
                "bad kind rejected");
    expect_true(phx_bulk_write(PHX_BULK_KIND_IMAGE, "ok", NULL, 5) == PHX_BULK_ERR_PARAM,
                "null data with len>0 rejected");
    /* zero-length object is allowed */
    expect_true(phx_bulk_write(PHX_BULK_KIND_IMAGE, "empty", NULL, 0) == PHX_BULK_OK,
                "zero-length write ok");
    size_t got = 99;
    expect_true(phx_bulk_read(PHX_BULK_KIND_IMAGE, "empty", NULL, 0, &got) == PHX_BULK_OK &&
                got == 0, "zero-length read ok");
}

static void test_fat_backend_via_tmpdir(void) {
    char base[160] = {0};
    for (int attempt = 0; attempt < 32; ++attempt) {
        snprintf(base, sizeof(base), "/tmp/phx_bulk_%lu_%lx_%d",
                 (unsigned long)time(NULL), (unsigned long)(uintptr_t)&base, attempt);
        if (mkdir(base, 0700) == 0) break;
        base[0] = '\0';
    }
    if (!base[0]) { fprintf(stderr, "FAIL: temp mkdir\n"); failures++; return; }

    phx_bulk_init();
    phx_bulk_set_fat_mount(true, base);
    expect_true(phx_bulk_active_backend() == PHX_BULK_BACKEND_FAT, "fat backend active");

    const char img[] = "\x89PNG-ish-raw-frame";
    size_t ilen = sizeof(img);
    expect_true(phx_bulk_write(PHX_BULK_KIND_IMAGE, "run1.raw", img, ilen) == PHX_BULK_OK,
                "fat write ok");
    expect_true(phx_bulk_exists(PHX_BULK_KIND_IMAGE, "run1.raw"), "fat exists");
    expect_true(phx_bulk_count(PHX_BULK_KIND_IMAGE) == 1, "fat count 1");

    char buf[64];
    size_t got = 0;
    expect_true(phx_bulk_read(PHX_BULK_KIND_IMAGE, "run1.raw", buf, sizeof(buf), &got) == PHX_BULK_OK,
                "fat read ok");
    expect_true(got == ilen && memcmp(buf, img, ilen) == 0, "fat content matches");

    expect_true(phx_bulk_read(PHX_BULK_KIND_IMAGE, "run1.raw", buf, 4, &got) == PHX_BULK_ERR_NOSPACE
                && got == ilen, "fat read small cap -> NOSPACE + needed size");
    expect_true(phx_bulk_read(PHX_BULK_KIND_AUDIT, "none", buf, sizeof(buf), &got)
                == PHX_BULK_ERR_NOTFOUND, "fat read missing -> NOTFOUND");

    expect_true(phx_bulk_delete(PHX_BULK_KIND_IMAGE, "run1.raw") == PHX_BULK_OK, "fat delete ok");
    expect_true(!phx_bulk_exists(PHX_BULK_KIND_IMAGE, "run1.raw"), "fat gone after delete");
    expect_true(phx_bulk_count(PHX_BULK_KIND_IMAGE) == 0, "fat count 0 after delete");

    uint64_t fs = 0;
    expect_true(phx_bulk_free_space(&fs) == PHX_BULK_OK, "fat free_space ok (skeleton)");

    /* revert to RAM; the board would call this on unmount */
    phx_bulk_set_fat_mount(false, NULL);
    expect_true(phx_bulk_active_backend() == PHX_BULK_BACKEND_RAM, "revert to RAM");

    /* best-effort cleanup of the temp dirs */
    char p[160];
    snprintf(p, sizeof(p), "%s/img", base); remove(p);
    remove(base);
}

int main(void) {
    test_default_backend_is_ram();
    test_ram_round_trip();
    test_ram_capacity_and_free_space();
    test_param_guards();
    test_fat_backend_via_tmpdir();
    if (failures) {
        fprintf(stderr, "%d bulk_store test(s) failed\n", failures);
        return 1;
    }
    puts("bulk_store tests passed");
    return 0;
}
