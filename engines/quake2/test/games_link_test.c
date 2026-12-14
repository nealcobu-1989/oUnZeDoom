// Host check (cloud): the four isolated game objects link into one program and keep their own entry points.
#include <stdio.h>
void *q2g_baseq2_GetGameAPI(void *);
void *q2g_xatrix_GetGameAPI(void *);
void *q2g_rogue_GetGameAPI(void *);
void *q2g_rr_GetGameAPI(void *);
const void *q2g_rr_GetGameAPIEx(const void *);
int main(void)
{
	void *p[] = { (void *)q2g_baseq2_GetGameAPI, (void *)q2g_xatrix_GetGameAPI, (void *)q2g_rogue_GetGameAPI,
		(void *)q2g_rr_GetGameAPI, (void *)q2g_rr_GetGameAPIEx };
	for (int i = 0; i < 5; i++)
		for (int j = i + 1; j < 5; j++)
			if (p[i] == p[j]) { printf("FAIL: entry points %d and %d are the same\n", i, j); return 1; }
	printf("OK: 4 game libraries, 5 distinct entry points\n");
	return 0;
}
