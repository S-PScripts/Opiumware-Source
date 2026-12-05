// clang-format off

bool IsScriptable(uintptr_t Property)
{
	uintptr_t Scriptable = *(uintptr_t *)(Property + Offsets::Scriptable);
	return (Scriptable & Offsets::IsScriptableBit) != 0;
}

void SetScriptable(uintptr_t Property, bool Enabled) {
    int* Value = (int*)(Property + Offsets::Scriptable);
    if (Enabled) {
        *Value &= ~Offsets::IsScriptableBit; // makes it scriptable
    } else {
        *Value |= Offsets::IsScriptableBit; // doesnt make it scriptable
    }
}

// clang-format on

namespace Instances
{
	int setscriptable(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		luaL_argexpected(L, lua_isboolean(L, 3), 3, OBF("boolean"));

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		bool Enabled = lua_toboolean(L, 3);
		uintptr_t Property = GetProperty(L, Instance, false);
		bool WasScriptable = IsScriptable(Property);
		SetScriptable(Property, !Enabled);
		lua_pushboolean(L, WasScriptable);
		return 1;
	}

	int setcallbackthread(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		luaL_argexpected(L, lua_isthread(L, 3), 3, OBF("thread"));

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		const char *Name = lua_tostring(L, 2);
		uintptr_t Property = GetProperty(L, Instance, true);

		int PropertyType = *(int *)(Property + Offsets::PropertyType);
		if (PropertyType != 4)
			luaL_error(L, "%s", OBF("property is not a callback value"));

		auto CallbackInstance = CallbackMap.find(Instance);
		if (CallbackInstance == CallbackMap.end())
			return 0;

		auto CallbackValue = CallbackInstance->second.find(Name);
		if (CallbackValue == CallbackInstance->second.end())
			return 0;

		CallbackValue->second.second = lua_ref(L, 3);
		return 0;
	}

	int setcallbackfunction(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		luaL_argexpected(L, lua_isfunction(L, 3), 3, OBF("function"));

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		const char *Name = lua_tostring(L, 2);
		uintptr_t Property = GetProperty(L, Instance, true);

		int PropertyType = *(int *)(Property + Offsets::PropertyType);
		if (PropertyType != 4)
			luaL_error(L, "%s", OBF("property is not a callback value"));

		auto CallbackInstance = CallbackMap.find(Instance);
		if (CallbackInstance == CallbackMap.end())
		{
			lua_pushvalue(L, 3);
			lua_setfield(L, 1, Name);
			return 0;
		}

		auto CallbackValue = CallbackInstance->second.find(Name);
		if (CallbackValue == CallbackInstance->second.end())
		{
			lua_pushvalue(L, 3);
			lua_setfield(L, 1, Name);
			return 0;
		}

		CallbackValue->second.first = lua_ref(L, 3);
		return 0;
		// uintptr_t InstOffset = *(uintptr_t *)(Property + 0x8) + 0x78;
		// if (!IsValidPointer((void *)InstOffset))
		// {
		// 	lua_pushvalue(L, 3);
		// 	lua_setfield(L, 1, Name);
		// 	return 0;
		// }

		// uintptr_t DescOffset = *(uintptr_t *)(Instance + *(uintptr_t *)InstOffset + 0x18);
		// if (!IsValidPointer((void *)DescOffset))
		// {
		// 	lua_pushvalue(L, 3);
		// 	lua_setfield(L, 1, Name);
		// 	return 0;
		// }

		// uintptr_t WeakRef = *(uintptr_t *)(DescOffset + 0x50);
		// if (!IsValidPointer((void *)WeakRef))
		// {
		// 	lua_pushvalue(L, 3);
		// 	lua_setfield(L, 1, Name);
		// 	return 0;
		// }

		// Structures::LiveThreadRef *LuaRef = *(Structures::LiveThreadRef **)(WeakRef + 0x28);
		// if (!IsValidPointer((void *)LuaRef))
		// {
		// 	lua_pushvalue(L, 3);
		// 	lua_setfield(L, 1, Name);
		// 	return 0;
		// }

		// int RefIndex = LuaRef->FunctionRef;
		// if (!RefIndex)
		// {
		// 	lua_pushvalue(L, 3);
		// 	lua_setfield(L, 1, Name);
		// 	return 0;
		// }

		// *(int *)(LuaRef + 0x14) = lua_ref(L, 3);
	}

	int getcallbackthread(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		const char *Name = lua_tostring(L, 2);
		uintptr_t Property = GetProperty(L, Instance, true);

		int PropertyType = *(int *)(Property + Offsets::PropertyType);
		if (PropertyType != 4)
			luaL_error(L, "%s", OBF("property is not a callback value"));

		auto CallbackInstance = CallbackMap.find(Instance);
		if (CallbackInstance == CallbackMap.end())
		{
			lua_pushnil(L);
			return 1;
		}

		auto CallbackValue = CallbackInstance->second.find(Name);
		if (CallbackValue == CallbackInstance->second.end())
		{
			lua_pushnil(L);
			return 1;
		}

		int Callback = CallbackValue->second.second;
		lua_getref(L, Callback);
		if (!lua_isthread(L, -1))
		{
			lua_pushnil(L);
			return 1;
		}
		return 1;
	}

	int getcallbackfunction(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		const char *Name = lua_tostring(L, 2);
		uintptr_t Property = GetProperty(L, Instance, true);

		int PropertyType = *(int *)(Property + Offsets::PropertyType);
		if (PropertyType != 4)
			luaL_error(L, "%s", OBF("property is not a callback value"));

		auto CallbackInstance = CallbackMap.find(Instance);
		if (CallbackInstance == CallbackMap.end())
		{
			lua_pushnil(L);
			return 1;
		}

		auto CallbackValue = CallbackInstance->second.find(Name);
		if (CallbackValue == CallbackInstance->second.end())
		{
			lua_pushnil(L);
			return 1;
		}

		int Callback = CallbackValue->second.first;
		lua_getref(L, Callback);
		if (!lua_isfunction(L, -1))
		{
			lua_pushnil(L);
			return 1;
		}
		return 1;
		// uintptr_t InstOffset = *(uintptr_t *)(Property + 0x8) + 0x78;

		// if (!IsValidPointer((void *)InstOffset))
		// {
		// 	luaL_error(L, "%s", OBF("no callback found"));
		// 	return 0;
		// }

		// uintptr_t DescOffset = *(uintptr_t *)(Instance + *(uintptr_t *)InstOffset + 0x18);
		// if (!IsValidPointer((void *)DescOffset))
		// {
		// 	luaL_error(L, "%s", OBF("no callback found [1]"));
		// 	return 0;
		// }

		// uintptr_t WeakRef = *(uintptr_t *)(DescOffset + 0x50);
		// if (!IsValidPointer((void *)WeakRef))
		// {
		// 	luaL_error(L, "%s", OBF("no callback found [2]"));
		// 	return 0;
		// }

		// Structures::LiveThreadRef *LuaRef = *(Structures::LiveThreadRef **)(WeakRef + 0x28);
		// if (!IsValidPointer((void *)LuaRef))
		// {
		// 	luaL_error(L, "%s", OBF("no callback found [3]"));
		// 	return 0;
		// }

		// int RefIndex = LuaRef->FunctionRef;
		// if (!RefIndex)
		// {
		// 	luaL_error(L, "%s", OBF("no callback found [4]"));
		// 	return 0;
		// }

		// lua_getref(L, RefIndex);
		// if (!lua_isfunction(L, -1))
		// {
		// 	luaL_error(L, "%s", OBF("no callback found [5]"));
		// 	return 0;
		// }
	}

	int isscriptable(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		uintptr_t Property = GetProperty(L, Instance, false);
		lua_pushboolean(L, IsScriptable(Property));
		return 1;
	}

	int getcustomasset(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));

		auto Workspace = std::filesystem::path(WorkspacePath) / lua_tostring(L, 1);
		auto AssetPath = std::filesystem::current_path() / OBF("content") / Workspace.filename();

		if (!std::filesystem::exists(Workspace))
			luaL_error(L, "%s", OBF("file referenced does not exist"));

		std::filesystem::copy_file(Workspace, AssetPath, std::filesystem::copy_options::update_existing);
		std::string AssetString = OBF("rbxasset://") + AssetPath.filename().string();
		lua_pushlstring(L, AssetString.data(), AssetString.size());
		return 1;
	}

	int fireclickdetector(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

		lua_getfield(L, 1, OBF("IsA"));
		lua_pushvalue(L, 1);
		lua_pushstring(L, OBF("ClickDetector"));
		int Status = lua_pcall(L, 2, 1, 0);
		luaL_argcheck(L, Status == LUA_OK && lua_toboolean(L, -1), 1, OBF("ClickDetector expected"));
		lua_pop(L, 1);

		float Distance = 1.0f;
		int EventType = 0;

		if (lua_isnumber(L, 2))
		{
			Distance = (float)lua_tonumber(L, 2);
			if (lua_isstring(L, 3))
			{
				const char *Event = lua_tostring(L, 3);
				if (inline_strcmp(Event, OBF("MouseClick")) == 0)
					EventType = 0;
				else if (inline_strcmp(Event, OBF("MouseHoverEnter")) == 0)
					EventType = 1;
				else if (inline_strcmp(Event, OBF("MouseHoverLeave")) == 0)
					EventType = 2;
				else if (inline_strcmp(Event, OBF("RightMouseClick")) == 0)
					EventType = 3;
			}
		}
		else if (lua_isnumber(L, 3))
		{
			Distance = (float)lua_tonumber(L, 3);
			if (lua_isstring(L, 2))
			{
				const char *Event = lua_tostring(L, 2);
				if (inline_strcmp(Event, OBF("MouseClick")) == 0)
					EventType = 0;
				else if (inline_strcmp(Event, OBF("MouseHoverEnter")) == 0)
					EventType = 1;
				else if (inline_strcmp(Event, OBF("MouseHoverLeave")) == 0)
					EventType = 2;
				else if (inline_strcmp(Event, OBF("RightMouseClick")) == 0)
					EventType = 3;
			}
		}

		uintptr_t Detector = *(uintptr_t *)lua_touserdata(L, 1);

		lua_getglobal(L, OBF("game"));
		lua_getfield(L, -1, OBF("GetService"));
		lua_pushvalue(L, -2);
		lua_pushstring(L, OBF("Players"));
		int Status2 = lua_pcall(L, 2, 1, 0);

		if (Status2 != LUA_OK)
			return 0;
		lua_getfield(L, -1, OBF("LocalPlayer"));

		uintptr_t Player = *(uintptr_t *)lua_touserdata(L, -1);
		lua_pop(L, 1);

		switch (EventType)
		{
		case 0:
			Offsets::FCD(Detector, Player, Distance);
			break;
		case 1:
			Offsets::FCD1(Detector, Player);
			break;
		case 2:
			Offsets::FCD2(Detector, Player);
			break;
		case 3:
			Offsets::FCD3(Detector, Player, Distance);
			break;
		default:
			return 0;
		}

		return 0;
	}

	int gethui(lua_State *L)
	{
		luaL_getmetatable(L, OBF("gethuicontainer"));
		if (lua_isnil(L, -1))
		{
			lua_getglobal(L, OBF("game"));
			lua_getfield(L, -1, OBF("GetService"));
			lua_pushvalue(L, -2);
			lua_pushstring(L, OBF("CoreGui"));
			lua_pcall(L, 2, 1, 0);
			lua_pushcclosure(L, Cache::cloneref, nullptr, 0);
			lua_insert(L, -2);
			int Status = lua_pcall(L, 1, 1, 0);
			if (Status != LUA_OK)
				luaL_error(L, "%s", OBF("failed to cloneref coregui"));
		}

		return 1;
	}

	int ishiddenproperty(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		std::string PropertyName = lua_tostring(L, 2);
		uintptr_t Object = GetProperty(L, Instance, false);
		int PropertyType = *(int *)(*(uintptr_t *)(Object + Offsets::ObjectDescriptor) + Offsets::ReflectionType);
		lua_pushboolean(L, PropertyType == Offsets::ReflectionTypeBinaryString || PropertyType == Offsets::ReflectionTypeSharedString || PropertyType == Offsets::ReflectionTypeSystemAddress);
		return 1;
	}

	int gethiddenproperty(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		std::string PropertyName = lua_tostring(L, 2);
		uintptr_t Object = GetProperty(L, Instance, false);
		if (!Object)
			luaL_error(L, "%s", OBF("failed to retrieve properties"));
		uintptr_t ObjectDescriptor = *(uintptr_t *)(Object + Offsets::ObjectDescriptor);
		if (!ObjectDescriptor)
			luaL_error(L, "%s", OBF("failed to retrieve properties"));

		int PropertyType = *(int *)(ObjectDescriptor + Offsets::ReflectionType);
		uintptr_t PropertyDescriptor = *(uintptr_t *)(Object + Offsets::PropertyDescriptorOffset);

		if (!IsValidPointer((void *)PropertyDescriptor))
			luaL_error(L, "%s", OBF("property does not exist"));
		uintptr_t GetImpl = *(uintptr_t *)(*(uintptr_t *)PropertyDescriptor + Offsets::GetImpl);
#if defined(ARM64V)
		if (PropertyType == Offsets::ReflectionTypeBinaryString)
		{
			std::string Result;
			asm volatile(
				"mov x8, %0\n"
				"mov x0, %1\n"
				"mov x1, %2\n"
				"blr %3\n"
				:
				: "r"(&Result),
				  "r"(PropertyDescriptor),
				  "r"(Instance),
				  "r"(GetImpl)
				: "x8", "x0", "x1", "memory");
			lua_pushlstring(L, Result.c_str(), Result.size());
			lua_pushboolean(L, IsScriptable(Object));
			return 2;
		}

		if (PropertyType == Offsets::ReflectionTypeSharedString)
		{
			uintptr_t Result;
			asm volatile(
				"mov x8, %1\n"
				"mov x0, %2\n"
				"mov x1, %3\n"
				"blr %0\n"
				:
				: "r"(GetImpl),
				  "r"(&Result),
				  "r"(PropertyDescriptor),
				  "r"(Instance)
				: "x0", "x1", "x8", "memory");

			std::string SharedString = *(std::string *)(Result + 0x10);
			lua_pushlstring(L, SharedString.c_str(), SharedString.size());
			lua_pushboolean(L, IsScriptable(Object));
			return 2;
		}

		if (PropertyType == Offsets::ReflectionTypeSystemAddress)
		{
			int SystemAddress = ((int (*)(uintptr_t, uintptr_t))GetImpl)(PropertyDescriptor, Instance);
			lua_pushinteger(L, SystemAddress);
			lua_pushboolean(L, IsScriptable(Object));
			return 2;
		}
#else
		if (PropertyType == Offsets::ReflectionTypeBinaryString)
		{
			std::string BinaryString;
			((void (*)(std::string *, uintptr_t, uintptr_t))GetImpl)(&BinaryString, PropertyDescriptor, Instance);

			lua_pushlstring(L, BinaryString.c_str(), BinaryString.size());
			lua_pushboolean(L, IsScriptable(Object));
			return 2;
		}

		if (PropertyType == Offsets::ReflectionTypeSharedString)
		{
			uintptr_t result;
			((void (*)(uintptr_t *, uintptr_t, uintptr_t))GetImpl)(&result, PropertyDescriptor, Instance);
			std::string SharedString = *(std::string *)(result + 0x10);
			lua_pushlstring(L, SharedString.c_str(), SharedString.size());
			lua_pushboolean(L, IsScriptable(Object));
			return 2;
		}

		if (PropertyType == Offsets::ReflectionTypeSystemAddress)
		{
			int SystemAddress = ((int (*)(uintptr_t, uintptr_t))GetImpl)(PropertyDescriptor, Instance);
			lua_pushinteger(L, SystemAddress);
			lua_pushboolean(L, IsScriptable(Object));
			return 2;
		}
#endif

		bool Scriptable = IsScriptable(Object);
		if (Scriptable)
		{
			lua_getfield(L, 1, PropertyName.c_str());
			lua_pushboolean(L, false);
			return 2;
		}
		else
		{
			SetScriptable(Object, false);
			lua_getfield(L, 1, PropertyName.c_str());
			lua_pushboolean(L, true);
			SetScriptable(Object, true);
			return 2;
		}
	}

	int isnetworkowner(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

		lua_getfield(L, 1, OBF("IsA"));
		lua_pushvalue(L, 1);
		lua_pushstring(L, OBF("BasePart"));
		int Status = lua_pcall(L, 2, 1, 0);
		luaL_argcheck(L, Status == LUA_OK && lua_toboolean(L, -1), 1, OBF("BasePart expected"));
		lua_pop(L, 1);

		lua_pushcclosure(L, gethiddenproperty, nullptr, 0);
		lua_pushvalue(L, 1);
		lua_pushstring(L, OBF("NetworkOwnerV3"));
		int Status2 = lua_pcall(L, 2, 2, 0);
		if (Status2 != LUA_OK)
			luaL_error(L, "%s", OBF("failed to retrieve value"));
		int PeerId = lua_tointeger(L, -2);
		lua_pop(L, 2);

		lua_pushboolean(L, PeerId >= 4);
		return 1;
	}

	int getsimulationradius(lua_State *L)
	{
		lua_getglobal(L, OBF("game"));
		lua_getfield(L, -1, OBF("GetService"));
		lua_pushvalue(L, -2);
		lua_pushstring(L, OBF("Players"));
		int Status = lua_pcall(L, 2, 1, 0);
		if (Status != LUA_OK)
			return 0;
		lua_pushcclosure(L, gethiddenproperty, nullptr, 0);
		lua_insert(L, -2);
		lua_getfield(L, -1, OBF("LocalPlayer"));
		lua_remove(L, -2);
		lua_pushstring(L, OBF("SimulationRadius"));
		int Status2 = lua_pcall(L, 2, 2, 0);
		if (Status2 != LUA_OK)
			luaL_error(L, "%s", OBF("failed to retrieve value"));
		lua_pushnumber(L, lua_tonumber(L, -2));
		return 1;
	}

	int sethiddenproperty(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		luaL_checkany(L, 3);

		uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
		std::string PropertyName = lua_tostring(L, 2);
		uintptr_t Object = GetProperty(L, Instance, false);
		if (!Object)
			luaL_error(L, "%s", OBF("failed to retrieve properties"));
		uintptr_t ObjectDescriptor = *(uintptr_t *)(Object + Offsets::ObjectDescriptor);
		if (!ObjectDescriptor)
			luaL_error(L, "%s", OBF("failed to retrieve properties"));

		int PropertyType = *(int *)(ObjectDescriptor + Offsets::ReflectionType);
		uintptr_t PropertyDescriptor = *(uintptr_t *)(Object + Offsets::PropertyDescriptorOffset);

		if (!IsValidPointer((void *)PropertyDescriptor))
			luaL_error(L, "%s", OBF("property does not exist"));

		uintptr_t SetImpl = *(uintptr_t *)(*(uintptr_t *)PropertyDescriptor + Offsets::SetImpl);
		if (PropertyType == Offsets::ReflectionTypeSharedString)
		{
			size_t size;
			const char *s = luaL_checklstring(L, 3, &size);
			std::string string(s, size);
			Structures::SharedString shared{};
			Offsets::SharedStringInitializer(&shared, &string);
			((void (*)(uintptr_t, uintptr_t, Structures::SharedString *))SetImpl)(PropertyDescriptor, Instance, &shared);
			lua_pushboolean(L, IsScriptable(Object));
			return 1;
		}

		if (PropertyType == Offsets::ReflectionTypeBinaryString)
		{
			std::string string = luaL_checklstring(L, 3, nullptr);
			((void (*)(uintptr_t, uintptr_t, std::string *))SetImpl)(PropertyDescriptor, Instance, &string);
			lua_pushboolean(L, IsScriptable(Object));
			return 1;
		}

		if (PropertyType == Offsets::ReflectionTypeSystemAddress)
		{
			int value = luaL_checkinteger(L, 3);
			Structures::SystemAddress result{};
			result.RemoteId.PeerIdValue = value;

			((void (*)(uintptr_t, uintptr_t, Structures::SystemAddress *))SetImpl)(PropertyDescriptor, Instance, &result);
			lua_pushboolean(L, IsScriptable(Object));
			return 1;
		}

		bool Scriptable = IsScriptable(Object);
		if (Scriptable)
		{
			lua_pushvalue(L, 3);
			lua_setfield(L, 1, PropertyName.c_str());
			lua_pushboolean(L, false);
			return 1;
		}
		else
		{
			SetScriptable(Object, false);
			lua_pushvalue(L, 3);
			lua_setfield(L, 1, PropertyName.c_str());
			lua_pushboolean(L, true);
			SetScriptable(Object, true);
			return 1;
		}

		return 0;
	}

	int fireproximityprompt(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

		lua_getfield(L, 1, OBF("IsA"));
		lua_pushvalue(L, 1);
		lua_pushstring(L, OBF("ProximityPrompt"));
		int Status = lua_pcall(L, 2, 1, 0);
		luaL_argcheck(L, Status == LUA_OK && lua_toboolean(L, -1), 1, OBF("ProximityPrompt expected"));
		lua_pop(L, 1);
		uintptr_t ProximityPrompt = *(uintptr_t *)lua_touserdata(L, 1);
		Offsets::FPP(ProximityPrompt);
		return 0;
	}

	int firetouchinterest(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isuserdata(L, 2), 2, OBF("userdata"));
		luaL_argexpected(L, lua_isboolean(L, 3) || lua_isnumber(L, 3), 3, OBF("number or boolean"));

		lua_getfield(L, 1, OBF("IsA"));
		lua_pushvalue(L, 1);
		lua_pushstring(L, OBF("BasePart"));
		int Status = lua_pcall(L, 2, 1, 0);
		luaL_argcheck(L, Status == LUA_OK && lua_toboolean(L, -1), 1, OBF("BasePart expected"));
		lua_pop(L, 1);

		lua_getfield(L, 2, OBF("IsA"));
		lua_pushvalue(L, 2);
		lua_pushstring(L, OBF("BasePart"));
		int Status2 = lua_pcall(L, 2, 1, 0);
		luaL_argcheck(L, Status2 == LUA_OK && lua_toboolean(L, -1), 2, OBF("BasePart expected"));
		lua_pop(L, 1);

		uintptr_t Part = *(uintptr_t *)lua_touserdata(L, 1);
		uintptr_t Transmitter = *(uintptr_t *)lua_touserdata(L, 2);
		int Callback = 0;
		if (lua_isboolean(L, 3))
			Callback = lua_toboolean(L, 3);
		else if (lua_isnumber(L, 3))
			Callback = lua_tointeger(L, 3);

		uintptr_t PartPrimitive = *(uintptr_t *)(Part + Offsets::Primitive);
		uintptr_t TransmitterPrimitive = *(uintptr_t *)(Transmitter + Offsets::Primitive);

		if (!PartPrimitive || !TransmitterPrimitive || *(uintptr_t *)(PartPrimitive + Offsets::Overlap) != *(uintptr_t *)(TransmitterPrimitive + Offsets::Overlap))
			luaL_error(L, "%s", OBF("new overlap in different world"));

		Offsets::FTI(*(uintptr_t *)(PartPrimitive + Offsets::Overlap), PartPrimitive, TransmitterPrimitive, Callback);
		return 0;
	}

	int getinstances(lua_State *L)
	{
		std::vector<std::weak_ptr<uintptr_t>> Instances = GetInstances(L);
		lua_newtable(L);

		int Count = 1;
		for (std::weak_ptr<uintptr_t> Instance : Instances)
		{
			if (Instance.expired())
				continue;

			auto Inst = Instance.lock();
			if (!Inst)
				continue;
			auto RawInst = Inst.get();
			if (!RawInst)
				continue;

			Offsets::PushInstance3(L, Inst);
			lua_rawseti(L, -2, Count++);
		}

		return 1;
	}

	int getnilinstances(lua_State *L)
	{
		std::vector<std::weak_ptr<uintptr_t>> Instances = GetInstances(L);
		lua_newtable(L);

		int Count = 1;
		for (std::weak_ptr<uintptr_t> Instance : Instances)
		{
			if (Instance.expired())
				continue;

			auto Inst = Instance.lock();
			if (!Inst)
				continue;
			auto RawInst = Inst.get();
			if (!RawInst)
				continue;

			if (*(uintptr_t *)((char *)RawInst + Offsets::Parent) == 0)
			{
				Offsets::PushInstance3(L, Inst);
				lua_rawseti(L, -2, Count++);
			}
		}

		return 1;
	}

	int getinstancelist(lua_State *L)
	{
		lua_pushlightuserdata(L, (void *)(Offsets::PushInstance_));
		lua_rawget(L, LUA_REGISTRYINDEX);
		return 1;
	}
}