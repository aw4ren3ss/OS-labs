#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <time.h>
#include <sys/mman.h>

#define BlockHeader FL_BlockHeader
#define Allocator FL_Allocator
#define createMemoryAllocator fl_createMemoryAllocator
#define alloc fl_alloc
#define free fl_free
#include "free_blocks_list.c"
#undef BlockHeader
#undef Allocator
#undef createMemoryAllocator
#undef alloc
#undef free

#define Allocator MK_Allocator
#define createMemoryAllocator mk_createMemoryAllocator
#define alloc mk_alloc
#define free mk_free
#include "mckusick_karels.c"
#undef Allocator
#undef createMemoryAllocator
#undef alloc
#undef free

typedef struct {
    const char* name;
    void* (*create)(void* realMemory, size_t memory_size);
    void* (*alloc)(void* allocator, size_t block_size);
    void* (*free)(void* allocator, void* block);
} AllocatorInterface;

static void* wrap_fl_create(void* mem, size_t size) { return fl_createMemoryAllocator(mem, size); }
static void* wrap_fl_alloc(void* a, size_t size)    { return fl_alloc((FL_Allocator*)a, size); }
static void* wrap_fl_free(void* a, void* ptr)       { return fl_free((FL_Allocator*)a, ptr); }

static void* wrap_mk_create(void* mem, size_t size) { return mk_createMemoryAllocator(mem, size); }
static void* wrap_mk_alloc(void* a, size_t size)    { return mk_alloc((MK_Allocator*)a, size); }
static void* wrap_mk_free(void* a, void* ptr)       { return mk_free((MK_Allocator*)a, ptr); }


static inline uint64_t get_time_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

static void* alloc_kernel_memory(size_t size) {
    void* ptr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (ptr == MAP_FAILED) {
        perror("mmap failed");
        exit(EXIT_FAILURE);
    }
    // предварительный прогрев страниц ядра чтобы page fault не искажал замеры аллокатора
    memset(ptr, 0, size);
    return ptr;
}

static void free_kernel_memory(void* ptr, size_t size) {
    munmap(ptr, size);
}


void run_speed_test(const AllocatorInterface* iface, const char* scenario_name,
                    const size_t* sizes, size_t count, size_t pool_size, bool shuffle_free) {
    void* raw_mem = alloc_kernel_memory(pool_size);
    void* allocator = iface->create(raw_mem, pool_size);
    
    void** ptrs = (void**)malloc(count * sizeof(void*));
    size_t* free_order = (size_t*)malloc(count * sizeof(size_t));
    for (size_t i = 0; i < count; ++i) {
        ptrs[i] = NULL;
        free_order[i] = i;
    }

    if (shuffle_free) {
        for (size_t i = count - 1; i > 0; --i) {
            size_t j = (size_t)rand() % (i + 1);
            size_t tmp = free_order[i];
            free_order[i] = free_order[j];
            free_order[j] = tmp;
        }
    }

    // замер alloc
    size_t success_count = 0;
    uint64_t t_start_alloc = get_time_ns();
    for (size_t i = 0; i < count; ++i) {
        void* p = iface->alloc(allocator, sizes[i]);
        if (p != NULL) {
            // записываем 1 байт чтобы компилятор не оптимизировал вызов
            *(volatile char*)p = 1;
            ptrs[success_count++] = p;
        }
    }
    uint64_t t_end_alloc = get_time_ns();

    // замер free
    uint64_t t_start_free = get_time_ns();
    for (size_t i = 0; i < success_count; ++i) {
        size_t idx = shuffle_free ? free_order[i] : i;
        if (idx < success_count && ptrs[idx] != NULL) {
            iface->free(allocator, ptrs[idx]);
        }
    }
    uint64_t t_end_free = get_time_ns();

    // средние значения
    double avg_alloc_ns = success_count > 0 ? (double)(t_end_alloc - t_start_alloc) / success_count : 0.0;
    double avg_free_ns  = success_count > 0 ? (double)(t_end_free - t_start_free) / success_count : 0.0;

    printf("| %-24s | %-26s | %8zu / %-6zu | %10.2f нс | %10.2f нс |\n",
           iface->name, scenario_name, success_count, count, avg_alloc_ns, avg_free_ns);

    free(ptrs);
    free(free_order);
    free_kernel_memory(raw_mem, pool_size);
}


void run_utilization_test(const AllocatorInterface* iface, const char* pattern_name,
                          size_t min_sz, size_t max_sz, size_t pool_size) {
    void* raw_mem = alloc_kernel_memory(pool_size);
    void* allocator = iface->create(raw_mem, pool_size);

    size_t total_requested = 0;
    size_t blocks_allocated = 0;

    srand(10);
    while (1) {
        size_t req = (min_sz == max_sz) ? min_sz : (min_sz + (size_t)rand() % (max_sz - min_sz + 1));
        void* p = iface->alloc(allocator, req);
        if (p == NULL) {
            break; // память исчерпана или не нашлось непрерывного куска
        }
        *(volatile char*)p = 1;
        total_requested += req;
        blocks_allocated++;
    }

    double utilization = ((double)total_requested / (double)pool_size) * 100.0;
    printf("| %-24s | %-26s | %12zu Б | %10zu шт. | %10.2f %% |\n",
           iface->name, pattern_name, total_requested, blocks_allocated, utilization);

    free_kernel_memory(raw_mem, pool_size);
}


int main(void) {
    AllocatorInterface allocators[2] = {
        {"Free-List (First-Fit)", wrap_fl_create, wrap_fl_alloc, wrap_fl_free},
        {"McKusick-Karels", wrap_mk_create, wrap_mk_alloc, wrap_mk_free}
    };

    const size_t POOL_SIZE = 16 * 1024 * 1024; // 16 МБ (4096 страниц по 4 КБ)
    const size_t OPS_COUNT = 20000;

    size_t* sizes_fixed_min = (size_t*)malloc(OPS_COUNT * sizeof(size_t));
    size_t* sizes_fixed_max = (size_t*)malloc(OPS_COUNT * sizeof(size_t));
    size_t* sizes_random = (size_t*)malloc(OPS_COUNT * sizeof(size_t));
    size_t* sizes_mixed = (size_t*)malloc(OPS_COUNT * sizeof(size_t));

    srand(12345);
    for (size_t i = 0; i < OPS_COUNT; ++i) {
        sizes_fixed_min[i] = 64; // фиксированные по 64
        sizes_fixed_max[i] = 8192;
        sizes_random[i] = 8 + (size_t)rand() % (2048 - 8 + 1); // случайные в пределах страницы (8..2048 Б)
        // 80% мелких (16..512 Б) и 20% крупных многостраничных (4096..16384 Б)
        if (rand() % 10 < 8) {
            sizes_mixed[i] = 16 + (size_t)rand() % 497;
        } else {
            sizes_mixed[i] = 4096 + (size_t)rand() % 12289;
        }
    }

    printf("1. ТЕСТ СКОРОСТИ ВЫДЕЛЕНИЯ И ОСВОБОЖДЕНИЯ (Пул: %zu МБ, Операций: %zu)\n", POOL_SIZE / (1024 * 1024), OPS_COUNT);
    printf("| %-24s | %-26s | %-17s | %-13s | %-13s |\n", "Аллокатор", "Сценарий", "Успешно / Всего", "Ср. alloc", "Ср. free");
    printf("|--------------------------|----------------------------|-------------------|---------------|---------------|\n");

    for (int a = 0; a < 2; ++a) {
        run_speed_test(&allocators[a], "Фикс. 64 Б (послед.)", sizes_fixed_min, OPS_COUNT, POOL_SIZE, false);
        run_speed_test(&allocators[a], "Фикс. 64 Б (вразброс)", sizes_fixed_min, OPS_COUNT, POOL_SIZE, true);
        run_speed_test(&allocators[a], "Фикс. 8192 Б (послед.)", sizes_fixed_max, 2000, POOL_SIZE, false);
        run_speed_test(&allocators[a], "Фикс. 8192 Б (вразброс)", sizes_fixed_max, 2000, POOL_SIZE, true);
        run_speed_test(&allocators[a], "Случ. 8..2048 Б (вразброс)", sizes_random, OPS_COUNT, POOL_SIZE, true);
        run_speed_test(&allocators[a], "Смешан. мал+крупн", sizes_mixed, 2000, POOL_SIZE, true);
        printf("|--------------------------|----------------------------|-------------------|---------------|---------------|\n");
    }

    printf("\n2. ТЕСТ ФАКТОРА ИСПОЛЬЗОВАНИЯ ПАМЯТИ (До первого отказа NULL, Пул: %zu МБ)\n", POOL_SIZE / (1024 * 1024));
    printf("| %-24s | %-26s | %-14s | %-14s | %-12s |\n", "Аллокатор", "Тип запросов", "Полезно байт", "Блоков", "Фактор исп.");
    printf("|--------------------------|----------------------------|----------------|----------------|--------------|\n");

    for (int a = 0; a < 2; ++a) {
        run_utilization_test(&allocators[a], "Мелкие по 16 Б", 16, 16, POOL_SIZE);
        run_utilization_test(&allocators[a], "Неудобные по 33 Б", 33, 33, POOL_SIZE);
        run_utilization_test(&allocators[a], "Неудобные по 1025 Б", 1025, 1025, POOL_SIZE);
        run_utilization_test(&allocators[a], "Случайные 16..1024 Б", 16, 1024, POOL_SIZE);
        printf("|--------------------------|----------------------------|----------------|----------------|--------------|\n");
    }

    free(sizes_fixed_min);
    free(sizes_fixed_max);
    free(sizes_random);
    free(sizes_mixed);
    return 0;
}
