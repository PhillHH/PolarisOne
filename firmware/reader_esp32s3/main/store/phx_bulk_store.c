/*
 * Polaris One — bulk storage tier (clean-room skeleton, A14).
 * See phx_bulk_store.h. RAM backend is the default/host stub; the FAT backend
 * is plain stdio under a board-mounted base path (e.g. "/sdcard").
 */

/* POSIX mkdir/opendir/readdir under -std=c11 on glibc need a feature macro;
 * harmless on macOS/clang and ESP-IDF newlib. */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif

#include "phx_bulk_store.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/* ---- module state ---- */
typedef struct {
    bool            used;
    phx_bulk_kind_t kind;
    char            name[PHX_BULK_NAME_MAX];
    size_t          len;
    uint8_t         data[PHX_BULK_RAM_OBJECT_BYTES];
} ram_obj_t;

static ram_obj_t          s_ram[PHX_BULK_RAM_OBJECTS];
static phx_bulk_backend_t s_backend = PHX_BULK_BACKEND_RAM;
static char               s_base[96];

/* ---- helpers ---- */
static bool name_ok(const char *n) {
    if (!n) return false;
    size_t len = strlen(n);
    if (len == 0 || len >= PHX_BULK_NAME_MAX) return false;
    for (size_t i = 0; i < len; ++i) {
        if (n[i] == '/' || n[i] == '\\') return false;   /* keep inside the kind dir */
    }
    if (strcmp(n, ".") == 0 || strcmp(n, "..") == 0) return false;
    return true;
}

const char *phx_bulk_kind_dir(phx_bulk_kind_t kind) {
    switch (kind) {
        case PHX_BULK_KIND_IMAGE: return "img";
        case PHX_BULK_KIND_AUDIT: return "audit";
        case PHX_BULK_KIND_LOG:   return "log";
        default:                  return NULL;
    }
}

void phx_bulk_init(void) {
    memset(s_ram, 0, sizeof(s_ram));
    s_backend = PHX_BULK_BACKEND_RAM;
    s_base[0] = '\0';
}

void phx_bulk_set_fat_mount(bool mounted, const char *base_path) {
    if (mounted && base_path && base_path[0]) {
        snprintf(s_base, sizeof(s_base), "%s", base_path);
        s_backend = PHX_BULK_BACKEND_FAT;
    } else {
        s_base[0] = '\0';
        s_backend = PHX_BULK_BACKEND_RAM;
    }
}

phx_bulk_backend_t phx_bulk_active_backend(void) { return s_backend; }

/* ---- RAM backend ---- */
static ram_obj_t *ram_find(phx_bulk_kind_t kind, const char *name) {
    for (int i = 0; i < PHX_BULK_RAM_OBJECTS; ++i) {
        if (s_ram[i].used && s_ram[i].kind == kind &&
            strcmp(s_ram[i].name, name) == 0) {
            return &s_ram[i];
        }
    }
    return NULL;
}

static phx_bulk_status_t ram_write(phx_bulk_kind_t kind, const char *name,
                                   const void *data, size_t len) {
    if (len > PHX_BULK_RAM_OBJECT_BYTES) return PHX_BULK_ERR_NOSPACE;
    ram_obj_t *o = ram_find(kind, name);
    if (!o) {
        for (int i = 0; i < PHX_BULK_RAM_OBJECTS; ++i) {
            if (!s_ram[i].used) { o = &s_ram[i]; break; }
        }
    }
    if (!o) return PHX_BULK_ERR_NOSPACE;
    o->used = true;
    o->kind = kind;
    snprintf(o->name, sizeof(o->name), "%s", name);
    if (len > 0 && data) memcpy(o->data, data, len);
    o->len = len;
    return PHX_BULK_OK;
}

static phx_bulk_status_t ram_read(phx_bulk_kind_t kind, const char *name,
                                  void *buf, size_t cap, size_t *read_out) {
    ram_obj_t *o = ram_find(kind, name);
    if (!o) return PHX_BULK_ERR_NOTFOUND;
    if (read_out) *read_out = o->len;
    if (cap < o->len) return PHX_BULK_ERR_NOSPACE;
    if (o->len > 0) memcpy(buf, o->data, o->len);
    return PHX_BULK_OK;
}

/* ---- FAT backend (stdio under s_base) ---- */
static bool fat_paths(phx_bulk_kind_t kind, const char *name,
                      char *dir, size_t dir_cap, char *path, size_t path_cap) {
    const char *kd = phx_bulk_kind_dir(kind);
    if (!kd) return false;
    snprintf(dir, dir_cap, "%s/%s", s_base, kd);
    if (path) snprintf(path, path_cap, "%s/%s", dir, name);
    return true;
}

static phx_bulk_status_t fat_write(phx_bulk_kind_t kind, const char *name,
                                   const void *data, size_t len) {
    char dir[160], path[224];
    if (!fat_paths(kind, name, dir, sizeof(dir), path, sizeof(path)))
        return PHX_BULK_ERR_PARAM;
    (void)mkdir(s_base, 0777);   /* ignore EEXIST */
    (void)mkdir(dir, 0777);
    FILE *f = fopen(path, "wb");
    if (!f) return PHX_BULK_ERR_IO;
    size_t wrote = (len > 0 && data) ? fwrite(data, 1, len, f) : 0;
    int rc = fclose(f);
    if (rc != 0 || wrote != len) return PHX_BULK_ERR_IO;
    return PHX_BULK_OK;
}

static phx_bulk_status_t fat_read(phx_bulk_kind_t kind, const char *name,
                                  void *buf, size_t cap, size_t *read_out) {
    char dir[160], path[224];
    if (!fat_paths(kind, name, dir, sizeof(dir), path, sizeof(path)))
        return PHX_BULK_ERR_PARAM;
    FILE *f = fopen(path, "rb");
    if (!f) return PHX_BULK_ERR_NOTFOUND;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return PHX_BULK_ERR_IO; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return PHX_BULK_ERR_IO; }
    rewind(f);
    if (read_out) *read_out = (size_t)sz;
    if ((size_t)sz > cap) { fclose(f); return PHX_BULK_ERR_NOSPACE; }
    size_t got = (sz > 0) ? fread(buf, 1, (size_t)sz, f) : 0;
    fclose(f);
    if (got != (size_t)sz) return PHX_BULK_ERR_IO;
    return PHX_BULK_OK;
}

static uint32_t fat_count(phx_bulk_kind_t kind) {
    char dir[160];
    if (!fat_paths(kind, "", dir, sizeof(dir), NULL, 0)) return 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    uint32_t n = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        ++n;
    }
    closedir(d);
    return n;
}

/* ---- public dispatch ---- */
phx_bulk_status_t phx_bulk_write(phx_bulk_kind_t kind, const char *name,
                                 const void *data, size_t len) {
    if (kind >= PHX_BULK_KIND_COUNT || !name_ok(name)) return PHX_BULK_ERR_PARAM;
    if (len > 0 && !data) return PHX_BULK_ERR_PARAM;
    return (s_backend == PHX_BULK_BACKEND_FAT)
               ? fat_write(kind, name, data, len)
               : ram_write(kind, name, data, len);
}

phx_bulk_status_t phx_bulk_read(phx_bulk_kind_t kind, const char *name,
                                void *buf, size_t cap, size_t *read_out) {
    if (read_out) *read_out = 0;
    if (kind >= PHX_BULK_KIND_COUNT || !name_ok(name) || (!buf && cap > 0))
        return PHX_BULK_ERR_PARAM;
    return (s_backend == PHX_BULK_BACKEND_FAT)
               ? fat_read(kind, name, buf, cap, read_out)
               : ram_read(kind, name, buf, cap, read_out);
}

bool phx_bulk_exists(phx_bulk_kind_t kind, const char *name) {
    if (kind >= PHX_BULK_KIND_COUNT || !name_ok(name)) return false;
    if (s_backend == PHX_BULK_BACKEND_FAT) {
        char dir[160], path[224];
        if (!fat_paths(kind, name, dir, sizeof(dir), path, sizeof(path))) return false;
        FILE *f = fopen(path, "rb");
        if (f) { fclose(f); return true; }
        return false;
    }
    return ram_find(kind, name) != NULL;
}

phx_bulk_status_t phx_bulk_delete(phx_bulk_kind_t kind, const char *name) {
    if (kind >= PHX_BULK_KIND_COUNT || !name_ok(name)) return PHX_BULK_ERR_PARAM;
    if (s_backend == PHX_BULK_BACKEND_FAT) {
        char dir[160], path[224];
        if (!fat_paths(kind, name, dir, sizeof(dir), path, sizeof(path)))
            return PHX_BULK_ERR_PARAM;
        return (remove(path) == 0) ? PHX_BULK_OK : PHX_BULK_ERR_NOTFOUND;
    }
    ram_obj_t *o = ram_find(kind, name);
    if (!o) return PHX_BULK_ERR_NOTFOUND;
    o->used = false;
    o->len = 0;
    return PHX_BULK_OK;
}

uint32_t phx_bulk_count(phx_bulk_kind_t kind) {
    if (kind >= PHX_BULK_KIND_COUNT) return 0;
    if (s_backend == PHX_BULK_BACKEND_FAT) return fat_count(kind);
    uint32_t n = 0;
    for (int i = 0; i < PHX_BULK_RAM_OBJECTS; ++i) {
        if (s_ram[i].used && s_ram[i].kind == kind) ++n;
    }
    return n;
}

phx_bulk_status_t phx_bulk_free_space(uint64_t *bytes_out) {
    if (!bytes_out) return PHX_BULK_ERR_PARAM;
    if (s_backend == PHX_BULK_BACKEND_FAT) {
        /* Skeleton: real statvfs over the FAT VFS is wired with the SD board
         * bring-up. Until then report "unknown". */
        *bytes_out = UINT64_MAX;
        return PHX_BULK_OK;
    }
    uint64_t free_objs = 0;
    for (int i = 0; i < PHX_BULK_RAM_OBJECTS; ++i) {
        if (!s_ram[i].used) ++free_objs;
    }
    *bytes_out = free_objs * (uint64_t)PHX_BULK_RAM_OBJECT_BYTES;
    return PHX_BULK_OK;
}

const char *phx_bulk_status_str(phx_bulk_status_t s) {
    switch (s) {
        case PHX_BULK_OK:            return "ok";
        case PHX_BULK_ERR_PARAM:     return "param";
        case PHX_BULK_ERR_BACKEND:   return "backend";
        case PHX_BULK_ERR_NOSPACE:   return "nospace";
        case PHX_BULK_ERR_NOTFOUND:  return "notfound";
        case PHX_BULK_ERR_IO:        return "io";
        default:                     return "unknown";
    }
}

const char *phx_bulk_backend_str(phx_bulk_backend_t b) {
    switch (b) {
        case PHX_BULK_BACKEND_RAM: return "ram";
        case PHX_BULK_BACKEND_FAT: return "fat";
        default:                   return "unknown";
    }
}
