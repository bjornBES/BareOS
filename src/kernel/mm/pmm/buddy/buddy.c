/*
 * File: buddy.c
 * File Created: 02 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 02 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#include "mm/pmm/frame_allocator.h"
#include "mm/pmm/pmm_register.h"
#include "mm/pmm/pmm_info.h"
#include "mm/pmm/pmm.h"

#include "debug/debug.h"

#include "asm/page_arch.h"

#include "math.h"
#include "align.h"
#include "memory.h"

#define MODULE                  "buddy"

#define BUDDY_MAX_ORDER         11 // 2^0 * 4KiB to 2^10 * 4KiB = 4KiB to 4MiB
#define MAX_SIZE                (1 << (BUDDY_MAX_ORDER - 1)) * PAGE_SIZE
#define LOW_SIZE                1 * PAGE_SIZE

#define BUDDY_BLOCK_SIZE(order) ((1 << order) * PAGE_SIZE)
#define MAX_ORDER0_BLOCKS       (0x40000000 / PAGE_SIZE)

typedef struct frame_allocator_stats
{
    size_t total_frames;
    size_t free_frames;
    size_t per_order_count[BUDDY_MAX_ORDER];

} frame_allocator_stats_t;

typedef struct buddy_free_node
{
    struct buddy_free_node *next;
    struct buddy_free_node *prev;
} buddy_free_node_t;

typedef struct buddy_order
{
    buddy_free_node_t *free_list;
    size_t count;
} buddy_order_t;

typedef struct buddy
{
    buddy_order_t orders[BUDDY_MAX_ORDER];
    paddr_t start;
    paddr_t end;
    size_t order_bit_offset[BUDDY_MAX_ORDER];
    paddr_t bitmap_phys;
    size_t bitmap_bytes;
    uint8_t *free_bitmap;
} buddy_t;

void buddy_print_info_verbose(allocator_info_t *allocator);
void buddy_print_info(allocator_info_t *allocator);
void buddy_stats(allocator_info_t *allocator, frame_allocator_stats_t *out);
status_t buddy_free(allocator_info_t *allocator, paddr_t physaddr, size_t nframes);
status_t buddy_alloc(allocator_info_t *allocator, size_t nframes, paddr_t *out_phys);
status_t buddy_alloc_at(allocator_info_t *allocator, paddr_t addr, size_t order, paddr_t *phys_out);

int buddy_free_block(allocator_info_t *allocator, paddr_t physaddr, uint32_t order);

INTERNAL ALWAYS_INLINE void buddy_list_push(buddy_order_t *o, buddy_free_node_t *node)
{
    node->prev = NULL;
    node->next = o->free_list;
    if (o->free_list)
    {
        o->free_list->prev = node;
    }
    o->free_list = node;
    o->count++;
}

INTERNAL ALWAYS_INLINE void buddy_list_remove(buddy_order_t *o, buddy_free_node_t *node)
{
    if (node->prev)
    {
        node->prev->next = node->next;
    }
    else
    {
        o->free_list = node->next;
    }
    if (node->next)
    {
        node->next->prev = node->prev;
    }
    o->count--;
}

INTERNAL ALWAYS_INLINE buddy_free_node_t *buddy_list_pop(buddy_order_t *o)
{
    buddy_free_node_t *node = o->free_list;
    if (node)
    {
        buddy_list_remove(o, node);
    }
    return node;
}

INTERNAL ALWAYS_INLINE size_t buddy_block_index(buddy_t *global_buddy, paddr_t addr, size_t order)
{
    return ((addr - global_buddy->start) / PAGE_SIZE) >> order;
}

INTERNAL ALWAYS_INLINE bool buddy_bit_test(buddy_t *global_buddy, size_t order, size_t index)
{
    size_t bit = global_buddy->order_bit_offset[order] + index;
    return (global_buddy->free_bitmap[bit / 8] >> (bit % 8)) & 1;
}

INTERNAL ALWAYS_INLINE void buddy_bit_set(buddy_t *global_buddy, size_t order, size_t index)
{
    size_t bit = global_buddy->order_bit_offset[order] + index;
    global_buddy->free_bitmap[bit / 8] |= (1 << (bit % 8));
}

INTERNAL ALWAYS_INLINE void buddy_bit_clear(buddy_t *global_buddy, size_t order, size_t index)
{
    size_t bit = global_buddy->order_bit_offset[order] + index;
    global_buddy->free_bitmap[bit / 8] &= ~(1 << (bit % 8));
}

status_t buddy_setup(allocator_info_t *out, const pmm_zone_info_t *info)
{
    ENTER_FUNC("%p, %p", out, info);
    paddr_t phys_buddy;
    status_t ret = pmm_alloc_frame(&phys_buddy);
    if (ret)
    {
        KERRNO_CHECK_RETURN(ret);
        KERNEL_PANIC(MODULE, "early heap is exhausted\n");
    }
    buddy_t *global_buddy = (buddy_t *)phys_to_virt_auto(phys_buddy);
    memset(global_buddy, 0, sizeof(buddy_t));

    trace_debug(MODULE, "start        = %016llx end      = %016llx\n", info->phys_start, info->phys_end);
    size_t total_frames = PAGE_COUNT(info->phys_end - info->phys_start);
    size_t total_bits = 0;
    for (size_t i = 0; i < BUDDY_MAX_ORDER; i++)
    {
        global_buddy->order_bit_offset[i] = total_bits;
        total_bits += (total_frames >> i) + 1;
    }
    size_t bitmap_bytes = PAGE_ALIGN_UP((total_bits + 7) / 8);
    size_t bitmap_frames = bitmap_bytes / PAGE_SIZE;

    paddr_t bitmap_phys;
    ret = pmm_alloc_frame(&bitmap_phys);
    KERRNO_CHECK_RETURN(ret);
    if (ret)
    {
        KERNEL_PANIC(MODULE, "early heap is exhausted\n");
    }
    for (size_t f = 1; f < bitmap_frames; f++)
    {
        ret = pmm_alloc_frame(NULL);
        KERRNO_CHECK_RETURN(ret);
        if (ret)
        {
            KERNEL_PANIC(MODULE, "early heap is exhausted\n");
        }
    }

    global_buddy->bitmap_phys = bitmap_phys;
    global_buddy->bitmap_bytes = bitmap_bytes;

    out->priv = (void *)global_buddy;

    return KERRNO_SUCCESS;
}

status_t buddy_initialize(allocator_info_t *out, const pmm_zone_info_t *info)
{
    ENTER_FUNC("%p, %p", out, info);
    buddy_t *global_buddy = out->priv;

    global_buddy->start = info->phys_start;
    global_buddy->end = info->phys_end;
    global_buddy->free_bitmap = (uint8_t *)phys_to_virt_auto(global_buddy->bitmap_phys);
    trace_debug(MODULE, "global_buddy->bitmap_phys = %p\n", global_buddy->bitmap_phys);
    trace_debug(MODULE, "global_buddy->free_bitmap = %p\n", global_buddy->free_bitmap);
    memset(global_buddy->free_bitmap, 0, global_buddy->bitmap_bytes);

    // trace_debug(MODULE, "region start=%p end=%p", global_buddy->start, global_buddy->end);
    // trace_debug(MODULE, "mapping the frames");
    // trace_debug(MODULE, "%p..%p size %x", global_buddy->start, global_buddy->end, global_buddy->end - global_buddy->start);

    paddr_t addr = global_buddy->start;
    while (addr < global_buddy->end)
    {
        uint32_t order = BUDDY_MAX_ORDER - 1;
        while (order > 0)
        {
            size_t block_size = BUDDY_BLOCK_SIZE(order);
            if (addr + block_size <= global_buddy->end && (addr % block_size == 0))
            {
                break;
            }
            order--;
        }

        trace_debug(MODULE, "  inserting addr=%p order=%d\n", addr, order);
        buddy_free_block(out, addr, order);
        addr += BUDDY_BLOCK_SIZE(order);
    }
    return KERRNO_SUCCESS;
}

void buddy_print_info_verbose(allocator_info_t *allocator)
{
    buddy_t *global_buddy = allocator->priv;
    buddy_print_info(allocator);

    for (size_t i = 0; i < BUDDY_MAX_ORDER; i++)
    {
        buddy_order_t *o = &global_buddy->orders[i];
        if (o->count == 0)
        {
            continue;
        }

        trace_debug(MODULE, "  order[%u] blocks:\n", i);
        buddy_free_node_t *node = o->free_list;
        size_t j = 0;
        while (node)
        {
            paddr_t addr = virt_to_phys_auto((vaddr_t)node);
            trace_debug(MODULE, "    [%4zu] %p/%p index=0x%x\n", j, addr, node, buddy_block_index(global_buddy, addr, i));
            node = node->next;
            j++;
        }
    }
}

void buddy_print_info(allocator_info_t *allocator)
{
    buddy_t *global_buddy = allocator->priv;
    frame_allocator_stats_t st;
    buddy_stats(allocator, &st);

    trace_debug(MODULE, "=== Buddy Allocator Info ===\n");
    trace_debug(MODULE, "Region: %p..%p (size: %x)\n\n", global_buddy->start, global_buddy->end, (uint32_t)(global_buddy->end - global_buddy->start));

    for (size_t i = 0; i < BUDDY_MAX_ORDER; i++)
    {
        size_t block_size = BUDDY_BLOCK_SIZE(i);
        size_t free_bytes = st.per_order_count[i] * block_size;
        trace_debug(MODULE, "  order[%2u] block_size=%8x  count=%5u  free=%x bytes\n", i, block_size, st.per_order_count[i], free_bytes);
    }

    trace_debug(MODULE, "\n");
    size_t total_free_bytes = st.free_frames * PAGE_SIZE;
    size_t total_bytes = st.total_frames * PAGE_SIZE;
    trace_debug(MODULE, "Total free: %x/%x bytes (%u KiB / %u MiB)\n", total_free_bytes, total_bytes, (uint32_t)(total_free_bytes / 1024), (uint32_t)(total_free_bytes / (1024 * 1024)));
    trace_debug(MODULE, "============================\n");
}

void buddy_stats(allocator_info_t *allocator, frame_allocator_stats_t *out)
{
    buddy_t *global_buddy = allocator->priv;
    memset(out, 0, sizeof(*out));
    out->total_frames = (global_buddy->end - global_buddy->start) / PAGE_SIZE;

    for (size_t i = 0; i < BUDDY_MAX_ORDER; i++)
    {
        buddy_order_t *o = &global_buddy->orders[i];
        out->per_order_count[i] = o->count;
        out->free_frames += o->count * (1 << i);
    }
}

status_t buddy_free_block(allocator_info_t *allocator, paddr_t physaddr, uint32_t order)
{
    buddy_t *global_buddy = allocator->priv;
    // trace_debug(MODULE, "buddy_free addr=%p order=%d", physaddr, order);
    if (order >= BUDDY_MAX_ORDER)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "order is not valid\n");
    }
    // trace_debug(MODULE, "global_buddy = %p", global_buddy);

    paddr_t addr = physaddr;

    while (order < BUDDY_MAX_ORDER - 1)
    {
        size_t idx = buddy_block_index(global_buddy, addr, order);
        size_t buddy_idx = idx ^ 1;
        paddr_t buddy_addr = global_buddy->start + (buddy_idx << order) * PAGE_SIZE;
        // trace_debug(MODULE, "buddy_addr = %p", buddy_addr);

        if (buddy_addr + BUDDY_BLOCK_SIZE(order) > global_buddy->end)
        {
            break;
        }
        if (!buddy_bit_test(global_buddy, order, buddy_idx))
        {
            break;
        }

        buddy_free_node_t *buddy_node = (buddy_free_node_t *)phys_to_virt_auto(buddy_addr);
        // trace_debug(MODULE, "buddy_node = %p", buddy_node);
        buddy_list_remove(&global_buddy->orders[order], buddy_node);
        buddy_bit_clear(global_buddy, order, buddy_idx);

        addr = (addr < buddy_addr) ? addr : buddy_addr;
        order++;
    }

    // trace_debug(MODULE, "addr = %p, order = %u", addr, order);
    size_t idx = buddy_block_index(global_buddy, addr, order);
    // trace_debug(MODULE, "idx = %u/0x%x", idx, idx);
    buddy_free_node_t *node = (buddy_free_node_t *)phys_to_virt_auto(addr);
    // trace_debug(MODULE, "node = %p", node);
    buddy_list_push(&global_buddy->orders[order], node);
    buddy_bit_set(global_buddy, order, idx);
    return KERRNO_SUCCESS;
}

status_t buddy_free(allocator_info_t *allocator, paddr_t phys, size_t nframes)
{
    paddr_t addr = phys;
    size_t remaining = nframes;

    while (remaining > 0)
    {
        size_t max_align_order = trailing_zero_count(addr / PAGE_SIZE);
        size_t max_fit_order = floor_log2(remaining);
        size_t chunk_order = min(max_align_order, max_fit_order);

        status_t ret = buddy_free_block(allocator, addr, chunk_order);
        if (ret)
        {
            return ret;
        }

        addr += (1 << chunk_order) * PAGE_SIZE;
        remaining -= (1 << chunk_order);
    }
    return KERRNO_SUCCESS;
}

status_t buddy_alloc_block(allocator_info_t *allocator, size_t order, paddr_t *phys_out)
{
    // ENTER_FUNC("%p, %u, %p", allocator, order, phys_out);
    buddy_t *global_buddy = allocator->priv;
    if (order >= BUDDY_MAX_ORDER)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "order is not valid\n");
    }

    uint32_t found_order = order;
    // trace_debug(MODULE, "global_buddy->orders[%u].count = %u", found_order, global_buddy->orders[found_order].count);
    while (found_order < BUDDY_MAX_ORDER && global_buddy->orders[found_order].count == 0)
    {
        found_order++;
        // trace_debug(MODULE, "global_buddy->orders[%u].count = %u", found_order, global_buddy->orders[found_order].count);
    }

    if (found_order == BUDDY_MAX_ORDER)
    {
        KERRNO_RETURN(KERRNO_PHYS_ALLOC_FAILED, "Out of memory\n");
    }

    buddy_free_node_t *node = buddy_list_pop(&global_buddy->orders[found_order]);
    paddr_t addr = virt_to_phys_auto((vaddr_t)node);
    // trace_debug(MODULE, "here 0 addr = %p, global_buddy = %p", addr, global_buddy);
    size_t index = buddy_block_index(global_buddy, addr, found_order);
    // trace_debug(MODULE, "here 0.1 index=0x%x", index);
    buddy_bit_clear(global_buddy, found_order, index);
    // trace_debug(MODULE, "here 1 found_order = %u, order = %u", found_order, order);

    while (found_order > order)
    {
        // trace_debug(MODULE, "here 2");
        found_order--;
        paddr_t split = addr + BUDDY_BLOCK_SIZE(found_order);
        // trace_debug(MODULE, "here 3");
        buddy_free_node_t *split_node = (buddy_free_node_t *)phys_to_virt_auto(split);
        // trace_debug(MODULE, "here 4");
        buddy_list_push(&global_buddy->orders[found_order], split_node);
        // trace_debug(MODULE, "here 5");
        buddy_bit_set(global_buddy, found_order, buddy_block_index(global_buddy, split, found_order));
        // trace_debug(MODULE, "here 6");
    }

    // trace_debug(MODULE, "got addr=%p order=%d", addr, order);
    *phys_out = addr;
    return KERRNO_SUCCESS;
}

status_t buddy_alloc(allocator_info_t *allocator, size_t nframes, paddr_t *out_phys)
{
    size_t order = ceil_log2(nframes);

    paddr_t base;
    status_t state = buddy_alloc_block(allocator, order, &base);
    if (state != 0)
    {
        return state;
    }

    size_t allocated = 1 << order;
    size_t excess = allocated - nframes;

    if (excess > 0)
    {
        paddr_t addr = base + nframes * PAGE_SIZE;
        size_t remaining = excess;
        while (remaining > 0)
        {
            size_t max_align_order = trailing_zero_count(addr / PAGE_SIZE);
            size_t max_fit_order = floor_log2(remaining);
            size_t chunk_order = min(max_align_order, max_fit_order);
            buddy_free_block(allocator, addr, chunk_order);
            addr += (1 << chunk_order) * PAGE_SIZE;
            remaining -= (1 << chunk_order);
        }
    }

    *out_phys = base;
    return KERRNO_SUCCESS;
}

INTERNAL status_t buddy_alloc_at_single(allocator_info_t *allocator, paddr_t addr)
{
    buddy_t *global_buddy = allocator->priv;
    for (uint32_t order = BUDDY_MAX_ORDER - 1;; order--)
    {
        paddr_t block_size = BUDDY_BLOCK_SIZE(order);
        paddr_t block_base = ALIGN_DOWN(addr, block_size);
        size_t idx = buddy_block_index(global_buddy, block_base, order);

        if (buddy_bit_test(global_buddy, order, idx))
        {
            buddy_free_node_t *node = (buddy_free_node_t *)phys_to_virt_auto(block_base);
            buddy_list_remove(&global_buddy->orders[order], node);
            buddy_bit_clear(global_buddy, order, idx);

            while (order > 0)
            {
                order--;
                block_size = BUDDY_BLOCK_SIZE(order);
                paddr_t upper = block_base + block_size;
                if (addr >= upper)
                {
                    buddy_free_block(allocator, block_base, order);
                    block_base = upper;
                }
                else
                {
                    buddy_free_block(allocator, upper, order);
                }
            }
            return KERRNO_SUCCESS;
        }
        if (order == 0)
        {
            break;
        }
    }
    return 1; // already allocated / not in any free list
}

status_t buddy_alloc_at(allocator_info_t *allocator, paddr_t addr, size_t nframes, paddr_t *phys_out)
{
    for (size_t i = 0; i < nframes; i++)
    {
        int rc = buddy_alloc_at_single(allocator, addr + i * PAGE_SIZE);
        if (rc != 0)
        {
            return rc;
        }
    }
    *phys_out = addr;
    return KERRNO_SUCCESS;
}

frame_allocator_t buddy_allocator = {
    .name = "buddy",
    .setup = buddy_setup,
    .initialize = buddy_initialize,
    .ops.stats = buddy_stats,
    .ops.print_stat = buddy_print_info,
    .ops.print_stat_verbose = buddy_print_info_verbose,
    .ops.alloc = buddy_alloc,
    .ops.free = buddy_free,
    .ops.alloc_at = buddy_alloc_at,
};
INITCALL_ALLOCATOR(buddy_allocator);
