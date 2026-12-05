// clang-format off

std::unordered_map<Structures::SlotBase *, Structures::SignalConnectionBridge> ConnectionTable;

int EmptyConnectionHandler(lua_State *L)
{
	std::string Key = lua_tostring(L, 2);
	if (Key == OBF("Enabled") || Key == OBF("ForeignState"))
	{
		lua_pushboolean(L, true);
	}
	else if (Key == OBF("LuaConnection") || Key == OBF("OnceConnection") || Key == OBF("WaitConnection"))
	{
		lua_pushboolean(L, false);
	}
	else if (Key == OBF("Fire") || Key == OBF("Defer") || Key == OBF("Disable") || Key == OBF("Enable") || Key == OBF("Disconnect"))
	{
		lua_pushcclosure(L, [](lua_State *) -> int { 
			return 0; 
		}, nullptr, 0);
	}
	else if (Key == OBF("Thread") || Key == OBF("Function"))
	{
		lua_pushnil(L);
	}
	return 1;
}

int ConnectionHandler(lua_State *L)
{
	Structures::SignalConnectionBridge *Connection = (Structures::SignalConnectionBridge *)lua_touserdata(L, 1);
	const char *KeyC = lua_tostring(L, 2);
	if (!KeyC)
	{
		lua_pushnil(L);
		return 1;
	}
	std::string Key(KeyC);

	if (!IsValidPointer(Connection))
		return EmptyConnectionHandler(L);

	Structures::SlotBase *Signal = Connection->Signal;
	
	if (!IsValidPointer(Signal))
		return EmptyConnectionHandler(L);

	Structures::ConnectionData *Data = IsValidPointer(Signal->Data) ? Signal->Data : nullptr;
	Structures::FunctionScriptSlot *FunctionScriptSlot = Signal->FunctionScriptSlot;
	bool ForeignState = !Data;
	if (!IsValidPointer(FunctionScriptSlot)) {
		FunctionScriptSlot = nullptr;
	}
	bool TouchedConnection = FunctionScriptSlot && (!ForeignState && ((uintptr_t)FunctionScriptSlot - 0x20 == (uintptr_t)Signal->FunctionScriptSlotRefCount));
	Structures::LiveThreadRef *LuaConnectionSlot = nullptr;
	bool WaitConnection = false;
	bool OnceConnection = (Data && Data->IsOnce || FunctionScriptSlot && FunctionScriptSlot->IsOnce);

	if (!ForeignState)
	{
		WaitConnection = Data->LuaConnectionSlot == nullptr;
		if (!WaitConnection)
		{
			if (!IsValidPointer(Data->LuaConnectionSlot))
				ForeignState = true;
			else
				LuaConnectionSlot = Data->LuaConnectionSlot;
		}
	}

	if (!ForeignState && LuaConnectionSlot && !WaitConnection)
	{
		lua_getref(L, LuaConnectionSlot->ThreadRef);
		if (!lua_isthread(L, -1))
		{
			lua_pop(L, 1);
			ForeignState = true;
		}
		else
		{
			lua_State *Thread = lua_tothread(L, -1);
			lua_pop(L, 1);
			ForeignState = L->global != Thread->global || L->global->mainthread != Thread->global->mainthread;
		}
	}

	if (Key == OBF("Enabled"))
		return lua_pushboolean(L, Signal && Signal->State != 0), 1;
	if (Key == OBF("ForeignState"))
		return lua_pushboolean(L, (TouchedConnection || WaitConnection || OnceConnection) ? false : ForeignState), 1;
	if (Key == OBF("OnceConnection"))
		return lua_pushboolean(L, (OnceConnection)), 1;
	if (Key == OBF("WaitConnection"))
		return lua_pushboolean(L, (TouchedConnection && FunctionScriptSlot && FunctionScriptSlot->LuaConnectionSlot == nullptr) || WaitConnection), 1;
	if (Key == OBF("TouchedConnection"))
		return lua_pushboolean(L, TouchedConnection), 1;

	if (Key == OBF("LuaConnection"))
	{
		if (TouchedConnection) 
			return lua_pushboolean(L, true), 1;

		if (WaitConnection)
		{
			Structures::LiveThreadRef *CSlot = Data->WaitConnectionSlot;

			if (IsValidPointer(CSlot) && CSlot->ThreadRef) {
				lua_getref(L, CSlot->ThreadRef);
				if (!lua_isthread(L, -1))
				{
					lua_pop(L, 1);
					return lua_pushboolean(L, false), 1;
				}
				lua_pop(L, 1);
				return lua_pushboolean(L, true), 1;
			}

			return lua_pushboolean(L, false), 1;
		}

		if (Data && Data->IsOnce) {
			Structures::LiveThreadRef *LSlot = LuaConnectionSlot;
			if (IsValidPointer(LSlot) && LSlot->FunctionRef && LSlot->ThreadRef) 
				return lua_pushboolean(L, true), 1;

			return lua_pushboolean(L, false), 1;
		}

		if (FunctionScriptSlot && FunctionScriptSlot->IsOnce) {
			Structures::LiveThreadRef *LSlot = FunctionScriptSlot->LuaConnectionSlot;

			if (IsValidPointer(LSlot) && LSlot->FunctionRef && LSlot->ThreadRef) {
				lua_getref(L, LSlot->FunctionRef);
				if (!lua_isfunction(L, -1))
				{
					lua_pop(L, 1);
					return lua_pushboolean(L, false), 1;
				}
				lua_pop(L, 1);

				lua_getref(L, LSlot->ThreadRef);
				if (!lua_isthread(L, -1))
				{
					lua_pop(L, 1);
					return lua_pushboolean(L, false), 1;
				}
				lua_pop(L, 1);
				return lua_pushboolean(L, true), 1;
			}

			return lua_pushboolean(L, false), 1;
		}

		if (ForeignState || !LuaConnectionSlot)
			return lua_pushboolean(L, false), 1;

		lua_getref(L, LuaConnectionSlot->FunctionRef);

		bool Result = !iscfunction(luaA_toobject(L, -1));
		lua_pop(L, 1);

		lua_pushboolean(L, Result);
		return 1;
	}

	Structures::LiveThreadRef *ActiveRef = nullptr;
	int ThreadRef = 0;
	int FuncRef = 0;

	if (TouchedConnection && FunctionScriptSlot)
	{
		if (FunctionScriptSlot->LuaConnectionSlot == nullptr)
		{
			ActiveRef = FunctionScriptSlot->WaitConnectionSlot;
			if (ActiveRef)
				ThreadRef = ActiveRef->ThreadRef;
		}
		else
		{
			ActiveRef = FunctionScriptSlot->LuaConnectionSlot;
			if (ActiveRef)
			{
				FuncRef = ActiveRef->FunctionRef;
				ThreadRef = ActiveRef->ThreadRef;
			}
		}
	} else if (WaitConnection && Data)
	{	
		ActiveRef = Data->WaitConnectionSlot;
		if (ActiveRef)
			ThreadRef = ActiveRef->ThreadRef;
	}
	else if (!ForeignState && LuaConnectionSlot)
	{
		ActiveRef = LuaConnectionSlot;
		if (ActiveRef)
		{
			FuncRef = LuaConnectionSlot->FunctionRef;
			ThreadRef = LuaConnectionSlot->ThreadRef;
		}
	}
	
	if (Key == OBF("Thread") && ActiveRef)
	{
		lua_getref(L, ThreadRef);
		if (!lua_isthread(L, -1))
		{
			lua_pop(L, 1);
			lua_pushnil(L);
		}
		return 1;
	}

	if ((Key == OBF("Fire") || Key == OBF("Defer")) && ActiveRef)
	{
		if (FuncRef)
		{
			lua_pushinteger(L, FuncRef);
			lua_pushstring(L, KeyC);
			lua_pushboolean(L, OnceConnection);
			lua_pushlightuserdata(L, Connection);
			lua_pushcclosure(L, [](lua_State *L) -> int { 
				lua_remove(L, 1);
				const int FuncRef = lua_tointeger(L, lua_upvalueindex(1));
				const char *Key = lua_tostring(L, lua_upvalueindex(2)); 
				bool IsOnce = lua_toboolean(L, lua_upvalueindex(3));
				Structures::SignalConnectionBridge* Connection = (Structures::SignalConnectionBridge*)lua_touserdata(L, lua_upvalueindex(4));
				lua_getref(L, FuncRef);
				if (!lua_isfunction(L, -1))
				{
					lua_pop(L, 1);
					return 0;
				}
				lua_insert(L, 1);
				if (!inline_strcmp(Key, OBF("Fire")))
					Offsets::Spawn(L);
				else 
					Offsets::Defer(L);
					
				if (IsOnce)
				{ 
					Connection->State = 0;
					Connection->Signal->State = 0;
					// void (*Disconnect)(Structures::SlotBase**) = reinterpret_cast<void (*)(Structures::SlotBase**)>(Offsets::Disconnect_);
					// Disconnect(&Connection->Signal);
				}
				
				return 0;
			}, nullptr, 4);
			return 1;
		}
		else
		{
			if (!ThreadRef)
			{
				lua_pushcclosure(L, [](lua_State *L) -> int {
					return 0;
				}, nullptr, 0);
				return 1;
			}

			lua_pushinteger(L, ThreadRef);
			lua_pushcclosure(L, [](lua_State *L) -> int { 
				lua_remove(L, 1); 
				const int ThreadRef = lua_tointeger(L, lua_upvalueindex(1));
				lua_getref(L, ThreadRef);
				if (!lua_isthread(L, -1))
				{
					lua_pop(L, 1);
					return 0;
				}

				lua_State *Thread = lua_tothread(L, -1);
				lua_pop(L, 1);
				int Status = lua_resume(Thread, nullptr, 0); 
				if (Status == LUA_ERRRUN) { 
					Offsets::Print(2, OBF("Exception during yielding: %s"), lua_tostring(Thread, -1)); 
					lua_pop(Thread, 1); 
				}
				return 0; 
			}, nullptr, 1);
			return 1;
		}
	}
	if (Key == OBF("Function") && FuncRef)
	{
		lua_getref(L, FuncRef);
		if (!lua_isfunction(L, -1))
		{
			lua_pop(L, 1);
			lua_pushcclosure(L, [](lua_State *) -> int { 
				return 0; 
			}, nullptr, 0);
		}
		return 1;
	}

	if (Key == OBF("Enable"))
	{
		lua_pushcclosure(L, [](lua_State *L) -> int { 
			Structures::SignalConnectionBridge* C = (Structures::SignalConnectionBridge*)lua_touserdata(L, 1); 
			if (IsValidPointer(C) && C->Signal && C->State) 
				C->Signal->State = C->State; 
			return 0; 
		}, nullptr, 0);
		return 1;
	}

	if (Key == OBF("Disable"))
	{
		lua_pushcclosure(L, [](lua_State *L) -> int{ 
			Structures::SignalConnectionBridge* C = (Structures::SignalConnectionBridge*)lua_touserdata(L, 1);
			if (IsValidPointer(C) && C->Signal && C->Signal->State) { 
				C->State = C->Signal->State; 
				C->Signal->State = 0; 
			} 
			return 0;
		}, nullptr, 0);
		return 1;
	}
	if (Key == OBF("Disconnect"))
	{
		lua_pushcclosure(L, [](lua_State *L) -> int{ 
			Structures::SignalConnectionBridge* C = (Structures::SignalConnectionBridge*)lua_touserdata(L, 1);
			if (IsValidPointer(C)) { 
				C->Signal->State = 0; 
				C->State = 0; 
			} 
			return 0; 
		}, nullptr, 0);
		return 1;
	}

	lua_pushnil(L);
	return 1;
}
// clang-format on 

namespace Signals
{
	int getconnections(lua_State *L)
	{
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		
		if (inline_strcmp(luaL_typename(L, 1), OBF("RBXScriptSignal")) != 0)
			luaL_error(L, "%s", OBF("getconnections only accepts a RBXScriptSignal"));

		if (!lua_getmetatable(L, 1))
			luaL_error(L, "%s", OBF("invalid signal provided"));
		lua_pop(L, 1);

		lua_getfield(L, 1, OBF("Connect"));
		if (lua_isnil(L, -1))
			luaL_error(L, "%s", OBF("invalid signal provided"));

		lua_pushvalue(L, 1);
		lua_pushcclosure(L, [](lua_State *L) -> int
						 { return 0; }, nullptr, 0);
		int Result = lua_pcall(L, 2, 1, 0);

		if (Result == LUA_ERRRUN || !lua_isuserdata(L, -1))
		{
			lua_newtable(L);
			lua_pushcfunction(L, EmptyConnectionHandler, nullptr);
			lua_setfield(L, -2, OBF("__index"));

			lua_pushstring(L, OBF("RBXScriptConnection"));
			lua_setfield(L, -2, OBF("__type"));
			lua_setmetatable(L, -2);
			return 1;
		}
		uintptr_t Userdata = *(uintptr_t *)lua_touserdata(L, -1);
		if (!IsValidPointer((void *)Userdata))
		{
			lua_newtable(L);
			lua_pushcfunction(L, EmptyConnectionHandler, nullptr);
			lua_setfield(L, -2, OBF("__index"));

			lua_pushstring(L, OBF("RBXScriptConnection"));
			lua_setfield(L, -2, OBF("__type"));
			lua_setmetatable(L, -2);
			return 1;
		}
		Structures::SlotBase *Signal = (Structures::SlotBase *)Userdata;

		if (!IsValidPointer((void *)Signal))
		{
			lua_newtable(L);
			lua_pushcfunction(L, EmptyConnectionHandler, nullptr);
			lua_setfield(L, -2, OBF("__index"));
			lua_pushstring(L, OBF("RBXScriptConnection"));
			lua_setfield(L, -2, OBF("__type"));
			lua_setmetatable(L, -2);
			return 1;
		}

		Signal = Signal->Next;

		lua_newtable(L);

		int Index = 1;

		while (Signal)
		{
			if (Signal->State == 0) {
				Signal = Signal->Next;
				continue;
			}
			Structures::SignalConnectionBridge NewConnection;
			if (!ConnectionTable.count(Signal))
			{
				NewConnection.Signal = Signal;
				NewConnection.Root = (uintptr_t)Signal;
				NewConnection.State = Signal->State;
				ConnectionTable[Signal] = NewConnection;
			}

			Structures::SignalConnectionBridge *Connection = (Structures::SignalConnectionBridge *)lua_newuserdata(L, sizeof(Structures::SignalConnectionBridge));
			*Connection = ConnectionTable[Signal];
			
			lua_newtable(L);
			lua_pushcclosure(L, ConnectionHandler, nullptr, 0);
			lua_setfield(L, -2, OBF("__index"));

			lua_pushstring(L, OBF("RBXScriptConnection"));
			lua_setfield(L, -2, OBF("__type"));
			lua_setmetatable(L, -2);

			lua_rawseti(L, -2, Index++);
			Signal = Signal->Next;
		}

		lua_getfield(L, -2, OBF("Disconnect"));
		lua_pushvalue(L, -3);
		int Status = lua_pcall(L, 1, 0, 0);
        if (Status != LUA_OK)
			luaL_error(L, "%s", OBF("failed to disconnect signal"));
		return 1;
	}

	// int hooksignal(lua_State* L) // CRASH ON LEAVE
	// {
	// 	lua_checkany(L, 1);
	// 	luaL_argexpected(L, lua_isfunction(L, 2), 1, OBF("function"));

	// 	if (!lua_getmetatable(L, 1))
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));
	// 	lua_pop(L, 1);

	// 	lua_getfield(L, 1, OBF("Connect"));
	// 	if (lua_isnil(L, -1))
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));

	// 	lua_pushvalue(L, 1);
	// 	lua_pushcclosure(L, [](lua_State *L) -> int
	// 					 { return 0; }, nullptr, 0);
	// 	int result = lua_pcall(L, 2, 1, 0);

	// 	if (result == LUA_ERRRUN || !lua_isuserdata(L, -1))
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));
		
	// 	uintptr_t Userdata = *(uintptr_t *)lua_touserdata(L, -1);
	// 	if (!IsValidPointer((void *)Userdata))
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));

	// 	if (!RBXScriptConnectionTag)
    //     	RBXScriptConnectionTag = lua_userdatatag(L, -1);
	// 	Structures::SlotBase *Signal = (Structures::SlotBase *)Userdata;

	// 	if (!IsValidPointer((void *)Signal))
	// 	{
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));
	// 		return 1;
	// 	}

	// 	Signal = Signal->Next;

	// 	int CallbackRef = lua_ref(L, 2);
	// 	int ConnectionIndex = 1;

	// 	while (Signal)
	// 	{
	// 		std::vector<Structures::LiveThreadRef*> Slots;

	// 		if (IsValidPointer(Signal->Data) && Signal->Data->IsNonWaitConnection)
	// 		{
	// 			Slots.push_back(Signal->Data->LuaConnectionSlot);
	// 		}

	// 		if (IsValidPointer(Signal->FunctionScriptSlot) && (Signal->FunctionScriptSlot->LuaConnectionSlot || Signal->FunctionScriptSlot->IsOnce))
	// 		{
	// 			Slots.push_back(Signal->FunctionScriptSlot->LuaConnectionSlot);
	// 		}

	// 		for (auto* Slot : Slots)
	// 		{
	// 			if (!Slot || !IsValidPointer(Slot)) 
	// 			{
	// 				continue;
	// 			}

	// 			if (!Slot->FunctionRef)
	// 			{
	// 				continue;
	// 			}

	// 			lua_getref(L, Slot->FunctionRef);
	// 			if (!lua_isfunction(L, -1)) {
	// 				lua_pop(L, 1);
	// 				continue;
	// 			} 

	// 			if (SignalHookMap.find(Slot) == SignalHookMap.end())
	// 			{
	// 				SignalHookMap[Slot] = Slot->FunctionRef;
	// 			}

	// 			int OriginalRef = Slot->FunctionRef;

	// 			lua_getref(L, CallbackRef);
	// 			lua_getref(L, OriginalRef);
	// 			lua_pushinteger(L, ConnectionIndex);
	// 			lua_pushlightuserdata(L, Signal);

	// 			lua_pushcclosure(L, [](lua_State* L) -> int
	// 			{
	// 				int ArgCount = lua_gettop(L);

	// 				if (!lua_isfunction(L, lua_upvalueindex(1)))
	// 					return 0;

	// 				lua_newtable(L);
	// 				lua_newtable(L);
	// 				lua_pushstring(L, OBF("__mode"));
	// 				lua_pushstring(L, OBF("kvs"));
	// 				lua_rawset(L, -3);
	// 				lua_setmetatable(L, -2); 
	// 				lua_pushvalue(L, lua_upvalueindex(2));
	// 				lua_setfield(L, -2, OBF("Function"));
	// 				lua_pushvalue(L, lua_upvalueindex(3));
	// 				lua_setfield(L, -2, OBF("Index"));
	// 				lua_pushlightuserdata(L, lua_touserdata(L, lua_upvalueindex(4)));
	// 				lua_setfield(L, -2, OBF("Connection"));

	// 				lua_pushvalue(L, lua_upvalueindex(1));
	// 				lua_insert(L, 1);
	// 				lua_insert(L, 2);
	// 				int status = lua_pcall(L, ArgCount + 1, LUA_MULTRET, 0);
	// 				if (status != LUA_OK)
	// 					return 0;

	// 				lua_remove(L, 1);
	// 				int Args = lua_gettop(L);
	// 				lua_pushvalue(L, lua_upvalueindex(2));
	// 				lua_insert(L, 1);
	// 				lua_pcall(L, Args, 0, 0);

	// 				return 0;
	// 			}, nullptr, 4);

	// 			Slot->FunctionRef = lua_ref(L, -1);
	// 			lua_pop(L, 5);
	// 		}

	// 		ConnectionIndex++;
	// 		Signal = Signal->Next;
	// 	}

	// 	lua_pop(L, 1);
	// 	return 0;
	// }

	// int restoresignal(lua_State *L)
	// {
	// 	lua_checkany(L, 1);

	// 	if (!lua_getmetatable(L, 1))
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));
	// 	lua_pop(L, 1);

	// 	lua_getfield(L, 1, OBF("Connect"));
	// 	if (lua_isnil(L, -1))
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));

	// 	lua_pushvalue(L, 1);
	// 	lua_pushcclosure(L, [](lua_State *L) -> int { return 0; }, nullptr, 0);
	// 	int success = lua_pcall(L, 2, 1, 0);

	// 	Structures::SlotBase *Signal = *(Structures::SlotBase **)lua_touserdata(L, -1);
	// 	if (success == LUA_ERRRUN || !IsValidPointer((void *)Signal))
	// 	{
	// 		return 0;
	// 	}

	// 	Signal = Signal->Next;

	// 	while (Signal)
	// 	{
	// 		std::vector<Structures::LiveThreadRef*> Slots;

	// 		if (IsValidPointer(Signal->Data) && Signal->Data->IsNonWaitConnection)
	// 			Slots.push_back(Signal->Data->LuaConnectionSlot);

	// 		if (IsValidPointer(Signal->FunctionScriptSlot) && (Signal->FunctionScriptSlot->LuaConnectionSlot || Signal->FunctionScriptSlot->IsOnce))
	// 			Slots.push_back(Signal->FunctionScriptSlot->LuaConnectionSlot);

	// 		for (auto* Slot : Slots)
	// 		{
	// 			auto it = SignalHookMap.find(Slot);
	// 			if (it != SignalHookMap.end())
	// 			{
	// 				Slot->FunctionRef = it->second;
	// 				SignalHookMap.erase(it);
	// 			}
	// 		}

	// 		Signal = Signal->Next;
	// 	}
	// 	return 0;
	// }

	// int issignalhooked(lua_State *L)
	// {
	// 	lua_checkany(L, 1);

	// 	if (!lua_getmetatable(L, 1))
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));

	// 	lua_pop(L, 1);

	// 	lua_getfield(L, 1, OBF("Connect"));
	// 	if (lua_isnil(L, -1))
	// 		luaL_error(L, "%s", OBF("invalid signal provided"));

	// 	lua_pushvalue(L, 1);
	// 	lua_pushcclosure(L, [](lua_State *L) -> int
	// 					 { return 0; }, nullptr, 0);
	// 	lua_pcall(L, 2, 1, 0);

	// 	Structures::SlotBase *Signal = *(Structures::SlotBase **)lua_touserdata(L, -1);
	// 	if (!IsValidPointer((void *)Signal))
	// 	{
	// 		lua_pop(L, 1);
	// 		lua_pushboolean(L, false);
	// 		return 1;
	// 	}

	// 	Signal = Signal->Next;

	// 	while (Signal)
	// 	{
	// 		Structures::LiveThreadRef *ConnectionSignal = Signal->Data->LuaConnectionSlot;

	// 		auto it = SignalHookMap.find(ConnectionSignal);
	// 		if (it != SignalHookMap.end())
	// 		{
	// 			if (ConnectionSignal->FunctionRef != it->second)
	// 			{
	// 				lua_pushboolean(L, true);
	// 				return 1;
	// 			}
	// 		}

	// 		Signal = Signal->Next;
	// 	}

	// 	lua_pushboolean(L, false);
	// 	return 1;
	// }

	int firesignal(lua_State *L)
	{
		int Arguments = lua_gettop(L);
		getconnections(L);
		if (!lua_istable(L, -1))
			luaL_error(L, "%s", OBF("firesignal cannot fire a C signal; use replicatesignal"));
            
		if (luaH_getn(hvalue(luaA_toobject(L, -1))) == 0)
			return 0;

		lua_pushnil(L);
		while (lua_next(L, -2))
		{
			lua_getfield(L, -1, OBF("ForeignState"));
			if (lua_toboolean(L, -1))
				luaL_error(L, "%s", OBF("firesignal cannot fire a C signal"));

			lua_pop(L, 1);

			lua_getfield(L, -1, OBF("Fire"));
			for (int i = 1; i <= Arguments; i++)
				lua_pushvalue(L, i);

			int Status = lua_pcall(L, Arguments, 0, 0);
			if (Status != LUA_OK)
				lua_pop(L, 1);
			lua_pop(L, 1);
		}

		return 0;
	}

	int defersignal(lua_State *L)
	{
		int Arguments = lua_gettop(L);
		getconnections(L);
		if (!lua_istable(L, -1))
			luaL_error(L, "%s", OBF("defersignal cannot defer a C signal"));
            
		if (luaH_getn(hvalue(luaA_toobject(L, -1))) == 0)
			return 0;

		lua_pushnil(L);
		while (lua_next(L, -2))
		{
			lua_getfield(L, -1, OBF("ForeignState"));
			if (lua_toboolean(L, -1))
				luaL_error(L, "%s", OBF("defersignal cannot defer a C signal"));

			lua_pop(L, 1);

			lua_getfield(L, -1, OBF("Defer"));
			for (int i = 1; i <= Arguments; i++)
				lua_pushvalue(L, i);

			int Status = lua_pcall(L, Arguments, 0, 0);
			if (Status != LUA_OK)
				lua_pop(L, 1);
			lua_pop(L, 1);
		}

		return 0;
	}

	int cansignalreplicate(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		if (inline_strcmp(luaL_typename(L, 1), OBF("RBXScriptSignal")) != 0)
		{
			lua_pushboolean(L, false);
			return 1;
		}
		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
    	uintptr_t Descriptor = *(uintptr_t *)Instance;

		lua_getglobal(L, OBF("game"));
		lua_getfield(L, -1, OBF("GetService"));
		lua_pushvalue(L, -2);
		lua_pushstring(L, OBF("NetworkClient"));
		int Status3 = lua_pcall(L, 2, 1, 0);
		if (Status3 != LUA_OK)
            luaL_error(L, "%s", OBF("failed to check signal"));
		if (!lua_isuserdata(L, -1))
		{
			lua_pushboolean(L, false);
			return 1;
		}
		lua_getfield(L, -1, OBF("ClientReplicator"));
		if (!lua_isuserdata(L, -1))
		{
			lua_pushboolean(L, false);
			return 1;
		}
		uintptr_t Replicator = *(uintptr_t *)(lua_touserdata(L, -1));
		lua_pop(L, 2);

		if (!Replicator)
		{
			lua_pushboolean(L, false);
			return 1;
		}

	    uintptr_t OwningInstance = *(uintptr_t *)(Instance + 0x18); // eventdescriptor->owner
		lua_pushboolean(L, Offsets::IsLegalSendEvent(Replicator, OwningInstance, Descriptor));
		return 1;
	}

	int getsignalargumentsinfo(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		if (inline_strcmp(luaL_typename(L, 1), OBF("RBXScriptSignal")) != 0)
			luaL_error(L, "%s", OBF("getsignalarguments only accepts a RBXScriptSignal"));
		
		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		uintptr_t Descriptor = *(uintptr_t *)Instance;
		uintptr_t Signature = *(uintptr_t *)(Descriptor + Offsets::DescriptorSignature);
		std::vector<std::pair<std::string*, Structures::Type*>> Info;

		for (uintptr_t Ptr = Signature; IsValidPointerOld((void *)Ptr); Ptr += Offsets::DescriptorIterator)
		{
			Structures::Type *Type = *(Structures::Type **)(Ptr + 0x8);
			if (!Type || !IsValidPointerOld(Type))
				break;
			std::string *Name = *(std::string **)Ptr;
			if (!IsValidPointerOld(Name))
				break;
			
			Info.emplace_back(Name, Type);
		}

		int index = 1;
		lua_newtable(L);
    	for (const auto& [Name, Type] : Info)
		{
			lua_newtable(L); 

			lua_pushstring(L, OBF("Name"));
			const char* str = (!Name || Name->empty()) ? OBF("Unknown") : Name->c_str();
			size_t size = (!Name || Name->empty()) ? strlen(str) : Name->size();
			lua_pushlstring(L, str, size);
			lua_rawset(L, -3);
			
			lua_pushstring(L, OBF("Type"));
			lua_pushlstring(L, Type->Name.c_str(), Type->Name.size());
			lua_rawset(L, -3);

			lua_rawseti(L, -2, index++);
		}

		return 1;
	}

	int getsignalarguments(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		if (inline_strcmp(luaL_typename(L, 1), OBF("RBXScriptSignal")) != 0)
			luaL_error(L, "%s", OBF("getsignalarguments only accepts a RBXScriptSignal"));
		
		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		uintptr_t Descriptor = *(uintptr_t *)Instance;
		/*
		EventSource* src = *(EventSource**)lua_touserdata(L, 1);
		EventDescriptor* desc = src->descriptor;*/
		std::vector<Structures::Type *> ExpectedTypes;
		uintptr_t Signature = *(uintptr_t *)(Descriptor + Offsets::DescriptorSignature);
		
		for (uintptr_t Ptr = Signature + 0x8; IsValidPointerOld((void *)Ptr); Ptr += Offsets::DescriptorIterator)
		{
			Structures::Type *Type = *(Structures::Type **)Ptr;
			if (!Type || !IsValidPointerOld((void *)Type))
				break;

			ExpectedTypes.push_back(Type);
		}

		lua_newtable(L);
    	for (size_t i = 0; i < ExpectedTypes.size(); i++)
		{
			Structures::Type *Expected = ExpectedTypes[i];
			lua_pushlstring(L, Expected->Name.c_str(), Expected->Name.size());
			lua_rawseti(L, -2, i + 1);
		}

		return 1;
	}

	// clang-format off
	int replicatesignal(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		if (inline_strcmp(luaL_typename(L, 1), OBF("RBXScriptSignal")) != 0)
			luaL_error(L, "%s", OBF("replicatesignal only accepts a RBXScriptSignal"));

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		uintptr_t Descriptor = *(uintptr_t *)Instance;
		int Arguments = lua_gettop(L);

		lua_getglobal(L, OBF("cansignalreplicate"));
		lua_pushvalue(L, 1);
		int status = lua_pcall(L, 1, 1, 0);
		if (status == LUA_ERRRUN || !lua_toboolean(L, -1)) 
			luaL_error(L, "%s", OBF("signal does not replicate"));
		lua_pop(L, 1);
		
		uintptr_t Signature = *(uintptr_t *)(Descriptor + Offsets::DescriptorSignature);
		std::vector<Structures::Type *> ExpectedTypes;

		for (uintptr_t Ptr = Signature + 0x8; IsValidPointerOld((void *)Ptr); Ptr += Offsets::DescriptorIterator)
		{
			Structures::Type *Type = *(Structures::Type **)Ptr;
			if (!Type || !IsValidPointerOld((void *)Type))
				break;

			ExpectedTypes.push_back(Type);
		}

		int TotalArgs = Arguments - 1;
		if (TotalArgs != (int)ExpectedTypes.size())
			luaL_error(L, OBF("%i arguments required, got %i"), ExpectedTypes.size(), TotalArgs);

		std::vector<Structures::Variant> ArgValues;
		ArgValues.reserve(TotalArgs);

		auto CastInt = reinterpret_cast<uintptr_t (*)(Structures::Variant*)>(Offsets::CastInt_);
  	 	auto CastInt64 = reinterpret_cast<uintptr_t (*)(Structures::Variant*)>(Offsets::CastInt64_);
  		auto CastFloat = reinterpret_cast<uintptr_t (*)(Structures::Variant*)>(Offsets::CastFloat_);

		for (int i = 2; i <= Arguments; i++)
		{
			Structures::Variant Value = {};
			Offsets::GetArguments(L, i, &Value, true, 0);
			Structures::Type *Expected = ExpectedTypes[i - 2];
			if (Value.Type != Expected)
			{
				try
				{
					if (lua_isnumber(L, i) || lua_isboolean(L, i))
					{
						if (Expected->Name == OBF("float"))
							CastFloat(&Value);
						else if (Expected->Name == OBF("int"))
							CastInt(&Value);
						else if (Expected->Name == OBF("int64"))
							CastInt64(&Value);
					}
				}
				catch (...)
				{}
			}
			ArgValues.push_back(Value);
		}

		Structures::EventSource::RemoteEventInvocationTargetOptions Options = {};
		Options.Target = nullptr;
		Options.IsExcludeTarget = Structures::EventSource::OnlyTarget;

		uintptr_t OwningInstance = *(uintptr_t *)(Instance + 0x18);
		uintptr_t Vftable = *(uintptr_t *)OwningInstance;
		void (*RaiseEventInvocation)(uintptr_t, uintptr_t, std::vector<Structures::Variant> *, Structures::EventSource::RemoteEventInvocationTargetOptions *) = *(void (**)(uintptr_t, uintptr_t, std::vector<Structures::Variant> *, Structures::EventSource::RemoteEventInvocationTargetOptions *))(Vftable + 0x20); // EventDescriptor * 2nd
		RaiseEventInvocation(OwningInstance, Descriptor, &ArgValues, &Options);
		return 0;
	}

	int getsignalwhitelist(lua_State *L)
	{
		lua_getglobal(L, OBF("game"));
		lua_getfield(L, -1, OBF("GetService"));
		lua_pushvalue(L, -2);
		lua_pushstring(L, OBF("NetworkClient"));
		int Status3 = lua_pcall(L, 2, 1, 0);
		if (Status3 != LUA_OK)
            luaL_error(L, "%s", OBF("failed to get signal whitelist"));
		if (!lua_isuserdata(L, -1))
		{
			lua_pushboolean(L, false);
			return 1;
		}
		lua_getfield(L, -1, OBF("ClientReplicator"));
		if (!lua_isuserdata(L, -1))
		{
			lua_pushboolean(L, false);
			return 1;
		}
		uintptr_t Replicator = *(uintptr_t *)lua_touserdata(L, -1);
		lua_pop(L, 2);

		if (!Replicator)
		{
			lua_pushboolean(L, false);
			return 1;
		}

		uintptr_t Filter = *(uintptr_t *)(Replicator + Offsets::Filter); // islegalsendevent
    	if (!Filter)
			luaL_error(L, "%s", OBF("invalid filter"));
 
		uintptr_t WhiteListShared = *(uintptr_t *)(Filter + 0x38);  //filterevent
		if (!WhiteListShared)
			luaL_error(L, "%s", OBF("invalid whitelist"));

		uintptr_t Buckets = *(uintptr_t *)WhiteListShared;
		uintptr_t BucketCount = *(uintptr_t *)(WhiteListShared + 0x8);
		uintptr_t BucketsSize = *(uintptr_t *)(WhiteListShared + 0x10);

		if (!Buckets || BucketCount == 0 || BucketsSize == 0)
			luaL_error(L, "%s", OBF("invalid buckets"));
		
		lua_newtable(L);
		int index = 1;

		for (uintptr_t i = 0; i < BucketCount; i++)
		{
			uintptr_t bucket = Buckets + (i * 0x8);
			uintptr_t first = *(uintptr_t *)bucket;

			if (!first)
				continue;

			uintptr_t node = *(uintptr_t *)first;
			if (!node)
				continue;

			while (node)
			{
				uintptr_t next = *(uintptr_t *)node;
				uintptr_t descriptor = *(uintptr_t *)(node + 0x10); // const RBX::Reflection::MemberDescriptor *const first;
				int mode = *(int*)(node + 0x18); // RBX::Network::StrictNetworkFilter::WhiteListItem second;

				if (descriptor && mode != 0)
				{
					Structures::MemberDescriptor* MemberDescriptor = (Structures::MemberDescriptor*)descriptor;
					std::string EventName = MemberDescriptor->category; 
					std::string Parent = MemberDescriptor->ClassDescriptor->ClassName; 
						
					lua_newtable(L);

					lua_pushstring(L, OBF("Event"));
					lua_pushlstring(L, EventName.c_str(), EventName.size());
					lua_rawset(L, -3);

					lua_pushstring(L, OBF("Parent"));
					lua_pushlstring(L, Parent.c_str(), Parent.size());
					lua_rawset(L, -3);

					lua_pushstring(L, OBF("WhitelistType"));
					lua_pushinteger(L, mode);
					lua_rawset(L, -3);

					lua_rawseti(L, -2, index++);
				}

				node = next;
			}
		}

		return 1;
	}

	int getrendersteppedlist(lua_State* L)
	{
		lua_getglobal(L, OBF("game"));
		lua_getfield(L, -1, OBF("GetService"));
		lua_pushvalue(L, -2);
		lua_pushstring(L, OBF("RunService"));

		if (lua_pcall(L, 2, 1, 0) != LUA_OK)
			luaL_error(L, "%s", OBF("failed to get renderstepped list"));

		uintptr_t RunService = *(uintptr_t *)(lua_touserdata(L, -1));
		lua_pop(L, 1);

		int index = 1;
		lua_newtable(L);

		uintptr_t node = *(uintptr_t *)(RunService + Offsets::RenderSteppedCallbacksStart);
		uintptr_t end = RunService + Offsets::RenderSteppedCallbacksEnd;

		while (node && node != end)
		{
			uintptr_t vstart = *(uintptr_t *)(node + 0x28);
			uintptr_t vend = *(uintptr_t *)(node + 0x30);

			if (vstart && vend && vstart < vend)
			{
				for (uintptr_t current = vstart + 0x18; current < vend; current += 0x48) // fireBindToRenderStepCallbacks
				{
					if (!*(uintptr_t *)(current + 0x10))
						continue;

					Structures::ObjectRef out{};
					Structures::WeakObjectRef *WeakObject = (Structures::WeakObjectRef *)(current);
					std::__shared_weak_count *result;
					#ifdef ARM64V
						asm volatile (
							"mov x0, %1\n\t"
							"mov x8, %2\n\t"
							"blr %3\n\t"
							"mov %0, x0\n\t"
							: "=r"(result)
							: "r"(WeakObject), "r"(&out), "r"(Offsets::GetObject_)
							: "x0", "x8", "memory"
						);
					#else
						result = Offsets::GetObject(&out, WeakObject);
					#endif
					if (!result || !out.LiveThreadRef)
						continue;

					lua_State *Thread = out.LiveThreadRef->Thread;
					int FunctionRef = out.LiveThreadRef->FunctionRef;
					std::string* name = (std::string*)(current - 0x18);
					int Priority = *(int*)(node + 0x20);

					lua_newtable(L);

					lua_pushstring(L, OBF("Priority"));
					lua_pushinteger(L, Priority);
					lua_rawset(L, -3);

					lua_pushstring(L, OBF("Name"));
					lua_pushlstring(L, name->c_str(), name->size());
					lua_rawset(L, -3);

					lua_pushstring(L, OBF("Foreign"));
                    lua_pushboolean(L, Thread->global->mainthread != L->global->mainthread);
					lua_rawset(L, -3);

					lua_pushstring(L, OBF("Function"));
					lua_getref(Thread, FunctionRef);
                    lua_xmove(Thread, L, 1);
					lua_rawset(L, -3);

					lua_pushstring(L, OBF("Thread"));
					lua_pushthread(Thread);
                    lua_xmove(Thread, L, 1);
					lua_rawset(L, -3);

					lua_rawseti(L, -2, index++);
				}
			}

			if (*(uintptr_t *)(node + 8))
			{
				node = *(uintptr_t *)(node + 8);

				while (*(uintptr_t *)node)
					node = *(uintptr_t *)node;
			}
			else
			{
				uintptr_t parent;

				while (true)
				{
					parent = *(uintptr_t *)(node + 16);
					if (!parent)
					{
						node = 0;
						break;
					}

					if (*(uintptr_t *)parent == node)
					{
						node = parent;
						break;
					}

					node = parent;
				}
			}
		}

		return 1;
	}
	// clang-format on
}
