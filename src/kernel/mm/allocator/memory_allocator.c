/*
 * File: memory_allocator.c
 * File Created: 07 Mar 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 02 Jul 2026
 * Modified By: BjornBEs
 * -----
 */

// credit to: https://github.com/levex/osdev for the core idea
// https://github.com/levex/osdev/blob/master/memory/malloc.c

#include "mm/allocator/memory_allocator.h"
#include "mm/pmm/pmm.h"
#include "mm/memdefs.h"

#include "asm/mmu_arch.h"

#include "debug/debug.h"

#include "memory.h"
#include "init.h"

#define MODULE "memory_allocator"

#define STATUS_ALLOCATED 0x01

vaddr_t last_alloc = 0;
vaddr_t heap_end = 0;
vaddr_t heap_begin = 0;
uint64_t memory_used = 0;
size_t heap_size;

status_t alloc_new_page()
{
	// ENTER_FUNC("", 0);
    paddr_t phys;
	status_t ret = pmm_alloc_frame(&phys);
    if (ret)
	{
		LOG_RETURN(ret);
	}
	vaddr_t virt = heap_end;  // next virtual page after current end
	// mmu_arch_enable_prints();
    size_t size_mapped;
	ret = mmu_arch_map_page(&kernel_page, virt, phys, kernel_data_flags, &size_mapped);
	// mmu_arch_disable_prints();
	if (ret)
	{
		LOG_RETURN(ret);
	}
	// trace_debug(MODULE, "mapped %p..%p for %u page(s)", virt, phys, PAGE_COUNT(size_mapped));
	
    heap_size++;
	// trace_info(MODULE, "%p + (%u * %x) = %p", heap_begin, heap_size, size_mapped, heap_begin + (heap_size * size_mapped));
    heap_end = heap_begin + (heap_size * size_mapped);
	memset((void*)virt, 0, size_mapped);
	return KERRNO_SUCCESS;
}

status_t allocator_init()
{
	trace_info(MODULE, "init allocator\n");
	heap_begin = MEMORY_HEAP_VIRT_BASE;
	heap_end = heap_begin;
	heap_size = 0;
	last_alloc = heap_begin;
	memory_used = 0;

	alloc_new_page();

	allocator_print_status();

	trace_info(MODULE, "Kernel heap starts at %p\n", heap_begin);
	return KERRNO_SUCCESS;
}
CORE_INITCALL(allocator_init);

void allocator_print_status()
{
	trace_debug(MODULE, "Memory used: %d bytes\n", memory_used);
	trace_debug(MODULE, "Memory free: %d bytes\n", heap_end - heap_begin - memory_used);
	trace_debug(MODULE, "Heap size: %d bytes\n", heap_end - heap_begin);
	trace_debug(MODULE, "Heap start: %p\n", heap_begin);
	trace_debug(MODULE, "Heap end: %p\n", heap_end);
	trace_debug(MODULE, "last_alloc: %p\n", last_alloc);
}

void allocator_print_blocks()
{
	trace_debug(MODULE, "=== Heap Blocks ===\n");
	vaddr_t mem = heap_begin;
	int block_index = 0;

	while (mem < last_alloc)
	{
		alloc_header_t *a = (alloc_header_t *)mem;

		if (!a->size)
			break; // no more blocks

		trace_debug(MODULE, "Block %d: addr=%p size=%u status=%s(%08b)\n",
				  block_index, (mem + sizeof(alloc_header_t)),
				  a->size, a->status ? "allocated" : "free", a->status);

		// move to next block
		mem += sizeof(alloc_header_t);
		mem += a->size;
		mem += sizeof(alloc_footer_t);
		mem += 0x10;
		block_index++;
	}
	trace_debug(MODULE, "=== End of Blocks ===\n");
}

status_t kfree(void *mem)
{
	if (mem == NULL)
	{
		KERRNO_RETURN(KERRNO_BAD_VALUE, "ptr was null\n");
	}
	alloc_header_t *alloc = (mem - sizeof(alloc_header_t));
	memory_used -= sizeof(alloc_header_t) + alloc->size + sizeof(alloc_footer_t);
	alloc->status = 0;
	return KERRNO_SUCCESS;
}

INTERNAL_INLINE status_t allocator_malloc(size_t size, void **ret)
{
	if (!size)
	{
		KERRNO_RETURN(KERRNO_BAD_VALUE, "size is zero\n");
	}

	size = ALIGN_2_UP(size, 0x10);

	vaddr_t mem = heap_begin;
	while (mem < last_alloc)
	{
		alloc_header_t *a = (alloc_header_t *)mem;
		// trace_debug(MODULE, "mem=%p-%p", mem, mem + a->size + sizeof(alloc_t));
		// trace_debug(MODULE, "mem=%p a={.status=%d, .size=%d}", mem, a->status, a->size);

		if (!a->size)
		{
			break;
		}

		if (a->status & STATUS_ALLOCATED)
		{
			mem += sizeof(alloc_header_t);
			mem += a->size;
			mem += sizeof(alloc_footer_t);
			mem += 0x10;
			continue;
		}

		if (a->size >= size && !(a->status & STATUS_ALLOCATED))
		{
			a->status |= STATUS_ALLOCATED;
			// trace_debug(MODULE, "RE: Allocated %d bytes from %p to %p", size, a, a + sizeof(alloc_t));
			// trace_debug(MODULE, "RE: Allocated %d bytes from %p to %p", size, a + sizeof(alloc_t), a + sizeof(alloc_t) + size);
			memory_used += sizeof(alloc_header_t) + size + sizeof(alloc_footer_t) + 0x10;
			*ret = (void *)(mem + sizeof(alloc_header_t));
			return KERRNO_SUCCESS;
		}

		mem += sizeof(alloc_header_t);
		mem += a->size;
		mem += sizeof(alloc_footer_t);
		mem += 0x10;
		if (mem >= heap_end)
		{
			if (alloc_new_page())
			{
				KERRNO_RETURN(KERRNO_OUT_OF_MEMORY, "Out of memory\n");
			}
		}
	}
	
	if (sizeof(alloc_header_t) + last_alloc + size + sizeof(alloc_footer_t) >= heap_end)
	{
		while (sizeof(alloc_header_t) + last_alloc + size + sizeof(alloc_footer_t) >= heap_end)
		{
			if (alloc_new_page())
			{
				KERRNO_RETURN(KERRNO_OUT_OF_MEMORY, "Out of memory\n");
			}
		}
		// KERNEL_PANIC(MODULE, "Cannot allocate %d bytes! Out of memory.", size);
	}
	// pmm_print_info_verbose();

	alloc_header_t *alloc = (alloc_header_t *)last_alloc;
	// trace_debug(MODULE, "Allocated %d bytes from %p to %p", size, alloc, alloc + sizeof(alloc_t));
	// trace_debug(MODULE, "Allocated %d bytes from %p to %p", size, alloc + sizeof(alloc_t), alloc + sizeof(alloc_t) + size);
	alloc->status |= STATUS_ALLOCATED;
	alloc->size = size;

	last_alloc += sizeof(alloc_header_t);
	last_alloc += size;
	last_alloc += 0x10;
	last_alloc += sizeof(alloc_footer_t);


	memory_used += sizeof(alloc_header_t) + size + 0x10 + sizeof(alloc_footer_t);
	*ret = (char *)((vaddr_t)alloc + sizeof(alloc_header_t));
	return KERRNO_SUCCESS;
}

INTERNAL_INLINE status_t allocator_calloc(size_t num, size_t size, void **out_ret)
{
	size_t total_size = num * size;
	void *ptr;
	status_t ret = allocator_malloc(total_size, &ptr);
	if (ret == KERRNO_SUCCESS)
	{
		memset(ptr, 0, total_size);
		*out_ret = ptr;
		return KERRNO_SUCCESS;
	}
	return ret;
}
INTERNAL_INLINE status_t allocator_realloc(void *ptr, size_t size, void **out_ret)
{
	void *new_ptr;
	status_t ret = allocator_malloc(size, &new_ptr);
	if (ret == KERRNO_SUCCESS)
	{
		alloc_header_t *old = (alloc_header_t *)((vaddr_t)ptr - sizeof(alloc_header_t));
		memcpy(new_ptr, ptr, old->size < size ? old->size : size);
		ret = kfree(ptr);
		if (ret != KERRNO_SUCCESS)
		{
			return ret;
		}
	}
	else
	{
		return ret;
	}
	*out_ret = new_ptr;
	return KERRNO_SUCCESS;
}

void* kmalloc(size_t size)
{
    void *ret;
    status_t status = allocator_malloc(size, &ret);
    if (status != KERRNO_SUCCESS)
    {
        return NULL;
    }
    return ret;
}

void* kzmalloc(size_t size)
{
    void *ret;
    status_t status = allocator_malloc(size, &ret);
    if (status != KERRNO_SUCCESS)
    {
        return NULL;
    }
	memset(ret, 0, size);
    return ret;
}

void* kcalloc(size_t num, size_t size)
{
    void *ret;
    status_t status = allocator_calloc(num, size, &ret);
    if (status != KERRNO_SUCCESS)
    {
        return NULL;
    }
    return ret;
}

void* krealloc(void* ptr, size_t size)
{
    void *ret;
    status_t status = allocator_realloc(ptr, size, &ret);
    if (status != KERRNO_SUCCESS)
    {
        return NULL;
    }
    return ret;
}

void *kmalloc_phys(size_t size, void **virt_out)
{
	void *virt = kmalloc(size);
	// trace_debug(MODULE, "malloc returned %p", virt);
	memset(virt, 0, size);
	*virt_out = virt;
	paddr_t phys;
	mmu_arch_virt_to_phys(&kernel_page, (vaddr_t)virt, &phys);
	// trace_debug(MODULE, "p%p = kmalloc_phys(%u, v%p)", phys, size, virt);
	return (void*)phys;
}

void *kcalloc_phys(size_t num, size_t size, void **virt_out)
{
	void *virt = kcalloc(num, size);
	memset(virt, 0, size * num);
	*virt_out = virt;
	paddr_t addr;
	mmu_arch_virt_to_phys(&kernel_page, (vaddr_t)virt, &addr);
	return (void*)addr;
}
