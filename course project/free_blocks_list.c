#include <sys/mman.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct BlockHeader {
    size_t size;
    struct BlockHeader* next;
} BlockHeader;

typedef struct {
    BlockHeader* head;
    size_t total_size;
} Allocator;

Allocator* createMemoryAllocator(void* realMemory, size_t memory_size) {
    if (!realMemory || memory_size < sizeof(Allocator) + sizeof(BlockHeader)) return NULL;
    
    Allocator* allocator = (Allocator*)realMemory;
    allocator->total_size = memory_size;

    BlockHeader* first_block = (BlockHeader*)((char*)realMemory + sizeof(Allocator));
    first_block->size = memory_size - sizeof(Allocator) - sizeof(BlockHeader);
    first_block->next = NULL;

    allocator->head = first_block;

    return allocator;
}

void* alloc(Allocator* allocator, size_t block_size) {
    if (allocator == NULL || block_size == 0) return NULL;

    // выравнивание до размера кратного 8
    block_size = (block_size + 7) & ~((size_t)7);

    BlockHeader* prev = NULL;
    BlockHeader* current = allocator->head;

    while (current != NULL) {
        if (current->size >= block_size) {
            break;
        }
        prev = current;
        current = current->next;
    }

    if (current == NULL) return NULL;

    BlockHeader* replacement = NULL;

    // остаток должен вместить хотя бы заголовок и минимальную информацию
    if (current->size - block_size >= sizeof(BlockHeader) + 8) {
        BlockHeader* next_block = (BlockHeader*)((char*)current + sizeof(BlockHeader) + block_size);

        next_block->size = current->size - sizeof(BlockHeader) - block_size;
        next_block->next = current->next;

        current->size = block_size;
        replacement = next_block;
    }
    else {
        replacement = current->next;
    }

    if (prev == NULL) {
        allocator->head = replacement;
    }
    else {
        prev->next = replacement;
    }

    return (void*)((char*)current + sizeof(BlockHeader));
}

void* free(Allocator* allocator, void* block) {
    if (allocator == NULL || block == NULL) return NULL;

    BlockHeader* header = (BlockHeader*)((char*)block - sizeof(BlockHeader));

    BlockHeader* prev = NULL;
    BlockHeader* current = allocator->head;

    // если перед освобождаемым блоком уже есть свободный блок
    while (current != NULL && current < header) {
        prev = current;
        current = current->next;
    }

    header->next = current;
    if (prev == NULL) {
        allocator->head = header;
    }
    else {
        prev->next = header;
    }
    
    // если блоки лежат подряд - соединяем
    if (current != NULL && (char*)header + sizeof(BlockHeader) + header->size == (char*)current) {
        header->size += sizeof(BlockHeader) + current->size;
        header->next = current->next;
    }

    if (prev != NULL && (char*)prev + sizeof(BlockHeader) + prev->size == (char*)header) {
        prev->size += sizeof(BlockHeader) + header->size;
        prev->next = header->next;
    }

    return NULL;
}