// Harness: NetFetch answers at once with g_fakeBody (collected on the app's next poll)
#include <string>
#include <cstdint>
#include "net_fetch.h"
extern std::string g_fakeBody;
static FetchOwner s_owner = FetchOwner::NONE;
namespace NetFetch {
void begin() {}
bool busy() { return s_owner != FetchOwner::NONE; }
bool pending(FetchOwner o) { return s_owner == o && o != FetchOwner::NONE; }
bool start(FetchOwner o, const char*, uint16_t) { if (busy()) return false; s_owner = o; return true; }
bool take(FetchOwner o, bool& ok, const char*& body) {
    if (s_owner != o) return false;
    s_owner = FetchOwner::NONE; ok = true; body = g_fakeBody.c_str(); return true;
}
}
