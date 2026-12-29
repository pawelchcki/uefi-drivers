#ifndef UEFI_DRIVERS_LINUX_SCATTERLIST_H
#define UEFI_DRIVERS_LINUX_SCATTERLIST_H

#include "dde_linux_compat.h"

#define SG_CHAIN  0x01UL
#define SG_END    0x02UL
#define SG_PAGE_LINK_MASK (SG_CHAIN | SG_END)

struct scatterlist {
    unsigned long page_link;
    unsigned int  offset;
    unsigned int  length;
    dma_addr_t    dma_address;
    unsigned int  dma_length;
};

static inline bool sg_is_chain(const struct scatterlist *sg) { return (sg->page_link & SG_CHAIN) != 0; }
static inline bool sg_is_last(const struct scatterlist *sg)  { return (sg->page_link & SG_END) != 0; }
static inline struct scatterlist *sg_chain_ptr(const struct scatterlist *sg) {
    return (struct scatterlist *)(sg->page_link & ~SG_PAGE_LINK_MASK);
}
static inline struct page *sg_page(const struct scatterlist *sg) {
    return (struct page *)(sg->page_link & ~SG_PAGE_LINK_MASK);
}
static inline void sg_assign_page(struct scatterlist *sg, struct page *page) {
    unsigned long page_link = sg->page_link & SG_PAGE_LINK_MASK;
    sg->page_link = page_link | (unsigned long)page;
}
static inline void sg_set_page(struct scatterlist *sg, struct page *page, unsigned int len, unsigned int offset) {
    sg_assign_page(sg, page);
    sg->offset = offset;
    sg->length = len;
    sg->dma_address = (dma_addr_t)((uintptr_t)page_address(page) + offset);
    sg->dma_length = len;
}
static inline void sg_set_buf(struct scatterlist *sg, const void *buf, unsigned int buflen) {
    struct page *pg = virt_to_page(buf);
    if (pg) {
        unsigned int off = (unsigned int)((uintptr_t)buf - (uintptr_t)page_address(pg));
        sg_set_page(sg, pg, buflen, off);
    } else {
        /* Fallback for kmalloc/stack buffers not in g_tracked_pages: store raw pointer in dma_address! */
        sg->page_link = sg->page_link & SG_PAGE_LINK_MASK;
        sg->offset = (unsigned int)((uintptr_t)buf & (PAGE_SIZE - 1));
        sg->length = buflen;
        sg->dma_address = (dma_addr_t)(uintptr_t)buf;
        sg->dma_length = buflen;
    }
}
static inline phys_addr_t sg_phys(const struct scatterlist *sg) {
    if (sg->dma_address) return (phys_addr_t)sg->dma_address;
    struct page *pg = sg_page(sg);
    return pg ? (phys_addr_t)((uintptr_t)page_address(pg) + sg->offset) : 0;
}
static inline void *sg_virt(const struct scatterlist *sg) {
    return (void *)(uintptr_t)sg_phys(sg);
}
#define sg_dma_address(sg) ((sg)->dma_address)
#define sg_dma_len(sg)     ((sg)->dma_length)
static inline void sg_mark_end(struct scatterlist *sg) {
    sg->page_link |= SG_END;
    sg->page_link &= ~SG_CHAIN;
}
static inline void sg_unmark_end(struct scatterlist *sg) { sg->page_link &= ~SG_END; }
static inline void sg_init_table(struct scatterlist *sgl, unsigned int nents) {
    memset(sgl, 0, sizeof(*sgl) * nents);
    if (nents > 0) sg_mark_end(&sgl[nents - 1]);
}
static inline void sg_init_one(struct scatterlist *sg, const void *buf, unsigned int buflen) {
    sg_init_table(sg, 1);
    sg_set_buf(sg, buf, buflen);
}
static inline void sg_chain(struct scatterlist *prv, unsigned int prv_nents, struct scatterlist *sgl) {
    prv[prv_nents - 1].offset = 0;
    prv[prv_nents - 1].length = 0;
    prv[prv_nents - 1].page_link = ((unsigned long)sgl | SG_CHAIN) & ~SG_END;
}
static inline struct scatterlist *sg_next(struct scatterlist *sg) {
    if (sg_is_last(sg)) return NULL;
    sg++;
    if (sg_is_chain(sg)) sg = sg_chain_ptr(sg);
    return sg;
}
#define for_each_sg(sglist, sg, nr, __i) \
    for (__i = 0, sg = (sglist); __i < (nr) && sg; __i++, sg = sg_next(sg))

#endif /* UEFI_DRIVERS_LINUX_SCATTERLIST_H */
