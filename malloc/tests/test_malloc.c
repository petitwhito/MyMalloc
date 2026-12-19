/*
 * Regression tests for the page-fit check in my_malloc.
 *
 * Build and run from the repository root:
 *   gcc -DDEBUG -D_DEFAULT_SOURCE -Wall -Wextra -Werror -std=c99 \
 *       -Imalloc/src malloc/tests/test_malloc.c \
 *       malloc/src/malloc.c malloc/src/utils.c -o /tmp/test_malloc
 *   /tmp/test_malloc
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "malloc.h"
#include "utils.h"

static int failures = 0;

#define CHECK(cond)                                                     \
    do                                                                  \
    {                                                                   \
        if (!(cond))                                                    \
        {                                                               \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
            failures++;                                                 \
        }                                                               \
    } while (0)

static int filled_with(const unsigned char *ptr, size_t size,
                       unsigned char value)
{
    for (size_t i = 0; i < size; i++)
        if (ptr[i] != value)
            return 0;
    return 1;
}

static void test_basic(void)
{
    unsigned char *a = my_malloc(64);
    unsigned char *b = my_malloc(128);
    CHECK(a != NULL);
    CHECK(b != NULL);
    if (!a || !b)
        return;
    memset(a, 0xA1, 64);
    memset(b, 0xB2, 128);
    CHECK(filled_with(a, 64, 0xA1));
    CHECK(filled_with(b, 128, 0xB2));
    my_free(a);
    my_free(b);
    my_free(NULL);
}

/*
 * Regression: two blocks that exactly fill one page, free the first
 * (non-terminal) one, then allocate the same size again.
 *
 * The old fit test summed live block sizes, so the freed bytes made it
 * believe the new block fit in the page, while the block was actually
 * placed after the second one -- past the end of the mmap'ed page
 * (data pointer at offset 4128 in a 4096-byte page). The new block
 * must come from a fresh page and be fully writable without touching
 * the surviving block.
 */
static void test_free_non_terminal_then_realloc(void)
{
    long page_size = sysconf(_SC_PAGESIZE);
    CHECK(page_size > 0);
    if (page_size <= 0)
        return;

    /* a and b together fill one page: page header, then per block a
     * block header plus size bytes. Sizes are derived from the real
     * page size and header sizes so the scenario holds anywhere. */
    size_t overhead = sizeof(struct page) + 2 * sizeof(struct mem_block);
    size_t size = ((size_t)page_size - overhead) / 2;
    size -= size % sizeof(long double); /* keep align(size) == size */

    unsigned char *a = my_malloc(size);
    unsigned char *b = my_malloc(size);
    CHECK(a != NULL);
    CHECK(b != NULL);
    if (!a || !b)
        return;
    memset(a, 0xA1, size);
    memset(b, 0xB2, size);

    my_free(a);

    unsigned char *c = my_malloc(size);
    CHECK(c != NULL);
    if (!c)
        return;
    /* c must not overlap the surviving block b. */
    CHECK(c + size <= b || b + size <= c);
    memset(c, 0xC3, size);
    CHECK(filled_with(c, size, 0xC3));
    CHECK(filled_with(b, size, 0xB2));

    my_free(b);
    my_free(c);
}

static void test_many_small(void)
{
    enum { N = 100, SIZE = 64 };
    unsigned char *ptrs[N];
    for (int i = 0; i < N; i++)
    {
        ptrs[i] = my_malloc(SIZE);
        CHECK(ptrs[i] != NULL);
        if (ptrs[i])
            memset(ptrs[i], i, SIZE);
    }
    for (int i = 0; i < N; i++)
        if (ptrs[i])
            CHECK(filled_with(ptrs[i], SIZE, (unsigned char)i));
    for (int i = 0; i < N; i++)
        my_free(ptrs[i]);
}

int main(void)
{
    test_basic();
    test_free_non_terminal_then_realloc();
    test_many_small();

    if (failures)
    {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all checks passed\n");
    return 0;
}
