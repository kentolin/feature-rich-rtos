/**
 * mempool.c - Memory Pool Implementation
 * 
 * Fixed-size block allocation for predictable real-time performance
 */

#include "kernel.h"
#include <string.h>

/* Memory pools */
static memory_pool_t memory_pools[MAX_MEMORY_POOLS];

/* Static memory for pools (32KB total) */
#define STATIC_POOL_SIZE (32 * 1024)
static uint8_t static_pool_memory[STATIC_POOL_SIZE] __attribute__((aligned(4)));
static uint32_t static_pool_offset = 0;

/* ============================================================================
 * MEMORY POOL MANAGEMENT
 * ============================================================================ */

memory_pool_t* mempool_create(uint32_t block_size, uint32_t num_blocks, const char *name) {
    if (block_size == 0 || num_blocks == 0) {
        return NULL;
    }
    
    /* Align block size to 4-byte boundary */
    block_size = (block_size + 3) & ~3;
    
    enter_critical();
    
    /* Find free memory pool */
    memory_pool_t *pool = NULL;
    for (int i = 0; i < MAX_MEMORY_POOLS; i++) {
        if (!memory_pools[i].is_allocated) {
            pool = &memory_pools[i];
            break;
        }
    }
    
    if (pool == NULL) {
        exit_critical();
        return NULL;
    }
    
    /* Allocate memory for pool */
    uint32_t total_size = block_size * num_blocks;
    if (static_pool_offset + total_size > STATIC_POOL_SIZE) {
        exit_critical();
        return NULL;  // Out of memory
    }
    
    pool->pool_start = &static_pool_memory[static_pool_offset];
    static_pool_offset += total_size;
    
    /* Initialize pool */
    pool->block_size = block_size;
    pool->num_blocks = num_blocks;
    pool->free_blocks = num_blocks;
    pool->is_allocated = true;
    strncpy(pool->name, name, sizeof(pool->name) - 1);
    pool->name[sizeof(pool->name) - 1] = '\0';
    
    /* Create free list - each free block contains pointer to next free block */
    uint8_t *block_ptr = (uint8_t *)pool->pool_start;
    pool->free_list = block_ptr;
    
    for (uint32_t i = 0; i < num_blocks - 1; i++) {
        void **next_ptr = (void **)block_ptr;
        block_ptr += block_size;
        *next_ptr = block_ptr;
    }
    
    /* Last block points to NULL */
    void **last_ptr = (void **)block_ptr;
    *last_ptr = NULL;
    
    /* Create mutex for thread safety */
    pool->pool_mutex = mutex_create(name);
    if (pool->pool_mutex == NULL) {
        pool->is_allocated = false;
        exit_critical();
        return NULL;
    }
    
    exit_critical();
    return pool;
}

int mempool_delete(memory_pool_t *pool) {
    if (pool == NULL || !pool->is_allocated) {
        return -1;
    }
    
    enter_critical();
    
    /* Delete mutex */
    if (pool->pool_mutex != NULL) {
        mutex_delete(pool->pool_mutex);
    }
    
    pool->is_allocated = false;
    
    exit_critical();
    return 0;
}

void* mempool_alloc(memory_pool_t *pool, uint32_t timeout_ms) {
    if (pool == NULL || !pool->is_allocated) {
        return NULL;
    }
    
    /* Lock pool mutex */
    if (mutex_lock(pool->pool_mutex, timeout_ms) != 0) {
        return NULL;  // Timeout
    }
    
    void *block = NULL;
    
    if (pool->free_list != NULL) {
        /* Get block from free list */
        block = pool->free_list;
        
        /* Update free list to next block */
        void **next_ptr = (void **)block;
        pool->free_list = *next_ptr;
        
        pool->free_blocks--;
        
        /* Clear block memory */
        memset(block, 0, pool->block_size);
    }
    
    mutex_unlock(pool->pool_mutex);
    
    return block;
}

int mempool_free(memory_pool_t *pool, void *block) {
    if (pool == NULL || !pool->is_allocated || block == NULL) {
        return -1;
    }
    
    /* Verify block is within pool range */
    uint8_t *block_ptr = (uint8_t *)block;
    uint8_t *pool_start = (uint8_t *)pool->pool_start;
    uint8_t *pool_end = pool_start + (pool->block_size * pool->num_blocks);
    
    if (block_ptr < pool_start || block_ptr >= pool_end) {
        return -1;  // Invalid block
    }
    
    /* Lock pool mutex */
    if (mutex_lock(pool->pool_mutex, TIMEOUT_INFINITE) != 0) {
        return -1;
    }
    
    /* Add block back to free list */
    void **next_ptr = (void **)block;
    *next_ptr = pool->free_list;
    pool->free_list = block;
    
    pool->free_blocks++;
    
    mutex_unlock(pool->pool_mutex);
    
    return 0;
}

uint32_t mempool_get_free_blocks(memory_pool_t *pool) {
    if (pool == NULL || !pool->is_allocated) {
        return 0;
    }
    return pool->free_blocks;
}

/* ============================================================================
 * HEAP STATISTICS (For general malloc/free tracking)
 * ============================================================================ */

static uint32_t heap_allocated = 0;
static uint32_t heap_max_allocated = 0;

uint32_t heap_get_free_size(void) {
    return STATIC_POOL_SIZE - static_pool_offset;
}

uint32_t heap_get_min_free_size(void) {
    return STATIC_POOL_SIZE - heap_max_allocated;
}
