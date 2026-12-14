// Test module (C++): two builds share a class name with different layouts and inline methods (hlsdk mods do this).
#include <string>
struct CBaseEntity
{
	int a = 1;
#if VARIANT == 2
	int b[8] = { 7 };
#endif
	virtual int Think() { return a * VARIANT; }
	int Size() const { return int(sizeof(*this)); }
};
static std::string tag = VARIANT == 1 ? "hl" : "opfor";
extern "C" int monster_test(void) { CBaseEntity e; return e.Think() * 1000 + e.Size(); }
extern "C" const char *GetEntityAPI(void) { return tag.c_str(); }
