/*
 * File: ioremap.h
 * File Created: 10 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include <types.h>

/// @brief 
status_t ioremap_init();

/// @brief 
/// @param phys 
/// @param size 
/// @param out_addr 
/// @return 
status_t ioremap(paddr_t phys, size_t size, vaddr_t *out_addr);
