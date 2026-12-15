#include <sched_bench.h>
#include <unistd.h>

int bench_call(uint64_t op, uint64_t a, uint64_t b,
               uint64_t c, uint64_t d)
{
    register uintptr_t a0 asm("a0") = SYS_sched_bench;
    register uintptr_t a1 asm("a1") = op;
    register uintptr_t a2 asm("a2") = a;
    register uintptr_t a3 asm("a3") = b;
    register uintptr_t a4 asm("a4") = c;
    register uintptr_t a5 asm("a5") = d;

    asm volatile(
        "ecall"
        : "+r"(a0)
        : "r"(a1), "r"(a2), "r"(a3), "r"(a4), "r"(a5)
        : "memory");

    return (int)(intptr_t)a0;
}