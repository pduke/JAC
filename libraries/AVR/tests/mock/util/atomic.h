/* JAC - Paul Duke - MIT; single-threaded host test only. */
#define ATOMIC_RESTORESTATE 0
#define ATOMIC_BLOCK(type) for (int mock_atomic=1; mock_atomic; mock_atomic=0)
