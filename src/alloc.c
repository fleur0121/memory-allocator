#define _DEFAULT_SOURCE
#include "alloc.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define HEADER_SIZE sizeof(struct header)

static uint64_t mem_limit = 0;
static struct header *free_blocks = NULL;
static enum algs curr_alg = FIRST_FIT;
static void *initial_program_break = NULL;
static struct allocinfo mem_info = {0, 0, 0, 0};

struct header *get_last_block()
{
    struct header *curr = free_blocks;
    void *pb = sbrk(0);
    while (curr)
    {
        if ((char *)curr + curr->size == (char *)pb)
        {
            return curr;
        }
        curr = curr->next;
    }
    return NULL;
}

void update_range()
{
    struct header *b = free_blocks;
    if (!b)
    {
        mem_info.largest_free_chunk_size = 0;
        mem_info.smallest_free_chunk_size = 0;
        return;
    }

    uint64_t largest = b->size - HEADER_SIZE;
    uint64_t smallest = b->size - HEADER_SIZE;
    while (b)
    {
        if (b->size - HEADER_SIZE > largest)
        {
            largest = b->size - HEADER_SIZE;
        }

        if (b->size - HEADER_SIZE < smallest)
        {
            smallest = b->size - HEADER_SIZE;
        }

        b = b->next;
    }

    mem_info.largest_free_chunk_size = largest;
    mem_info.smallest_free_chunk_size = smallest;
}

void *alloc(int size)
{
    if (size <= 0)
    {
        return NULL;
    }

    if (!initial_program_break)
    {
        initial_program_break = sbrk(0);
    }

    uint64_t tot_size = size + HEADER_SIZE;
    uint64_t num_blocks = ((tot_size + INCREMENT - 1) / INCREMENT);
    // ceil
    uint64_t total = num_blocks * INCREMENT;

    // No free blocks
    if (!free_blocks)
    {
        mem_info.largest_free_chunk_size = 0;
        mem_info.smallest_free_chunk_size = 0;
        mem_info.free_size = 0;
        mem_info.free_chunks = 0;
        // Increase heap
        if ((uint64_t)size > mem_limit)
        {
            return NULL;
        }

        uintptr_t used_mem = (uintptr_t)sbrk(0) - (uintptr_t)initial_program_break;
        if (used_mem + num_blocks * INCREMENT > mem_limit)
        {
            return NULL;
        }

        void *new_block = sbrk(num_blocks * INCREMENT);
        // Hit limit
        if (new_block == (void *)-1)
        {
            return NULL;
        }

        struct header *used = (struct header *)new_block;

        uint64_t rem_size = total - size - HEADER_SIZE;
        if (rem_size <= HEADER_SIZE)
        {
            used->size = total; // too small to make block
            used->next = NULL;
            return (void *)(used + 1);
        }

        struct header *free =
            (struct header *)((char *)(used) + size + HEADER_SIZE);
        free->size = rem_size;
        free->next = NULL;
        free_blocks = free;

        used->size = tot_size;
        used->next = NULL;

        mem_info.free_size = free->size - HEADER_SIZE;
        mem_info.free_chunks += 1;
        mem_info.largest_free_chunk_size = free->size - HEADER_SIZE;
        mem_info.smallest_free_chunk_size = free->size - HEADER_SIZE;
        return (void *)(used + 1);
    }

    // Find next free memory
    struct header *curr = free_blocks;
    struct header *prev = NULL;
    struct header *best = NULL;
    struct header *best_prev = NULL;

    switch (curr_alg)
    {
    case FIRST_FIT:
        while (curr)
        {
            if (curr->size >= tot_size)
            {
                break;
            }
            prev = curr;
            curr = curr->next;
        }
        break;

    case BEST_FIT:
        while (curr)
        {
            if (curr->size >= tot_size)
            {
                uint64_t size_diff = curr->size - tot_size;
                if (!best || size_diff < best->size - tot_size)
                {
                    best = curr;
                    best_prev = prev;
                }
            }
            prev = curr;
            curr = curr->next;
        }
        curr = best;
        prev = best_prev;
        break;

    case WORST_FIT:
        while (curr)
        {
            if (curr->size - HEADER_SIZE == mem_info.largest_free_chunk_size &&
                curr->size >= tot_size)
            {
                break;
            }
            prev = curr;
            curr = curr->next;
        }
        break;
    }

    // Could not find available space
    if (curr == NULL)
    {
        // Is there an ending free block we can use?
        struct header *last = get_last_block();
        if (last)
        {
            num_blocks = ((tot_size - last->size + INCREMENT - 1) / INCREMENT);
            // ceil
            total = last->size + num_blocks * INCREMENT;

            uintptr_t used_mem =
                (uintptr_t)sbrk(0) - (uintptr_t)initial_program_break;
            if (used_mem + num_blocks * INCREMENT > mem_limit)
            {
                return NULL;
            }

            void *new_block = sbrk(num_blocks * INCREMENT);
            if (new_block == (void *)-1)
            {
                return NULL;
            }

            last->size += num_blocks * INCREMENT;
            mem_info.free_size += num_blocks * INCREMENT;

            // Remove last from free list
            struct header *prev = NULL;
            struct header *scan = free_blocks;
            while (scan)
            {
                if (scan == last)
                    break;

                prev = scan;
                scan = scan->next;
            }

            struct header *used = (struct header *)last;
            used->size = size + HEADER_SIZE;
            used->next = NULL;

            mem_info.free_size -= size;

            if (prev)
            {
                prev->next = last->next;
            }
            else
            {
                free_blocks = last->next;
            }

            uint64_t rem_size = total - used->size;
            if (rem_size <= HEADER_SIZE)
            {
                used->size += rem_size;
                mem_info.free_size -= rem_size;
                mem_info.free_chunks--;
                return (void *)(used + 1);
            }

            struct header *free = (struct header *)((char *)(used + 1) + size);
            free->size = rem_size;
            free->next = free_blocks;
            free_blocks = free;

            mem_info.free_size -= free->size - HEADER_SIZE;
            update_range();
            return (void *)(used + 1);
        }

        uintptr_t used_mem = (uintptr_t)sbrk(0) - (uintptr_t)initial_program_break;
        if (used_mem + num_blocks * INCREMENT > mem_limit)
        {
            return NULL;
        }

        void *new_block = sbrk(num_blocks * INCREMENT);
        // Hit limit
        if (new_block == (void *)-1)
        {
            return NULL;
        }

        // Create header
        struct header *used = (struct header *)new_block;
        used->size = size + HEADER_SIZE;
        used->next = NULL;

        // Store free block
        // Check if we can split
        uint64_t rem_size = total - used->size;
        if (rem_size <= HEADER_SIZE)
        {
            mem_info.free_size -= rem_size;
            return (void *)(used + 1);
        }

        struct header *free = (struct header *)((char *)(used + 1) + size);
        free->size = rem_size;
        free->next = NULL;

        free->next = free_blocks;
        free_blocks = free;

        mem_info.free_size += free->size - HEADER_SIZE;
        mem_info.free_chunks += 1;

        update_range();

        return (void *)(used + 1);
    }

    // Allocate memory & update header
    // Check if we can split
    if (curr->size - HEADER_SIZE - size <= HEADER_SIZE)
    {
        // Remove the curr from free_blocks
        if (prev)
        {
            prev->next = curr->next;
        }
        else
        {
            free_blocks = curr->next;
        }

        curr->next = NULL;
        mem_info.free_chunks -= 1;
        mem_info.free_size -= (curr->size - HEADER_SIZE);
    }
    else
    {
        uint64_t rem_size = curr->size - HEADER_SIZE - size;
        struct header *new = (struct header *)((char *)(curr) + HEADER_SIZE + size);
        new->size = rem_size;
        curr->size = tot_size;

        mem_info.free_size -= size + HEADER_SIZE;

        if (curr == free_blocks)
        {
            new->next = curr->next;
            free_blocks = new;
            update_range();
            return (void *)(curr + 1);
        }

        if (prev)
        {
            prev->next = curr->next;
        }

        new->next = free_blocks;
        free_blocks = new;
    }

    update_range();

    return (void *)(curr + 1);
}

void dealloc(void *b)
{
    if (!b)
        return;

    struct header *h = ((struct header *)b) - 1;
    struct header *curr = free_blocks;
    struct header *prev = NULL;
    bool isFound = false;

    mem_info.free_size += h->size - HEADER_SIZE;

    while (curr)
    {
        if (curr == curr->next)
        {
            break;
        }
        else if (curr == h)
        {
            break;
        }
        // Does the current combine fowards?
        if ((char *)h + h->size == (char *)curr)
        {
            h->size += curr->size;
            h->next = curr->next;

            curr->next = NULL;
            if (prev)
            {
                prev->next = h;
            }

            // Check largest free
            if (h->size - HEADER_SIZE > mem_info.largest_free_chunk_size)
            {
                mem_info.largest_free_chunk_size = h->size - HEADER_SIZE;
            }

            mem_info.free_chunks--;
            mem_info.free_size += HEADER_SIZE;
            isFound = true;
        }

        // Can we combine backwards?
        if ((char *)curr + curr->size == (char *)h)
        {
            curr->size += h->size;
            h->next = NULL;

            // Check largest
            if (curr->size - HEADER_SIZE > mem_info.largest_free_chunk_size)
            {
                mem_info.largest_free_chunk_size = curr->size - HEADER_SIZE;
            }

            mem_info.free_chunks--;
            mem_info.free_size += HEADER_SIZE;
            isFound = true;
        }

        prev = curr;
        curr = curr->next;
    }

    // New block
    if (!isFound)
    {
        h->next = free_blocks;
        free_blocks = h;

        mem_info.free_chunks++;

        update_range();
    }
}

void allocopt(enum algs alg, int limit)
{
    curr_alg = alg;
    mem_limit = limit;
    void *program_break = sbrk(0);
    if (!initial_program_break)
    {
        initial_program_break = program_break;
    }

    brk(initial_program_break);

    mem_info.free_size = 0;
    mem_info.free_chunks = 0;
    mem_info.largest_free_chunk_size = 0;
    mem_info.smallest_free_chunk_size = 0;
    free_blocks = NULL;
}

struct allocinfo allocinfo() { return mem_info; }
