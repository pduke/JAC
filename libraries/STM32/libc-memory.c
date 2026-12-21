/* JAC - Paul Duke - MIT.
 * Newlib decimal conversion can allocate internally. Confine libc to a
 * fixed, linker-reserved 3 KiB area, separated from the minimum stack.
 * JAC core and calculator application do not directly allocate memory.
 */
#include <stddef.h>
#include <stdint.h>
#include <errno.h>
extern char _heap_start, _heap_end;
void *_sbrk(ptrdiff_t increment) {
    static uintptr_t current;
    uintptr_t start=(uintptr_t)&_heap_start, end=(uintptr_t)&_heap_end;
    if (!current) current=start;
    uintptr_t before=current;
    if (increment>=0) {
        if ((uintptr_t)increment > end-current) goto fail;
        current+=(uintptr_t)increment;
    } else {
        uintptr_t amount=(uintptr_t)(-(increment+1))+1u;
        if (amount>current-start) goto fail;
        current-=amount;
    }
    return (void *)before;
fail:
    errno=ENOMEM;
    return (void *)-1;
}
