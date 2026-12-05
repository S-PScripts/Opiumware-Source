#include "../misc/misc.hpp"

lua_CFunction OldActorIndexHook;
lua_CFunction OldActorNamecallHook;

int GenerateChannelID(int Len)
{
    const char* Digits = OBF("0123456789");

    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<int> dis(0, 9);

    int Id;
    do
    {
        std::string S;
        S.reserve(Len);

        for (int i = 0; i < Len; ++i)
            S += Digits[dis(gen)];

        Id = std::stoi(S);
    } while (CommunicationChannelMap.find(Id) != CommunicationChannelMap.end());

    return Id;
}

int ActorIndexHook(lua_State *L)
{
	if (!OldActorIndexHook)
		return 0;

	if (lua_isstring(L, 2))
	{
		if (!OurThreadCaller(L))
			return OldActorIndexHook(L);

		const char *Key = lua_tostring(L, 2);
		if (!Key)
			return OldActorIndexHook(L);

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

	return OldActorIndexHook(L);
}

int ActorNamecallHook(lua_State *L)
{
	if (!OldActorNamecallHook)
		return 0;

	if (L->namecall)
	{
		if (!OurThreadCaller(L))
			return OldActorNamecallHook(L);

		const char *Key = L->namecall->data;
		if (L->namecall->data[0] == '\0')
			return OldActorNamecallHook(L);

		lua_getglobal(L, OBF("game"));
		if (lua_rawequal(L, -1, 1) && inline_strcmp(Key, OBF("Load")) == 0)
			luaL_error(L, "%s", OBF("malicious function"));

		lua_pop(L, 1);

		if (!OverrideMalicious && std::find(MaliciousFunctions.begin(), MaliciousFunctions.end(), std::string(Key)) != MaliciousFunctions.end())
			luaL_error(L, OBF("malicious function invoked: %s"), Key);

		if (!inline_strcmp(Key, OBF("HttpGet")) || !inline_strcmp(Key, OBF("HttpGetAsync")))
			return Misc::HttpGet(L);

		if (!inline_strcmp(Key, OBF("GetObjects")) || !inline_strcmp(Key, OBF("GetObjectsAsync")))
			return Misc::GetObjects(L);
	}

	return OldActorNamecallHook(L);
}

namespace Actor
{
	static void pushargs(lua_State *L, lua_State *Target, int Index, int Depth);

	static void pushtable(lua_State *L, lua_State *Target, int Index, int Depth)
	{
		if (Depth > 8)
		{
			lua_pushnil(Target);
			return;
		}

		int Abs = lua_absindex(L, Index);
		lua_newtable(Target);

		lua_pushnil(L);
		while (lua_next(L, Abs))
		{
			pushargs(L, Target, -2, Depth + 1);
			pushargs(L, Target, -1, Depth + 1);
			lua_settable(Target, -3);
			lua_pop(L, 1);
		}
	}

	static void pushargs(lua_State *L, lua_State *Target, int Index, int Depth)
	{
		luaC_threadbarrier(L);
		int Type = lua_type(L, Index);
		switch (Type)
		{
		case LUA_TNIL:
			lua_pushnil(Target);
			break;
		case LUA_TBOOLEAN:
			lua_pushboolean(Target, lua_toboolean(L, Index));
			break;
		case LUA_TNUMBER:
			lua_pushnumber(Target, lua_tonumber(L, Index));
			break;
		case LUA_TSTRING:
		{
			size_t Len = 0;
			const char *Str = lua_tolstring(L, Index, &Len);
			lua_pushlstring(Target, Str, Len);
			break;
		}
		case LUA_TTABLE:
			pushtable(L, Target, Index, Depth);
			break;
		case LUA_TUSERDATA:
		{
			if (lua_userdatatag(L, Index) == InstanceTag)
			{
				uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, Index);
				if (Instance)
					Offsets::PushInstance(Target, &Instance);
				else
					lua_pushnil(Target);
			}
			else
			{
				lua_pushnil(Target);
			}
			break;
		}
		default:
			lua_pushnil(Target);
			break;
		}
	}

	int getcommchannel(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		int Id = lua_tointeger(L, 1);
		lua_State *CurrentMainThread = MainThread.load();

		if (CurrentMainThread && CommunicationChannelMap.find(Id) != CommunicationChannelMap.end())
		{
			lua_getref(CurrentMainThread, CommunicationChannelMap[Id]);
			lua_xmove(CurrentMainThread, L, 1);
			lua_rawgetfield(L, LUA_REGISTRYINDEX, OBF("Instance"));
			lua_setmetatable(L, -2);
		}
		else
		{
			lua_pushnil(L);
		}

		return 1;
	}

	int createcommchannel(lua_State *L)
	{
		lua_getglobal(L, OBF("Instance"));
		lua_getfield(L, -1, OBF("new"));
		lua_pushstring(L, OBF("BindableEvent"));
		int Status = lua_pcall(L, 1, 1, 0);
		if (Status != LUA_OK)
			luaL_error(L, "%s", OBF("failed to create communication channel"));
		int BindableRef = lua_ref(L, -1);
		int Id = GenerateChannelID(8);
		CommunicationChannelMap[Id] = BindableRef;
		lua_pop(L, 1);

		lua_pushinteger(L, Id);
		lua_getref(L, BindableRef);
		return 2;
	}

	int getthreadfromactor(lua_State *L)
	{
		// ARG_CHECK(L, 1, OBF("thread"), OBF("getthreadfromactor"), false);

		// lua_State *TargetThread = lua_tothread(L, 1);
		// uintptr_t ScriptContext = L->userdata->SharedExtraSpace->ScriptContext;
		// HashMap *ActorMap = (HashMap *)(ScriptContext + Offsets::StateOffset + Offsets::ActorMapOffset);

		// for (uintptr_t i = 0; i < ActorMap->count; ++i)
		// {
		// 	Node *node = ActorMap->buckets[i];
		// 	while (node && IsValidPointer((void *)node->key) && IsValidPointer((void *)node->value))
		// 	{
		// 		lua_State *thread = GetDecryptedGlobalState(node->value);
		// 		if (thread == TargetThread)
		// 		{
		// 			luaC_threadbarrier(L);
		// 			Offsets::PushInstance(L, (uintptr_t*)node->key);
		// 			lua_ref(L, -1);
		// 			return 1;
		// 		}
		// 		node = node->next;
		// 	}
		// }

		luaL_error(L, "%s", OBF("could not get actor from thread"));
		return 0;
	}

	int getactors(lua_State *L)
	{
		lua_newtable(L);
    	lua_newtable(L);
    	lua_pushstring(L, OBF("kvs"));
    	lua_setfield(L, -2, OBF("__mode"));
    	lua_setmetatable(L, -2);

		int index = 1;
		uintptr_t ScriptContext = L->userdata->SharedExtraSpace->ScriptContext;

		auto &Actors = *(std::unordered_map<std::weak_ptr<uintptr_t>, uintptr_t> *)(ScriptContext + Offsets::StateOffset + Offsets::ActorMapOffset);
		for (auto &it : Actors)
		{
			if (it.first.expired())
				continue;

			auto Instance = it.first.lock();
			if (!Instance)
				continue;

			auto InstancePtr = Instance.get();
			if (!InstancePtr)
				continue;

			lua_pushlightuserdata(L, (void*)Offsets::PushInstance_);
			lua_rawget(L, LUA_REGISTRYINDEX);
			lua_pushlightuserdata(L, InstancePtr);
			lua_rawget(L, -2);
			if (!lua_type(L, -1)) 
			{
				lua_settop(L, -2);
				void *userdata = lua_newuserdatatagged(L, 0x10, InstanceTag);  
				new (userdata) std::weak_ptr<uintptr_t>(Instance);
				lua_rawgetfield(L, LUA_REGISTRYINDEX, OBF("Instance"));
  				lua_setmetatable(L, -2);
				lua_pushlightuserdata(L, InstancePtr);
      			lua_pushvalue(L, -2);
      			lua_rawset(L, -4);
			}
			lua_remove(L, -2);
			lua_ref(L, -1);
			lua_rawseti(L, -2, index++);
		}

		return 1;
	}

	int getactorthreads(lua_State *L)
	{
		lua_newtable(L);
		uintptr_t ScriptContext = L->userdata->SharedExtraSpace->ScriptContext;
		uintptr_t start = *(uintptr_t *)(ScriptContext + Offsets::StateOffset + Offsets::ActorContainerStartOffset);
		uintptr_t end = *(uintptr_t *)(ScriptContext + Offsets::StateOffset + Offsets::ActorContainerEndOffset);

		int index = 1;
		for (uintptr_t list = start; list != end; list += 8)
		{
			uintptr_t Key = *(uintptr_t *)list;
			lua_rawcheckstack(L, 1);
			setthvalue(L, L->top, GetDecryptedGlobalState(Key));
			L->top++;
			lua_rawseti(L, -2, index++);
		}

		return 1;
	}

	int getactorthread(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

		uintptr_t ScriptContext = L->userdata->SharedExtraSpace->ScriptContext;
		uintptr_t Inst = *(uintptr_t *)lua_touserdata(L, 1);

		uintptr_t *Actor = Offsets::ActorLookup((uintptr_t *)(ScriptContext + Offsets::StateOffset + Offsets::ActorMapOffset), &Inst);

		if (Actor)
		{
			lua_rawcheckstack(L, 1);
			setthvalue(L, L->top, GetDecryptedGlobalState(Actor[3]));
			L->top++;
			return 1;
		}

		luaL_error(L, "%s", OBF("could not get thread from actor"));
		return 0;
	}

	int run_on_actor_thread(lua_State *L)
	{
		luaL_argexpected(L, lua_isthread(L, 1), 1, OBF("thread"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		lua_State *ActorThread = (lua_State *)lua_tothread(L, 1);
		std::string Source = lua_tostring(L, 2);

		lua_remove(L, 2);
		lua_remove(L, 1);

		int Arguments = lua_gettop(L);

		lua_State *New = lua_newthread(ActorThread);
		lua_ref(ActorThread, -1);
		lua_pop(ActorThread, 1);
		New->userdata->actor = ActorThread->userdata->actor;
		luaL_sandboxthread(New);
		SetIdentity(New, 8);
		LoadEnvironment(New);

		if (!OurThreadCaller(New))
		{
			OpiumwareThreads.insert(New->gt);
			lua_getglobal(New, OBF("game"));
			luaL_getmetafield(New, -1, OBF("__namecall"));
			Closure *Namecall = clvalue(luaA_toobject(New, -1));
			if (!OldActorNamecallHook)
				OldActorNamecallHook = Namecall->c.f;
			lua_pop(New, 2);
			Namecall->c.f = ActorNamecallHook;

			lua_getglobal(New, OBF("game"));
			luaL_getmetafield(New, -1, OBF("__index"));
			Closure *Index = clvalue(luaA_toobject(New, -1));
			if (!OldActorIndexHook)
				OldActorIndexHook = Index->c.f;
			lua_pop(New, 2);
			Index->c.f = ActorIndexHook;
		}

		bool Res = Execution::Execute(New, Init);
		if (Res == false)
			luaL_error(L, "%s", OBF("run_on_actor_thread failed to execute init script"));

		std::string Bytecode = Execution::CompileScript(Source);
		int LoadResult1 = luau_load(New, OBF("=run_on_actor_thread"), Bytecode.data(), Bytecode.size(), 0);
		if (LoadResult1 != LUA_OK)
			luaL_error(L, OBF("run_on_actor_thread failed: %s"), lua_tostring(New, -1));

		SetProtoCapabilities(clvalue(luaA_toobject(New, -1))->l.p);

		for (int i = 1; i <= Arguments; i++)
		{
			lua_pushvalue(L, i);
			lua_xmove(L, New, 1);
		}

		int Status = lua_resume(New, L, Arguments);
		if (Status == LUA_ERRRUN)
		{
			Offsets::Print(2, OBF("Exception during yielding: %s"), lua_tostring(New, -1));
			lua_pop(New, 1); 
		}
		return 0;
	}

	int run_on_actor(lua_State *L)
	{
		// if (lua_istable(L, 1) && lua_gettop(L) == 1)
		// {
		// 	lua_rawgeti(L, 1, 1);
		// 	lua_rawgeti(L, 1, 2);
		// 	lua_rawgeti(L, 1, 3);
		// 	lua_remove(L, 1);
		// 	if (lua_isnil(L, 3))
		// 		lua_pop(L, 1);
		// }

		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		uintptr_t ActorInstance = *(uintptr_t *)lua_touserdata(L, 1);
		if (!ActorInstance)
			luaL_error(L, "%s", OBF("invalid argument #1 to 'run_on_actor' (Actor expected)"));

		const char *ClassName = GetClassName(ActorInstance);

		if (inline_strcmp(ClassName, OBF("Actor")))
			luaL_error(L, "%s", OBF("invalid argument #1 to 'run_on_actor' (Actor expected)"));

		int Id = -1;
		if (lua_gettop(L) == 3 && lua_isnumber(L, 3))
		{
			Id = lua_tointeger(L, 3);
			auto ChannelIt = CommunicationChannelMap.find(Id);
			if (ChannelIt == CommunicationChannelMap.end() || !ChannelIt->second)
				luaL_error(L, "%s", OBF("invalid argument #3 to 'run_on_actor' (provided communication channel not found)"));
		}

		std::string Source = lua_tostring(L, 2);

		if (Id != -1)
			lua_remove(L, 3);
		lua_remove(L, 2);
		lua_remove(L, 1);

		int Arguments = lua_gettop(L);

		const uintptr_t CurrentScriptContext = ScriptContext.load();
		uintptr_t *Actor = Offsets::ActorLookup((uintptr_t *)(CurrentScriptContext + Offsets::StateOffset + Offsets::ActorMapOffset), &ActorInstance);

		if (!Actor)
			luaL_error(L, "%s", OBF("run_on_actor failed to run on provided actor, linked thread does not exist"));

		lua_State *Thread = GetDecryptedGlobalState(Actor[3]);
		lua_State *New = lua_newthread(Thread);
		lua_ref(Thread, -1);
		lua_pop(Thread, 1);
		New->userdata->actor = ActorInstance;
		luaL_sandboxthread(New);
		SetIdentity(New, 8);
		LoadEnvironment(New);

		if (!OurThreadCaller(New))
		{
			OpiumwareThreads.insert(New->gt);
			lua_getglobal(New, OBF("game"));
			luaL_getmetafield(New, -1, OBF("__namecall"));
			Closure *Namecall = clvalue(luaA_toobject(New, -1));
			if (!OldActorNamecallHook)
				OldActorNamecallHook = Namecall->c.f;
			Namecall->c.f = ActorNamecallHook;
			lua_pop(New, 2);

			lua_getglobal(New, OBF("game"));
			luaL_getmetafield(New, -1, OBF("__index"));
			Closure *Index = clvalue(luaA_toobject(New, -1));
			if (!OldActorIndexHook)
				OldActorIndexHook = Index->c.f;
			Index->c.f = ActorIndexHook;
			lua_pop(New, 2);

		}

		bool Res = Execution::Execute(New, Init);
		if (Res == false)
			luaL_error(L, "%s", OBF("run_on_actor failed to execute init script"));

		std::string Bytecode = Execution::CompileScript(Source);
		int LoadResult1 = luau_load(New, OBF("=run_on_actor"), Bytecode.data(), Bytecode.size(), 0);
		if (LoadResult1 != LUA_OK)
			luaL_error(L, OBF("run_on_actor failed: %s"), lua_tostring(New, -1));

		SetProtoCapabilities(clvalue(luaA_toobject(New, -1))->l.p);

		for (int i = 1; i <= Arguments; i++)
			pushargs(L, New, i, 0);

		int Status = lua_resume(New, L, Arguments);
		if (Status == LUA_ERRRUN)
		{
			Offsets::Print(2, OBF("Exception during yielding: %s"), lua_tostring(New, -1));
			lua_pop(New, 1);
		}
		return 0;
	}

	int checkparallel(lua_State *L)
	{
		lua_State *CurrentMainThread = MainThread.load();
		lua_pushboolean(L, L->userdata->actor && CurrentMainThread && L->global->mainthread != CurrentMainThread->global->mainthread);
		return 1;
	}
}
