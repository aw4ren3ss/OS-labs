#include <sys/mman.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    void* freelistarr[9]; // хранит указатели на первые блоки размеров 8, 16, ...
    void* free_pages_head; // список страниц для которых kmemsizes = 0
    size_t* kmemsizes; // хранит размеры деления страницы на блоки
    void* pages_start; // начало страниц после размещения аллокатора и kmemsizes
    size_t num_pages; // количество страниц
} Allocator;

Allocator* createMemoryAllocator(void* realMemory, size_t memory_size) {
    if (!realMemory || memory_size < sizeof(Allocator)) return NULL;

    size_t available = memory_size - sizeof(Allocator);
    size_t max_pages = available / (4096 + sizeof(size_t));

    Allocator* allocator = (Allocator*)realMemory;
    allocator->kmemsizes = (size_t*)((char*)realMemory + sizeof(Allocator));
    
    size_t raw_pages_start = (size_t)((char*)realMemory + sizeof(Allocator) + max_pages * sizeof(size_t));
    allocator->pages_start = (void*)((raw_pages_start + 4095) & ~((size_t)4095));

    if ((char*)allocator->pages_start >= (char*)realMemory + memory_size) return NULL;
    
    size_t final_available = ((char*)realMemory + memory_size) - (char*)allocator->pages_start;
    allocator->num_pages = final_available / 4096;
    if (allocator->num_pages == 0) return NULL;

    for (size_t i = 0; i < 9; ++i) {
        allocator->freelistarr[i] = NULL;
    }

    allocator->free_pages_head = allocator->pages_start;
    for (size_t i = 0; i < allocator->num_pages; ++i) {
        allocator->kmemsizes[i] = 0;
        char* current_page = (char*)allocator->pages_start + i * 4096;
        if (i + 1 < allocator->num_pages) {
            // записываем адрес следующей страницы
            *(void**)current_page = current_page + 4096;
        }
        else {
            *(void**)current_page = NULL;
        }
    }
    return allocator;
}

void* alloc(Allocator* allocator, size_t block_size) {
    if (allocator == NULL || block_size == 0) return NULL;

    size_t size = 8;
    size_t k = 0;
    if (block_size <= 2048) {
        while (size < block_size) {
            size <<= 1;
            k++;
        }
        if (allocator->freelistarr[k] != NULL) {
            void* block = allocator->freelistarr[k];
            allocator->freelistarr[k] = *(void**)block;
            return block;
        }
        else {
            if (allocator->free_pages_head == NULL) return NULL;

            void* free_page = allocator->free_pages_head;
            allocator->free_pages_head = *(void**)free_page;
            
            size_t page_index = ((char*)free_page - (char*)allocator->pages_start) >> 12;
            allocator->kmemsizes[page_index] = size;

            size_t blocks_per_page = 4096 / size;
            for (size_t i = 0; i < blocks_per_page; ++i) {
                char* block = (char*)free_page + i * size;
                if (i + 1 < blocks_per_page) {
                    *(void**)block = block + size;
                }
                else {
                    *(void**)block = NULL;
                }
            }
            allocator->freelistarr[k] = (char*)free_page + size;
            return free_page;
        }
    }
    else {
        size_t needed_pages = (block_size + 4095) / 4096;
        size_t cnt = 0;
        size_t first_idx = 0;
        for (size_t i = 0; i < allocator->num_pages; ++i) {
            if (allocator->kmemsizes[i] == 0) cnt++;
            else cnt = 0;
            if (cnt == needed_pages) {
                first_idx = i - needed_pages + 1;
                break;
            }
        }
        if (cnt < needed_pages) return NULL;

        char* range_start = (char*)allocator->pages_start + first_idx * 4096;
        char* range_end = range_start + needed_pages * 4096;

        void* prev = NULL;
        void* cur = allocator->free_pages_head;
        size_t removed = 0;
        while (cur != NULL) {
            if ((char*)cur >= range_start && (char*)cur < range_end) {
                void* next = *(void**)cur;
                if (prev == NULL) {
                    allocator->free_pages_head = next;
                }
                else {
                    *(void**)prev = next;
                }
                cur = next;
                if (++removed == needed_pages) break;
            }
            else {
                prev = cur;
                cur = *(void**)cur;
            }
        }

        allocator->kmemsizes[first_idx] = needed_pages * 4096;
        for (size_t i = first_idx + 1; i < first_idx + needed_pages; ++i) {
            allocator->kmemsizes[i] = SIZE_MAX;
        }

        return (void*)range_start;
    }
}

void* free(Allocator* allocator, void* block) {
    if (allocator == NULL || block == NULL) return NULL;

    size_t page_index = ((char*)block - (char*)allocator->pages_start) >> 12;
    size_t block_size = allocator->kmemsizes[page_index];

    if (block_size <= 2048) {
        size_t size = 8;
        size_t k = 0;
        while (size < block_size) {
            size <<= 1;
            k++;
        }
        *(void**)block = allocator->freelistarr[k];
        allocator->freelistarr[k] = block;
    }
    else {
        size_t page_count = block_size / 4096;
        for (size_t i = 0; i < page_count; ++i) {
            allocator->kmemsizes[page_index + i] = 0;
            void* freed_page = (char*)allocator->pages_start + (page_index + i) * 4096;
            *(void**)freed_page = allocator->free_pages_head;
            allocator->free_pages_head = freed_page;
        }
    }
    return NULL;
}