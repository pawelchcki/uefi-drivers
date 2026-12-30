/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Freestanding kernel-side torture suite linked against sdk/src/dde_core.c.
 */
#include "dde_host.h"
#include "dde_linux_compat.h"
#include "dde_mac80211.h"
#include <linux/scatterlist.h>
#ifdef DDE_TEST_MAC80211
#include "dde_wpa2.h"
#endif

extern void   torture_set_alloc_mode(int guard_pages, int use_arena);
extern size_t torture_live_pages(void);
extern size_t torture_live_pool(void);
extern void   torture_fail(const char *msg, long long a, long long b);
extern void   torture_pass(const char *msg);
extern void   torture_rx_reset(void);
extern size_t torture_rx_count(void);
extern size_t torture_rx_last_len(void);
extern const uint8_t *torture_rx_last_buf(void);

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

/* 5. Wave-2 hardening regressions for dde_core.c */
static int g_timer_fired = 0;
static void test_timer_cb(struct timer_list *t) { (void)t; g_timer_fired++; }
static void test_timer_poison_cb(struct timer_list *t) { (void)t; torture_fail("cancelled timer fired", 0, 0); }

static int g_work_fired = 0;
static struct work_struct *g_reentrant_victim = NULL;
static void test_work_cb(struct work_struct *w) { (void)w; g_work_fired++; }
static void test_work_poison_cb(struct work_struct *w) { (void)w; torture_fail("cancelled work fired", 0, 0); }
static void test_work_cancels_victim_cb(struct work_struct *w) {
    (void)w;
    g_work_fired++;
    if (g_reentrant_victim) {
        cancel_work_sync(g_reentrant_victim);
        memset(g_reentrant_victim, 0xFE, sizeof(*g_reentrant_victim));
        kfree(g_reentrant_victim);
        g_reentrant_victim = NULL;
    }
}

static int g_tasklet_fired = 0;
static void test_tasklet_cb(struct tasklet_struct *t) { (void)t; g_tasklet_fired++; }
static void test_tasklet_poison_cb(struct tasklet_struct *t) { (void)t; torture_fail("killed tasklet fired", 0, 0); }

static int test_kthread_ret_fn(void *data) {
    int code = *(int *)data;
    while (!kthread_should_stop()) schedule();
    return code;
}

static int test_kthread_nested_outer(void *data) {
    struct task_struct *inner = (struct task_struct *)data;
    int rc = kthread_stop(inner);
    while (!kthread_should_stop()) schedule();
    return rc + 100;
}

static int test_dummy_napi_poll(struct napi_struct *n, int budget) {
    (void)n; (void)budget; return 0;
}

static void test_wave2_core_hardening(void) {
    torture_set_alloc_mode(0, 0);

    /* 5a. fmt_uint stack overflow, width/prec clamping, INT64_MIN, %pM/%pV NULL */
    char buf[256];
    int r = snprintf(buf, sizeof(buf), "%40d", 123);
    if (r != 40 || strlen(buf) != 40 || strcmp(buf + 37, "123") != 0) {
        torture_fail("snprintf %40d", r, (long long)strlen(buf));
    }
    r = snprintf(buf, sizeof(buf), "%0100u", 7u);
    if (r != 100 || strlen(buf) != 100 || buf[0] != '0' || buf[99] != '7') {
        torture_fail("snprintf %0100u", r, (long long)strlen(buf));
    }
    r = snprintf(buf, sizeof(buf), "%lld", (long long)S64_MIN);
    if (strcmp(buf, "-9223372036854775808") != 0) {
        torture_fail("snprintf INT64_MIN", r, (long long)strlen(buf));
    }
    /* Extreme width must clamp without signed int overflow UB */
    const char *volatile huge_fmt = "%999999999999d";
    r = snprintf(buf, sizeof(buf), huge_fmt, 42);
    if (r != 4096) torture_fail("snprintf huge width clamp", r, 4096);

    /* %pM and %pV with NULL must consume suffix and print "(null)", NOT "0x0M"/"0x0V" */
    snprintf(buf, sizeof(buf), "[%pM][%pV][%pI4][%pU][%pg]",
             (const void *)NULL, (const void *)NULL, (const void *)NULL,
             (const void *)NULL, (const void *)NULL);
    if (strcmp(buf, "[(null)][(null)][(null)][(null)][(null)]") != 0) {
        torture_fail("snprintf %p* NULL", (long long)strlen(buf), 0);
    }

    /* 5b. Timer / work / delayed_work / tasklet cancel+free UAF & >64 cycles saturation */
    for (int i = 0; i < 80; i++) {
        struct timer_list *t = (struct timer_list *)kzalloc(sizeof(*t), GFP_KERNEL);
        timer_setup(t, test_timer_poison_cb, 0);
        mod_timer(t, dde_jiffies() + 1);
        del_timer_sync(t);
        memset(t, 0xFE, sizeof(*t));
        kfree(t);
    }
    mdelay(5);
    dde_core_poll_once(); /* Must not UAF any freed timer! */

    /* Verify timer table did not saturate: 81st timer fires cleanly */
    g_timer_fired = 0;
    struct timer_list *live_t = (struct timer_list *)kzalloc(sizeof(*live_t), GFP_KERNEL);
    timer_setup(live_t, test_timer_cb, 0);
    mod_timer(live_t, dde_jiffies() + 1);
    mdelay(5);
    dde_core_poll_once();
    if (g_timer_fired != 1) torture_fail("timer after 80 cancels did not fire", g_timer_fired, 1);
    memset(live_t, 0xFE, sizeof(*live_t));
    kfree(live_t);
    dde_core_poll_once(); /* One-shot timer removed on fire: must not UAF! */

    for (int i = 0; i < 80; i++) {
        struct work_struct *w = (struct work_struct *)kzalloc(sizeof(*w), GFP_KERNEL);
        INIT_WORK(w, test_work_poison_cb);
        if (!schedule_work(w)) torture_fail("schedule_work saturated", i, 0);
        cancel_work_sync(w);
        memset(w, 0xFE, sizeof(*w));
        kfree(w);
    }
    flush_scheduled_work();

    /* Verify work queue did not saturate: 81st work item fires cleanly */
    g_work_fired = 0;
    struct work_struct *live_w = (struct work_struct *)kzalloc(sizeof(*live_w), GFP_KERNEL);
    INIT_WORK(live_w, test_work_cb);
    if (!schedule_work(live_w)) torture_fail("schedule_work after 80 cancels", 0, 0);
    flush_scheduled_work();
    if (g_work_fired != 1) torture_fail("81st work item did not fire", g_work_fired, 1);
    kfree(live_w);

    /* Re-entrant cancel + free of work B inside work A callback */
    g_work_fired = 0;
    struct work_struct *wa = (struct work_struct *)kzalloc(sizeof(*wa), GFP_KERNEL);
    g_reentrant_victim = (struct work_struct *)kzalloc(sizeof(*g_reentrant_victim), GFP_KERNEL);
    INIT_WORK(wa, test_work_cancels_victim_cb);
    INIT_WORK(g_reentrant_victim, test_work_poison_cb);
    schedule_work(wa);
    schedule_work(g_reentrant_victim);
    flush_scheduled_work();
    if (g_work_fired != 1 || g_reentrant_victim != NULL) {
        torture_fail("reentrant work cancel", g_work_fired, 1);
    }
    kfree(wa);

    /* Delayed work cancel + free */
    for (int i = 0; i < 40; i++) {
        struct delayed_work *dw = (struct delayed_work *)kzalloc(sizeof(*dw), GFP_KERNEL);
        INIT_DELAYED_WORK(dw, test_work_poison_cb);
        schedule_delayed_work(dw, 2);
        cancel_delayed_work_sync(dw);
        memset(dw, 0xFE, sizeof(*dw));
        kfree(dw);
    }
    mdelay(5);
    dde_core_poll_once();

    /* Tasklet kill + free & >64 cycles saturation */
    for (int i = 0; i < 80; i++) {
        struct tasklet_struct *tl = (struct tasklet_struct *)kzalloc(sizeof(*tl), GFP_KERNEL);
        tasklet_setup(tl, test_tasklet_poison_cb);
        tasklet_schedule(tl);
        tasklet_kill(tl);
        memset(tl, 0xFE, sizeof(*tl));
        kfree(tl);
    }
    dde_core_poll_once();

    g_tasklet_fired = 0;
    struct tasklet_struct *live_tl = (struct tasklet_struct *)kzalloc(sizeof(*live_tl), GFP_KERNEL);
    tasklet_setup(live_tl, test_tasklet_cb);
    tasklet_schedule(live_tl);
    dde_core_poll_once();
    if (g_tasklet_fired != 1) torture_fail("tasklet after 80 kills did not fire", g_tasklet_fired, 1);
    tasklet_kill(live_tl);
    kfree(live_tl);

    /* 5c. skb_linearize + netif_receive_skb nonlinear > 4096B & mac_header underflow */
    {
        struct sk_buff *skb = alloc_skb(128, GFP_ATOMIC);
        skb_reserve(skb, 16);
        skb_put_data(skb, "HEADER0123456789", 16);
        struct page *p0 = alloc_pages(GFP_ATOMIC, 0);
        struct page *p1 = alloc_pages(GFP_ATOMIC, 0);
        memset(page_address(p0), 0xA1, 4096);
        memset(page_address(p1), 0xB2, 4096);
        skb_add_rx_frag(skb, 0, p0, 128, 3000, 4096);
        skb_add_rx_frag(skb, 1, p1, 64, 2000, 4096);
        if (skb_linearize(skb) != 0) torture_fail("skb_linearize failed", 0, 0);
        if (skb_is_nonlinear(skb) || skb->len != 5016 || skb->shinfo.nr_frags != 0 ||
            memcmp(skb->data, "HEADER0123456789", 16) != 0 ||
            skb->data[16] != 0xA1 || skb->data[3015] != 0xA1 ||
            skb->data[3016] != 0xB2 || skb->data[5015] != 0xB2) {
            torture_fail("skb_linearize data mismatch", (long long)skb->len, 5016);
        }
        dev_kfree_skb(skb);
    }

    /* netif_receive_skb with nonlinear > 4096B frame (5014 bytes!) */
    {
        torture_rx_reset();
        struct sk_buff *skb = alloc_skb(128, GFP_ATOMIC);
        skb_reserve(skb, 16);
        u8 eth_hdr_bytes[14] = { 0xff,0xff,0xff,0xff,0xff,0xff, 0x02,1,2,3,4,5, 0x08,0x00 };
        skb_put_data(skb, eth_hdr_bytes, 14);
        skb_reset_mac_header(skb);
        skb_pull(skb, 14);
        struct page *p0 = alloc_pages(GFP_ATOMIC, 0);
        struct page *p1 = alloc_pages(GFP_ATOMIC, 0);
        memset(page_address(p0), 0x33, 4096);
        memset(page_address(p1), 0x77, 4096);
        skb_add_rx_frag(skb, 0, p0, 0, 3000, 4096);
        skb_add_rx_frag(skb, 1, p1, 0, 2000, 4096);
        netif_receive_skb(skb);
        if (torture_rx_count() != 1 || torture_rx_last_len() != 5014 ||
            torture_rx_last_buf()[14] != 0x33 || torture_rx_last_buf()[3014] != 0x77 ||
            torture_rx_last_buf()[5013] != 0x77) {
            torture_fail("netif_receive_skb nonlinear > 4096B",
                         (long long)torture_rx_count(), (long long)torture_rx_last_len());
        }
    }

    /* netif_receive_skb with mac_header > skb->data - skb->head (underflow guard) */
    {
        torture_rx_reset();
        struct sk_buff *skb = alloc_skb(128, GFP_ATOMIC);
        skb_put_zero(skb, 64);
        skb->mac_header = 200; /* Past skb->data! */
        netif_receive_skb(skb);
        if (torture_rx_count() != 0) {
            torture_fail("netif_receive_skb accepted underflow mac_header",
                         (long long)torture_rx_count(), 0);
        }
    }

    /* 5d. skb_to_sgvec negative offset, INT_MIN, and OOB bounds */
    {
        struct sk_buff *skb = alloc_skb(128, GFP_ATOMIC);
        skb_put_zero(skb, 64);
        struct scatterlist sg[4];
        sg_init_table(sg, 4);
        if (skb_to_sgvec(skb, sg, -1, 16) != -EINVAL ||
            skb_to_sgvec(skb, sg, INT_MIN, 16) != -EINVAL ||
            skb_to_sgvec(skb, sg, 0, -4) != -EINVAL ||
            skb_to_sgvec(skb, sg, 60, 10) != -EINVAL ||
            skb_to_sgvec(skb, sg, 65, 1) != -EINVAL) {
            torture_fail("skb_to_sgvec accepted invalid offset/len", 0, 0);
        }
        int nsg = skb_to_sgvec(skb, sg, 16, 32);
        if (nsg != 1) torture_fail("skb_to_sgvec valid failed", nsg, 1);
        dev_kfree_skb(skb);
    }

    /* 5e. skb_page_frag_refill u32 wraparound */
    {
        struct page_frag pfrag;
        memset(&pfrag, 0, sizeof(pfrag));
        if (!skb_page_frag_refill(1024, &pfrag, GFP_ATOMIC) || !pfrag.page) {
            torture_fail("skb_page_frag_refill initial", 0, 0);
        }
        struct page *orig = pfrag.page;
        pfrag.offset = 0xFFFFFF00u; /* Wraparound trap: offset + 0x200 == 0x100 <= size! */
        if (!skb_page_frag_refill(0x200u, &pfrag, GFP_ATOMIC)) {
            torture_fail("skb_page_frag_refill wraparound refill", 0, 0);
        }
        if (pfrag.offset != 0 || pfrag.page == NULL) {
            torture_fail("skb_page_frag_refill did not refill on wraparound",
                         (long long)pfrag.offset, (long long)(uintptr_t)orig);
        }
        /* Huge sz wraparound must return false */
        pfrag.offset = 100;
        if (skb_page_frag_refill(0xFFFFFFA0u, &pfrag, GFP_ATOMIC)) {
            torture_fail("skb_page_frag_refill accepted huge sz wraparound", 0, 0);
        }
        put_page(pfrag.page);
    }

    /* 5f. idr_get_next negative *nextid */
    {
        struct idr idr;
        idr_init(&idr);
        int id0 = idr_alloc(&idr, (void *)0xCAFE, 0, 64, GFP_KERNEL);
        int next = -5;
        void *got = idr_get_next(&idr, &next);
        if (id0 != 0 || got != (void *)0xCAFE || next != 0) {
            torture_fail("idr_get_next negative nextid", next, (long long)(uintptr_t)got);
        }
        next = INT_MIN;
        got = idr_get_next(&idr, &next);
        if (got != (void *)0xCAFE || next != 0) {
            torture_fail("idr_get_next INT_MIN", next, 0);
        }
        idr_destroy(&idr);
    }

    /* 5g. Tombstone slot reuse (kthread + NAPI + PCI) and nested kthread_stop return code */
    {
        for (int i = 0; i < 16; i++) {
            int code = 10 + i;
            struct task_struct *kt = kthread_run(test_kthread_ret_fn, &code, "kt%d", i);
            if (IS_ERR(kt)) torture_fail("kthread_run slot reuse", i, 0);
            int rc = kthread_stop(kt);
            if (rc != code) torture_fail("kthread_stop return code", rc, code);
        }
        /* Nested kthread_stop: outer stops inner without clobbering g_main_sp */
        int inner_code = 42;
        struct task_struct *inner = kthread_run(test_kthread_ret_fn, &inner_code, "inner");
        struct task_struct *outer = kthread_run(test_kthread_nested_outer, inner, "outer");
        if (IS_ERR(inner) || IS_ERR(outer)) torture_fail("nested kthread_run", 0, 0);
        int outer_rc = kthread_stop(outer);
        if (outer_rc != 142) torture_fail("nested kthread_stop rc", outer_rc, 142);

        for (int i = 0; i < 20; i++) {
            struct napi_struct napi;
            netif_napi_add(NULL, &napi, test_dummy_napi_poll);
            netif_napi_del(&napi);
        }
        for (int i = 0; i < 20; i++) {
            struct pci_driver drv;
            memset(&drv, 0, sizeof(drv));
            if (pci_register_driver(&drv) != 0) torture_fail("pci_register_driver reuse", i, 0);
            pci_unregister_driver(&drv);
        }
    }

    if (torture_live_pages() != 0 || torture_live_pool() != 0) {
        torture_fail("wave2 core leak", (long long)torture_live_pages(), (long long)torture_live_pool());
    }
    torture_pass("wave2 dde_core hardening (fmt/timers/works/tasklets/skb/sgvec/pfrag/idr/tombstones, 0 leaks)");
}

#ifdef DDE_TEST_MAC80211
/* 6. Wave-2 hardening regressions for dde_mac80211.c */
static int g_mock_set_key_calls = 0;
static int g_mock_disable_key_calls = 0;
static bool g_mock_hw_crypto_ok = true;
static u8 g_mock_last_m2_snonce[32];
static bool g_mock_got_m2 = false;
static bool g_mock_got_m4 = false;
static int g_mock_sta_count = 0;
static int g_mock_chanctx_count = 0;
static int g_mock_start_count = 0;
static bool g_mock_fail_add_iface = false;

static const u8 MOCK_AP_BSSID[6] = { 0x02, 0xAA, 0xBB, 0xCC, 0xDD, 0x01 };
static const u8 MOCK_STA_MAC[6]  = { 0x52, 0x54, 0x00, 0x11, 0x22, 0x33 };
static const u8 MOCK_SSID[]      = "Wave2-Test-AP";
static const u8 MOCK_PASS[]      = "wave2-secret-passphrase";
static const u8 MOCK_RSN_IE[22]  = {
    WLAN_EID_RSN, 20, 0x01, 0x00,
    0x00, 0x0f, 0xac, 0x04, 0x01, 0x00,
    0x00, 0x0f, 0xac, 0x04, 0x01, 0x00,
    0x00, 0x0f, 0xac, 0x02, 0x00, 0x00,
};
static const u8 MOCK_LLC_SNAP[6] = { 0xaa, 0xaa, 0x03, 0x00, 0x00, 0x00 };

static u8 g_mock_pmk[32], g_mock_anonce[32], g_mock_ptk[48], g_mock_gtk[16];
static bool g_mock_inject_m1_after_m3 = false;
static bool g_mock_send_bad_kde_m3 = false;

static void mock_inject_rx(struct ieee80211_hw *hw, const u8 *frame, size_t len, u32 rx_flags) {
    struct sk_buff *skb = alloc_skb((unsigned int)len + 32, GFP_ATOMIC);
    skb_put_data(skb, frame, (unsigned int)len);
    IEEE80211_SKB_RXCB(skb)->flag = rx_flags;
    ieee80211_rx_napi(hw, NULL, skb, NULL);
}

static void mock_build_eapol(u8 *out, size_t *out_len, u16 key_info, u16 key_len,
                             u64 replay, const u8 *nonce, const u8 *kd, size_t kd_len,
                             const u8 *kck) {
    memset(out, 0, 32 + 99 + kd_len);
    out[0] = 0x08; out[1] = 0x02; /* Data, FromDS */
    memcpy(out + 4, MOCK_STA_MAC, 6);
    memcpy(out + 10, MOCK_AP_BSSID, 6);
    memcpy(out + 16, MOCK_AP_BSSID, 6);
    memcpy(out + 24, MOCK_LLC_SNAP, 6);
    out[30] = 0x88; out[31] = 0x8e;
    u8 *e = out + 32;
    size_t elen = 99 + kd_len;
    e[0] = 2; e[1] = 3;
    e[2] = (u8)((elen - 4) >> 8); e[3] = (u8)(elen - 4);
    e[4] = 2;
    e[5] = (u8)(key_info >> 8); e[6] = (u8)key_info;
    e[7] = (u8)(key_len >> 8);  e[8] = (u8)key_len;
    for (int i = 0; i < 8; i++) e[9 + i] = (u8)(replay >> (56 - i * 8));
    if (nonce) memcpy(e + 17, nonce, 32);
    if (kd && kd_len) {
        e[97] = (u8)(kd_len >> 8); e[98] = (u8)kd_len;
        memcpy(e + 99, kd, kd_len);
    }
    if (kck) {
        u8 mic[20];
        dde_hmac_sha1(kck, 16, e, elen, mic);
        memcpy(e + 81, mic, 16);
    }
    *out_len = 32 + elen;
}

static void mock_wifi_tx(struct ieee80211_hw *hw, struct ieee80211_tx_control *ctrl,
                         struct sk_buff *skb) {
    (void)ctrl;
    if (skb && skb->len >= 24) {
        u16 fc = (u16)skb->data[0] | ((u16)skb->data[1] << 8);
        u16 ftype = fc & IEEE80211_FCTL_FTYPE;
        u16 stype = fc & IEEE80211_FCTL_STYPE;
        if (ftype == IEEE80211_FTYPE_MGMT && stype == IEEE80211_STYPE_AUTH) {
            u8 resp[30];
            memset(resp, 0, sizeof(resp));
            resp[0] = 0xB0;
            memcpy(resp + 4, MOCK_STA_MAC, 6);
            memcpy(resp + 10, MOCK_AP_BSSID, 6);
            memcpy(resp + 16, MOCK_AP_BSSID, 6);
            resp[26] = 2; /* seq 2, status 0 */
            mock_inject_rx(hw, resp, sizeof(resp), 0);
        } else if (ftype == IEEE80211_FTYPE_MGMT && stype == IEEE80211_STYPE_ASSOC_REQ) {
            u8 resp[30];
            memset(resp, 0, sizeof(resp));
            resp[0] = 0x10;
            memcpy(resp + 4, MOCK_STA_MAC, 6);
            memcpy(resp + 10, MOCK_AP_BSSID, 6);
            memcpy(resp + 16, MOCK_AP_BSSID, 6);
            resp[24] = 0x11; resp[25] = 0x04;
            resp[28] = 0x01; resp[29] = 0xC0;
            mock_inject_rx(hw, resp, sizeof(resp), 0);
            /* Send M1 (replay=1) */
            u8 m1[256];
            size_t m1_len = 0;
            mock_build_eapol(m1, &m1_len, 0x008Au, 16, 1, g_mock_anonce, NULL, 0, NULL);
            mock_inject_rx(hw, m1, m1_len, 0);
        } else if (ftype == IEEE80211_FTYPE_DATA && skb->len >= 32 + 99 &&
                   memcmp(skb->data + 24, MOCK_LLC_SNAP, 6) == 0 &&
                   skb->data[30] == 0x88 && skb->data[31] == 0x8e) {
            const u8 *e = skb->data + 32;
            u16 ki = ((u16)e[5] << 8) | e[6];
            if ((ki & 0x0200u) == 0) { /* M2 */
                g_mock_got_m2 = true;
                memcpy(g_mock_last_m2_snonce, e + 17, 32);
                dde_wpa2_derive_ptk(g_mock_pmk, MOCK_AP_BSSID, MOCK_STA_MAC,
                                    g_mock_anonce, g_mock_last_m2_snonce, g_mock_ptk);
                u8 m3[512];
                size_t m3_len = 0;
                if (g_mock_send_bad_kde_m3) {
                    /* Malformed M3 with kd_len=16 (< 24) MUST be rejected! */
                    u8 bad_kd[16] = { 0 };
                    mock_build_eapol(m3, &m3_len, 0x13CAu, 16, 2, g_mock_anonce,
                                     bad_kd, sizeof(bad_kd), g_mock_ptk);
                    mock_inject_rx(hw, m3, m3_len, 0);
                    /* Also M3 with truncated GTK KDE (elen=10 != 22) MUST be rejected! */
                    u8 bad_plain[16] = { 0xdd, 10, 0x00, 0x0f, 0xac, 0x01, 1, 0, 1,2,3,4, 0xdd, 0, 0, 0 };
                    u8 wrapped_bad[24];
                    size_t wlen = 0;
                    dde_aes128_key_wrap(g_mock_ptk + 16, bad_plain, 16, wrapped_bad, &wlen);
                    mock_build_eapol(m3, &m3_len, 0x13CAu, 16, 2, g_mock_anonce,
                                     wrapped_bad, wlen, g_mock_ptk);
                    mock_inject_rx(hw, m3, m3_len, 0);
                    /* Also M3 with Key Descriptor Version 1 (TKIP) MUST be rejected! */
                    u8 kd_plain[48];
                    memset(kd_plain, 0, sizeof(kd_plain));
                    memcpy(kd_plain, MOCK_RSN_IE, 22);
                    kd_plain[22] = 0xdd; kd_plain[23] = 22;
                    kd_plain[24] = 0x00; kd_plain[25] = 0x0f; kd_plain[26] = 0xac; kd_plain[27] = 0x01;
                    kd_plain[28] = 0x01; kd_plain[29] = 0x00;
                    memcpy(kd_plain + 30, g_mock_gtk, 16);
                    kd_plain[46] = 0xdd; kd_plain[47] = 0x00;
                    u8 wrapped[56];
                    dde_aes128_key_wrap(g_mock_ptk + 16, kd_plain, 48, wrapped, &wlen);
                    mock_build_eapol(m3, &m3_len, 0x13C9u, 16, 2, g_mock_anonce,
                                     wrapped, wlen, g_mock_ptk);
                    mock_inject_rx(hw, m3, m3_len, 0);
                    /* Also M3 with rollback replay=0 (< M1 replay=1) MUST be rejected! */
                    mock_build_eapol(m3, &m3_len, 0x13CAu, 16, 0, g_mock_anonce,
                                     wrapped, wlen, g_mock_ptk);
                    mock_inject_rx(hw, m3, m3_len, 0);
                    if (skb) dev_kfree_skb(skb);
                    return;
                }
                u8 kd_plain[48];
                memset(kd_plain, 0, sizeof(kd_plain));
                memcpy(kd_plain, MOCK_RSN_IE, 22);
                kd_plain[22] = 0xdd; kd_plain[23] = 22;
                kd_plain[24] = 0x00; kd_plain[25] = 0x0f; kd_plain[26] = 0xac; kd_plain[27] = 0x01;
                kd_plain[28] = 0x01; kd_plain[29] = 0x00;
                memcpy(kd_plain + 30, g_mock_gtk, 16);
                kd_plain[46] = 0xdd; kd_plain[47] = 0x00;
                u8 wrapped[56];
                size_t wlen = 0;
                dde_aes128_key_wrap(g_mock_ptk + 16, kd_plain, 48, wrapped, &wlen);
                mock_build_eapol(m3, &m3_len, 0x13CAu, 16, 2, g_mock_anonce,
                                 wrapped, wlen, g_mock_ptk);
                mock_inject_rx(hw, m3, m3_len, 0);
            } else { /* M4 */
                g_mock_got_m4 = true;
                if (g_mock_inject_m1_after_m3) {
                    /* Attacker injects a fresh M1 with higher replay=99 during the 20ms M4 window! */
                    u8 evil_anonce[32];
                    memset(evil_anonce, 0xEE, 32);
                    u8 m1[256];
                    size_t m1_len = 0;
                    mock_build_eapol(m1, &m1_len, 0x008Au, 16, 99, evil_anonce, NULL, 0, NULL);
                    mock_inject_rx(hw, m1, m1_len, 0);
                }
            }
        }
    }
    if (skb) dev_kfree_skb(skb);
}

static int mock_wifi_start(struct ieee80211_hw *hw) { (void)hw; g_mock_start_count++; return 0; }
static void mock_wifi_stop(struct ieee80211_hw *hw, bool s) { (void)hw; (void)s; g_mock_start_count--; }
static int mock_wifi_add_iface(struct ieee80211_hw *hw, struct ieee80211_vif *v) {
    (void)hw; (void)v; return g_mock_fail_add_iface ? -EIO : 0;
}
static void mock_wifi_rem_iface(struct ieee80211_hw *hw, struct ieee80211_vif *v) { (void)hw; (void)v; }
static int mock_wifi_sta_add(struct ieee80211_hw *hw, struct ieee80211_vif *v, struct ieee80211_sta *s) {
    (void)hw; (void)v; (void)s; g_mock_sta_count++; return 0;
}
static int mock_wifi_sta_rem(struct ieee80211_hw *hw, struct ieee80211_vif *v, struct ieee80211_sta *s) {
    (void)hw; (void)v; (void)s; g_mock_sta_count--; return 0;
}
static int mock_wifi_add_ctx(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *c) {
    (void)hw; (void)c; g_mock_chanctx_count++; return 0;
}
static void mock_wifi_rem_ctx(struct ieee80211_hw *hw, struct ieee80211_chanctx_conf *c) {
    (void)hw; (void)c; g_mock_chanctx_count--;
}
static int mock_wifi_assign_ctx(struct ieee80211_hw *hw, struct ieee80211_vif *v,
                                struct ieee80211_bss_conf *b, struct ieee80211_chanctx_conf *c) {
    (void)hw; (void)v; (void)b; (void)c; return 0;
}
static void mock_wifi_unassign_ctx(struct ieee80211_hw *hw, struct ieee80211_vif *v,
                                   struct ieee80211_bss_conf *b, struct ieee80211_chanctx_conf *c) {
    (void)hw; (void)v; (void)b; (void)c;
}
static int mock_wifi_set_key(struct ieee80211_hw *hw, enum set_key_cmd cmd,
                             struct ieee80211_vif *v, struct ieee80211_sta *s,
                             struct ieee80211_key_conf *k) {
    (void)hw; (void)v; (void)s; (void)k;
    if (cmd == DISABLE_KEY) { g_mock_disable_key_calls++; return 0; }
    if (!g_mock_hw_crypto_ok) return -EOPNOTSUPP;
    g_mock_set_key_calls++;
    return 0;
}
static int mock_wifi_hw_scan(struct ieee80211_hw *hw, struct ieee80211_vif *v,
                             struct ieee80211_scan_request *req) {
    (void)v; (void)req;
    /* Inject 1 valid WPA2 beacon and 1 malformed RSN beacon */
    u8 bcn[128];
    memset(bcn, 0, sizeof(bcn));
    bcn[0] = 0x80; /* Beacon */
    memcpy(bcn + 4, "\xff\xff\xff\xff\xff\xff", 6);
    memcpy(bcn + 10, MOCK_AP_BSSID, 6);
    memcpy(bcn + 16, MOCK_AP_BSSID, 6);
    size_t pos = 36;
    bcn[pos++] = WLAN_EID_SSID; bcn[pos++] = (u8)(sizeof(MOCK_SSID) - 1);
    memcpy(bcn + pos, MOCK_SSID, sizeof(MOCK_SSID) - 1); pos += sizeof(MOCK_SSID) - 1;
    bcn[pos++] = WLAN_EID_DS_PARAMS; bcn[pos++] = 1; bcn[pos++] = 6;
    memcpy(bcn + pos, MOCK_RSN_IE, sizeof(MOCK_RSN_IE)); pos += sizeof(MOCK_RSN_IE);
    mock_inject_rx(hw, bcn, pos, 0);

    /* Bogus beacon with truncated RSN IE (elen=2) + channel=0 -> MUST be ignored */
    u8 bad_bcn[96];
    memset(bad_bcn, 0, sizeof(bad_bcn));
    bad_bcn[0] = 0x80;
    memcpy(bad_bcn + 4, "\xff\xff\xff\xff\xff\xff", 6);
    memcpy(bad_bcn + 10, "\x02\xde\xad\xbe\xef\x00", 6);
    memcpy(bad_bcn + 16, "\x02\xde\xad\xbe\xef\x00", 6);
    size_t bpos = 36;
    bad_bcn[bpos++] = WLAN_EID_SSID; bad_bcn[bpos++] = 7;
    memcpy(bad_bcn + bpos, "EvilRSN", 7); bpos += 7;
    bad_bcn[bpos++] = WLAN_EID_RSN; bad_bcn[bpos++] = 2; bad_bcn[bpos++] = 1; bad_bcn[bpos++] = 0;
    mock_inject_rx(hw, bad_bcn, bpos, 0);

    struct cfg80211_scan_info info = { .aborted = false };
    ieee80211_scan_completed(hw, &info);
    return 0;
}

static const struct ieee80211_ops g_mock_wifi_ops = {
    .tx = mock_wifi_tx,
    .start = mock_wifi_start,
    .stop = mock_wifi_stop,
    .add_interface = mock_wifi_add_iface,
    .remove_interface = mock_wifi_rem_iface,
    .sta_add = mock_wifi_sta_add,
    .sta_remove = mock_wifi_sta_rem,
    .add_chanctx = mock_wifi_add_ctx,
    .remove_chanctx = mock_wifi_rem_ctx,
    .assign_vif_chanctx = mock_wifi_assign_ctx,
    .unassign_vif_chanctx = mock_wifi_unassign_ctx,
    .set_key = mock_wifi_set_key,
    .hw_scan = mock_wifi_hw_scan,
};

static void test_wave2_mac80211_hardening(void) {
    torture_set_alloc_mode(0, 0);
    for (int i = 0; i < 32; i++) g_mock_anonce[i] = (u8)(0x50 + i);
    for (int i = 0; i < 16; i++) g_mock_gtk[i] = (u8)(0x90 + i);
    dde_pbkdf2_sha1(MOCK_PASS, sizeof(MOCK_PASS) - 1, MOCK_SSID, sizeof(MOCK_SSID) - 1, 4096, g_mock_pmk, 32);

    struct ieee80211_hw *hw = ieee80211_alloc_hw(64, &g_mock_wifi_ops);
    if (!hw) torture_fail("ieee80211_alloc_hw", 0, 0);
    SET_IEEE80211_PERM_ADDR(hw, MOCK_STA_MAC);
    if (ieee80211_register_hw(hw) != 0) torture_fail("ieee80211_register_hw", 0, 0);

    /* 6a. Failed add_interface must unwind start() */
    g_mock_start_count = 0;
    g_mock_fail_add_iface = true;
    if (dde_mac80211_open() == 0 || g_mock_start_count != 0) {
        torture_fail("add_interface failure leaked start()", g_mock_start_count, 0);
    }
    g_mock_fail_add_iface = false;
    if (dde_mac80211_open() != 0 || g_mock_start_count != 1) {
        torture_fail("dde_mac80211_open failed", g_mock_start_count, 1);
    }

    /* 6b. Scan filters malformed RSN IE */
    struct dde_wifi_bss bss[8];
    int32_t nbss = dde_mac80211_scan(bss, 8);
    if (nbss != 1 || bss[0].security != DDE_WIFI_SEC_WPA2 || bss[0].channel != 6) {
        torture_fail("scan RSN validation", nbss, bss[0].security);
    }

    /* 6c. Malformed M3 KDE / wrong version / rollback replay must all fail connect AND unwind STA/chanctx */
    g_mock_send_bad_kde_m3 = true;
    g_mock_hw_crypto_ok = true;
    int32_t rc = dde_mac80211_connect(MOCK_SSID, sizeof(MOCK_SSID) - 1, MOCK_PASS, sizeof(MOCK_PASS) - 1);
    if (rc == 0 || g_mock_sta_count != 0 || g_mock_chanctx_count != 0) {
        torture_fail("malformed M3 accepted or leaked STA/chanctx", rc, g_mock_sta_count);
    }
    g_mock_send_bad_kde_m3 = false;

    /* 6d. Connect with HW crypto + M1-after-M3 injection during 20ms M4 wait must NOT clobber PTK */
    g_mock_set_key_calls = g_mock_disable_key_calls = 0;
    g_mock_got_m2 = g_mock_got_m4 = false;
    g_mock_inject_m1_after_m3 = true;
    rc = dde_mac80211_connect(MOCK_SSID, sizeof(MOCK_SSID) - 1, MOCK_PASS, sizeof(MOCK_PASS) - 1);
    if (rc != 0 || !g_mock_got_m2 || !g_mock_got_m4 || g_mock_set_key_calls != 2) {
        torture_fail("connect with M1-after-M3 failed", rc, g_mock_set_key_calls);
    }
    g_mock_inject_m1_after_m3 = false;

    /* 6e. HW crypto bypass: Protected=1 plaintext frame WITHOUT RX_FLAG_DECRYPTED MUST be DROPPED! */
    u8 forged[128];
    memset(forged, 0, sizeof(forged));
    forged[0] = 0x08; forged[1] = 0x42; /* Data | FromDS | Protected=1 */
    memcpy(forged + 4, MOCK_STA_MAC, 6);
    memcpy(forged + 10, MOCK_AP_BSSID, 6);
    memcpy(forged + 16, MOCK_AP_BSSID, 6);
    memcpy(forged + 24, MOCK_LLC_SNAP, 6);
    forged[30] = 0x08; forged[31] = 0x00;
    memset(forged + 32, 0xAB, 40);
    torture_rx_reset();
    mock_inject_rx(hw, forged, 72, 0); /* NO RX_FLAG_DECRYPTED! */
    if (torture_rx_count() != 0) {
        torture_fail("HW crypto bypass accepted unencrypted Protected=1 frame!",
                     (long long)torture_rx_count(), 0);
    }
    /* Same frame WITH RX_FLAG_DECRYPTED IS accepted */
    mock_inject_rx(hw, forged, 72, RX_FLAG_DECRYPTED);
    if (torture_rx_count() != 1) {
        torture_fail("HW decrypted frame not delivered", (long long)torture_rx_count(), 1);
    }

    /* 6f. Structural validation: fragmented, non-zero fragnum, 4-addr WDS, +HTC/Order, Null, QoS-Null, A-MSDU MUST all drop! */
    torture_rx_reset();
    /* MoreFrag */
    forged[1] = 0x46; /* FromDS | MoreFrag | Protected */
    mock_inject_rx(hw, forged, 72, RX_FLAG_DECRYPTED);
    /* Non-zero fragment number */
    forged[1] = 0x42; forged[22] = 0x01;
    mock_inject_rx(hw, forged, 72, RX_FLAG_DECRYPTED);
    forged[22] = 0x00;
    /* 4-address WDS (ToDS | FromDS) */
    forged[1] = 0x43;
    mock_inject_rx(hw, forged, 72, RX_FLAG_DECRYPTED);
    /* +HTC / Order */
    forged[1] = 0xC2;
    mock_inject_rx(hw, forged, 72, RX_FLAG_DECRYPTED);
    /* Null data (stype=0x40) */
    forged[0] = 0x48; forged[1] = 0x42;
    mock_inject_rx(hw, forged, 72, RX_FLAG_DECRYPTED);
    /* QoS-Null (stype=0xC0) */
    forged[0] = 0xC8; forged[1] = 0x42;
    mock_inject_rx(hw, forged, 72, RX_FLAG_DECRYPTED);
    /* A-MSDU QoS Data (qc bit 7 set) */
    u8 amsdu[80];
    memset(amsdu, 0, sizeof(amsdu));
    amsdu[0] = 0x88; amsdu[1] = 0x42;
    memcpy(amsdu + 4, MOCK_STA_MAC, 6);
    memcpy(amsdu + 10, MOCK_AP_BSSID, 6);
    memcpy(amsdu + 16, MOCK_AP_BSSID, 6);
    amsdu[24] = 0x80; /* A-MSDU present */
    memcpy(amsdu + 26, MOCK_LLC_SNAP, 6);
    amsdu[32] = 0x08; amsdu[33] = 0x00;
    mock_inject_rx(hw, amsdu, 74, RX_FLAG_DECRYPTED);
    if (torture_rx_count() != 0) {
        torture_fail("structural validation accepted forbidden 802.11 data frame",
                     (long long)torture_rx_count(), 0);
    }

    /* 6g. Nonlinear RX skb (valid <= 2400 linearized; > 2400 dropped safely) */
    {
        torture_rx_reset();
        struct sk_buff *nl = alloc_skb(64, GFP_ATOMIC);
        forged[0] = 0x08; forged[1] = 0x42;
        skb_put_data(nl, forged, 24);
        struct page *pg = alloc_pages(GFP_ATOMIC, 0);
        memcpy(page_address(pg), forged + 24, 48);
        skb_add_rx_frag(nl, 0, pg, 0, 48, 4096);
        IEEE80211_SKB_RXCB(nl)->flag = RX_FLAG_DECRYPTED;
        ieee80211_rx_napi(hw, NULL, nl, NULL);
        if (torture_rx_count() != 1) {
            torture_fail("nonlinear valid mac80211 RX skb not linearized", (long long)torture_rx_count(), 1);
        }

        /* Oversized nonlinear skb (> 2400B) dropped cleanly */
        torture_rx_reset();
        struct sk_buff *big = alloc_skb(64, GFP_ATOMIC);
        skb_put_data(big, forged, 24);
        struct page *pg2 = alloc_pages(GFP_ATOMIC, 0);
        skb_add_rx_frag(big, 0, pg2, 0, 3000, 4096);
        IEEE80211_SKB_RXCB(big)->flag = RX_FLAG_DECRYPTED;
        ieee80211_rx_napi(hw, NULL, big, NULL);
        if (torture_rx_count() != 0) {
            torture_fail("oversized nonlinear mac80211 RX skb accepted", (long long)torture_rx_count(), 0);
        }
    }

    /* 6h. Disconnect disables HW keys (PTK + GTK) */
    dde_mac80211_disconnect();
    if (g_mock_disable_key_calls != 2 || g_mock_sta_count != 0 || g_mock_chanctx_count != 0) {
        torture_fail("disconnect did not disable keys / unwind",
                     g_mock_disable_key_calls, g_mock_sta_count);
    }

    /* 6i. SW CCMP QoS Data RX + per-TID PN + Key ID verification */
    g_mock_hw_crypto_ok = false;
    rc = dde_mac80211_connect(MOCK_SSID, sizeof(MOCK_SSID) - 1, MOCK_PASS, sizeof(MOCK_PASS) - 1);
    if (rc != 0) torture_fail("SW crypto connect failed", rc, 0);

    u8 qhdr[26], qplain[48], qenc[128];
    size_t qenc_len = 0;
    memset(qhdr, 0, sizeof(qhdr));
    qhdr[0] = 0x88; qhdr[1] = 0x02; /* QoS Data, FromDS */
    memcpy(qhdr + 4, MOCK_STA_MAC, 6);
    memcpy(qhdr + 10, MOCK_AP_BSSID, 6);
    memcpy(qhdr + 16, MOCK_AP_BSSID, 6);
    memcpy(qplain, MOCK_LLC_SNAP, 6);
    qplain[6] = 0x08; qplain[7] = 0x00;
    memset(qplain + 8, 0x55, 40);

    /* TID 3, PN=10 with wrong Key ID=1 (PTK expects Key ID=0) -> MUST DROP! */
    qhdr[24] = 3;
    torture_rx_reset();
    dde_ccmp_encrypt(g_mock_ptk + 32, 1, 10, qhdr, qplain, sizeof(qplain), qenc, &qenc_len);
    mock_inject_rx(hw, qenc, qenc_len, 0);
    if (torture_rx_count() != 0) torture_fail("SW CCMP accepted wrong PTK Key ID", 1, 0);

    /* TID 3, PN=10 with Key ID=0 -> ACCEPTED */
    dde_ccmp_encrypt(g_mock_ptk + 32, 0, 10, qhdr, qplain, sizeof(qplain), qenc, &qenc_len);
    mock_inject_rx(hw, qenc, qenc_len, 0);
    if (torture_rx_count() != 1) torture_fail("SW CCMP QoS TID=3 failed", 0, 1);

    /* TID 5, PN=1 (< TID 3's PN=10) -> ACCEPTED because per-TID PN! */
    qhdr[24] = 5;
    dde_ccmp_encrypt(g_mock_ptk + 32, 0, 1, qhdr, qplain, sizeof(qplain), qenc, &qenc_len);
    mock_inject_rx(hw, qenc, qenc_len, 0);
    if (torture_rx_count() != 2) torture_fail("SW CCMP per-TID PN failed", (long long)torture_rx_count(), 2);

    /* Replay TID 5, PN=1 -> DROPPED */
    mock_inject_rx(hw, qenc, qenc_len, 0);
    if (torture_rx_count() != 2) torture_fail("SW CCMP accepted replayed TID=5 PN", (long long)torture_rx_count(), 2);

    /* 6j. unregister_hw followed by scan must return -ENODEV cleanly (no NULL deref!) */
    dde_mac80211_disconnect();
    ieee80211_unregister_hw(hw);
    if (dde_mac80211_scan(bss, 8) != -ENODEV) {
        torture_fail("scan after unregister_hw did not return -ENODEV", 0, 0);
    }
    ieee80211_free_hw(hw);

    if (torture_live_pages() != 0 || torture_live_pool() != 0) {
        torture_fail("wave2 mac80211 leak", (long long)torture_live_pages(), (long long)torture_live_pool());
    }
    torture_pass("wave2 dde_mac80211 hardening (HW crypto bypass/QoS CCMP/per-TID/M1-after-M3/KDE/structural/unregister, 0 leaks)");
}
#endif

int torture_run_all(void) {
    test_guard_page_skb_pool();
    test_50k_rx_churn();
    test_page_hash_collisions_and_oom();
    test_misc_torture();
    test_wave2_core_hardening();
#ifdef DDE_TEST_MAC80211
    test_wave2_mac80211_hardening();
#endif
    return 0;
}
