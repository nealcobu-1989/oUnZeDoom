/* Test module (C): built twice, as "game" (VARIANT 1) and "xatrix" (VARIANT 2), with the same symbol names. */
int counter = 100 * VARIANT;          /* initialised data */
int scratch[64];                      /* bss */
int helper(int x) { return x * VARIANT; }
int GetValue(void) { counter++; scratch[0] += 1; return helper(counter) + scratch[0]; }
const char *GetName(void) { return VARIANT == 1 ? "game" : "xatrix"; }
