#include <stdio.h>
#include <stdlib.h>
#include <stddef.h> 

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
        + sizeof(deallocate_implementation); // что же это???!? (2)
}

#pragma region COMMON META

static allocator_context *get_sorted_list_allocator_parent_context_addr(
    allocator_context target_manager)
{
    return (allocator_context *)target_manager;
}

static void **get_sorted_list_allocator_first_block_addr(
    allocator_context target_manager)
{
    return (void **)(get_sorted_list_allocator_parent_context_addr(target_manager) + 1);
}

static allocate_implementation *get_sorted_list_allocator_allocate_impl_addr(
    allocator_context target_manager)
{
    return (allocate_implementation *)(get_sorted_list_allocator_first_block_addr(target_manager) + 1);
}

static deallocate_implementation *get_sorted_list_allocator_deallocate_impl_addr(
    allocator_context target_manager)
{
    return (deallocate_implementation *)(get_sorted_list_allocator_allocate_impl_addr(target_manager) + 1);
}

#pragma endregion

#pragma region ANCILLARY BLOCK

static size_t get_ancillary_block_meta_size()
{
    return sizeof(size_t) + sizeof(void *);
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

#pragma endregion

int allocator_init(
    allocator_context init_context, // откуда выделяем
    allocator_context *to_init, // под что выделяем
    allocate_implementation allocate, // реализация выделения блока
    deallocate_implementation deallocate, // реализация освобождения блока
    size_t available_space_size, // размер инициализируемой кучи
    allocator_fit_mode initial_fit_mode) // исходный режим подходящего
{
    void *allocator_placement;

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
    *get_sorted_list_allocator_first_block_addr(allocator_placement) = ((char *)allocator_placement) + get_sorted_list_allocator_meta_size();
    *get_sorted_list_allocator_allocate_impl_addr(allocator_placement) = allocate;
    *get_sorted_list_allocator_deallocate_impl_addr(allocator_placement) = deallocate;

    // настроить метаданные единственного (пока что) свободного блока
    *get_ancillary_block_size_addr(*get_sorted_list_allocator_first_block_addr(allocator_placement)) = available_space_size - get_ancillary_block_meta_size();
    *get_ancillary_block_next_block_addr_addr(*get_sorted_list_allocator_first_block_addr(allocator_placement)) = NULL;

    *to_init = allocator_placement;

    return 0;
}

int allocator_deinit(
    allocator_context *to_deinit)
{
    // TODO: тут могла бы быть Ваша реклама =)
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
    // TODO: ?!
}

int allocator_dump(
    allocator_context const custom_manager,
    void (*block_dump_callback)(
        allocator_context const *custom_manager,
        void const *block_local_address_shift,
        size_t block_size,
        allocator_block_state block_state))
{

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

void *allocator_sorted_list_allocate(
    void *buffer,
    size_t block_size)
{
    printf("3gapoBa 6aHguTbI))0)0\nTyT MorJIa 6bI 6bITb BaLLIa peKJIaMa))0)0");

    return NULL;
}

void allocator_sorted_list_deallocate(
    void *buffer,
    void *to_deallocate)
{

}

int main()
{
    allocator_context cntxt;
    allocator_block demo;

    allocator_init(NULL, &cntxt, allocator_sorted_list_allocate, allocator_sorted_list_deallocate, 1000, ALLOCATOR_FIT_MODE_FIRST);
    //
    allocator_malloc(cntxt, 100, &demo);
    allocator_free(cntxt, &demo);
    //
    allocator_deinit(&cntxt);

    return 0;
}