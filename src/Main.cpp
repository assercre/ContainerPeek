#include "ExtraRead.h"
#include "Diagnostics30.h"
#ifdef LL_PLAT_C
#include "Client.h"
static peek::Client instance;
LL_REGISTER_MOD(peek::Client, instance)
#else
#include "Server.h"
static peek::Server instance;
LL_REGISTER_MOD(peek::Server, instance)
#endif
