/*
 * File: hash.h
 * File Created: 29 Sep 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 29 Sep 2026
 * Modified By: BjornBEs
 * -----
 */

#pragma once

#include "hasht.h"

#include <types.h>

uint64_t hash_do_hash_key_length(const char *key, size_t key_length, int capacity);
uint64_t hash_key(hash_map_t *mp, const char *key);

status_t hash_map_create(hash_map_t **mp, int max_capacity);
void hash_map_destroy(hash_map_t *mp);

status_t hash_insert(hash_map_t *mp, char *key, void *value);
#define hash_delete(mp, key)                      \
    ({                                            \
        hash_delete_length(mp, key, strlen(key)); \
    })
status_t hash_search(hash_map_t *mp, char *key, hash_node_t **out);

status_t hash_insert_length(hash_map_t *mp, void *key, size_t key_size, void *value);
status_t hash_delete_length(hash_map_t *mp, void *key, size_t key_size);
status_t hash_search_length(hash_map_t *mp, void *key, size_t key_size, hash_node_t **out);
status_t hash_has_key(hash_map_t *mp, char *key);
