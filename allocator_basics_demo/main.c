#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <time.h>
#include <string.h>

typedef enum allocator_fit_mode
{
    ALLOCATOR_FIT_MODE_FIRST,
    ALLOCATOR_FIT_MODE_BEST,
    ALLOCATOR_FIT_MODE_WORST
} allocator_fit_mode;

typedef void *(*allocate_implementation)(void *buffer, size_t block_size);
typedef void (*deallocate_implementation)(void *buffer, void *to_deallocate);

typedef enum allocator_block_state
{
    ALLOCATOR_BLOCK_STATE_ANCILLARY,
    ALLOCATOR_BLOCK_STATE_OCCUPIED
} allocator_block_state;

typedef void *allocator_context;
typedef void *allocator_block;
// TODO: препад нисмог в тз((9(9
// typedef void const *allocator_block_const;

static size_t get_sorted_list_allocator_meta_size()
{
    return sizeof(allocator_context) // откуда взяли память под текущий контекст
        + sizeof(void *) // указатель на начало списка свободных блоков
        + sizeof(allocate_implementation) // что же это???!?
        + sizeof(deallocate_implementation) // что же это???!? (2)
        + sizeof(allocator_fit_mode) // режим подходящего
        + sizeof(size_t); // размер доступной для выделения памяти
}

#pragma region COMMON META

// int *p = ...;
// a = *p; - read
// *p = ...; - write

static allocator_context *get_sorted_list_allocator_parent_context_addr(
    allocator_context target_manager)
{
    return (allocator_context *)target_manager;
}

static void **get_sorted_list_allocator_first_block_addr_addr(
    allocator_context target_manager)
{
    return (void **)(get_sorted_list_allocator_parent_context_addr(target_manager) + 1);
}

static allocate_implementation *get_sorted_list_allocator_allocate_impl_addr(
    allocator_context target_manager)
{
    return (allocate_implementation *)(get_sorted_list_allocator_first_block_addr_addr(target_manager) + 1);
}

static deallocate_implementation *get_sorted_list_allocator_deallocate_impl_addr(
    allocator_context target_manager)
{
    return (deallocate_implementation *)(get_sorted_list_allocator_allocate_impl_addr(target_manager) + 1);
}

static allocator_fit_mode *get_sorted_list_allocator_fit_mode_addr(allocator_context target_manager)
{
    return (allocator_fit_mode *)(get_sorted_list_allocator_deallocate_impl_addr(target_manager) + 1);
}

static size_t *get_sorted_list_allocator_full_size(allocator_context target_manager)
{
    return (size_t *)(get_sorted_list_allocator_fit_mode_addr(target_manager) + 1);
}

#pragma endregion

#pragma region ANCILLARY BLOCK

static size_t get_ancillary_block_meta_size()
{
    return sizeof(size_t) // размер блока без метаданных
        + sizeof(void *); // адрес следующего блока в списке
}

static size_t *get_ancillary_block_size_addr(
    allocator_block block)
{
    return (size_t *)block;
}

static void **get_ancillary_block_next_block_addr_addr(
    allocator_block block)
{
    return (void **)(get_ancillary_block_size_addr(block) + 1);
}

#pragma endregion

#pragma region OCCUPIED BLOCK

static size_t get_occupied_block_meta_size()
{
    return sizeof(size_t) + sizeof(void *);
}

static size_t *get_occupied_block_size_addr(
    allocator_block block)
{
    return (size_t *)block;
}

static allocator_context *get_occupied_block_owning_allocator(
    allocator_block block)
{
    return (allocator_context *)(get_occupied_block_size_addr(block) + 1);
}

#pragma endregion

int allocator_init(
    allocator_context init_context, // откуда выделяем
    allocator_context *to_init, // под что выделяем
    allocate_implementation allocate, // реализация выделения блока
    deallocate_implementation deallocate, // реализация освобождения блока
    size_t available_space_size, // размер инициализируемой кучи
    allocator_fit_mode initial_fit_mode) // исходный режим подходящего
{
    allocator_context allocator_placement;

    if (to_init == NULL)
    {
        return 1;
    }

    if (allocate == NULL)
    {
        return 2;
    }

    if (deallocate == NULL)
    {
        return 3;
    }

    if (available_space_size < get_ancillary_block_meta_size())
    {
        return 4;
    }

    if (initial_fit_mode < 0 || initial_fit_mode > 2)
    {
        return 5;
    }

    // allocator_placement = (init_context == NULL
    //     ? malloc(available_space_size + get_sorted_list_allocator_meta_size())
    //     : (*((allocate_implementation *)(((void **)(((allocator_context *)init_context) + 1)) + 1)))(init_context, available_space_size + get_sorted_list_allocator_meta_size()));

    if ((allocator_placement = (init_context == NULL
        ? malloc(available_space_size + get_sorted_list_allocator_meta_size())
        : (*((allocate_implementation *)((char *)init_context + sizeof(allocator_context) + sizeof(void *))))(init_context, available_space_size + get_sorted_list_allocator_meta_size()))) == NULL)
    {
        return 6;
    }

    // настроить метаданные всей памяти
    *get_sorted_list_allocator_parent_context_addr(allocator_placement) = init_context;
    *get_sorted_list_allocator_first_block_addr_addr(allocator_placement) = ((char *)allocator_placement) + get_sorted_list_allocator_meta_size();
    *get_sorted_list_allocator_allocate_impl_addr(allocator_placement) = allocate;
    *get_sorted_list_allocator_deallocate_impl_addr(allocator_placement) = deallocate;
    *get_sorted_list_allocator_fit_mode_addr(allocator_placement) = initial_fit_mode;
    *get_sorted_list_allocator_full_size(allocator_placement) = available_space_size;

    // настроить метаданные единственного (пока что) свободного блока
    *get_ancillary_block_size_addr(*get_sorted_list_allocator_first_block_addr_addr(allocator_placement)) = available_space_size - get_ancillary_block_meta_size();
    *get_ancillary_block_next_block_addr_addr(*get_sorted_list_allocator_first_block_addr_addr(allocator_placement)) = NULL;

    *to_init = allocator_placement;

    return 0;
}

int allocator_deinit(
    allocator_context *to_deinit)
{
    allocator_context parent;

    if (to_deinit == NULL)
    {
        return 1;
    }

    parent = *get_sorted_list_allocator_parent_context_addr(*to_deinit);
    if (parent == NULL)
    {
        free(*to_deinit);
    }
    else
    {
        allocator_free(parent, to_deinit);
    }

    return 0;
}

int allocator_malloc(
    allocator_context context, // откуда взять блок (если NULL, то дёргаем malloc)
    size_t block_size, // размер выделяемого блока
    allocator_block *result_target) // куда записать адрес выделенного блока
{
    if (context == NULL)
    {
        return 1;
    }

    if (result_target == NULL)
    {
        return 2;
    }

    *result_target = (*get_sorted_list_allocator_allocate_impl_addr(context))(context, block_size);

    return 0;
}

int allocator_free(
    allocator_context context,
    allocator_block *to_deallocate)
{
    if (context == NULL)
    {
        return 1;
    }

    if (to_deallocate == NULL)
    {
        return 2;
    }

    (*get_sorted_list_allocator_deallocate_impl_addr(context))(context, *to_deallocate);
    *to_deallocate = NULL;

    return 0;
}

int allocator_dump(
    allocator_context const custom_manager,
    void (*block_dump_callback)(
        allocator_context const *custom_manager,
        void const *block_local_address_shift,
        size_t block_size,
        allocator_block_state block_state))
{
    allocator_block current_from_ancillary_list;
    allocator_block current_from_all_list;
    size_t current_block_size;

    if (custom_manager == NULL)
    {
        return 1;
    }

    if (block_dump_callback == NULL)
    {
        return 2;
    }

    current_from_ancillary_list = *get_sorted_list_allocator_first_block_addr_addr(custom_manager);
    current_from_all_list = (char *)custom_manager + get_sorted_list_allocator_meta_size();

    while (current_from_all_list != (char *)custom_manager + get_sorted_list_allocator_meta_size() + *get_sorted_list_allocator_full_size(custom_manager))
    {
        // TODO: читы))0)0
        current_block_size = *get_ancillary_block_size_addr(current_from_all_list);
        block_dump_callback(custom_manager, (void *)((char *)current_from_all_list - (char *)custom_manager + get_occupied_block_meta_size()), current_block_size, current_from_all_list == current_from_ancillary_list
            ? ALLOCATOR_BLOCK_STATE_ANCILLARY
            : ALLOCATOR_BLOCK_STATE_OCCUPIED);
        if (current_from_all_list == current_from_ancillary_list)
        {
            current_from_ancillary_list = *get_ancillary_block_next_block_addr_addr(current_from_ancillary_list);
        }

        current_from_all_list = (char *)current_from_all_list + get_ancillary_block_meta_size() + current_block_size;
    }
}

int allocator_set_fit_mode(
    allocator_context target,
    allocator_fit_mode to_set)
{

}

int lection()
{
    // typedef struct list_item
    // {
    //     int data;
    //     struct list_item *next;
    // } list_item;

    void *block_with_meta = malloc(100);
    // size == 67, next = 0x12345678
    if (!block_with_meta)
    {
        // TODO: handle
    }

    *((size_t *)block_with_meta) = 67;
    *((void **)(((size_t *)block_with_meta) + 1)) = 0x1234567;

    //  _size_next_________________________________________________
    // |  67       |                                                 |
    //  ^
    //  |
    //  block_with_meta

    return 0;
}

static void *allocator_sorted_list_allocate(
    void *buffer,
    size_t block_size)
{
    // static int x = 0;
    // printf("CALL ID: %d\n", x++);

    allocator_context cntxt = (allocator_context)buffer;
    void *current = *get_sorted_list_allocator_first_block_addr_addr(cntxt), *previous = NULL;
    allocator_block to_allocate_from = NULL, *previous_for_to_allocate_from = NULL;
    allocator_fit_mode fit_mode = *get_sorted_list_allocator_fit_mode_addr(cntxt);
    void *after_cut_block;

    while (current != NULL)
    {
        if (*get_ancillary_block_size_addr(current) >= block_size)
        {
            if (fit_mode == ALLOCATOR_FIT_MODE_FIRST
                || (fit_mode == ALLOCATOR_FIT_MODE_BEST && (to_allocate_from == NULL || *get_ancillary_block_size_addr(current) < *get_ancillary_block_size_addr(to_allocate_from)))
                || (fit_mode == ALLOCATOR_FIT_MODE_WORST && (to_allocate_from == NULL || *get_ancillary_block_size_addr(current) > *get_ancillary_block_size_addr(to_allocate_from))))
            {
                to_allocate_from = current;
                previous_for_to_allocate_from = previous;

                if (fit_mode == ALLOCATOR_FIT_MODE_FIRST)
                {
                    break;
                }
            }
        }

        previous = current;
        current = *get_ancillary_block_next_block_addr_addr(current);
    }

    if (to_allocate_from == NULL)
    {
        return NULL;
    }

    if (*get_ancillary_block_size_addr(to_allocate_from) - block_size < get_ancillary_block_meta_size())
    {
        block_size = *get_ancillary_block_size_addr(to_allocate_from);
    }

    if (block_size == *get_ancillary_block_size_addr(to_allocate_from))
    {
        // занимаем выделяемый блок полностью
        *(previous_for_to_allocate_from == NULL
            ? get_sorted_list_allocator_first_block_addr_addr(cntxt)
            : get_ancillary_block_next_block_addr_addr(previous_for_to_allocate_from)) = *get_ancillary_block_next_block_addr_addr(to_allocate_from);
    }
    else
    {
        after_cut_block = (char *)to_allocate_from + get_occupied_block_meta_size() + block_size;
        *get_ancillary_block_size_addr(after_cut_block) = *get_ancillary_block_size_addr(to_allocate_from) - get_ancillary_block_meta_size() - block_size;
        *get_ancillary_block_next_block_addr_addr(after_cut_block) = *get_ancillary_block_next_block_addr_addr(to_allocate_from);

        *(previous_for_to_allocate_from == NULL
            ? get_sorted_list_allocator_first_block_addr_addr(cntxt)
            : get_ancillary_block_next_block_addr_addr(previous_for_to_allocate_from)) = after_cut_block;
    }
    
    *get_occupied_block_size_addr(to_allocate_from) = block_size;
    *get_occupied_block_owning_allocator(to_allocate_from) = cntxt;

    return (void *)((char *)to_allocate_from + get_occupied_block_meta_size());
}

static void allocator_sorted_list_deallocate(
    void *buffer,
    void *to_deallocate)
{
    allocator_context cntxt;
    allocator_block blck;
    allocator_block current, previous = NULL;

    if (buffer == NULL || to_deallocate == NULL)
    {
        return;
    }

    cntxt = (allocator_context)buffer;
    blck = (allocator_block)to_deallocate;

    if (to_deallocate < (char *)cntxt + get_sorted_list_allocator_meta_size() + get_occupied_block_meta_size() || to_deallocate >(char *)cntxt + get_sorted_list_allocator_meta_size() + *get_sorted_list_allocator_full_size(cntxt))
    {
        return;
    }

    blck = (void *)((char *)blck - get_occupied_block_meta_size());
    current = *get_sorted_list_allocator_first_block_addr_addr(cntxt);
    
    if (*get_occupied_block_owning_allocator(blck) != cntxt)
    {
        return;
    }

    while (current != NULL)
    {
        if (current > blck)
        {
            break;
        }

        previous = current;
        current = *get_ancillary_block_next_block_addr_addr(current);
    }

    // обработка свободного блока справа
    if (current == NULL)
    {
        // свободного блока справа нет
        *get_ancillary_block_next_block_addr_addr(blck) = NULL;
    }
    else
    {
        if ((char *)blck + get_occupied_block_meta_size() + *get_occupied_block_size_addr(blck) == current)
        {
            // освобождаемый блок и свободный блок справа находятся рядом
            // нужно слить в один свободный

            *get_ancillary_block_next_block_addr_addr(blck) = *get_ancillary_block_next_block_addr_addr(current);
            *get_ancillary_block_size_addr(blck) += (*get_ancillary_block_size_addr(current) + get_ancillary_block_meta_size());
        }
        else
        {
            // освобождаемый блок и свободный блок справа не находятся рядом
            // нужно перебросить указатель на следующий блок

            *get_ancillary_block_next_block_addr_addr(blck) = current;
        }
    }

    if (previous == NULL)
    {
        *get_sorted_list_allocator_first_block_addr_addr(cntxt) = blck;
    }
    else
    {
        if ((char *)previous + get_ancillary_block_meta_size() + *get_ancillary_block_size_addr(previous) == blck)
        {
            // свободный блок слева и освобождаемый блок находятся рядом
            // нужно слить в один свободный

            *get_ancillary_block_next_block_addr_addr(previous) = *get_ancillary_block_next_block_addr_addr(blck);
            *get_ancillary_block_size_addr(previous) += (*get_ancillary_block_size_addr(blck) + get_ancillary_block_meta_size());
        }
        else
        {
            // свободный блок слева и освобождаемый блок не находятся рядом
            // нужно перебросить указатель на следующий блок

            *get_ancillary_block_next_block_addr_addr(previous) = blck;
        }
    }
}

void block_dump_callback_demo(
    allocator_context const *custom_manager,
    void const *block_local_address_shift,
    size_t block_size,
    allocator_block_state block_state)
{
    printf("%c%zu|", block_state == ALLOCATOR_BLOCK_STATE_ANCILLARY
        ? 'A'
        : 'O', block_size);
}

#define MAX_BLOCKS_COUNT (100)
#define MIN_BLOCK_SIZE (8)
#define MAX_BLOCK_SIZE (67)

int macro_brackets_demo()
{
#define MUL(x, y) (x)*(y)

    printf("%d", MUL(1+2,3+4));
    return 0;
}

int main()
{
    //return macro_brackets_demo();

    allocator_context cntxt, cntxt2;
    allocator_block block_to_deallocate_address;
    size_t block_idx, block_size, iteration;
    allocator_block allocated_blocks[MAX_BLOCKS_COUNT];
    size_t allocated_blocks_count = 0;

    // {-50...100} -> {0..150}
    // 
    // int a = -50;
    // int b = 100;
    // int i;
    // 
    // for (i = 0; i < 100; ++i)
    // {
    //     // {a...b}
    //     printf("%d ", rand() % (b - a + 1) + a); // {0..RAND_MAX}
    // }
    // return 0;

    //
    // allocator_free(cntxt, &demo);

    srand((unsigned)time(NULL));
    memset(allocated_blocks, 0, sizeof(allocator_block) * MAX_BLOCKS_COUNT);

    allocator_init(NULL, &cntxt, allocator_sorted_list_allocate, allocator_sorted_list_deallocate, 5267, ALLOCATOR_FIT_MODE_FIRST);
    //allocator_init(cntxt, &cntxt2, allocator_sorted_list_allocate, //allocator_sorted_list_deallocate, 1600, ALLOCATOR_FIT_MODE_BEST);
    //void *allocated_block = (char *)cntxt2 + get_sorted_list_allocator_meta_size() + get_occupied_block_meta_size();

    printf("ALLOCATOR INITIAL STATE DUMP:\n\t|");
    allocator_dump(cntxt, block_dump_callback_demo);
    printf("\n");

    for (iteration = 1; iteration <= 10'000; ++iteration)
    {
        printf("ITERATION #%06zu: ", iteration);
        switch (rand() % 2)
        {
        case 0: // allocate
            if (allocated_blocks_count == MAX_BLOCKS_COUNT)
            {
                printf("MAX BLOCKS (COUNT == %d) ALREADY ALLOCATED!!1!1\n", MAX_BLOCKS_COUNT);
            }
            else
            {
                allocator_malloc(cntxt, block_size = rand() % (MAX_BLOCK_SIZE - MIN_BLOCK_SIZE + 1) + MIN_BLOCK_SIZE, allocated_blocks + allocated_blocks_count);
                printf("ALLOCATION FOR %zu BYTES %s\n", block_size, (allocated_blocks[allocated_blocks_count] == NULL
                    ? "FAILED!!1!1"
                    : "SUCCEEDED."));
                if (allocated_blocks[allocated_blocks_count] != NULL)
                {
                    ++allocated_blocks_count;
                }
            }
            break;
        case 1: // deallocate
            if (allocated_blocks_count == 0)
            {
                printf("CAN'T DEALLOCATE BLOCK THAT DOESN'T EXIST!!1!1\n");
            }
            else
            {
                block_to_deallocate_address = allocated_blocks[block_idx = rand() % allocated_blocks_count];
                if (allocator_free(cntxt, allocated_blocks + block_idx) == 0)
                {
                    printf("DEALLOCATED BLOCK (IDX = %zu) BY ADDRESS == 0x%p\n", block_idx, block_to_deallocate_address);
                }
                else
                {
                    printf("BLOCK (IDX = %zu) BY ADDRESS == 0x%p\n", block_idx, block_to_deallocate_address);
                }

                memcpy(allocated_blocks + block_idx, allocated_blocks + block_idx + 1, sizeof(allocator_block) * (allocated_blocks_count - block_idx - 1));
                --allocated_blocks_count;
            }
            break;
        }

        printf("DUMP AFTER ITERATION #%zu:\n\t|", iteration);
        allocator_dump(cntxt, block_dump_callback_demo);
        printf("\n");
    }

    printf("DEALLOCATION OF ALL LEFT BLOCKS:\n");
    while (allocated_blocks_count != 0)
    {
        block_to_deallocate_address = allocated_blocks[block_idx = rand() % allocated_blocks_count];
        if (allocator_free(cntxt, allocated_blocks + block_idx) == 0)
        {
            printf("DEALLOCATED BLOCK (IDX = %zu) BY ADDRESS == 0x%p\n", block_idx, block_to_deallocate_address);
        }
        else
        {
            printf("BLOCK (IDX = %zu) BY ADDRESS == 0x%p\n", block_idx, block_to_deallocate_address);
        }

        memcpy(allocated_blocks + block_idx, allocated_blocks + block_idx + 1, sizeof(allocator_block) *(allocated_blocks_count - block_idx - 1));
        --allocated_blocks_count;

        printf("DUMP AFTER DEALLOCATION:\n\t|");
        allocator_dump(cntxt, block_dump_callback_demo);
        printf("\n");
    }
    
    //while (demo != NULL)
    //{
    //    allocator_malloc(cntxt2, 0, &demo);
    //    printf("ALLOCATED BLOCK #%02d PLACED AT ADDR = 0x%p == 0x%p\n", block_id, //demo, allocated_block);
    //    allocated_block = (char *)allocated_block + 0 + /get_occupied_block_meta_size/();
    //
    //    ++block_id;
    //}
    //printf("ALLOCATOR RIGHT BORDER EXCLUSIVE = 0x%p", (char *)cntxt2 + get_sorted_list_allocator_meta_size() + 1600);
    
    //

    //allocator_deinit(&cntxt2);
    
    allocator_deinit(&cntxt);

    return 0;
}