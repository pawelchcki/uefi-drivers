/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Host-side guard-page harness for dde_core_torture_test.
 * Every host_alloc_pages() allocation in guard-page mode is surrounded by
 * PROT_NONE guard pages so ANY 1-byte OOB read/write immediately SIGSEGVs.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "dde_host.h"

struct page_rec {
    void  *raw;
    void  *user;
    size_t map_len;
    size_t npages;
    int    used;
};

#define MAX_HOST_PAGES 16384
static struct page_rec g_host_pages[MAX_HOST_PAGES];
static size_t g_live_host_pages = 0;
static size_t g_live_host_pool = 0;
static bool   g_use_guard_pages = true;

static uint8_t *g_arena_base = NULL;
static const size_t g_arena_stride = 8192;
static uint8_t  g_arena_used[10000];
static bool     g_use_arena = false;

static void init_arena(void) {
    if (g_arena_base) return;
    g_arena_base = (uint8_t *)mmap(NULL, 10000u * g_arena_stride,
                                   PROT_READ | PROT_WRITE,
                                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (g_arena_base == MAP_FAILED) {
        perror("mmap arena");
        abort();
    }
}

void torture_set_alloc_mode(int guard_pages, int use_arena) {
    g_use_guard_pages = guard_pages != 0;
    g_use_arena = use_arena != 0;
}

size_t torture_live_pages(void) { return g_live_host_pages; }
size_t torture_live_pool(void)  { return g_live_host_pool; }

void torture_fail(const char *msg, long long a, long long b) {
    fprintf(stderr, "FAIL: %s (%lld, %lld)\n", msg, a, b);
    exit(1);
}

void torture_pass(const char *msg) {
    printf("PASS: %s\n", msg);
}

static void *mock_host_alloc_pages(void *ctx, size_t num_pages) {
    (void)ctx;
    if (num_pages == 0) num_pages = 1;

    if (g_use_arena && num_pages == 1) {
        init_arena();
        for (size_t i = 0; i < 10000u; i++) {
            if (!g_arena_used[i]) {
                g_arena_used[i] = 1;
                g_live_host_pages += 1;
                void *p = g_arena_base + i * g_arena_stride;
                memset(p, 0, 4096);
                return p;
            }
        }
        return NULL;
    }

    size_t slot = MAX_HOST_PAGES;
    for (size_t i = 0; i < MAX_HOST_PAGES; i++) {
        if (!g_host_pages[i].used) { slot = i; break; }
    }
    if (slot == MAX_HOST_PAGES) return NULL;

    size_t body = num_pages * 4096u;
    if (g_use_guard_pages) {
        size_t total = body + 8192u;
        uint8_t *raw = (uint8_t *)mmap(NULL, total, PROT_NONE,
                                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (raw == MAP_FAILED) return NULL;
        if (mprotect(raw + 4096u, body, PROT_READ | PROT_WRITE) != 0) {
            munmap(raw, total);
            return NULL;
        }
        g_host_pages[slot].raw = raw;
        g_host_pages[slot].user = raw + 4096u;
        g_host_pages[slot].map_len = total;
    } else {
        void *mem = aligned_alloc(4096u, body);
        if (!mem) return NULL;
        memset(mem, 0, body);
        g_host_pages[slot].raw = mem;
        g_host_pages[slot].user = mem;
        g_host_pages[slot].map_len = 0;
    }
    g_host_pages[slot].npages = num_pages;
    g_host_pages[slot].used = 1;
    g_live_host_pages += num_pages;
    return g_host_pages[slot].user;
}

static void mock_host_free_pages(void *ctx, void *ptr, size_t num_pages) {
    (void)ctx;
    if (!ptr) return;
    if (num_pages == 0) num_pages = 1;

    if (g_arena_base && (uint8_t *)ptr >= g_arena_base &&
        (uint8_t *)ptr < g_arena_base + 10000u * g_arena_stride) {
        size_t off = (size_t)((uint8_t *)ptr - g_arena_base);
        if (off % g_arena_stride != 0 || num_pages != 1) {
            fprintf(stderr, "FAIL: bad arena free_pages ptr=%p npages=%zu\n", ptr, num_pages);
            abort();
        }
        size_t idx = off / g_arena_stride;
        if (!g_arena_used[idx]) {
            fprintf(stderr, "FAIL: double free_pages in arena idx=%zu\n", idx);
            abort();
        }
        g_arena_used[idx] = 0;
        g_live_host_pages -= 1;
        return;
    }

    for (size_t i = 0; i < MAX_HOST_PAGES; i++) {
        if (g_host_pages[i].used && g_host_pages[i].user == ptr) {
            if (g_host_pages[i].npages != num_pages) {
                fprintf(stderr, "FAIL: host_free_pages size mismatch %zu != %zu\n",
                        num_pages, g_host_pages[i].npages);
                abort();
            }
            if (g_host_pages[i].map_len > 0) {
                munmap(g_host_pages[i].raw, g_host_pages[i].map_len);
            } else {
                free(g_host_pages[i].raw);
            }
            g_host_pages[i].used = 0;
            g_live_host_pages -= num_pages;
            return;
        }
    }
    fprintf(stderr, "FAIL: host_free_pages on untracked ptr %p\n", ptr);
    abort();
}

static void *mock_host_alloc_pool(void *ctx, size_t size, size_t align) {
    (void)ctx;
    size_t a = align < 64 ? 64 : align;
    size_t sz = ((size + a - 1) / a) * a;
    if (sz == 0) sz = a;
    void *p = aligned_alloc(a, sz);
    if (!p) return NULL;
    memset(p, 0, sz);
    g_live_host_pool++;
    return p;
}

static void mock_host_free_pool(void *ctx, void *ptr) {
    (void)ctx;
    if (!ptr) return;
    if (g_live_host_pool == 0) {
        fprintf(stderr, "FAIL: host_free_pool underflow (double free!)\n");
        abort();
    }
    g_live_host_pool--;
    free(ptr);
}

static uint64_t g_fake_us = 1000;
static uint64_t mock_time_us(void *ctx) { (void)ctx; return g_fake_us; }
static void mock_stall_us(void *ctx, uint64_t us) { (void)ctx; g_fake_us += us; }
static void mock_log(void *ctx, uint32_t lvl, const char *msg, size_t len) {
    (void)ctx; (void)lvl; (void)msg; (void)len;
}

static size_t g_rx_count = 0;
static size_t g_rx_last_len = 0;
static uint8_t g_rx_last_buf[16384];

static void mock_rx_packet(void *ctx, const uint8_t *frame, size_t len) {
    (void)ctx;
    g_rx_count++;
    g_rx_last_len = len;
    if (frame && len > 0) {
        size_t cp = len <= sizeof(g_rx_last_buf) ? len : sizeof(g_rx_last_buf);
        memcpy(g_rx_last_buf, frame, cp);
    }
}

void torture_rx_reset(void) {
    g_rx_count = 0;
    g_rx_last_len = 0;
}
size_t torture_rx_count(void) { return g_rx_count; }
size_t torture_rx_last_len(void) { return g_rx_last_len; }
const uint8_t *torture_rx_last_buf(void) { return g_rx_last_buf; }

extern int32_t dde_module_entry(const struct dde_host_ops *ops, struct dde_driver_api *api);
extern int torture_run_all(void);

int main(void) {
    struct dde_host_ops ops;
    memset(&ops, 0, sizeof(ops));
    ops.abi_version = UEFI_DRIVERS_ABI_VERSION;
    ops.alloc_pages = mock_host_alloc_pages;
    ops.free_pages  = mock_host_free_pages;
    ops.alloc_pool  = mock_host_alloc_pool;
    ops.free_pool   = mock_host_free_pool;
    ops.time_us     = mock_time_us;
    ops.stall_us    = mock_stall_us;
    ops.log         = mock_log;
    ops.rx_packet   = mock_rx_packet;

    struct dde_driver_api api;
    memset(&api, 0, sizeof(api));
    if (dde_module_entry(&ops, &api) != 0) {
        fprintf(stderr, "FAIL: dde_module_entry failed\n");
        return 1;
    }

    if (torture_run_all() != 0) return 1;
    printf("ALL DDE_CORE GUARD-PAGE & CHURN TORTURE TESTS PASSED\n");
    return 0;
}
