#pragma once
#include "../../main.h"
#include "../../init/init.hpp"
#include "../../hooks/hooks.hpp"
#include "../../execution/execution.hpp"
#include "dependencies/lz4/lib/lz4.h"
#include <cstdio>

namespace Misc
{
    int getallthreads(lua_State *L)
    {
        lua_getglobal(L, OBF("coroutine"));
        lua_getfield(L, -1, OBF("running"));
        int Status = lua_pcall(L, 0, 1, 0);
        if (Status != LUA_OK)
            luaL_error(L, "%s", OBF("failed to get current thread"));
        lua_State *CurrentThread = lua_tothread(L, -1);
        lua_pop(L, 1);

        lua_newtable(L);

        int i = 1;
        lua_pushnil(L);
        while (lua_next(L, LUA_REGISTRYINDEX))
        {
            if (lua_isthread(L, -1))
            {
                lua_State *Thread = lua_tothread(L, -1);
                if (Thread != CurrentThread)
                {
                    lua_pushvalue(L, -1);
                    lua_rawseti(L, -4, i++);
                }
            }

            lua_pop(L, 1);
        }

        return 1;
    }

    int identifyexecutor(lua_State *L)
    {
        lua_pushlstring(L, ExecutorIdentifier.c_str(), ExecutorIdentifier.size());
        lua_pushlstring(L, ExecutorVersion.c_str(), ExecutorVersion.size());
        return 2;
    }

    int getcurrentthread(lua_State *L)
    {
        lua_getglobal(L, OBF("coroutine"));
        lua_getfield(L, -1, OBF("running"));
        int Status = lua_pcall(L, 0, 1, 0);
        if (Status != LUA_OK)
            luaL_error(L, "%s", OBF("failed to get current thread"));
        return 1;
    }

    int gettenv(lua_State *L)
    {
        luaL_argexpected(L, lua_isthread(L, 1), 1, OBF("thread"));
        TValue i;
        sethvalue(L, &i, lua_tothread(L, 1)->gt);
        luaA_pushobject(L, &i);
        return 1;
    }

    int getscriptfromthread(lua_State *L)
    {
        luaL_argexpected(L, lua_isthread(L, 1), 1, OBF("thread"));
        lua_State *Thread = lua_tothread(L, 1);
        if (!Thread->userdata || Thread->userdata->script.expired() || Thread->userdata->script.lock() == nullptr)
        {
            lua_pushnil(L);
            return 1;
        }

        Offsets::PushInstance3(L, Thread->userdata->script.lock());
        return 1;
    }

    int setclipboard(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, "string");

        size_t Len;
        const char *ClipboardString = lua_tolstring(L, 1, &Len);
        std::string ClipString = std::string(ClipboardString, Len);

        PasteboardRef Clipboard = nullptr;
        if (CALL(&PasteboardCreate, kPasteboardClipboard, &Clipboard) != noErr || Clipboard == nullptr)
            luaL_error(L, "%s", OBF("failed to copy text to clipboard"));

        CALL(&PasteboardClear, Clipboard);

        CFDataRef CFData = CALL(&CFDataCreate, NULL, (const UInt8 *)ClipString.c_str(), static_cast<CFIndex>(ClipString.length()));
        if (CFData)
        {
            CALL(&PasteboardPutItemFlavor, Clipboard, (PasteboardItemID)1, kUTTypeUTF8PlainText, CFData, 0);
            CALL(&CFRelease, CFData);
        }

        CALL(&PasteboardSynchronize, Clipboard);
        CALL(&CFRelease, Clipboard);
        return 0;
    }

    int run_on_thread(lua_State *L)
    {
        luaL_argexpected(L, lua_isthread(L, 1), 1, OBF("thread"));
        luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
        lua_State *Thread = lua_tothread(L, 1);
        if (Thread->status != LUA_OK && Thread->status != LUA_YIELD)
            luaL_error(L, "%s", OBF("target thread is not in a runnable state"));

        lua_getglobal(L, OBF("getactorthreads"));
        lua_pushvalue(L, 1);
        if (lua_pcall(L, 1, 1, 0) != LUA_OK)
            luaL_error(L, "%s", OBF("failed to get actor threads"));

        bool Actor = false;
        if (lua_istable(L, -1))
        {
            lua_pushnil(L);
            while (lua_next(L, -2))
            {
                if (Thread == lua_tothread(L, -1))
                {
                    Actor = true;
                    break;
                }

                lua_pop(L, 1);
            }
            lua_pop(L, 2);
        }

        if (Actor)
        {
            int Arguments = lua_gettop(L);
            lua_getglobal(L, OBF("run_on_actor_thread"));
            for (int i = 1; i <= Arguments; i++)
                lua_pushvalue(L, i);

            if (lua_pcall(L, Arguments, 0, 0) != LUA_OK)
                luaL_error(L, "%s", OBF("failed to run on actor thread"));
            return 0;
        }

        const char *Code = lua_tostring(L, 2);

        lua_remove(L, 2);
        lua_remove(L, 1);
        int Arguments = lua_gettop(L);
        lua_State *Newthread = lua_newthread(L);
        lua_ref(L, -1);
        lua_pop(L, 1);
        luaL_sandboxthread(Newthread);
        SetIdentity(Newthread, 8);
        LoadEnvironment(Newthread);

        bool Res = Execution::Execute(Newthread, Init);
        if (Res == false)
            luaL_error(L, "%s", OBF("run_on_thread failed to execute init script"));

        std::string Bytecode = Execution::CompileScript(Code);
        int LoadResult = luau_load(Newthread, OBF("=run_on_thread"), Bytecode.data(), Bytecode.size(), 0);
        if (LoadResult != LUA_OK)
            luaL_error(L, OBF("run_on_thread failed: %s"), lua_tostring(Newthread, -1));

        SetProtoCapabilities(clvalue(luaA_toobject(Newthread, -1))->l.p);

        for (int i = 1; i <= Arguments; i++)
        {
            lua_pushvalue(L, i);
            lua_xmove(L, Newthread, 1);
        }

        int Status = lua_resume(Newthread, L, Arguments);
        if (Status == LUA_ERRRUN)
        {
            Offsets::Print(2, OBF("Exception during yielding: %s"), lua_tostring(Newthread, -1));
            lua_pop(Newthread, 1); 
        }
        return 0;
    }

    int spoofscripthwid(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        SpoofedHWID = lua_tostring(L, 1);
        return 0;
    }

    int messagebox(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

        const char *Text = lua_tostring(L, 1);
        const char *Caption = lua_tostring(L, 2);

        int Flags = luaL_optnumber(L, 3, 0);

        CFOptionFlags Result;
        CFOptionFlags AlertFlags;

        if (Flags & 0x00000010) // MB_ICONHAND / MB_ICONERROR
            AlertFlags = kCFUserNotificationStopAlertLevel;
        else if (Flags & 0x00000020) // MB_ICONQUESTION
            AlertFlags = kCFUserNotificationNoteAlertLevel;
        else if (Flags & 0x00000030) // MB_ICONWARNING
            AlertFlags = kCFUserNotificationCautionAlertLevel;
        else
            AlertFlags = kCFUserNotificationPlainAlertLevel;

        CFStringRef CaptionRef = CALL(&CFStringCreateWithCString, nullptr, Caption, kCFStringEncodingUTF8);
        CFStringRef TextRef = CALL(&CFStringCreateWithCString, nullptr, Text, kCFStringEncodingUTF8);

        CFStringRef DefaultButton = CFSTR("OK");
        CFStringRef AlternateButton = nullptr;
        CFStringRef OtherButton = nullptr;

        switch (Flags & 0xF)
        {
        case 0x0: // MB_OK
            DefaultButton = CFSTR("OK");
            break;

        case 0x1: // MB_OKCANCEL
            DefaultButton = CFSTR("OK");
            AlternateButton = CFSTR("Cancel");
            break;

        case 0x2: // MB_ABORTRETRYIGNORE
            DefaultButton = CFSTR("Abort");
            AlternateButton = CFSTR("Retry");
            OtherButton = CFSTR("Ignore");
            break;

        case 0x3: // MB_YESNOCANCEL
            DefaultButton = CFSTR("Yes");
            AlternateButton = CFSTR("No");
            OtherButton = CFSTR("Cancel");
            break;

        case 0x4: // MB_YESNO
            DefaultButton = CFSTR("Yes");
            AlternateButton = CFSTR("No");
            break;

        case 0x5: // MB_RETRYCANCEL
            DefaultButton = CFSTR("Retry");
            AlternateButton = CFSTR("Cancel");
            break;

        case 0x6: // MB_CANCELTRYCONTINUE
            DefaultButton = CFSTR("Cancel");
            AlternateButton = CFSTR("Try Again");
            OtherButton = CFSTR("Continue");
            break;

        default:
            DefaultButton = CFSTR("OK");
            break;
        }

        CALL(&CFUserNotificationDisplayAlert,
             0,
             AlertFlags,
             nullptr,
             nullptr,
             nullptr,
             CaptionRef,
             TextRef,
             DefaultButton,
             AlternateButton,
             OtherButton,
             &Result);

        switch (Result)
        {
        case kCFUserNotificationDefaultResponse:
            switch (Flags & 0xF)
            {
            case 0x2:
                lua_pushinteger(L, 3);
                break; // Abort
            case 0x3:
                lua_pushinteger(L, 6);
                break; // Yes
            case 0x4:
                lua_pushinteger(L, 6);
                break; // Yes
            case 0x5:
                lua_pushinteger(L, 4);
                break; // Retry
            case 0x6:
                lua_pushinteger(L, 2);
                break; // Cancel
            default:
                lua_pushinteger(L, 1);
                break; // OK
            }
            break;

        case kCFUserNotificationAlternateResponse:
            switch (Flags & 0xF)
            {
            case 0x2:
                lua_pushinteger(L, 4);
                break; // Retry
            case 0x3:
                lua_pushinteger(L, 7);
                break; // No
            case 0x4:
                lua_pushinteger(L, 7);
                break; // No
            case 0x5:
                lua_pushinteger(L, 2);
                break; // Cancel
            case 0x6:
                lua_pushinteger(L, 10);
                break; // Try Again
            default:
                lua_pushinteger(L, 2);
                break; // Cancel
            }
            break;

        case kCFUserNotificationOtherResponse:
            switch (Flags & 0xF)
            {
            case 0x2:
                lua_pushinteger(L, 5);
                break; // Ignore
            case 0x3:
                lua_pushinteger(L, 2);
                break; // Cancel
            case 0x6:
                lua_pushinteger(L, 11);
                break; // Continue
            default:
                lua_pushinteger(L, 2);
                break;
            }
            break;

        default:
            lua_pushinteger(L, -1);
            break;
        }

        return 1;
    }

    int overridemalicious(lua_State *L)
    {
        lua_settop(L, 0);
        lua_pushstring(L, OBF("Do you want to enable malicious function overrides?"));
        lua_pushstring(L, OBF("Opiumware"));
        lua_pushinteger(L, 0x4); // MB_YESNO
        int ResultCount = messagebox(L);
        int Choice = 0;
        if (ResultCount > 0)
            Choice = (int)lua_tointeger(L, -1);
        OverrideMalicious = (Choice == 6); // IDYES
        return 0;
    }

    // int getrenderproperty(lua_State *L)
    // {
    //     luaL_argexpected(L, lua_isuserdata(L, 1) || lua_istable(L, 1), 1, OBF("userdata or table"));
    //     luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
    //     int value = lua_getfield(L, 1, lua_tostring(L, 2));
    //     if (value == LUA_TNIL)
    //         luaL_error(L, "%s", OBF("invalid property"));

    //     return 1;
    // }

    // int setrenderproperty(lua_State *L)
    // {
    //     luaL_argexpected(L, lua_istable(L, 1), 1, OBF("table"));
    //     luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
    //     int value = lua_getfield(L, 1, lua_tostring(L, 2));
    //     if (value == LUA_TNIL)
    //         luaL_error(L, "%s", OBF("invalid property"));
    //     lua_pushvalue(L, 3);
    //     lua_setfield(L, 1, lua_tostring(L, 2));
    //     return 0;
    // }

    int getfflag(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        std::string Flag = lua_tostring(L, 1);
        std::string RetrievedValue;
        bool Found = Offsets::GetFFlag(Flag, RetrievedValue, 1);

        if (!Found)
            luaL_error(L, "%s", OBF("FFlag not found"));

        lua_pushlstring(L, RetrievedValue.c_str(), RetrievedValue.size());
        return 1;
    }

    int setfflag(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        std::string Flag = lua_tostring(L, 1);
        std::string Value = "";

        if (lua_isboolean(L, 2))
        {
            bool BoolValue = lua_toboolean(L, 2);
            Value = BoolValue ? OBF("true") : OBF("false");
        }
        else if (lua_isnumber(L, 2))
        {
            int NumberValue = lua_tonumber(L, 2);
            Value = std::to_string(NumberValue);
        }
        else if (lua_isstring(L, 2))
        {
            Value = lua_tostring(L, 2);
        }
        else
        {
            luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
            return 0;
        }

        std::string CurrentValue;
        bool Found = Offsets::GetFFlag(Flag, CurrentValue, 1);
        if (!Found)
            luaL_error(L, "%s", OBF("FFlag not found"));

        Offsets::SetFFlag(Flag, Value, 127, 0, 0);
        return 0;
    }

    int HttpGet(lua_State *L)
    {
        std::string Url;

        if (lua_isuserdata(L, 1) && lua_isstring(L, 2))
        {
            Url = lua_tostring(L, 2);
        }
        else if (lua_isstring(L, 1))
        {
            Url = lua_tostring(L, 1);
        }
        else
        {
            luaL_typeerrorL(L, 1, OBF("string"));
        }

        return Yielding::Yield(L, [Url]() -> Yielding::YieldingFunction
                               {
            std::string Response = HttpGetC(nullptr, Url);
            return [Response = std::move(Response)](lua_State *L)
            {
                lua_pushlstring(L, Response.data(), Response.size());
                return 1;
            }; });
    }

    int request(lua_State *L)
    {
        luaL_argexpected(L, lua_istable(L, 1), 1, OBF("table"));

        std::string Url;
        std::string Method = OBF("GET");
        std::string Body;

        std::unordered_map<std::string, std::string> Headers;
        std::unordered_map<std::string, std::string> Cookies;

        int Type = lua_getfield(L, 1, OBF("Url"));
        if (Type != LUA_TSTRING)
            luaL_error(L, "%s", OBF("Must provide a URL for request"));

        Url = lua_tostring(L, -1);

        if (Url.find(OBF("economy.roblox.com")) != std::string::npos ||
            Url.find(OBF("auth.roblox.com")) != std::string::npos)
            return 0;

        int Type2 = lua_getfield(L, 1, OBF("Method"));
        if (Type2 == LUA_TSTRING)
        {
            Method = lua_tostring(L, -1);
            std::transform(Method.begin(), Method.end(), Method.begin(), [](unsigned char C)
                           { return std::toupper(C); });

            if (Method != OBF("GET") && Method != OBF("POST") && Method != OBF("PUT") && Method != OBF("DELETE") && Method != OBF("PATCH") && Method != OBF("HEAD") && Method != OBF("OPTIONS"))
                luaL_error(L, "%s", OBF("Invalid HTTP method"));
        }
        lua_pop(L, 1);

        int Type3 = lua_getfield(L, 1, OBF("Headers"));
        if (Type3 == LUA_TTABLE)
        {
            lua_pushnil(L);
            while (lua_next(L, -2))
            {
                if (lua_isstring(L, -2) && lua_isstring(L, -1))
                    Headers.emplace(lua_tostring(L, -2), lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);

        int Type4 = lua_getfield(L, 1, OBF("Cookies"));
        if (Type4 == LUA_TTABLE)
        {
            lua_pushnil(L);
            while (lua_next(L, -2))
            {
                if (lua_isstring(L, -2) && lua_isstring(L, -1))
                    Cookies.emplace(lua_tostring(L, -2), lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);

        int Type5 = lua_getfield(L, 1, OBF("Body"));
        if (Type5 == LUA_TSTRING)
        {
            size_t BodySize;
            const char *RawBody = lua_tolstring(L, -1, &BodySize);
            Body = std::string(RawBody, BodySize);
        }
        lua_pop(L, 1);

        // clang-format off
        return Yielding::Yield(L, [Url, Method, Body, Headers, Cookies]() -> Yielding::YieldingFunction
        {
            Structures::WebResponse Response = RequestC(Url, Method, Body, Headers, Cookies);
            return ([Response = std::move(Response)](lua_State *L)
            {
				lua_newtable(L);

				lua_pushlstring(L, Response.ResponseBody.c_str(), Response.ResponseBody.size());
				lua_setfield(L, -2, OBF("Body"));

				lua_pushinteger(L, Response.StatusCode);
				lua_setfield(L, -2, OBF("StatusCode"));

				auto It = StatusMessages.find(Response.StatusCode);
                std::string StatusMsg = (It != StatusMessages.end()) ? It->second : std::to_string(Response.StatusCode);
                lua_pushlstring(L, StatusMsg.c_str(), StatusMsg.size());
                lua_setfield(L, -2, OBF("StatusMessage"));

                lua_pushboolean(L, Response.ResponseSuccess);
                lua_setfield(L, -2, OBF("Success"));

				lua_newtable(L);
				for (const auto& HeaderPair : Response.Headers)
				{
					lua_pushlstring(L, HeaderPair.second.c_str(), HeaderPair.second.size());
					lua_setfield(L, -2, HeaderPair.first.c_str());
				}
				lua_setfield(L, -2, OBF("Headers"));

				lua_newtable(L);
				for (const auto& CookiePair : Response.Cookies)
				{
					lua_pushlstring(L, CookiePair.second.c_str(), CookiePair.second.size());
					lua_setfield(L, -2, CookiePair.first.c_str());
				}
				lua_setfield(L, -2, OBF("Cookies"));

				return 1; 
            }); 
        });
        // clang-format on
    }

    int GetObjects(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

        lua_getglobal(L, OBF("game"));
        lua_getfield(L, -1, OBF("GetService"));
        lua_pushvalue(L, -2);
        lua_pushstring(L, OBF("InsertService"));
        if (lua_pcall(L, 2, 1, 0) != LUA_OK)
        {
            lua_settop(L, 0);
            luaL_error(L, "%s", OBF("GetObjects failed"));
        }
        lua_getglobal(L, OBF("cloneref"));
        lua_insert(L, -2);
        if (lua_pcall(L, 1, 1, 0) != LUA_OK)
        {
            lua_settop(L, 0);
            luaL_error(L, "%s", OBF("GetObjects failed"));
        }
        lua_getfield(L, -1, OBF("LoadLocalAsset"));
        lua_pushvalue(L, -2);
        lua_pushvalue(L, 2);
        if (lua_pcall(L, 2, 1, 0) != LUA_OK)
        {
            lua_settop(L, 0);
            luaL_error(L, "%s", OBF("GetObjects failed"));
        }
        lua_newtable(L);
        lua_pushvalue(L, -2);
        lua_rawseti(L, -2, 1);
        return 1;
    }

    int setnamecallmethod(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        if (L->namecall)
        {
            size_t Size;
            const char *Name = lua_tolstring(L, 1, &Size);
            L->namecall = luaS_newlstr(L, Name, Size);
            luaS_fix(L->namecall);
        }
        return 0;
    }

    int saveinstance(lua_State *L)
    {
        if (lua_gettop(L) == 0)
        {
            lua_getglobal(L, OBF("game"));
            lua_insert(L, 1);
        }
        else
        {
            luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
            luaL_argexpected(L, lua_istable(L, 2), 2, OBF("table"));
        }
        const int ArgCount = lua_gettop(L);

        std::string Script = OBF(R"(
            local Params = {
                RepoURL = "https://raw.githubusercontent.com/luau/SynSaveInstance/main/",
                SSI = "saveinstance",
            }

            local synsaveinstance = loadstring(
                game:HttpGet(Params.RepoURL .. Params.SSI .. ".luau", true),
                Params.SSI
            )()

            local Instance, UserOptions = ...

            local Options = {
                SafeMode = false,
                KillAllScripts = false,
                AntiIdle = false,
            }

            if type(UserOptions) == "table" then
                for k,v in pairs(UserOptions) do
                    Options[k] = v
                end
            end

            synsaveinstance(Instance, Options)
        )");

        std::string Bytecode = Execution::CompileScript(Script);
        lua_State *Thread = lua_newthread(L);
        int ThreadRef = lua_ref(L, -1);
        lua_pop(L, 1);

        SetIdentity(Thread, 8);
        luaL_sandboxthread(Thread);
        OpiumwareThreads.insert(Thread->gt);
        int LoadResult = luau_load(Thread, Identifier.c_str(), Bytecode.data(), Bytecode.size(), 0);
        if (LoadResult != LUA_OK)
        {
            Offsets::Print(2, lua_tostring(Thread, -1));
            lua_unref(Thread, ThreadRef);
            lua_settop(Thread, 0);
            return 0;
        }

        SetProtoCapabilities(clvalue(luaA_toobject(Thread, -1))->l.p);

        for (int i = 1; i <= ArgCount; ++i)
        {
            lua_pushvalue(L, i);
            lua_xmove(L, Thread, 1);
        }

        Offsets::Defer(Thread);

        lua_unref(Thread, ThreadRef);
        lua_settop(Thread, 0);
        return 0;
    }

    int savegame(lua_State *L)
    {
        saveinstance(L);
        return 1;
    }

    int setidentity(lua_State *L)
    {
        luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));

        int Identity = lua_tointeger(L, 1);
        if (Identity >= 0 && Identity <= 12)
            SetIdentity(L, Identity);

        return 0;
    }

    int getidentity(lua_State *L)
    {
        lua_pushinteger(L, GetIdentity(L));
        return 1;
    }

    int setfpscap(lua_State *L)
    {
        luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
        double FPS = lua_tonumber(L, 1);
        luaL_argcheck(L, FPS >= 0, 1, OBF("invalid number provided"));
        uintptr_t Scheduler = GetTaskScheduler();
        if (Scheduler)
        {
            *(double *)(Scheduler + Offsets::FPS) = 1 / (FPS == 0.0 ? 60.0 : FPS);
        }
        else
        {
            luaL_error(L, "%s", OBF("could not get scheduler"));
        }
        return 0;
    }
    
    int gethwid(lua_State *L)
    {
        std::string HWID = GetHWID();
        lua_pushlstring(L, HWID.c_str(), HWID.size());
        return 1;
    }

    int queue_on_teleport(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        std::lock_guard<std::mutex> lock(TeleportQueueMutex);
        TeleportQueue.push(lua_tostring(L, 1));
        return 0;
    }

    int getteleportqueue(lua_State *L)
    {
        lua_newtable(L);
        int i = 1;
        std::queue<std::string> Copy;
        {
            std::lock_guard<std::mutex> lock(TeleportQueueMutex);
            Copy = TeleportQueue;
        }

        while (!Copy.empty())
        {
            lua_pushlstring(L, Copy.front().c_str(), Copy.front().size());
            lua_rawseti(L, -2, i++);
            Copy.pop();
        }

        return 1;
    }

    int clearteleportqueue(lua_State *L)
    {
        std::lock_guard<std::mutex> lock(TeleportQueueMutex);
        while (!TeleportQueue.empty())
            TeleportQueue.pop();
        return 0;
    }

    int getfpscap(lua_State *L)
    {
        uintptr_t Scheduler = GetTaskScheduler();
        if (Scheduler)
        {
            double FPSCap = *(double *)(Scheduler + Offsets::FPS);
            if (FPSCap == 0.0)
                lua_pushnumber(L, 60.0);
            else
                lua_pushnumber(L, 1.0 / FPSCap);
        }
        else
        {
            luaL_error(L, "%s", OBF("could not get scheduler"));
        }
        return 1;
    }

    int lz4compress(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        size_t Len;
        const char *Data = lua_tolstring(L, 1, &Len);

        if (Len <= 0)
        {
            lua_pushstring(L, "");
            return 1;
        }

        int MaxCompressedSize = CALL(&LZ4_compressBound, (int)Len);
        std::vector<char> Out((size_t)MaxCompressedSize);

        int CompressedSize = CALL(&LZ4_compress_default, Data, Out.data(), (int)Len, MaxCompressedSize);

        if (CompressedSize <= 0)
            luaL_error(L, "%s", OBF("lz4 compression failed"));

        lua_pushlstring(L, Out.data(), CompressedSize);
        return 1;
    }

    int lz4decompress(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));
        size_t Len;
        const char *Data = lua_tolstring(L, 1, &Len);
        int DecompressedSize = lua_tointeger(L, 2);

        if (DecompressedSize <= 0)
        {
            lua_pushstring(L, "");
            return 1;
        }

        std::vector<char> Out((size_t)DecompressedSize);

        int Result = CALL(&LZ4_decompress_safe, Data, Out.data(), (int)Len, DecompressedSize);
        if (Result < 0)
            luaL_error(L, "%s", OBF("lz4 decompression failed"));

        lua_pushlstring(L, Out.data(), Result);
        return 1;
    }

    int zstdcompress(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        size_t Len;
        const char *Data = lua_tolstring(L, 1, &Len);

        if (Len <= 0)
        {
            lua_pushstring(L, "");
            return 1;
        }

        size_t MaxCompressedSize = CALL(&ZSTD_compressBound, Len);
        std::vector<char> Out(MaxCompressedSize);

        size_t CompressedSize = CALL(&ZSTD_compress, Out.data(), MaxCompressedSize, Data, Len, 1);

        if (CALL(&ZSTD_isError, CompressedSize))
            luaL_error(L, "%s", OBF("zstd compression failed"));

        lua_pushlstring(L, Out.data(), CompressedSize);
        return 1;
    }

    int zstddecompress(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));

        size_t Len;
        const char *Data = lua_tolstring(L, 1, &Len);
        int DecompressedSize = lua_tointeger(L, 2);

        if (DecompressedSize <= 0)
        {
            lua_pushstring(L, "");
            return 1;
        }

        std::vector<char> Out((size_t)DecompressedSize);

        size_t Result = CALL(&ZSTD_decompress, Out.data(), DecompressedSize, Data, Len);

        if (CALL(&ZSTD_isError, Result))
            luaL_error(L, "%s", OBF("lz4 decompression failed"));

        lua_pushlstring(L, Out.data(), Result);
        return 1;
    }

    int decompilefunction(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        lua_getglobal(L, OBF("getfunctionbytecode"));
        lua_pushvalue(L, 1);
        int Status = lua_pcall(L, 1, 1, 0);
        if (Status != LUA_OK)
            luaL_error(L, "%s", OBF("failed to get function bytecode"));
        size_t BytecodeLen;
        const char *BytecodeData = lua_tolstring(L, -1, &BytecodeLen);
        std::string Encoded = CALL(&encodeb64, std::string(BytecodeData, BytecodeLen));
        lua_pop(L, 1);
        std::unordered_map<std::string, std::string> Headers;
        Headers[OBF("Content-Type")] = OBF("text/plain");
        // clang-format off
        return Yielding::Yield(L, [Encoded, Headers]() -> Yielding::YieldingFunction
        {
            Structures::WebResponse Request = RequestC(OBF("http://127.0.0.1:9002"), OBF("POST"), Encoded, Headers, {});
            return [Request = std::move(Request)](lua_State *L) {
					if (Request.Success) {
						lua_pushlstring(L, Request.ResponseBody.c_str(), Request.ResponseBody.size()); 
					} else {
                    lua_pushstring(L, OBF("-- failed to decompile script or decompiler server not active"));
                }
				return 1;
	    	}; 
        });
        // clang-format on
    }

    int decompile(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
        uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
        if (!Instance)
        {
            lua_pushstring(L, OBF("-- no script bytecode found"));
            return 1;
        }
        const char *ClassName = GetClassName(Instance);

        std::string Compressed;
        if (!inline_strcmp(ClassName, OBF("LocalScript")) || !inline_strcmp(ClassName, OBF("Script")))
            Compressed = *(std::string *)(*(uintptr_t *)(Instance + Offsets::LocalScriptBytecode) + 0x10);
        else if (!inline_strcmp(ClassName, OBF("ModuleScript")))
            Compressed = *(std::string *)(*(uintptr_t *)(Instance + Offsets::ModuleScriptBytecode) + 0x10);
        else
        {
            lua_pushstring(L, OBF("-- no script bytecode found"));
            return 1;
        }

        if (Compressed.empty())
        {
            lua_pushstring(L, OBF("-- no script bytecode found"));
            return 1;
        }

        std::string Bytecode = Execution::Decompress(Compressed);
        if (Bytecode.empty())
        {
            lua_pushstring(L, OBF("-- no script bytecode found"));
            return 1;
        }

        std::string Encoded = CALL(&encodeb64, std::string(Bytecode.data(), Bytecode.size()));
        std::unordered_map<std::string, std::string> Headers;
        Headers[OBF("Content-Type")] = OBF("text/plain");
        // clang-format off
        return Yielding::Yield(L, [Encoded, Headers]() -> Yielding::YieldingFunction
        {
            Structures::WebResponse Request = RequestC(OBF("http://127.0.0.1:9002"), OBF("POST"), Encoded, Headers, {});
            return [Request = std::move(Request)](lua_State *L) {
					if (Request.Success) {
						lua_pushlstring(L, Request.ResponseBody.c_str(), Request.ResponseBody.size()); 
					} else {
                    lua_pushstring(L, OBF("-- failed to decompile script or decompiler server not active"));
                }
				return 1;
	    	}; 
        });
        // clang-format on
    }

    int sex(lua_State *L)
    {
        DesyncEnabled = lua_toboolean(L, 1);
        return 0;
    }
}
