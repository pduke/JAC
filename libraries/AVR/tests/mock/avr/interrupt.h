/* JAC - Paul Duke - MIT; host-only ISR shim. */
#define ISR(vector) void vector(void)
#define sei() ((void)0)
