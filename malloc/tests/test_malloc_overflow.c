/*
 * Regression tests for huge allocation requests.
 *
 * Build and run from the repository root:
 *   gcc -DDEBUG -D_DEFAULT_SOURCE -Wall -Wextra -Werror -std=c99 \
 *       -Imalloc/src malloc/tests/test_malloc_overflow.c \
 *       malloc/src/malloc.c malloc/src/utils.c -o /tmp/test_malloc_overflow
 *   /tmp/test_malloc_overflow
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "malloc.h"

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

int main(void)
{
    /*
     * align() returns 0 when rounding up overflows size_t. Without a
     * guard these requests allocated a tiny block and returned it as
     * success instead of NULL.
     */
    CHECK(my_malloc(SIZE_MAX) == NULL);
    CHECK(my_malloc(SIZE_MAX - 8) == NULL);
    CHECK(my_malloc(SIZE_MAX - 100) == NULL);

    /*
     * A huge but non-overflowing request must fail through mmap
     * returning MAP_FAILED, not by looping one page at a time in the
     * page-size computation (this used to take billions of iterations).
     */
    CHECK(my_malloc((size_t)1 << 62) == NULL);

    /* The allocator must still work after the rejected requests. */
    unsigned char *ptr = my_malloc(64);
    CHECK(ptr != NULL);
    if (ptr)
    {
        memset(ptr, 0x5A, 64);
        CHECK(ptr[0] == 0x5A && ptr[63] == 0x5A);
        my_free(ptr);
    }

    if (failures)
    {
        printf("%d check(s) failed\n", failures);
        return 1;
    }
    printf("all checks passed\n");
    return 0;
}
