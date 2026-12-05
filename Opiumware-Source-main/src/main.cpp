#include <cstdlib>
#include <semaphore.h>
#include <sstream>
#include <fstream>
#include <libproc.h>
#include <thread>
#include <ApplicationServices/ApplicationServices.h>
#include <CoreFoundation/CoreFoundation.h>

#include "dependencies/luau/VM/include/lua.h"
#include "dependencies/luau/VM/include/lualib.h"
#include "dependencies/luau/VM/src/lobject.h"
#include "dependencies/luau/VM/src/lapi.h"
#include "dependencies/luau/VM/src/lcommon.h"
#include "dependencies/luau/VM/src/lstring.h"
#include "dependencies/luau/VM/src/lmem.h"
#include "dependencies/luau/VM/src/lfunc.h"
#include "dependencies/luau/VM/src/lgc.h"
#include "dependencies/luau/VM/src/ltable.h"
#include "dependencies/luau/Common/include/Luau/StringUtils.h"
#include "yielding/yielding.hpp"
#include "update/update.hpp"
#include "decl/decl.hpp"
#include "decl/structs.hpp"
#include "hooks/hooks.hpp"
#include "execution/execution.hpp"
#include "socket/socket.hpp"
#include "dependencies/tinyhook/include/tinyhook.h"
#include "dependencies/nlohmann/json.hpp"
#include "obfuscation/ObfuscateV1.h"
#include "obfuscation/ObfuscateV2.h"

static void LoadEnvironment(lua_State *MainThread)
{
    luaC_checkGC(MainThread);
    luaC_threadbarrier(MainThread);
    lua_checkstack(MainThread, LUA_MINSTACK);
    lua_pushcfunction(MainThread, Actor::run_on_actor_thread, ("run_on_actor_thread"));
    lua_setglobal(MainThread, OBFUSCATE("run_on_actor_thread"));
    lua_pushcfunction(MainThread, Actor::run_on_actor_thread, ("runonactorthread"));
    lua_setglobal(MainThread, OBFUSCATE("runonactorthread"));
    lua_pushcfunction(MainThread, Actor::checkparallel, ("isparallel"));
    lua_setglobal(MainThread, OBFUSCATE("isparallel"));
    lua_pushcfunction(MainThread, Actor::checkparallel, ("checkparallel"));
    lua_setglobal(MainThread, OBFUSCATE("checkparallel"));
    lua_pushcfunction(MainThread, Actor::getactors, ("getactors"));
    lua_setglobal(MainThread, OBFUSCATE("getactors"));
    lua_pushcfunction(MainThread, Actor::getactorthreads, ("getactorstates"));
    lua_setglobal(MainThread, OBFUSCATE("getactorstates"));
    lua_pushcfunction(MainThread, Actor::getactorthreads, ("getactorthreads"));
    lua_setglobal(MainThread, OBFUSCATE("getactorthreads"));
    lua_pushcfunction(MainThread, Actor::getactorthread, ("getactorstate"));
    lua_setglobal(MainThread, OBFUSCATE("getactorstate"));
    lua_pushcfunction(MainThread, Actor::getactorthread, ("getactorthread"));
    lua_setglobal(MainThread, OBFUSCATE("getactorthread"));
    // lua_pushcfunction(MainThread, Actor::getactorfromthread, ("getactorfromstate"));
    // lua_setglobal(MainThread, OBFUSCATE("getactorfromstate"));
    // lua_pushcfunction(MainThread, Actor::getactorfromthread, ("getactorfromthread"));
    // lua_setglobal(MainThread, OBFUSCATE("getactorfromthread"));
    // lua_pushcfunction(MainThread, Actor::getthreadfromactor, ("getstatefromactor"));
    // lua_setglobal(MainThread, OBFUSCATE("getstatefromactor"));
    // lua_pushcfunction(MainThread, Actor::getthreadfromactor, ("getthreadfromactor"));
    // lua_setglobal(MainThread, OBFUSCATE("getthreadfromactor"));
    // lua_pushcfunction(MainThread, Actor::getthreadfromactor, ("getthreadactor"));
    // lua_setglobal(MainThread, OBFUSCATE("getthreadactor"));
    // lua_pushcfunction(MainThread, Actor::getthreadfromactor, ("getthreadstate"));
    // lua_setglobal(MainThread, OBFUSCATE("getthreadstate"));
    lua_pushcfunction(MainThread, Actor::getcommchannel, ("getcommchannel"));
    lua_setglobal(MainThread, OBFUSCATE("getcommchannel"));
    lua_pushcfunction(MainThread, Actor::getcommchannel, ("getcommunicationchannel"));
    lua_setglobal(MainThread, OBFUSCATE("getcommunicationchannel"));
    lua_pushcfunction(MainThread, Actor::getcommchannel, ("get_comm_channel"));
    lua_setglobal(MainThread, OBFUSCATE("get_comm_channel"));
    lua_pushcfunction(MainThread, Actor::getcommchannel, ("get_communication_channel"));
    lua_setglobal(MainThread, OBFUSCATE("get_communication_channel"));
    lua_pushcfunction(MainThread, Actor::createcommchannel, ("createcommchannel"));
    lua_setglobal(MainThread, OBFUSCATE("createcommchannel"));
    lua_pushcfunction(MainThread, Actor::createcommchannel, ("create_comm_channel"));
    lua_setglobal(MainThread, OBFUSCATE("create_comm_channel"));
    lua_pushcfunction(MainThread, Actor::createcommchannel, ("createcommunicationchannel"));
    lua_setglobal(MainThread, OBFUSCATE("createcommunicationchannel"));
    lua_pushcfunction(MainThread, Actor::createcommchannel, ("create_communication_channel"));
    lua_setglobal(MainThread, OBFUSCATE("create_communication_channel"));
    lua_pushcfunction(MainThread, Actor::run_on_actor, ("run_on_actor"));
    lua_setglobal(MainThread, OBFUSCATE("run_on_actor"));
    lua_pushcfunction(MainThread, Actor::run_on_actor, ("runonactor"));
    lua_setglobal(MainThread, OBFUSCATE("runonactor"));
    lua_pushcfunction(MainThread, Crypt::random, "random");
    lua_setglobal(MainThread, OBFUSCATE("random"));
    lua_pushcfunction(MainThread, Crypt::hmac, "hmac");
    lua_setglobal(MainThread, OBFUSCATE("hmac"));
    lua_pushcfunction(MainThread, Crypt::base64encode, "base64encode");
    lua_setglobal(MainThread, OBFUSCATE("base64encode"));
    lua_pushcfunction(MainThread, Crypt::base64encode, "base64_encode");
    lua_setglobal(MainThread, OBFUSCATE("base64_encode"));
    lua_pushcfunction(MainThread, Crypt::base64decode, "base64decode");
    lua_setglobal(MainThread, OBFUSCATE("base64decode"));
    lua_pushcfunction(MainThread, Crypt::base64decode, "base64_decode");
    lua_setglobal(MainThread, OBFUSCATE("base64_decode"));
    lua_pushcfunction(MainThread, Cache::compareinstances, ("compareinstances"));
    lua_setglobal(MainThread, OBFUSCATE("compareinstances"));
    lua_pushcfunction(MainThread, Cache::invalidate, ("invalidate"));
    lua_setglobal(MainThread, OBFUSCATE("invalidate"));
    lua_pushcfunction(MainThread, Cache::iscached, ("iscached"));
    lua_setglobal(MainThread, OBFUSCATE("iscached"));
    lua_pushcfunction(MainThread, Cache::replace, ("replace"));
    lua_setglobal(MainThread, OBFUSCATE("replace"));
    lua_pushcfunction(MainThread, Cache::cloneref, ("cloneref"));
    lua_setglobal(MainThread, OBFUSCATE("cloneref"));
    lua_pushcfunction(MainThread, Cache::cloneref, ("clonereference"));
    lua_setglobal(MainThread, OBFUSCATE("clonereference"));
    lua_pushcfunction(MainThread, Closures::loadstring, ("loadstring"));
    lua_setglobal(MainThread, OBFUSCATE("loadstring"));
    lua_pushcfunction(MainThread, Closures::newcclosure, ("newcclosure"));
    lua_setglobal(MainThread, OBFUSCATE("newcclosure"));
    lua_pushcfunction(MainThread, Closures::checkcaller, ("checkcaller"));
    lua_setglobal(MainThread, OBFUSCATE("checkcaller"));
    lua_pushcfunction(MainThread, Closures::getcallingscript, ("getcallingscript"));
    lua_setglobal(MainThread, OBFUSCATE("getcallingscript"));
    lua_pushcfunction(MainThread, Closures::getcallingscript, ("getcaller"));
    lua_setglobal(MainThread, OBFUSCATE("getcaller"));
    lua_pushcfunction(MainThread, Closures::iscclosure, ("iscclosure"));
    lua_setglobal(MainThread, OBFUSCATE("iscclosure"));
    lua_pushcfunction(MainThread, Closures::islclosure, ("islclosure"));
    lua_setglobal(MainThread, OBFUSCATE("islclosure"));
    lua_pushcfunction(MainThread, Closures::isnewcclosure, ("isnewcclosure"));
    lua_setglobal(MainThread, OBFUSCATE("isnewcclosure"));
    lua_pushcfunction(MainThread, Closures::getfunctionhash, ("getfunctionhash"));
    lua_setglobal(MainThread, OBFUSCATE("getfunctionhash"));
    lua_pushcfunction(MainThread, Closures::isexecutorclosure, ("isexecutorclosure"));
    lua_setglobal(MainThread, OBFUSCATE("isexecutorclosure"));
    lua_pushcfunction(MainThread, Closures::isexecutorclosure, ("issynapsefunction"));
    lua_setglobal(MainThread, OBFUSCATE("issynapsefunction"));
    lua_pushcfunction(MainThread, Closures::isexecutorclosure, ("isourfunction"));
    lua_setglobal(MainThread, OBFUSCATE("isourfunction"));
    lua_pushcfunction(MainThread, Closures::isexecutorclosure, ("is_our_function"));
    lua_setglobal(MainThread, OBFUSCATE("is_our_function"));
    lua_pushcfunction(MainThread, Closures::isexecutorclosure, ("is_our_closure"));
    lua_setglobal(MainThread, OBFUSCATE("is_our_closure"));
    lua_pushcfunction(MainThread, Closures::isexecutorclosure, ("isourclosure"));
    lua_setglobal(MainThread, OBFUSCATE("isourclosure"));
    lua_pushcfunction(MainThread, Closures::isexecutorclosure, ("checkclosure"));
    lua_setglobal(MainThread, OBFUSCATE("checkclosure"));
    lua_pushcfunction(MainThread, Closures::isexecutorclosure, ("isexploitclosure"));
    lua_setglobal(MainThread, OBFUSCATE("isexploitclosure"));
    lua_pushcfunction(MainThread, Closures::comparefunction, ("comparefunction"));
    lua_setglobal(MainThread, OBFUSCATE("comparefunction"));
    lua_pushcfunction(MainThread, Closures::comparefunction, ("comparefunction"));
    lua_setglobal(MainThread, OBFUSCATE("comparefunctions"));
    lua_pushcfunction(MainThread, Closures::clonefunction, ("clonefunction"));
    lua_setglobal(MainThread, OBFUSCATE("clonefunction"));
    lua_pushcfunction(MainThread, Closures::newlclosure, ("newlclosure"));
    lua_setglobal(MainThread, OBFUSCATE("newlclosure"));
    lua_pushcfunction(MainThread, Closures::hookproto, ("hookproto"));
    lua_setglobal(MainThread, OBFUSCATE("hookproto"));
    lua_pushcfunction(MainThread, Closures::hookfunction, ("hookfunction"));
    lua_setglobal(MainThread, OBFUSCATE("hookfunction"));
    lua_pushcfunction(MainThread, Closures::hookfunction, ("detourfunction"));
    lua_setglobal(MainThread, OBFUSCATE("detourfunction"));
    lua_pushcfunction(MainThread, Closures::hookfunction, ("detourfunc"));
    lua_setglobal(MainThread, OBFUSCATE("detourfunc"));
    lua_pushcfunction(MainThread, Closures::hookfunction, ("detour_function"));
    lua_setglobal(MainThread, OBFUSCATE("detour_function"));
    lua_pushcfunction(MainThread, Closures::hookfunction, ("hookfunc"));
    lua_setglobal(MainThread, OBFUSCATE("hookfunc"));
    lua_pushcfunction(MainThread, Closures::hookfunction, ("replaceclosure"));
    lua_setglobal(MainThread, OBFUSCATE("replaceclosure"));
    lua_pushcfunction(MainThread, Closures::restorefunction, ("restorefunction"));
    lua_setglobal(MainThread, OBFUSCATE("restorefunction"));
    lua_pushcfunction(MainThread, Closures::restorefunction, ("unhookfunction"));
    lua_setglobal(MainThread, OBFUSCATE("unhookfunction"));
    lua_pushcfunction(MainThread, Closures::restorefunction, ("restoreclosure"));
    lua_setglobal(MainThread, OBFUSCATE("restoreclosure"));
    lua_pushcfunction(MainThread, Closures::restorefunction, ("restorefunc"));
    lua_setglobal(MainThread, OBFUSCATE("restorefunc"));
    lua_pushcfunction(MainThread, Closures::hookmetamethod, ("hookmetamethod"));
    lua_setglobal(MainThread, OBFUSCATE("hookmetamethod"));
    lua_pushcfunction(MainThread, Closures::hookmetamethod, ("replacemetamethod"));
    lua_setglobal(MainThread, OBFUSCATE("replacemetamethod"));
    lua_pushcfunction(MainThread, Closures::isfunctionhooked, ("isfunctionhooked"));
    lua_setglobal(MainThread, OBFUSCATE("isfunctionhooked"));
    lua_pushcfunction(MainThread, Debug::getinfo, "getinfo");
    lua_setglobal(MainThread, OBFUSCATE("getinfo"));
    lua_pushcfunction(MainThread, Debug::getinfo, "getfuncinfo");
    lua_setglobal(MainThread, OBFUSCATE("getfuncinfo"));
    lua_pushcfunction(MainThread, Debug::getinfo, "getfunctioninfo");
    lua_setglobal(MainThread, OBFUSCATE("getfunctioninfo"));
    lua_pushcfunction(MainThread, Debug::setstack, "setstack");
    lua_setglobal(MainThread, OBFUSCATE("setstack"));
    lua_pushcfunction(MainThread, Debug::setstack, "setcallstack");
    lua_setglobal(MainThread, OBFUSCATE("setcallstack"));
    lua_pushcfunction(MainThread, Debug::getstack, "getstack");
    lua_setglobal(MainThread, OBFUSCATE("getstack"));
    lua_pushcfunction(MainThread, Debug::getcallstack, "getcallstack");
    lua_setglobal(MainThread, OBFUSCATE("getcallstack"));
    lua_pushcfunction(MainThread, Debug::isvalidlevel, "isvalidlevel");
    lua_setglobal(MainThread, OBFUSCATE("isvalidlevel"));
    lua_pushcfunction(MainThread, Debug::isvalidlevel, "validlevel");
    lua_setglobal(MainThread, OBFUSCATE("validlevel"));
    lua_pushcfunction(MainThread, Debug::getupvalues, "getupvalues");
    lua_setglobal(MainThread, OBFUSCATE("getupvalues"));
    lua_pushcfunction(MainThread, Debug::getupvalues, "getupvals");
    lua_setglobal(MainThread, OBFUSCATE("getupvals"));
    lua_pushcfunction(MainThread, Debug::getupvalue, "getupval");
    lua_setglobal(MainThread, OBFUSCATE("getupval"));
    lua_pushcfunction(MainThread, Debug::getupvalue, "getupvalue");
    lua_setglobal(MainThread, OBFUSCATE("getupvalue"));
    lua_pushcfunction(MainThread, Debug::setupvalueC, "setupvalue");
    lua_setglobal(MainThread, OBFUSCATE("setupvalue"));
    lua_pushcfunction(MainThread, Debug::setupvalueC, "setupval");
    lua_setglobal(MainThread, OBFUSCATE("setupval"));
    lua_pushcfunction(MainThread, Debug::setupvalueC, "setupvals");
    lua_setglobal(MainThread, OBFUSCATE("setupvals"));
    lua_pushcfunction(MainThread, Debug::getconstant, "getconst");
    lua_setglobal(MainThread, OBFUSCATE("getconst"));
    lua_pushcfunction(MainThread, Debug::getconstant, "getconstant");
    lua_setglobal(MainThread, OBFUSCATE("getconstant"));
    lua_pushcfunction(MainThread, Debug::getconstants, "getconsts");
    lua_setglobal(MainThread, OBFUSCATE("getconsts"));
    lua_pushcfunction(MainThread, Debug::getconstants, "getconstants");
    lua_setglobal(MainThread, OBFUSCATE("getconstants"));
    lua_pushcfunction(MainThread, Debug::setconstant, "setconstant");
    lua_setglobal(MainThread, OBFUSCATE("setconstant"));
    lua_pushcfunction(MainThread, Debug::setconstant, "setconst");
    lua_setglobal(MainThread, OBFUSCATE("setconst"));
    lua_pushcfunction(MainThread, Debug::setconstant, "setconsts");
    lua_setglobal(MainThread, OBFUSCATE("setconsts"));
    lua_pushcfunction(MainThread, Debug::getprotos, "getprotos");
    lua_setglobal(MainThread, OBFUSCATE("getprotos"));
    lua_pushcfunction(MainThread, Debug::getproto, "getproto");
    lua_setglobal(MainThread, OBFUSCATE("getproto"));
    lua_pushcfunction(MainThread, Debug::makeallprotosinactive, "makeallprotosinactive");
    lua_setglobal(MainThread, OBFUSCATE("makeallprotosinactive"));
    lua_pushcfunction(MainThread, Debug::makeallprotosinactive, "setallprotosinactive");
    lua_setglobal(MainThread, OBFUSCATE("setallprotosinactive"));
    lua_pushcfunction(MainThread, Debug::makeprotoinactive, "makeprotoinactive");
    lua_setglobal(MainThread, OBFUSCATE("makeprotoinactive"));
    lua_pushcfunction(MainThread, Debug::makeprotoinactive, "setprotoinactive");
    lua_setglobal(MainThread, OBFUSCATE("setprotoinactive"));
    lua_pushcfunction(MainThread, Debug::getinstructions, "getinstructions");
    lua_setglobal(MainThread, OBFUSCATE("getinstructions"));
    lua_pushcfunction(MainThread, Debug::disassemblefunction, "disassemblefunction");
    lua_setglobal(MainThread, OBFUSCATE("disassemblefunction"));
    lua_pushcfunction(MainThread, Debug::getfunctionbytecode, "getfunctionbytecode");
    lua_setglobal(MainThread, OBFUSCATE("getfunctionbytecode"));
    lua_pushcfunction(MainThread, Debug::getfunctionbytecode, "dumpfunctionbytecode");
    lua_setglobal(MainThread, OBFUSCATE("dumpfunctionbytecode"));
    // lua_pushcfunction(MainThread, Oth::hook, "hook");
    // lua_setglobal(MainThread, OBFUSCATE("hook"));
    // lua_pushcfunction(MainThread, Oth::unhook, "unhook");
    // lua_setglobal(MainThread, OBFUSCATE("unhook"));
    // lua_pushcfunction(MainThread, Oth::get_root_callback, "getrootcallback");
    // lua_setglobal(MainThread, OBFUSCATE("getrootcallback"));
    // lua_pushcfunction(MainThread, Oth::get_root_callback, "get_root_callback");
    // lua_setglobal(MainThread, OBFUSCATE("get_root_callback"));
    // lua_pushcfunction(MainThread, Oth::get_original_thread, "getoriginalthread");
    // lua_setglobal(MainThread, OBFUSCATE("getoriginalthread"));
    // lua_pushcfunction(MainThread, Oth::get_original_thread, "get_original_thread");
    // lua_setglobal(MainThread, OBFUSCATE("get_original_thread"));
    // lua_pushcfunction(MainThread, Oth::is_hook_thread, "is_hook_thread");
    // lua_setglobal(MainThread, OBFUSCATE("is_hook_thread"));
    // lua_pushcfunction(MainThread, Oth::is_hook_thread, "ishookthread");
    // lua_setglobal(MainThread, OBFUSCATE("ishookthread"));
    lua_pushcfunction(MainThread, [](lua_State *L)
                      { return 0; }, "rconsoleshow");
    lua_setglobal(MainThread, OBFUSCATE("rconsoleshow"));
    lua_pushcfunction(MainThread, [](lua_State *L)
                      { return 0; }, "rconsolename");
    lua_setglobal(MainThread, OBFUSCATE("rconsolename"));
    lua_pushcfunction(MainThread, [](lua_State *L)
                      { return 0; }, "rconsolehide");
    lua_setglobal(MainThread, OBFUSCATE("rconsolehide"));
    lua_pushcfunction(MainThread, RConsole::rconsoleprint, "rconsoleprint");
    lua_setglobal(MainThread, OBFUSCATE("rconsoleprint"));
    lua_pushcfunction(MainThread, RConsole::rconsoleprint, "consoleprint");
    lua_setglobal(MainThread, OBFUSCATE("consoleprint"));
    lua_pushcfunction(MainThread, RConsole::rconsolewarn, "rconsolewarn");
    lua_setglobal(MainThread, OBFUSCATE("rconsolewarn"));
    lua_pushcfunction(MainThread, RConsole::rconsolewarn, "consolewarn");
    lua_setglobal(MainThread, OBFUSCATE("consolewarn"));
    lua_pushcfunction(MainThread, RConsole::rconsoleinfo, "rconsoleinfo");
    lua_setglobal(MainThread, OBFUSCATE("rconsoleinfo"));
    lua_pushcfunction(MainThread, RConsole::rconsoleinfo, "consoleinfo");
    lua_setglobal(MainThread, OBFUSCATE("consoleinfo"));
    lua_pushcfunction(MainThread, RConsole::rconsoleerror, "rconsoleerror");
    lua_setglobal(MainThread, OBFUSCATE("rconsoleerror"));
    lua_pushcfunction(MainThread, RConsole::rconsoleerror, "rconsoleerr");
    lua_setglobal(MainThread, OBFUSCATE("rconsoleerr"));
    lua_pushcfunction(MainThread, RConsole::rconsoleerror, "consoleerror");
    lua_setglobal(MainThread, OBFUSCATE("consoleerror"));
    lua_pushcfunction(MainThread, RConsole::rconsoleerror, "consoleerr");
    lua_setglobal(MainThread, OBFUSCATE("consoleerr"));
    lua_pushcfunction(MainThread, RConsole::rconsoleclear, "rconsoleclear");
    lua_setglobal(MainThread, OBFUSCATE("rconsoleclear"));
    lua_pushcfunction(MainThread, RConsole::rconsoleclear, "consoleclear");
    lua_setglobal(MainThread, OBFUSCATE("consoleclear"));
    lua_pushcfunction(MainThread, RConsole::rconsoleclear, "rconsolereset");
    lua_setglobal(MainThread, OBFUSCATE("rconsolereset"));
    lua_pushcfunction(MainThread, RConsole::rconsoleclear, "rconsoledestroy");
    lua_setglobal(MainThread, OBFUSCATE("rconsoledestroy"));
    lua_pushcfunction(MainThread, RConsole::rconsoleinput, "rconsoleinput");
    lua_setglobal(MainThread, OBFUSCATE("rconsoleinput"));
    lua_pushcfunction(MainThread, RConsole::rconsoleinput, "consoleinput");
    lua_setglobal(MainThread, OBFUSCATE("consoleinput"));
    lua_pushcfunction(MainThread, RConsole::printconsole, "printconsole");
    lua_setglobal(MainThread, OBFUSCATE("printconsole"));
    lua_pushcfunction(MainThread, RConsole::printconsole, "rprintconsole");
    lua_setglobal(MainThread, OBFUSCATE("rprintconsole"));
    lua_pushcfunction(MainThread, Misc::sex, ("sex"));
    lua_setglobal(MainThread, OBFUSCATE("sex"));
    lua_pushcfunction(MainThread, Misc::setnamecallmethod, ("setnamecallmethod"));
    lua_setglobal(MainThread, OBFUSCATE("setnamecallmethod"));
    lua_pushcfunction(MainThread, Misc::setnamecallmethod, ("setnamecall"));
    lua_setglobal(MainThread, OBFUSCATE("setnamecall"));
    lua_pushcfunction(MainThread, Misc::setnamecallmethod, ("set_namecall"));
    lua_setglobal(MainThread, OBFUSCATE("set_namecall"));
    lua_pushcfunction(MainThread, Misc::setidentity, ("setidentity"));
    lua_setglobal(MainThread, OBFUSCATE("setidentity"));
    lua_pushcfunction(MainThread, Misc::setidentity, ("setthreadcontext"));
    lua_setglobal(MainThread, OBFUSCATE("setthreadcontext"));
    lua_pushcfunction(MainThread, Misc::setidentity, ("set_thread_context"));
    lua_setglobal(MainThread, OBFUSCATE("set_thread_context"));
    lua_pushcfunction(MainThread, Misc::setidentity, ("setthreadcapabilities"));
    lua_setglobal(MainThread, OBFUSCATE("setthreadcapabilities"));
    lua_pushcfunction(MainThread, Misc::setidentity, ("set_thread_capabilities"));
    lua_setglobal(MainThread, OBFUSCATE("set_thread_capabilities"));
    lua_pushcfunction(MainThread, Misc::setidentity, ("setthreadidentity"));
    lua_setglobal(MainThread, OBFUSCATE("setthreadidentity"));
    lua_pushcfunction(MainThread, Misc::setidentity, ("set_thread_identity"));
    lua_setglobal(MainThread, OBFUSCATE("set_thread_identity"));
    lua_pushcfunction(MainThread, Misc::getidentity, ("getidentity"));
    lua_setglobal(MainThread, OBFUSCATE("getidentity"));
    lua_pushcfunction(MainThread, Misc::getidentity, ("getthreadcontext"));
    lua_setglobal(MainThread, OBFUSCATE("getthreadcontext"));
    lua_pushcfunction(MainThread, Misc::getidentity, ("get_thread_context"));
    lua_setglobal(MainThread, OBFUSCATE("get_thread_context"));
    lua_pushcfunction(MainThread, Misc::getidentity, ("getthreadcapabilities"));
    lua_setglobal(MainThread, OBFUSCATE("getthreadcapabilities"));
    lua_pushcfunction(MainThread, Misc::getidentity, ("get_thread_capabilities"));
    lua_setglobal(MainThread, OBFUSCATE("get_thread_capabilities"));
    lua_pushcfunction(MainThread, Misc::getidentity, ("getthreadidentity"));
    lua_setglobal(MainThread, OBFUSCATE("getthreadidentity"));
    lua_pushcfunction(MainThread, Misc::spoofscripthwid, ("spoofscripthwid"));
    lua_setglobal(MainThread, OBFUSCATE("spoofscripthwid"));
    lua_pushcfunction(MainThread, Misc::messagebox, ("messagebox"));
    lua_setglobal(MainThread, OBFUSCATE("messagebox"));
    lua_pushcfunction(MainThread, Misc::overridemalicious, ("overridemalicious"));
    lua_setglobal(MainThread, OBFUSCATE("overridemalicious"));
    lua_pushcfunction(MainThread, Misc::lz4compress, "lz4compress");
    lua_setglobal(MainThread, OBFUSCATE("lz4compress"));
    lua_pushcfunction(MainThread, Misc::lz4decompress, "lz4decompress");
    lua_setglobal(MainThread, OBFUSCATE("lz4decompress"));
    lua_pushcfunction(MainThread, Misc::zstdcompress, "zstdcompress");
    lua_setglobal(MainThread, OBFUSCATE("zstdcompress"));
    lua_pushcfunction(MainThread, Misc::zstddecompress, "zstddecompress");
    lua_setglobal(MainThread, OBFUSCATE("zstddecompress"));
    lua_pushcfunction(MainThread, Misc::saveinstance, ("saveinstance"));
    lua_setglobal(MainThread, OBFUSCATE("saveinstance"));
    lua_pushcfunction(MainThread, Misc::savegame, ("saveplace"));
    lua_setglobal(MainThread, OBFUSCATE("saveplace"));
    lua_pushcfunction(MainThread, Misc::savegame, ("savegame"));
    lua_setglobal(MainThread, OBFUSCATE("savegame"));
    lua_pushcfunction(MainThread, Misc::run_on_thread, ("run_on_thread"));
    lua_setglobal(MainThread, OBFUSCATE("run_on_thread"));
    lua_pushcfunction(MainThread, Misc::run_on_thread, ("runonthread"));
    lua_setglobal(MainThread, OBFUSCATE("runonthread"));
    lua_pushcfunction(MainThread, Misc::getidentity, ("get_thread_identity"));
    lua_setglobal(MainThread, OBFUSCATE("get_thread_identity"));
    lua_pushcfunction(MainThread, Misc::setfpscap, ("setfpscap"));
    lua_setglobal(MainThread, OBFUSCATE("setfpscap"));
    lua_pushcfunction(MainThread, Misc::getfpscap, ("getfpscap"));
    lua_setglobal(MainThread, OBFUSCATE("getfpscap"));
    lua_pushcfunction(MainThread, Misc::gettenv, ("getthreadenv"));
    lua_setglobal(MainThread, OBFUSCATE("getthreadenv"));
    lua_pushcfunction(MainThread, Misc::gettenv, ("gettenv"));
    lua_setglobal(MainThread, OBFUSCATE("gettenv"));
    lua_pushcfunction(MainThread, Misc::gethwid, ("get_hwid"));
    lua_setglobal(MainThread, OBFUSCATE("get_hwid"));
    lua_pushcfunction(MainThread, Misc::gethwid, ("gethwid"));
    lua_setglobal(MainThread, OBFUSCATE("gethwid"));
    lua_pushcfunction(MainThread, WebSocket::connect, ("connect"));
    lua_setglobal(MainThread, OBFUSCATE("connect"));
    lua_pushcfunction(MainThread, Misc::request, ("request"));
    lua_setglobal(MainThread, OBFUSCATE("request"));
    lua_pushcfunction(MainThread, Misc::request, ("http_request"));
    lua_setglobal(MainThread, OBFUSCATE("http_request"));
    lua_pushcfunction(MainThread, Misc::clearteleportqueue, ("cleartpqueue"));
    lua_setglobal(MainThread, OBFUSCATE("cleartpqueue"));
    lua_pushcfunction(MainThread, Misc::clearteleportqueue, ("clear_teleport_queue"));
    lua_setglobal(MainThread, OBFUSCATE("clear_teleport_queue"));
    lua_pushcfunction(MainThread, Misc::clearteleportqueue, ("clearteleportqueue"));
    lua_setglobal(MainThread, OBFUSCATE("clearteleportqueue"));
    lua_pushcfunction(MainThread, Misc::clearteleportqueue, ("clear_queue_on_teleport"));
    lua_setglobal(MainThread, OBFUSCATE("clear_queue_on_teleport"));
    lua_pushcfunction(MainThread, Misc::clearteleportqueue, ("clearqueueonteleport"));
    lua_setglobal(MainThread, OBFUSCATE("clearqueueonteleport"));
    lua_pushcfunction(MainThread, Misc::getteleportqueue, ("getteleportqueue"));
    lua_setglobal(MainThread, OBFUSCATE("getteleportqueue"));
    lua_pushcfunction(MainThread, Misc::getcurrentthread, ("getcurrentthread"));
    lua_setglobal(MainThread, OBFUSCATE("getcurrentthread"));
    lua_pushcfunction(MainThread, Misc::queue_on_teleport, ("queueontp"));
    lua_setglobal(MainThread, OBFUSCATE("queueontp"));
    lua_pushcfunction(MainThread, Misc::queue_on_teleport, ("queue_on_teleport"));
    lua_setglobal(MainThread, OBFUSCATE("queue_on_teleport"));
    lua_pushcfunction(MainThread, Misc::queue_on_teleport, ("queueonteleport"));
    lua_setglobal(MainThread, OBFUSCATE("queueonteleport"));
    lua_pushcfunction(MainThread, Misc::getscriptfromthread, ("getscriptfromthread"));
    lua_setglobal(MainThread, OBFUSCATE("getscriptfromthread"));
    lua_pushcfunction(MainThread, Misc::getfflag, ("getfflag"));
    lua_setglobal(MainThread, OBFUSCATE("getfflag"));
    lua_pushcfunction(MainThread, Misc::setfflag, ("setfflag"));
    lua_setglobal(MainThread, OBFUSCATE("setfflag"));
    lua_pushcfunction(MainThread, Misc::HttpGet, ("HttpGet"));
    lua_setglobal(MainThread, OBFUSCATE("HttpGet"));
    lua_pushcfunction(MainThread, Misc::decompile, ("decompile"));
    lua_setglobal(MainThread, OBFUSCATE("decompile"));
    lua_pushcfunction(MainThread, Misc::decompilefunction, ("decompilefunction"));
    lua_setglobal(MainThread, OBFUSCATE("decompilefunction"));
    lua_pushcfunction(MainThread, Misc::GetObjects, ("GetObjects"));
    lua_setglobal(MainThread, OBFUSCATE("GetObjects"));
    lua_pushcfunction(MainThread, Misc::setclipboard, ("setrbxclipboard"));
    lua_setglobal(MainThread, OBFUSCATE("setrbxclipboard"));
    lua_pushcfunction(MainThread, Misc::setclipboard, ("toclipboard"));
    lua_setglobal(MainThread, OBFUSCATE("toclipboard"));
    lua_pushcfunction(MainThread, Misc::setclipboard, ("setclipboard"));
    lua_setglobal(MainThread, OBFUSCATE("setclipboard"));
    lua_pushcfunction(MainThread, Misc::getallthreads, ("getallthreads"));
    lua_setglobal(MainThread, OBFUSCATE("getallthreads"));
    lua_pushcfunction(MainThread, Misc::getallthreads, ("getthreads"));
    lua_setglobal(MainThread, OBFUSCATE("getthreads"));
    lua_pushcfunction(MainThread, Misc::identifyexecutor, ("identifyexecutor"));
    lua_setglobal(MainThread, OBFUSCATE("identifyexecutor"));
    lua_pushcfunction(MainThread, Misc::identifyexecutor, ("getexecutorname"));
    lua_setglobal(MainThread, OBFUSCATE("getexecutorname"));
    // lua_pushcfunction(MainThread, Misc::getrenderproperty, ("getrenderproperty"));
    // lua_setglobal(MainThread, OBFUSCATE("getrenderproperty"));
    // lua_pushcfunction(MainThread, Misc::setrenderproperty, ("setrenderproperty"));
    // lua_setglobal(MainThread, OBFUSCATE("setrenderproperty"));
    lua_pushcfunction(MainThread, Instances::setcallbackthread, ("setcallbackthread"));
    lua_setglobal(MainThread, OBFUSCATE("setcallbackthread"));
    lua_pushcfunction(MainThread, Instances::setcallbackfunction, ("setcallbackmember"));
    lua_setglobal(MainThread, OBFUSCATE("setcallbackmember"));
    lua_pushcfunction(MainThread, Instances::setcallbackfunction, ("setcallbackfunction"));
    lua_setglobal(MainThread, OBFUSCATE("setcallbackfunction"));
    lua_pushcfunction(MainThread, Instances::setcallbackfunction, ("setcallbackvalue"));
    lua_setglobal(MainThread, OBFUSCATE("setcallbackvalue"));
    lua_pushcfunction(MainThread, Instances::getcallbackfunction, ("getcallbackvalue"));
    lua_setglobal(MainThread, OBFUSCATE("getcallbackvalue"));
    lua_pushcfunction(MainThread, Instances::getcallbackfunction, ("getcallbackfunction"));
    lua_setglobal(MainThread, OBFUSCATE("getcallbackfunction"));
    lua_pushcfunction(MainThread, Instances::getcallbackfunction, ("getcallbackmember"));
    lua_setglobal(MainThread, OBFUSCATE("getcallbackmember"));
    lua_pushcfunction(MainThread, Instances::getcallbackthread, ("getcallbackthread"));
    lua_setglobal(MainThread, OBFUSCATE("getcallbackthread"));
    lua_pushcfunction(MainThread, Instances::firetouchinterest, ("firetouchtransmitter"));
    lua_setglobal(MainThread, OBFUSCATE("firetouchtransmitter"));
    lua_pushcfunction(MainThread, Instances::firetouchinterest, ("firetouchinterest"));
    lua_setglobal(MainThread, OBFUSCATE("firetouchinterest"));
    lua_pushcfunction(MainThread, Instances::isnetworkowner, ("isnetworkowner"));
    lua_setglobal(MainThread, OBFUSCATE("isnetworkowner"));
    lua_pushcfunction(MainThread, Instances::isnetworkowner, ("getnetworkowner"));
    lua_setglobal(MainThread, OBFUSCATE("getnetworkowner"));
    lua_pushcfunction(MainThread, Instances::getsimulationradius, ("getsimulationradius"));
    lua_setglobal(MainThread, OBFUSCATE("getsimulationradius"));
    lua_pushcfunction(MainThread, Instances::getsimulationradius, ("getsimradius"));
    lua_setglobal(MainThread, OBFUSCATE("getsimradius"));
    lua_pushcfunction(MainThread, Instances::gethiddenproperty, ("gethiddenproperty"));
    lua_setglobal(MainThread, OBFUSCATE("gethiddenproperty"));
    lua_pushcfunction(MainThread, Instances::ishiddenproperty, ("ishiddenproperty"));
    lua_setglobal(MainThread, OBFUSCATE("ishiddenproperty"));
    lua_pushcfunction(MainThread, Instances::sethiddenproperty, ("sethiddenproperty"));
    lua_setglobal(MainThread, OBFUSCATE("sethiddenproperty"));
    lua_pushcfunction(MainThread, Instances::fireproximityprompt, ("fireproximityprompt"));
    lua_setglobal(MainThread, OBFUSCATE("fireproximityprompt"));
    lua_pushcfunction(MainThread, Instances::getinstancelist, ("getinstancelist"));
    lua_setglobal(MainThread, OBFUSCATE("getinstancelist"));
    lua_pushcfunction(MainThread, Instances::getinstancelist, ("getinstancecache"));
    lua_setglobal(MainThread, OBFUSCATE("getinstancecache"));
    lua_pushcfunction(MainThread, Instances::getnilinstances, ("getnilinstances"));
    lua_setglobal(MainThread, OBFUSCATE("getnilinstances"));
    lua_pushcfunction(MainThread, Instances::getinstances, ("getinstances"));
    lua_setglobal(MainThread, OBFUSCATE("getinstances"));
    lua_pushcfunction(MainThread, Instances::fireclickdetector, ("fireclickdetector"));
    lua_setglobal(MainThread, OBFUSCATE("fireclickdetector"));
    lua_pushcfunction(MainThread, Instances::gethui, ("get_hidden_gui"));
    lua_setglobal(MainThread, OBFUSCATE("get_hidden_gui"));
    lua_pushcfunction(MainThread, Instances::gethui, ("gethui"));
    lua_setglobal(MainThread, OBFUSCATE("gethui"));
    lua_pushcfunction(MainThread, Instances::setscriptable, ("setscriptable"));
    lua_setglobal(MainThread, OBFUSCATE("setscriptable"));
    lua_pushcfunction(MainThread, Instances::isscriptable, ("isscriptable"));
    lua_setglobal(MainThread, OBFUSCATE("isscriptable"));
    lua_pushcfunction(MainThread, Instances::getcustomasset, ("getcustomasset"));
    lua_setglobal(MainThread, OBFUSCATE("getcustomasset"));
    lua_pushcfunction(MainThread, Input::isrbxactive, "isrbxactive");
    lua_setglobal(MainThread, OBFUSCATE("isrbxactive"));
    lua_pushcfunction(MainThread, Input::isrbxactive, "iswindowactive");
    lua_setglobal(MainThread, OBFUSCATE("iswindowactive"));
    lua_pushcfunction(MainThread, Input::isrbxactive, "isgameactive");
    lua_setglobal(MainThread, OBFUSCATE("isgameactive"));
    lua_pushcfunction(MainThread, Input::mouse1click, "mouse1click");
    lua_setglobal(MainThread, OBFUSCATE("mouse1click"));
    lua_pushcfunction(MainThread, Input::mouse1press, "mouse1press");
    lua_setglobal(MainThread, OBFUSCATE("mouse1press"));
    lua_pushcfunction(MainThread, Input::mouse1release, "mouse1release");
    lua_setglobal(MainThread, OBFUSCATE("mouse1release"));
    lua_pushcfunction(MainThread, Input::mouse2click, "mouse2click");
    lua_setglobal(MainThread, OBFUSCATE("mouse2click"));
    lua_pushcfunction(MainThread, Input::mouse2press, "mouse2press");
    lua_setglobal(MainThread, OBFUSCATE("mouse2press"));
    lua_pushcfunction(MainThread, Input::mouse2release, "mouse2release");
    lua_setglobal(MainThread, OBFUSCATE("mouse2release"));
    lua_pushcfunction(MainThread, Input::mousemoveabs, "mousemoveabs");
    lua_setglobal(MainThread, OBFUSCATE("mousemoveabs"));
    lua_pushcfunction(MainThread, Input::mousemoverel, "mousemoverel");
    lua_setglobal(MainThread, OBFUSCATE("mousemoverel"));
    lua_pushcfunction(MainThread, Input::mousescroll, "mousescroll");
    lua_setglobal(MainThread, OBFUSCATE("mousescroll"));
    lua_pushcfunction(MainThread, Input::keypress, "keypress");
    lua_setglobal(MainThread, OBFUSCATE("keypress"));
    lua_pushcfunction(MainThread, Input::keypressmac, "keypressmac");
    lua_setglobal(MainThread, OBFUSCATE("keypressmac"));
    lua_pushcfunction(MainThread, Input::keypressmac, "keypress_mac");
    lua_setglobal(MainThread, OBFUSCATE("keypress_mac"));
    lua_pushcfunction(MainThread, Input::keyrelease, "keyrelease");
    lua_setglobal(MainThread, OBFUSCATE("keyrelease"));
    lua_pushcfunction(MainThread, Input::keyreleasemac, "keyreleasemac");
    lua_setglobal(MainThread, OBFUSCATE("keyreleasemac"));
    lua_pushcfunction(MainThread, Input::keyreleasemac, "keyrelease_mac");
    lua_setglobal(MainThread, OBFUSCATE("keyrelease_mac"));
    lua_pushcfunction(MainThread, Input::keytap, "keytap");
    lua_setglobal(MainThread, OBFUSCATE("keytap"));
    lua_pushcfunction(MainThread, Input::keytapmac, "keytapmac");
    lua_setglobal(MainThread, OBFUSCATE("keytapmac"));
    lua_pushcfunction(MainThread, Input::keytapmac, "keytap_mac");
    lua_setglobal(MainThread, OBFUSCATE("keytap_mac"));
    lua_pushcfunction(MainThread, Input::keytap, "keyclick");
    lua_setglobal(MainThread, OBFUSCATE("keyclick"));
    lua_pushcfunction(MainThread, Input::keytapmac, "keyclickmac");
    lua_setglobal(MainThread, OBFUSCATE("keyclickmac"));
    lua_pushcfunction(MainThread, Input::keytapmac, "keyclick_mac");
    lua_setglobal(MainThread, OBFUSCATE("keyclick_mac"));
    // lua_pushcfunction(MainThread, Signals::hooksignal, ("hooksignal"));
    // lua_setglobal(MainThread, OBFUSCATE("hooksignal"));
    // lua_pushcfunction(MainThread, Signals::restoresignal, ("restoresignal"));
    // lua_setglobal(MainThread, OBFUSCATE("restoresignal"));
    lua_pushcfunction(MainThread, Signals::getconnections, ("getconnections"));
    lua_setglobal(MainThread, OBFUSCATE("getconnections"));
    lua_pushcfunction(MainThread, Signals::getsignalwhitelist, ("getsignalwhitelist"));
    lua_setglobal(MainThread, OBFUSCATE("getsignalwhitelist"));
    lua_pushcfunction(MainThread, Signals::getrendersteppedlist, ("getrendersteppedlist"));
    lua_setglobal(MainThread, OBFUSCATE("getrendersteppedlist"));
    lua_pushcfunction(MainThread, Signals::getconnections, ("getcons"));
    lua_setglobal(MainThread, OBFUSCATE("getcons"));
    lua_pushcfunction(MainThread, Signals::getconnections, ("getsignals"));
    lua_setglobal(MainThread, OBFUSCATE("getsignals"));
    lua_pushcfunction(MainThread, Signals::firesignal, ("firesignal"));
    lua_setglobal(MainThread, OBFUSCATE("firesignal"));
    lua_pushcfunction(MainThread, Signals::defersignal, ("defersignal"));
    lua_setglobal(MainThread, OBFUSCATE("defersignal"));
    lua_pushcfunction(MainThread, Signals::replicatesignal, ("replicatesignal"));
    lua_setglobal(MainThread, OBFUSCATE("replicatesignal"));
    lua_pushcfunction(MainThread, Signals::getsignalargumentsinfo, ("getsignalargsinfo"));
    lua_setglobal(MainThread, OBFUSCATE("getsignalargsinfo"));
    lua_pushcfunction(MainThread, Signals::getsignalargumentsinfo, ("getsignalargumentsinfo"));
    lua_setglobal(MainThread, OBFUSCATE("getsignalargumentsinfo"));
    lua_pushcfunction(MainThread, Signals::getsignalarguments, ("getsignalarguments"));
    lua_setglobal(MainThread, OBFUSCATE("getsignalarguments"));
    lua_pushcfunction(MainThread, Signals::getsignalarguments, ("getsignalargs"));
    lua_setglobal(MainThread, OBFUSCATE("getsignalargs"));
    lua_pushcfunction(MainThread, Signals::cansignalreplicate, ("cansignalreplicate"));
    lua_setglobal(MainThread, OBFUSCATE("cansignalreplicate"));
    lua_pushcfunction(MainThread, Metatable::isuntouched, ("isuntouched"));
    lua_setglobal(MainThread, OBFUSCATE("isuntouched"));
    lua_pushcfunction(MainThread, Metatable::setuntouched, ("setuntouched"));
    lua_setglobal(MainThread, OBFUSCATE("setuntouched"));
    lua_pushcfunction(MainThread, Metatable::getrawmetatable, ("getrawmetatable"));
    lua_setglobal(MainThread, OBFUSCATE("getrawmetatable"));
    lua_pushcfunction(MainThread, Metatable::setrawmetatable, ("setrawmetatable"));
    lua_setglobal(MainThread, OBFUSCATE("setrawmetatable"));
    lua_pushcfunction(MainThread, Metatable::setreadonly, ("setreadonly"));
    lua_setglobal(MainThread, OBFUSCATE("setreadonly"));
    lua_pushcfunction(MainThread, Metatable::isreadonly, ("isreadonly"));
    lua_setglobal(MainThread, OBFUSCATE("isreadonly"));
    lua_pushcfunction(MainThread, Metatable::makewritable, ("makewritable"));
    lua_setglobal(MainThread, OBFUSCATE("makewritable"));
    lua_pushcfunction(MainThread, Metatable::makewritable, ("make_writable"));
    lua_setglobal(MainThread, OBFUSCATE("make_writable"));
    lua_pushcfunction(MainThread, Metatable::makereadonly, ("makereadonly"));
    lua_setglobal(MainThread, OBFUSCATE("makereadonly"));
    lua_pushcfunction(MainThread, Metatable::makereadonly, ("make_readonly"));
    lua_setglobal(MainThread, OBFUSCATE("make_readonly"));
    // lua_pushcfunction(MainThread, Scripts::getsenv, ("getsenv"));
    // lua_setglobal(MainThread, OBFUSCATE("getsenv"));
    // lua_pushcfunction(MainThread, Scripts::getsenv, ("getmenv"));
    // lua_setglobal(MainThread, OBFUSCATE("getmenv"));
    // lua_pushcfunction(MainThread, Scripts::getsenv, ("getscriptsenv"));
    // lua_setglobal(MainThread, OBFUSCATE("getscriptsenv"));
    // lua_pushcfunction(MainThread, Scripts::getsenv, ("getscriptenv"));
    // lua_setglobal(MainThread, OBFUSCATE("getscriptenv"));
    // lua_pushcfunction(MainThread, Scripts::getsenv, ("getmodulesenv"));
    // lua_setglobal(MainThread, OBFUSCATE("getmodulesenv"));
    // lua_pushcfunction(MainThread, Scripts::getsenv, ("getmoduleenv"));
    // lua_setglobal(MainThread, OBFUSCATE("getmoduleenv"));
    lua_pushcfunction(MainThread, Scripts::getscriptbytecode, "getscriptbytecode");
    lua_setglobal(MainThread, OBFUSCATE("getscriptbytecode"));
    lua_pushcfunction(MainThread, Scripts::getscriptbytecode, "dumpstring");
    lua_setglobal(MainThread, OBFUSCATE("dumpstring"));
    lua_pushcfunction(MainThread, Scripts::getscriptclosure, "getscriptclosure");
    lua_setglobal(MainThread, OBFUSCATE("getscriptclosure"));
    lua_pushcfunction(MainThread, Scripts::getscriptclosure, "getscriptfunction");
    lua_setglobal(MainThread, OBFUSCATE("getscriptfunction"));
    lua_pushcfunction(MainThread, Scripts::getscripthash, "getscripthash");
    lua_setglobal(MainThread, OBFUSCATE("getscripthash"));
    lua_pushcfunction(MainThread, Scripts::getgenv, ("getgenv"));
    lua_setglobal(MainThread, OBFUSCATE("getgenv"));
    lua_pushcfunction(MainThread, Scripts::getregistry, ("getregistry"));
    lua_setglobal(MainThread, OBFUSCATE("getregistry"));
    lua_pushcfunction(MainThread, Scripts::gcstop, ("gcstop"));
    lua_setglobal(MainThread, OBFUSCATE("gcstop"));
    lua_pushcfunction(MainThread, Scripts::gcstart, ("gcstart"));
    lua_setglobal(MainThread, OBFUSCATE("gcstart"));
    lua_pushcfunction(MainThread, Scripts::getgc, ("getgc"));
    lua_setglobal(MainThread, OBFUSCATE("getgc"));
    lua_pushcfunction(MainThread, Scripts::getgc, ("getgarbagecollector"));
    lua_setglobal(MainThread, OBFUSCATE("getgarbagecollector"));
    lua_pushcfunction(MainThread, Scripts::getregistry, ("getreg"));
    lua_setglobal(MainThread, OBFUSCATE("getreg"));
    lua_pushcfunction(MainThread, Scripts::getgenv, ("getgenv_access"));
    lua_setglobal(MainThread, OBFUSCATE("getgenv_access"));
    lua_pushcfunction(MainThread, Scripts::getrenv, ("getrenv"));
    lua_setglobal(MainThread, OBFUSCATE("getrenv"));
    lua_pushcfunction(MainThread, Scripts::getrenv, ("getrobloxenv"));
    lua_setglobal(MainThread, OBFUSCATE("getrobloxenv"));
    lua_pushcfunction(MainThread, Scripts::getloadedmodules, ("getloadedmodules"));
    lua_setglobal(MainThread, OBFUSCATE("getloadedmodules"));
    lua_pushcfunction(MainThread, Scripts::getmodules, ("getmodules"));
    lua_setglobal(MainThread, OBFUSCATE("getmodules"));
    lua_pushcfunction(MainThread, Scripts::getscripts, ("getscripts"));
    lua_setglobal(MainThread, OBFUSCATE("getscripts"));
    lua_pushcfunction(MainThread, Scripts::getnamecallmethod, ("getnamecallmethod"));
    lua_setglobal(MainThread, OBFUSCATE("getnamecallmethod"));
    lua_pushcfunction(MainThread, Scripts::getnamecallmethod, ("get_namecall_method"));
    lua_setglobal(MainThread, OBFUSCATE("get_namecall_method"));
    lua_pushcfunction(MainThread, Scripts::getnamecallmethod, ("get_namecall"));
    lua_setglobal(MainThread, OBFUSCATE("get_namecall"));
    lua_pushcfunction(MainThread, Scripts::getnamecallmethod, ("getnamecall"));
    lua_setglobal(MainThread, OBFUSCATE("getnamecall"));
    lua_pushcfunction(MainThread, FileSystem::readfile, ("readfile"));
    lua_setglobal(MainThread, OBFUSCATE("readfile"));
    lua_pushcfunction(MainThread, FileSystem::writefile, ("writefile"));
    lua_setglobal(MainThread, OBFUSCATE("writefile"));
    lua_pushcfunction(MainThread, FileSystem::listfiles, ("listfiles"));
    lua_setglobal(MainThread, OBFUSCATE("listfiles"));
    lua_pushcfunction(MainThread, FileSystem::appendfile, ("appendfile"));
    lua_setglobal(MainThread, OBFUSCATE("appendfile"));
    lua_pushcfunction(MainThread, FileSystem::makefolder, ("makefolder"));
    lua_setglobal(MainThread, OBFUSCATE("makefolder"));
    lua_pushcfunction(MainThread, FileSystem::isfolder, ("isfolder"));
    lua_setglobal(MainThread, OBFUSCATE("isfolder"));
    lua_pushcfunction(MainThread, FileSystem::isfile, ("isfile"));
    lua_setglobal(MainThread, OBFUSCATE("isfile"));
    lua_pushcfunction(MainThread, FileSystem::delfile, ("delfile"));
    lua_setglobal(MainThread, OBFUSCATE("delfile"));
    lua_pushcfunction(MainThread, FileSystem::delfolder, ("delfolder"));
    lua_setglobal(MainThread, OBFUSCATE("delfolder"));
    lua_pushcfunction(MainThread, FileSystem::loadfile, ("loadfile"));
    lua_setglobal(MainThread, OBFUSCATE("loadfile"));
    lua_pushcfunction(MainThread, FileSystem::dofile, ("dofile"));
    lua_setglobal(MainThread, OBFUSCATE("dofile"));
    lua_pushcfunction(MainThread, FileSystem::dofile, ("runfile"));
    lua_setglobal(MainThread, OBFUSCATE("runfile"));
    lua_pushcfunction(MainThread, Drawing::cleardrawcache, "cleardrawcache");
    lua_setglobal(MainThread, OBFUSCATE("cleardrawcache"));
    lua_pushcfunction(MainThread, Drawing::getrenderproperty, "getrenderproperty");
    lua_setglobal(MainThread, OBFUSCATE("getrenderproperty"));
    lua_pushcfunction(MainThread, Drawing::setrenderproperty, "setrenderproperty");
    lua_setglobal(MainThread, OBFUSCATE("setrenderproperty"));
    lua_pushcfunction(MainThread, Drawing::isrenderobj, "isrenderobj");
    lua_setglobal(MainThread, OBFUSCATE("isrenderobj"));

    const luaL_Reg CacheLib[] = {
        {("invalidate"), Cache::invalidate},
        {("iscached"), Cache::iscached},
        {("cached"), Cache::iscached},
        {("cloneref"), Cache::cloneref},
        {("compareinstances"), Cache::compareinstances},
        {("replace"), Cache::replace},
        {NULL, NULL},
    };

    const luaL_Reg DebugLib[] = {
        {("getrawmetatable"), Metatable::getrawmetatable},
        {("getmetatable"), Metatable::getrawmetatable},
        {("setrawmetatable"), Metatable::setrawmetatable},
        {("setmetatable"), Metatable::setrawmetatable},
        {("getregistry"), Scripts::getregistry},
        {("getreg"), Scripts::getregistry},
        {("getcallstack"), Debug::getcallstack},
        {("getstack"), Debug::getstack},
        {("setstack"), Debug::setstack},
        {("setcallstack"), Debug::setstack},
        {("isvalidlevel"), Debug::isvalidlevel},
        {("validlevel"), Debug::isvalidlevel},
        {("getinfo"), Debug::getinfo},
        {("getfuncinfo"), Debug::getinfo},
        {("getfunctioninfo"), Debug::getinfo},
        {("getproto"), Debug::getproto},
        {("getprotos"), Debug::getprotos},
        {("getconst"), Debug::getconstant},
        {("getconstant"), Debug::getconstant},
        {("getconsts"), Debug::getconstants},
        {("getconstants"), Debug::getconstants},
        {("setconst"), Debug::setconstant},
        {("setconsts"), Debug::setconstant},
        {("setconstant"), Debug::setconstant},
        {("setupval"), Debug::setupvalueC},
        {("setupvals"), Debug::setupvalueC},
        {("setupvalue"), Debug::setupvalueC},
        {("getupval"), Debug::getupvalue},
        {("getupvalue"), Debug::getupvalue},
        {("getupvals"), Debug::getupvalues},
        {("getupvalues"), Debug::getupvalues},
        {("disassemblefunction"), Debug::disassemblefunction},
        {("getfunctionbytecode"), Debug::getfunctionbytecode},
        {("dumpfunctionbytecode"), Debug::getfunctionbytecode},
        {NULL, NULL}};

    const luaL_Reg HttpLib[] = {
        {("request"), Misc::request},
        {("HttpGet"), Misc::HttpGet},
        {NULL, NULL}};

    const luaL_Reg Base64Lib[] = {
        {("encode"), Crypt::base64encode},
        {("decode"), Crypt::base64decode},
        {NULL, NULL}};

    const luaL_Reg WSLib[] = {
        {("connect"), WebSocket::connect},
        {("Connect"), WebSocket::connect},
        {NULL, NULL}};

    const luaL_Reg FsLib[] = {
        {("dofile"), FileSystem::dofile},
        {("loadfile"), FileSystem::loadfile},
        {("delfolder"), FileSystem::delfolder},
        {("delfile"), FileSystem::delfile},
        {("isfile"), FileSystem::isfile},
        {("isfolder"), FileSystem::isfolder},
        {("makefolder"), FileSystem::makefolder},
        {("appendfile"), FileSystem::appendfile},
        {("listfiles"), FileSystem::listfiles},
        {("writefile"), FileSystem::writefile},
        {("readfile"), FileSystem::readfile},
        {NULL, NULL}};

    const luaL_Reg CryptLib[] = {
        {("lz4compress"), Misc::lz4compress},
        {("lz4decompress"), Misc::lz4decompress},
        {("zstdcompress"), Misc::zstdcompress},
        {("zstddecompress"), Misc::zstddecompress},
        {("random"), Crypt::random},
        {("hmac"), Crypt::hmac},
        {("hash"), Crypt::hash},
        {("encrypt"), Crypt::encrypt},
        {("decrypt"), Crypt::decrypt},
        {("generatebytes"), Crypt::generatebytes},
        {("generatekey"), Crypt::generatekey},
        {("base64encode"), Crypt::base64encode},
        {("base64decode"), Crypt::base64decode},
        {("base64_decode"), Crypt::base64decode},
        {("base64_encode"), Crypt::base64encode},
        {nullptr, nullptr}};

    luaL_register(MainThread, OBFUSCATE("ws"), WSLib);
    luaL_register(MainThread, OBFUSCATE("WebSocket"), WSLib);
    luaL_register(MainThread, OBFUSCATE("Websocket"), WSLib);
    luaL_register(MainThread, OBFUSCATE("websocket"), WSLib);
    luaL_register(MainThread, OBFUSCATE("cache"), CacheLib);
    luaL_register(MainThread, OBFUSCATE("crypt"), CryptLib);
    luaL_register(MainThread, OBFUSCATE("filesystem"), FsLib);
    luaL_register(MainThread, OBFUSCATE("fs"), FsLib);
    luaL_register(MainThread, OBFUSCATE("http"), HttpLib);
    luaL_register(MainThread, OBFUSCATE("base64"), Base64Lib);
    OverrideLib(MainThread, OBFUSCATE("debug"), DebugLib);

    lua_newtable(MainThread);
    lua_pushcfunction(MainThread, Crypt::base64encode, "encode");
    lua_setfield(MainThread, -2, OBFUSCATE("encode"));
    lua_pushcfunction(MainThread, Crypt::base64decode, "decode");
    lua_setfield(MainThread, -2, OBFUSCATE("decode"));

    lua_newtable(MainThread);
    lua_pushinteger(MainThread, (int)Drawing::FontType::UI);
    lua_setfield(MainThread, -2, OBFUSCATE("UI"));
    lua_pushinteger(MainThread, (int)Drawing::FontType::System);
    lua_setfield(MainThread, -2, OBFUSCATE("System"));
    lua_pushinteger(MainThread, (int)Drawing::FontType::Plex);
    lua_setfield(MainThread, -2, OBFUSCATE("Plex"));
    lua_pushinteger(MainThread, (int)Drawing::FontType::Monospace);
    lua_setfield(MainThread, -2, OBFUSCATE("Monospace"));
    lua_setfield(MainThread, -2, OBFUSCATE("Fonts"));
    lua_pushcfunction(MainThread, Drawing::New, nullptr);
    lua_setfield(MainThread, -2, OBFUSCATE("new"));
    lua_setglobal(MainThread, OBFUSCATE("Drawing"));

    int Type = lua_getglobal(MainThread, OBFUSCATE("crypt"));
    if (Type == LUA_TNIL)
    {
        lua_pop(MainThread, 2);
    }
    else
    {
        lua_pushvalue(MainThread, -2);
        lua_setfield(MainThread, -2, OBFUSCATE("base64"));
        lua_pop(MainThread, 1);
    }

    lua_newtable(MainThread);
    lua_setglobal(MainThread, OBFUSCATE("shared"));

    lua_newtable(MainThread);
    lua_setglobal(MainThread, OBFUSCATE("_G"));
}

__attribute__((constructor)) static void Initialize()
{
    WATERMARK("Opiumware Mac", "g", "is the rewrite real?", "@therealbitdancer", "nemi save us", "YVL trim ✌🏼", "ken carson", "the xperiment", "yeat", "adl x2", "playboi carti", "babyboi", "double o 5 shit", "einthismf", "wake up f1lthy", "outtatown", "legion", "starboy", "skai", "misogi", "bnyx", "rok", "gyro", "draco fm", "pink noise", "working on dying");

    char Pathbuf[PROC_PIDPATHINFO_MAXSIZE];
    pid_t pid = CALL(&getpid);

    if (CALL(&proc_pidpath, pid, Pathbuf, sizeof(Pathbuf)) > 0)
    {
        if (inline_strstr(Pathbuf, OBF("RobloxPlayer")) == NULL)
        {
            return;
        }
    }

    std::thread([]
                {
                    std::lock_guard<std::mutex> lock(InitMutex);
                    CALL(&srand, (unsigned)CALL(&time, 0));
                    CALL(&sem_unlink, OBF("/RobloxPlayerUniq"));
                    #ifdef ARM64V
                    CALL(&printf, OBF("arm64\n"));
                    #else
                    CALL(&printf, OBF("x86\n"));
                    #endif
                    Hooks::InitializeHooks();
                    std::thread(Socket::InitializeConnection).detach();

                    const char *Home = CALL(&getenv, OBF("HOME"));
                    if (!Home)
                        return;

                    std::string ReadBuffer;

                    CURL *Curl = CALL(&curl_easy_init);
                    if (!Curl)
                        return;
#ifdef ARM64V
#else
                    CALL(&curl_easy_setopt, Curl, CURLOPT_URL, OBF("https://raw.githubusercontent.com/norbyv1/OpiumwareInstall/refs/heads/main/version.json"));
                    CALL(&curl_easy_setopt, Curl, CURLOPT_TIMEOUT, 10L);
                    CALL(&curl_easy_setopt, Curl, CURLOPT_FOLLOWLOCATION, 1L);
                    CALL(&curl_easy_setopt, Curl, CURLOPT_WRITEFUNCTION, +[](void *Contents, size_t Size, size_t Nmemb, void *Userp) -> size_t
                         {
                            ((std::string*)Userp)->append((char*)Contents, Size * Nmemb);
                            return Size * Nmemb; });
                    CALL(&curl_easy_setopt, Curl, CURLOPT_WRITEDATA, &ReadBuffer);

                    CURLcode Res = CALL(&curl_easy_perform, Curl);
                    CALL(&curl_easy_cleanup, Curl);

                    if (Res != CURLE_OK)
                        return;

                    nlohmann::json RemoteJson;
                    try
                    {
                        RemoteJson = nlohmann::json::parse(ReadBuffer);
                    }
                    catch (...)
                    {
                        return;
                    }

                    if (!RemoteJson.is_object())
                        return;

                    std::string RemoteVersion = "";
                    std::string ChangeLog = "";
                    bool Required = false;

                    if (RemoteJson.contains(OBF("CurrentVersion")) && RemoteJson[OBF("CurrentVersion")].is_string())
                        RemoteVersion = RemoteJson[OBF("CurrentVersion")].get<std::string>();

                    if (RemoteJson.contains(OBF("Changelog")) && RemoteJson[OBF("Changelog")].is_string())
                        ChangeLog = RemoteJson[OBF("Changelog")].get<std::string>();

                    if (RemoteJson.contains(OBF("RequiredUpd")) && RemoteJson[OBF("RequiredUpd")].is_boolean())
                        Required = RemoteJson[OBF("RequiredUpd")].get<bool>();

                    if (Required)
                    {
                        CFStringRef msg = CALL(&CFStringCreateWithCString, nullptr, ChangeLog.c_str(), kCFStringEncodingUTF8);
                        std::string TitleStr = std::string(OBF("Error"));
                        CFStringRef title = CALL(&CFStringCreateWithCString, nullptr, TitleStr.c_str(), kCFStringEncodingUTF8);

                        CFOptionFlags response;
                        CALL(&CFUserNotificationDisplayAlert, 0, kCFUserNotificationStopAlertLevel, nullptr, nullptr, nullptr, title, msg, CFSTR("OK"), nullptr, nullptr, &response);

                        if (msg)
                            CALL(&CFRelease, msg);
                        if (title)
                            CALL(&CFRelease, title);
                        CALL(&exit, -9);
                        return;
                    }

                    std::string UpdatePath = std::string(Home) + OBF("/Opiumware/modules/update.json");
                    std::string UpdateDir = std::string(Home) + OBF("/Opiumware/modules");

                    try
                    {
                        if (!std::filesystem::exists(UpdateDir))
                            std::filesystem::create_directories(UpdateDir);
                    }
                    catch (...)
                    {
                    }

                    nlohmann::json LocalJson;
                    std::string LocalVersion = "";

                    bool FileExists = std::filesystem::exists(UpdatePath);

                    if (FileExists)
                    {
                        std::ifstream LocalFile(UpdatePath);
                        if (LocalFile.is_open())
                        {
                            try
                            {
                                LocalFile >> LocalJson;
                            }
                            catch (...)
                            {
                            }
                            LocalFile.close();

                            if (LocalJson.is_object() &&
                                LocalJson.contains(OBF("CurrentVersion")) &&
                                LocalJson[OBF("CurrentVersion")].is_string())
                            {
                                LocalVersion = LocalJson[OBF("CurrentVersion")].get<std::string>();
                            }
                        }
                    }
                    else
                    {
                        std::ofstream OutFile(UpdatePath);
                        if (OutFile.is_open())
                        {
                            OutFile << RemoteJson.dump(4);
                            OutFile.close();

                            LocalVersion = RemoteVersion;
                        }
                    }

                    if (!RemoteVersion.empty() && RemoteVersion != LocalVersion)
                    {
                        CFStringRef msg = CALL(&CFStringCreateWithCString, nullptr, ChangeLog.c_str(), kCFStringEncodingUTF8);
                        std::string TitleStr = std::string(OBF("Update Found (")) + RemoteVersion + OBF(")");
                        CFStringRef title = CALL(&CFStringCreateWithCString, nullptr, TitleStr.c_str(), kCFStringEncodingUTF8);

                        CFOptionFlags response;

                        CALL(&CFUserNotificationDisplayAlert, 0, kCFUserNotificationStopAlertLevel, nullptr, nullptr, nullptr, title, msg, Required ? CFSTR("OK") : CFSTR("Install"), Required ? nullptr : CFSTR("Skip"), nullptr, &response);

                        if (response == kCFUserNotificationDefaultResponse)
                        {
                            CALL(&system, OBF("osascript -e 'tell application \"Terminal\" to do script \"curl -fsSL https://raw.githubusercontent.com/norbyv1/OpiumwareInstall/main/inst | /bin/bash\"'"));

                            std::ofstream OutFile(UpdatePath);
                            if (OutFile.is_open())
                            {
                                OutFile << RemoteJson.dump(4);
                                OutFile.close();
                            }
                        }

                        if (msg)
                            CALL(&CFRelease, msg);
                        if (title)
                            CALL(&CFRelease, title);
                    }
                    else if (LocalVersion.empty() && !RemoteVersion.empty())
                    {
                        std::ofstream OutFile(UpdatePath);
                        if (OutFile.is_open())
                        {
                            OutFile << RemoteJson.dump(4);
                            OutFile.close();
                        }
                    }
#endif
                })
        .detach();

    return;
}
