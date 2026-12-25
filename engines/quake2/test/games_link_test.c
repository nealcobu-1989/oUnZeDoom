// Host check (cloud): the four isolated game objects link into one program and keep their own entry points.
#include <stdio.h>
void *q2g_baseq2_GetGameAPI(void *);
void *q2g_xatrix_GetGameAPI(void *);
void *q2g_rogue_GetGameAPI(void *);
void *q2g_rr_GetGameAPI(void *);
const void *q2g_rr_GetGameAPIEx(const void *);
extern char __start_q2g_data_rr[] __attribute__((weak)), __stop_q2g_data_rr[] __attribute__((weak));
extern char __start_q2g_bss_xatrix[] __attribute__((weak)), __stop_q2g_bss_xatrix[] __attribute__((weak));
int main(void)
{
	if (!__start_q2g_data_rr || __stop_q2g_data_rr <= __start_q2g_data_rr || !__start_q2g_bss_xatrix ||
		__stop_q2g_bss_xatrix <= __start_q2g_bss_xatrix) { printf("FAIL: data sections not found\n"); return 1; }
	printf("re-release data %ld bytes, xatrix bss %ld bytes\n", (long)(__stop_q2g_data_rr - __start_q2g_data_rr),
		(long)(__stop_q2g_bss_xatrix - __start_q2g_bss_xatrix));
	void *p[] = { (void *)q2g_baseq2_GetGameAPI, (void *)q2g_xatrix_GetGameAPI, (void *)q2g_rogue_GetGameAPI,
		(void *)q2g_rr_GetGameAPI, (void *)q2g_rr_GetGameAPIEx };
	for (int i = 0; i < 5; i++)
		for (int j = i + 1; j < 5; j++)
			if (p[i] == p[j]) { printf("FAIL: entry points %d and %d are the same\n", i, j); return 1; }
	printf("OK: 4 game libraries, 5 distinct entry points\n");
	return 0;
}
