/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Freestanding kernel-side torture suite linked against sdk/src/dde_core.c.
 */
#include "dde_host.h"
#include "dde_linux_compat.h"
#include "dde_mac80211.h"

extern void   torture_set_alloc_mode(int guard_pages, int use_arena);
extern size_t torture_live_pages(void);
extern size_t torture_live_pool(void);
extern void   torture_fail(const char *msg, long long a, long long b);
extern void   torture_pass(const char *msg);

static uint64_t g_rng = 0xD1B54A32D192ED03ULL;
static uint64_t rng64(void) {
    uint64_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_rng = x;
    return x;
}

static int dummy_initcall(void) { return 0; }
static const dde_initcall_t __test_initcall
    __attribute__((used, section("dde_initcalls"), aligned(8))) = dummy_initcall;

/* 1. Guard-page page_pool + build_skb + skb_free_frag (catches Trial #13 OOB!) */
static void test_guard_page_skb_pool(void) {
    torture_set_alloc_mode(1, 0);

    struct page_pool_params params = { .order = 0, .dma_dir = DMA_FROM_DEVICE };
    struct page_pool *pp = page_pool_create(&params);
    if (!pp || IS_ERR(pp)) torture_fail("page_pool_create", 0, 0);

    for (int i = 0; i < 512; i++) {
        u32 off = 0;
        struct page *pg = page_pool_dev_alloc_frag(pp, &off, 2048);
        if (!pg) torture_fail("page_pool_dev_alloc_frag", i, 0);
        void *va = (u8 *)page_address(pg) + off;
        if (virt_to_head_page(va) != pg || virt_to_head_page((u8 *)va + 4095) != pg) {
            torture_fail("virt_to_head_page mismatch", i, 0);
        }
        struct sk_buff *skb = napi_build_skb(va, 2048);
        if (!skb) torture_fail("napi_build_skb", i, 0);
        skb_put(skb, 1500);
        memset(skb->data, i & 0xff, 1500);
        dev_kfree_skb(skb);
    }

    u32 off = 0;
    struct page *pg = page_pool_dev_alloc_frag(pp, &off, 2048);
    skb_free_frag(page_address(pg));
    void *kfrag = netdev_alloc_frag(1536);
    skb_free_frag(kfrag);
    page_pool_destroy(pp);

    if (torture_live_pages() != 0 || torture_live_pool() != 0) {
        torture_fail("guard-page skb leak", (long long)torture_live_pages(), (long long)torture_live_pool());
    }
    torture_pass("guard-page page_pool + build_skb + skb_free_frag (0 OOB, 0 leaks)");
}

/* 2. 50,000-packet RX ring churn (6x MAX_TRACKED_PAGES!) */
static void test_50k_rx_churn(void) {
    torture_set_alloc_mode(0, 1);

    struct page_pool_params params = { .order = 0, .dma_dir = DMA_FROM_DEVICE };
    struct page_pool *pp = page_pool_create(&params);
    struct sk_buff *ring[512];
    memset(ring, 0, sizeof(ring));

    for (int i = 0; i < 512; i++) {
        u32 off = 0;
        struct page *pg = page_pool_dev_alloc_frag(pp, &off, 2048);
        if (!pg) torture_fail("prefill", i, 0);
        ring[i] = napi_build_skb(page_address(pg), 2048);
    }

    for (int pkt = 0; pkt < 50000; pkt++) {
        int slot = pkt & 511;
        if (!virt_to_head_page(ring[slot]->head)) torture_fail("lost tracked page", pkt, 0);
        dev_kfree_skb(ring[slot]);
        u32 off = 0;
        struct page *pg = page_pool_dev_alloc_frag(pp, &off, 2048);
        if (!pg) torture_fail("OOM during 50k churn", pkt, 0);
        if (virt_to_head_page(page_address(pg)) != pg) torture_fail("untracked page", pkt, 0);
        ring[slot] = napi_build_skb(page_address(pg), 2048);
        if (!ring[slot]) torture_fail("build_skb OOM", pkt, 0);
    }

    for (int i = 0; i < 512; i++) dev_kfree_skb(ring[i]);
    page_pool_destroy(pp);

    if (torture_live_pages() != 0 || torture_live_pool() != 0) {
        torture_fail("50k churn leak", (long long)torture_live_pages(), (long long)torture_live_pool());
    }
    torture_pass("50,000-packet RX ring churn (0 leaks, 0 untracked pages)");
}

/* 3. Multi-order PFN hash collisions + 8,192-page OOM cap & recovery */
static void test_page_hash_collisions_and_oom(void) {
    torture_set_alloc_mode(0, 0);

    struct page *multi[256];
    for (int i = 0; i < 256; i++) {
        unsigned int order = (unsigned int)(i & 3);
        multi[i] = alloc_pages(GFP_ATOMIC, order);
        if (!multi[i]) torture_fail("multi-order alloc", i, order);
        size_t sz = PAGE_SIZE << order;
        u8 *base = (u8 *)page_address(multi[i]);
        for (size_t off = 0; off < sz; off += 4096) {
            if (virt_to_head_page(base + off) != multi[i] ||
                virt_to_head_page(base + off + 4095) != multi[i]) {
                torture_fail("multi-order lookup", i, (long long)off);
            }
        }
    }
    for (int i = 255; i > 0; i--) {
        int j = (int)(rng64() % (uint64_t)(i + 1));
        struct page *t = multi[i]; multi[i] = multi[j]; multi[j] = t;
    }
    for (int i = 0; i < 256; i++) {
        void *va = page_address(multi[i]);
        put_page(multi[i]);
        if (virt_to_head_page(va) != NULL) torture_fail("freed page still in hash", i, 0);
        for (int k = i + 1; k < 256; k++) {
            if (virt_to_head_page(page_address(multi[k])) != multi[k]) {
                torture_fail("backward-shift broke live lookup", i, k);
            }
        }
    }

    torture_set_alloc_mode(0, 1);
    static struct page *full[8192];
    for (int i = 0; i < 8192; i++) {
        full[i] = alloc_pages(GFP_ATOMIC, 0);
        if (!full[i]) torture_fail("failed before cap", i, 0);
    }
    size_t pages_at_cap = torture_live_pages();
    if (alloc_pages(GFP_ATOMIC, 0) != NULL) torture_fail("8193rd alloc should return NULL", 0, 0);
    if (torture_live_pages() != pages_at_cap) {
        torture_fail("rejected alloc leaked host pages", (long long)torture_live_pages(), (long long)pages_at_cap);
    }
    for (int i = 0; i < 8192; i += 2) {
        put_page(full[i]);
        full[i] = NULL;
    }
    for (int i = 1; i < 8192; i += 2) {
        if (virt_to_head_page(page_address(full[i])) != full[i]) {
            torture_fail("odd page lost after 4096 deletions", i, 0);
        }
    }
    for (int i = 0; i < 8192; i += 2) {
        full[i] = alloc_pages(GFP_ATOMIC, 0);
        if (!full[i]) torture_fail("refill failed", i, 0);
    }
    for (int i = 0; i < 8192; i++) put_page(full[i]);

    if (torture_live_pages() != 0 || torture_live_pool() != 0) {
        torture_fail("OOM/collision leak", (long long)torture_live_pages(), (long long)torture_live_pool());
    }
    torture_pass("multi-order PFN hash collisions + 8,192-page OOM cap & recovery (0 leaks)");
}

/* 4. Mixed skb refcounts, multi-frags, kmalloc/krealloc, idr, kthread fibers */
static int test_fiber_fn(void *data) {
    int *target = (int *)data;
    while (!kthread_should_stop()) {
        *target += 1;
        schedule();
    }
    return 0;
}

static void test_misc_torture(void) {
    torture_set_alloc_mode(0, 0);

    struct sk_buff *skb = alloc_skb(512, GFP_ATOMIC);
    struct page *fpg0 = alloc_pages(GFP_ATOMIC, 0);
    struct page *fpg1 = alloc_pages(GFP_ATOMIC, 0);
    get_page(fpg0);
    skb->shinfo.frags[0].page = fpg0;
    skb->shinfo.frags[0].size = 1024;
    skb->shinfo.frags[1].page = fpg1;
    skb->shinfo.frags[1].size = 2048;
    skb->shinfo.nr_frags = 2;
    atomic_inc(&skb->users);
    dev_kfree_skb(skb);
    if (virt_to_head_page(page_address(fpg1)) != fpg1) torture_fail("skb freed early", 0, 0);
    dev_kfree_skb(skb);
    if (virt_to_head_page(page_address(fpg1)) != NULL ||
        virt_to_head_page(page_address(fpg0)) != fpg0) {
        torture_fail("skb frag refcount mismatch", 0, 0);
    }
    put_page(fpg0);

    static const size_t sizes[] = { 0, 1, 7, 16, 63, 64, 65, 128, 511, 512, 2048, 4096, 16384 };
    for (size_t i = 0; i < ARRAY_SIZE(sizes); i++) {
        uint8_t *p = (uint8_t *)kmalloc(sizes[i], GFP_KERNEL | __GFP_ZERO);
        if (!p) torture_fail("kmalloc", (long long)sizes[i], 0);
        size_t expected_sz = sizes[i] ? sizes[i] : 16;
        if (ksize(p) != expected_sz) torture_fail("ksize", (long long)ksize(p), (long long)expected_sz);
        memset(p, 0x5A, expected_sz);
        uint8_t *p2 = (uint8_t *)krealloc(p, expected_sz + 137, GFP_KERNEL);
        if (!p2 || p2[0] != 0x5A || p2[expected_sz - 1] != 0x5A) torture_fail("krealloc", (long long)i, 0);
        kfree(p2);
        kfree(NULL);
    }

    /* 4b2. Integer-overflow & bogus-pointer allocator exploit regressions */
    if (kmalloc((size_t)-16, GFP_KERNEL | __GFP_ZERO) != NULL ||
        kcalloc(0x100000001ULL, 0x100000000ULL, GFP_KERNEL) != NULL ||
        kmalloc_array(0x100000001ULL, 0x100000000ULL, GFP_KERNEL) != NULL) {
        torture_fail("allocator integer overflow not rejected", 0, 0);
    }
    uint8_t fake_stack[128];
    memset(fake_stack, 0xEE, sizeof(fake_stack));
    if (krealloc(fake_stack + 64, 32, GFP_KERNEL) != NULL) {
        torture_fail("krealloc accepted non-kmalloc pointer", 0, 0);
    }

    /* 4b3. vsnprintf %*phN / %pg / %pU / %.*s varargs-desync regression (broken live by btrfs!) */
    static const u8 hex4[4] = { 0xde, 0xad, 0xbe, 0xef };
    static const u8 uuid16[16] = { 0,1,2,3, 4,5, 6,7, 8,9, 10,11,12,13,14,15 };
    char fbuf[160];
    snprintf(fbuf, sizeof(fbuf), "dev=%pg uuid=%pU wanted=0x%*phN found=0x%*phN tail=%.*s:%d",
             (const void *)1, uuid16, 4, hex4, 4, hex4, 4, "OKAY_EXTRA", 42);
    static const char expected_fmt[] =
        "dev=/dev/uefi0 uuid=00010203-0405-0607-0809-0a0b0c0d0e0f wanted=0xdeadbeef found=0xdeadbeef tail=OKAY:42";
    if (strcmp(fbuf, expected_fmt) != 0) {
        torture_fail("vsnprintf %*phN/%pU/%pg mismatch", (long long)strlen(fbuf), (long long)strlen(expected_fmt));
    }

    struct idr idr;
    idr_init(&idr);
    int id0 = idr_alloc(&idr, NULL, 0, 64, GFP_KERNEL);
    int id1 = idr_alloc(&idr, (void *)0x1234, 0, 64, GFP_KERNEL);
    if (id0 != 0 || id1 != 1 || idr_find(&idr, 0) != NULL || idr_find(&idr, 1) != (void *)0x1234) {
        torture_fail("idr basic", id0, id1);
    }
    idr_remove(&idr, 0);
    int id2 = idr_alloc(&idr, (void *)0x5678, 0, 64, GFP_KERNEL);
    if (id2 != 0 || idr_find(&idr, 0) != (void *)0x5678) torture_fail("idr reuse", id2, 0);
    idr_destroy(&idr);

    int counter = 0;
    struct task_struct *kt = kthread_run(test_fiber_fn, &counter, "torture");
    if (IS_ERR(kt)) torture_fail("kthread_run", 0, 0);
    for (int i = 0; i < 10; i++) {
        wake_up_process(kt);
        dde_core_poll_once();
    }
    kthread_stop(kt);
    if (counter < 10) torture_fail("kthread counter", counter, 10);

    if (torture_live_pages() != 0 || torture_live_pool() != 0) {
        torture_fail("misc leak", (long long)torture_live_pages(), (long long)torture_live_pool());
    }
    torture_pass("skb refcounts + kmalloc/krealloc + idr + kthread fibers (0 leaks)");
}

int torture_run_all(void) {
    test_guard_page_skb_pool();
    test_50k_rx_churn();
    test_page_hash_collisions_and_oom();
    test_misc_torture();
    return 0;
}
