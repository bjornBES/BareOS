/*
 * File: memory_allocator.h
 * File Created: 07 Mar 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 18 Jun 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once
#include <types.h>

typedef union {
	struct
	{
		size_t size;
	};
	uint8_t raw[16];
} alloc_footer_t;

typedef struct {
	size_t size;
	uint8_t status;
} alloc_header_t;

void allocator_print_status();
void allocator_print_blocks();

