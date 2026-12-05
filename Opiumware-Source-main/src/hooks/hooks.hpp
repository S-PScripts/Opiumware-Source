#pragma once
#include <set>
#include <map>
#include <list>
#include <mutex>
#include <string>
#include <random>
#include <cfloat>
#include <cstdlib>
#include <algorithm>
#include <filesystem>
#include <mach/mach.h>
#include <mach/vm_map.h>
#include <unordered_map>
#include <objc/objc.h>
#include <objc/runtime.h>
#include <objc/message.h>
#include "dependencies/imgui/imgui.h"
#include "dependencies/imgui/imgui_internal.h"
#include "dependencies/imgui/backends/imgui_impl_osx.h"
#include "dependencies/imgui/backends/imgui_impl_metal.h"
#include "../environment/actor/actor.hpp"
#include "../environment/cache/cache.hpp"
#include "../environment/closure/closure.hpp"
#include "../environment/crypt/crypt.hpp"
#include "../environment/drawing/drawing.hpp"
#include "../environment/oth/oth.hpp"
#include "../environment/debug/debug.hpp"
#include "../environment/input/input.hpp"
#include "../environment/rconsole/rconsole.hpp"
#include "../environment/instances/instances.hpp"
#include "../environment/raknet/raknet.hpp"
#include "../environment/scripts/scripts.hpp"
#include "../environment/metatable/metatable.hpp"
#include "../environment/signals/signals.hpp"
#include "../environment/filesystem/filesystem.hpp"
#include "../environment/misc/misc.hpp"
#include "../environment/websocket/websocket.hpp"
#include "../init/init.hpp"
#include "../execution/execution.hpp"
#include "dependencies/tinyhook/include/tinyhook.h"

#ifdef __cplusplus
extern "C"
{
#endif

    void HookMTKView();

#ifdef __cplusplus
}
#endif

uintptr_t (*OldWaitingHybridScriptsJobHook)(uintptr_t, uintptr_t *);
int (*OldBytecodeCheck)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t);
uintptr_t (*OldAssignLuaCallback)(uintptr_t, uintptr_t, lua_State *, uintptr_t);
uintptr_t (*OldTeleporterHook)(uintptr_t, uintptr_t, uintptr_t);
uintptr_t (*OldTeleportSuccess)();
uintptr_t (*OldUpdateFunction)(uintptr_t, Structures::WeakObjectRef *);

int (*OldHookedRakPeerSends)(
    uintptr_t rakPeer,
    uintptr_t bitStream,
    Structures::PacketPriority priority,
    Structures::PacketReliability reliability,
    char orderingChannel,
    uintptr_t systemAddress,
    bool broadcast,
    unsigned int forceReceiptNumber, uintptr_t trace);

int (*OldHookedRakPeerSend)(
    uintptr_t rakPeer,
    uintptr_t bitStream,
    Structures::PacketPriority priority,
    Structures::PacketReliability reliability,
    char orderingChannel,
    uintptr_t systemAddress,
    bool broadcast,
    unsigned int forceReceiptNumber, uintptr_t trace);
int (*OldRaknetSend)(void *Peer, void *Stream, int Length, Structures::PacketPriority Priority, Structures::PacketReliability Reliability, char OrderingChannel, Structures::SystemAddress SystemIdentifier, bool Broadcast, uint32_t ForceReceiptNumber, void *Trace);
int (*OldRaknetSendSharedPtr)(void *Peer, uintptr_t *Stream, Structures::PacketPriority Priority, Structures::PacketReliability Reliability, char OrderingChannel, Structures::SystemAddress SystemIdentifier, bool Broadcast, uint32_t ForceReceiptNumber, void *Trace);
int (*OldRaknetSendShared)(void *Peer, uintptr_t *Stream, Structures::PacketPriority Priority, Structures::PacketReliability Reliability, char OrderingChannel, Structures::SystemAddress SystemIdentifier, bool Broadcast, uint32_t ForceReceiptNumber, void *Trace);

void (*OldTimestampCheck)();
int (*OldDTCFlag)();
void (*OldBlank)();
lua_CFunction OldIndexHook;
lua_CFunction OldNamecallFuncHook;
// int (*OldHackFlagCheck)(uintptr_t, uintptr_t);

int DTCFlag()
{
    int Flags = OldDTCFlag();
    if (Flags != 7)
    {
        CALL(&printf, OBF("0x1: %i\n"), Flags);
        volatile int *P = nullptr;
        *P = 0;
        return 7;
    }

    return Flags;
}

int BytecodeCheck()
{
    return 0;
}

void TimestampCheck()
{
    return;
}

uintptr_t TeleportSuccess()
{
    {
        std::lock_guard<std::mutex> lock(LuaMutex);
        Drawing::NotifyGameState(false);
        WebSocket::CloseAll();
        Yielding::ClearYieldMap();
        CallbackMap.clear();
        OpiumwareThreads.clear();
        MainThread.store(nullptr);
        DataModel.store(0);
        ScriptContext.store(0);
        Teleported.store(true);
    }

    return OldTeleportSuccess();
}

// worst method of all time lowk fix this norby
// bro js wait 
uintptr_t AssignLuaCallback(uintptr_t Property, uintptr_t Instance, lua_State *L, uintptr_t SecurityContext)
{
    unsigned int AsyncCallback = *(unsigned int *)(Property + 0x70); // async ud
    if (AsyncCallback && lua_isfunction(L, 3))
    {
        Structures::WeakObjectRef Callback{};
        Structures::ObjectRef out{};
        std::__shared_weak_count *result;
        
        #ifdef ARM64V
            auto lua_tofunction = reinterpret_cast<Structures::WeakObjectRef *(*)(Structures::WeakObjectRef *Result, lua_State *L, int Index, int Unk)>(Offsets::ToFunction_);
            lua_tofunction(&Callback, L, 3, 8);
            asm volatile (
                "mov x0, %1\n\t"
                "mov x8, %2\n\t"
                "blr %3\n\t"
                "mov %0, x0\n\t"
                : "=r"(result)
                : "r"(&Callback), "r"(&out), "r"(Offsets::GetObject_)
                : "x0", "x8", "memory"
            );
        #else
            auto lua_tofunction = reinterpret_cast<Structures::WeakObjectRef *(*)(Structures::WeakObjectRef *result, lua_State *L, int index)>(Offsets::ToFunction_);
            lua_tofunction(&Callback, L, 3);
            result = Offsets::GetObject(&out, &Callback);
        #endif
        if (result && out.LiveThreadRef)
        {
            Structures::LiveThreadRef *LiveThread = out.LiveThreadRef;
            const char *Name = lua_tostring(L, 2);
            if (LiveThread && Name)
                CallbackMap[Instance][Name] = {LiveThread->FunctionRef, LiveThread->ThreadRef};
        }
    }
    return OldAssignLuaCallback(Property, Instance, L, SecurityContext);
}

uintptr_t UpdateFunction(uintptr_t arg1, Structures::WeakObjectRef *arg2)
{
    Structures::ObjectRef out{};
    std::__shared_weak_count *result;
    #ifdef ARM64V
        asm volatile (
            "mov x0, %1\n\t"   
            "mov x8, %2\n\t"
            "blr %3\n\t"
            "mov %0, x0\n\t"
            : "=r"(result)
            : "r"(arg2), "r"(&out), "r"(Offsets::GetObject_)
            : "x0", "x8", "memory"
        );
    #else
        result = Offsets::GetObject(&out, arg2);
    #endif
    if (result && out.LiveThreadRef)
	{
        lua_State *L = out.LiveThreadRef->Thread;
        lua_pushvalue(L, 2);
        lua_getglobal(L, OBF("Enum"));
        lua_getfield(L, -1, OBF("AppUpdateStatus"));
        lua_getfield(L, -1, OBF("NotAvailable"));
        lua_remove(L, -2);
        lua_remove(L, -2);
        lua_pcall(L, 1, 0, 0);
    }
    return 0;
}

int IndexHook(lua_State *L)
{
    if (!OldIndexHook)
        return 0;

    if (lua_isstring(L, 2))
    {
        if (!OurThreadCaller(L))
            return OldIndexHook(L);
        const char *Key = lua_tostring(L, 2);
        if (!Key)
            return OldIndexHook(L);

        if (!inline_strcmp(Key, OBF("HttpGet")) || !inline_strcmp(Key, OBF("HttpGetAsync")))
        {
            lua_pushcclosure(L, Misc::HttpGet, nullptr, 0);
            return 1;
        }

        if (!inline_strcmp(Key, OBF("GetObjects")))
        {
            lua_pushcclosure(L, Misc::GetObjects, nullptr, 0);
            return 1;
        }

        lua_getglobal(L, OBF("game"));
        bool IsGameObj = lua_rawequal(L, -1, 1);
        if (IsGameObj && inline_strcmp(Key, OBF("Load")) == 0)
            luaL_error(L, "%s", OBF("malicious function"));

        lua_pop(L, 1);

        if (!OverrideMalicious && std::find(MaliciousFunctions.begin(), MaliciousFunctions.end(), std::string(Key)) != MaliciousFunctions.end())
            luaL_error(L, OBF("malicious function invoked: %s"), Key);

        if (IsGameObj && std::find(RobloxServices.begin(), RobloxServices.end(), std::string(Key)) != RobloxServices.end())
        {
            lua_getglobal(L, OBF("game"));
            lua_getfield(L, -1, OBF("GetService"));
            lua_pushvalue(L, -2);
            lua_pushstring(L, Key);
            lua_pcall(L, 2, 1, 0);

            if (!lua_isuserdata(L, -1))
                return 0;

            return 1;
        }
    }

    return OldIndexHook(L);
}

int NamecallContinuationHook(lua_State *L, int status);

int NamecallHook(lua_State *L)
{
    if (!OldNamecallFuncHook)
        return 0;

    if (L->namecall)
    {
        if (!OurThreadCaller(L))
            return OldNamecallFuncHook(L);
        const char *Key = L->namecall->data;
        if (L->namecall->data[0] == '\0')
            return OldNamecallFuncHook(L);

        lua_getglobal(L, OBF("game"));
        if (lua_rawequal(L, -1, 1) && inline_strcmp(Key, OBF("Load")) == 0)
            luaL_error(L, "%s", OBF("malicious function"));
        lua_pop(L, 1);

        if (!OverrideMalicious && std::find(MaliciousFunctions.begin(), MaliciousFunctions.end(), std::string(Key)) != MaliciousFunctions.end())
            luaL_error(L, OBF("malicious function invoked: %s"), Key);

        if (!inline_strcmp(Key, OBF("HttpGet")) || !inline_strcmp(Key, OBF("HttpGetAsync")))
        {
            return Misc::HttpGet(L);
        }

        if (!inline_strcmp(Key, OBF("GetObjects")) || !inline_strcmp(Key, OBF("GetObjectsAsync")))
        {
            return Misc::GetObjects(L);
        }
    }

    return OldNamecallFuncHook(L);
}

int SchedulerHook(lua_State *L)
{
    const uintptr_t CurrentDataModel = DataModel.load();
    const uintptr_t Workspace = CurrentDataModel ? *(uintptr_t *)(CurrentDataModel + Offsets::Workspace) : 0;
    Drawing::NotifyGameState(Workspace != 0);
    if (Workspace == 0)
        return 0;

    std::string Script;
    {
        std::lock_guard<std::mutex> lock(SocketMutex);

        if (!ScriptQueue.empty())
        {
            Script = std::move(ScriptQueue.front());
            ScriptQueue.pop_front();
        }
    }

    if (!Script.empty())
    {
        Execution::Execute(L, Script);
    }

    if (!Yielding::YieldMap.empty())
    {
        std::function<void()> Func;
        if (Yielding::YieldMap.try_dequeue(Func))
        {
            try
            {
                Func();
            }
            catch (const std::exception &Ex)
            {
                Offsets::Print(2, OBF("Exception during yielding: %s"), Ex.what());
            }
        }
    }
    return 0;
}

// clang-format off
uintptr_t WaitingHybridScriptsJobHook(uintptr_t arg1, uintptr_t *arg2)
{
    const uintptr_t CurrentScriptContext = *arg2;
    ScriptContext.store(CurrentScriptContext);
    uintptr_t Old = OldWaitingHybridScriptsJobHook(arg1, arg2);
    const uintptr_t CurrentDataModel = *(uintptr_t *)(CurrentScriptContext + Offsets::Parent);
    DataModel.store(CurrentDataModel);
    if (!CurrentDataModel)
        return Old;
    int PlaceId = *(int *)(CurrentDataModel + Offsets::PlaceId);
    uintptr_t Workspace = *(uintptr_t *)(CurrentDataModel + Offsets::Workspace);
    if (!PlaceId && Workspace == 0) // Fuckass join after search player gives placeid 0 for some bs reason
        return Old;
    const char *Name = *(const char **)(CurrentDataModel + Offsets::Name);
    #ifdef ARM64V
    if (inline_strcmp(Name, OBF("Ugc")) != 0)
        return Old;
    #else 
    if (!inline_strcmp(Name, OBF("Ugc")))
        return Old;
    #endif
        
    std::thread([CurrentScriptContext]
    {
        std::lock_guard<std::mutex> lock(LuaMutex);
        if (!Teleported.load()) {
            Drawing::NotifyGameState(false);
            WebSocket::CloseAll();
            Yielding::ClearYieldMap();
            OpiumwareThreads.clear();
            CallbackMap.clear();
        }
        lua_State *L = GetGlobalState(CurrentScriptContext);
        lua_gc(L, LUA_GCSTOP, 0);
        lua_State *CurrentMainThread = lua_newthread(L);
        MainThread.store(CurrentMainThread);
        lua_ref(L, -1);
        lua_pop(L, 1);
        luaL_sandboxthread(CurrentMainThread);
        SetIdentity(CurrentMainThread, 8);
        LoadEnvironment(CurrentMainThread);

        lua_getglobal(CurrentMainThread, OBF("game"));
        lua_getfield(CurrentMainThread, -1, OBF("GetService"));
        lua_pushvalue(CurrentMainThread, -2);
        lua_pushstring(CurrentMainThread, OBF("RunService"));
        int Status = lua_pcall(CurrentMainThread, 2, 1, 0);
        if (Status != LUA_OK)
            return;
        lua_getfield(CurrentMainThread, -1, OBF("RenderStepped"));
        lua_getfield(CurrentMainThread, -1, OBF("Connect"));
        lua_pushvalue(CurrentMainThread, -2);
        lua_pushcfunction(CurrentMainThread, SchedulerHook, nullptr);
        int Status2 = lua_pcall(CurrentMainThread, 2, 0, 0);
        if (Status2 != LUA_OK)
            return;
        lua_getglobal(CurrentMainThread, OBF("game"));
        lua_getfield(CurrentMainThread, -1, OBF("GetService"));
        lua_pushvalue(CurrentMainThread, -2);
        lua_pushstring(CurrentMainThread, OBF("CoreGui"));
        int Status3 = lua_pcall(CurrentMainThread, 2, 1, 0);
        if (Status3 != LUA_OK)
            return;
        lua_pushcfunction(CurrentMainThread, Cache::cloneref, nullptr);
        lua_insert(CurrentMainThread, -2);
        lua_pcall(CurrentMainThread, 1, 1, 0);
        lua_setfield(CurrentMainThread, LUA_REGISTRYINDEX, OBF("gethuicontainer"));
        lua_getglobal(CurrentMainThread, OBF("Instance"));
        lua_getfield(CurrentMainThread, -1, OBF("new"));
        lua_pushstring(CurrentMainThread, OBF("LocalScript"));
        int Status4 = lua_pcall(CurrentMainThread, 1, 1, 0);
        if (Status4 != LUA_OK)
            return;
        lua_pushstring(CurrentMainThread, OBF("*"));
        lua_setfield(CurrentMainThread, -2, OBF("Name"));
        lua_setglobal(CurrentMainThread, OBF("script"));

        lua_getglobal(CurrentMainThread, OBF("game"));
        InstanceTag = lua_userdatatag(CurrentMainThread, -1);
        luaL_getmetafield(CurrentMainThread, -1, OBF("__namecall"));
        Closure *Namecall = clvalue(luaA_toobject(CurrentMainThread, -1));
        lua_pop(CurrentMainThread, 2);
        OldNamecallFuncHook = Namecall->c.f;
        Namecall->c.f = NamecallHook;

        lua_getglobal(CurrentMainThread, OBF("game"));
        luaL_getmetafield(CurrentMainThread, -1, OBF("__index"));
        Closure *Index = clvalue(luaA_toobject(CurrentMainThread, -1));
        lua_pop(CurrentMainThread, 2);
        OldIndexHook = Index->c.f;
        Index->c.f = IndexHook;

        L->global->totalbytes = 50000; // i HATE you gcinfo
        lua_gc(L, LUA_GCRESTART, 0);

        {
            std::lock_guard<std::mutex> ScriptLock(SocketMutex);
            ScriptQueue.emplace_back(Init);
        }

        std::error_code Ec;
        if (std::filesystem::exists(AutoExecute, Ec) && !Ec)
        {
            for (const auto &Entry : std::filesystem::directory_iterator(AutoExecute))
            {
                if (Entry.is_regular_file())
                {
                    std::ifstream File(Entry.path());
                    std::string Filedata((std::istreambuf_iterator<char>(File)), std::istreambuf_iterator<char>());
                    std::lock_guard<std::mutex> ScriptLock(SocketMutex);
                    ScriptQueue.emplace_back(Filedata);
                }
            }
        }

        if (Teleported.load())
        {
            {
                std::vector<std::string> QueuedTeleportScripts;
                {
                    std::lock_guard<std::mutex> teleportLock(TeleportQueueMutex);
                    while (!TeleportQueue.empty())
                    {
                        QueuedTeleportScripts.emplace_back(std::move(TeleportQueue.front()));
                        TeleportQueue.pop();
                    }
                }

                if (!QueuedTeleportScripts.empty())
                {
                    std::lock_guard<std::mutex> ScriptLock(SocketMutex);
                    for (auto &QueuedScript : QueuedTeleportScripts)
                        ScriptQueue.emplace_back(OBF("repeat task.wait(1) until game:IsLoaded();\n") + QueuedScript);
                }
            }
            Teleported.store(false);
        }
    }).detach();

    return Old;
}
// clang-format on

namespace Hooks
{
    void InitializeHooks()
    {
        CALL(&HookMTKView);
        CALL(&tiny_hook, (void *)(Offsets::UpdaterFunction), (void *)&UpdateFunction, (void **)&OldUpdateFunction);
        CALL(&tiny_hook, (void *)(Offsets::whsj), (void *)&WaitingHybridScriptsJobHook, (void **)&OldWaitingHybridScriptsJobHook);
        CALL(&tiny_hook, (void *)(Offsets::TeleportSucceeded), (void *)&TeleportSuccess, (void **)&OldTeleportSuccess);
        CALL(&tiny_hook, (void *)(Offsets::LuauBytecodeCheck), (void *)&BytecodeCheck, (void **)&OldBytecodeCheck);
        CALL(&tiny_hook, (void *)(Offsets::LuauTimestampCheck), (void *)&TimestampCheck, (void **)&OldTimestampCheck);
        CALL(&tiny_hook, (void *)(Offsets::DTCFlag), (void *)&DTCFlag, (void **)&OldDTCFlag);
        // CALL(&tiny_hook, (void *)(Offsets::AssignLuaCallback), (void *)&AssignLuaCallback, (void **)&OldAssignLuaCallback);
    }
}
