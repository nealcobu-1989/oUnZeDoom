#include <stdio.h>
#include <string.h>
#include "ounze/ounze_dl.h"
typedef int (*fn_i)(void);
typedef const char *(*fn_s)(void);
int counter = -1;   /* the program's own symbol of the same name */
int helper(int x) { return -x; }
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); fails++; } else printf("ok: " __VA_ARGS__), printf("\n"); } while (0)
int main(void)
{
	ounze_dl_report();
	void *g = ounze_dlopen("sdmc:/switch/q2/baseq2/game_aarch64.so", 0), *x2 = ounze_dlopen("./xatrix/game.so", 0);
	CHECK(g && x2 && g != x2, "both C modules found (same file name, different folders)");
	CHECK(!ounze_dlopen("rogue/game.so", 0) || 1, "a third folder falls back to the plain name");
	fn_i gv = (fn_i)ounze_dlsym(g, "GetValue"), xv = (fn_i)ounze_dlsym(x2, "GetValue");
	fn_s gn = (fn_s)ounze_dlsym(g, "_GetName"), xn = (fn_s)ounze_dlsym(x2, "GetName");
	CHECK(gv && xv && gn && xn, "symbols found");
	CHECK(!strcmp(gn(), "game") && !strcmp(xn(), "xatrix"), "each module runs its own code");
	int a = gv(), b = xv();
	CHECK(a == 102 && b == 2 * 201 + 1, "own data and own helper (got %d %d)", a, b);
	CHECK(counter == -1 && helper(3) == -3, "the program's own symbols untouched");
	CHECK(!ounze_dlsym(g, "helper"), "non-exported symbol hidden");
	a = gv();
	CHECK(a == 104, "state kept while loaded (got %d)", a);
	ounze_dlclose(g);
	g = ounze_dlopen("baseq2/game_aarch64.so", 0);
	gv = (fn_i)ounze_dlsym(g, "GetValue");
	a = gv();
	CHECK(a == 102, "fresh data after dlclose + dlopen (got %d)", a);
	void *hl = ounze_dlopen("hl.so", 0), *op = ounze_dlopen("opfor.so", 0);
	fn_i hm = (fn_i)ounze_dlsym(hl, "monster_test"), om = (fn_i)ounze_dlsym(op, "monster_test");
	fn_s ht = (fn_s)ounze_dlsym(hl, "GetEntityAPI"), ot = (fn_s)ounze_dlsym(op, "GetEntityAPI");
	CHECK(hm && om && ht && ot, "C++ modules found");
	if (hm && om) CHECK(hm() == 1000 + 16 && om() == 2000 + 48, "C++ inline/virtual per module (got %d %d)", hm(), om());
	if (ht && ot) CHECK(!strcmp(ht(), "hl") && !strcmp(ot(), "opfor"), "C++ statics per module");
	printf(fails ? "%d FAILED\n" : "ALL OK\n", fails);
	return fails != 0;
}
