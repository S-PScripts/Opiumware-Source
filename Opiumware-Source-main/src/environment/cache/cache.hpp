namespace Cache
{
	int invalidate(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

		void *Instance = *(void **)lua_touserdata(L, 1);
		lua_pushlightuserdata(L, (void *)Offsets::PushInstance_);
		lua_rawget(L, LUA_REGISTRYINDEX);
		lua_pushlightuserdata(L, Instance);
		lua_pushnil(L);
		lua_rawset(L, -3);
		return 0;
	}

	int iscached(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

		void *Instance = *(void **)lua_touserdata(L, 1);
		lua_pushlightuserdata(L, (void *)Offsets::PushInstance_);
		lua_rawget(L, LUA_REGISTRYINDEX);
		lua_pushlightuserdata(L, Instance);
		lua_rawget(L, -2);
		lua_pushboolean(L, !lua_isnil(L, -1));
		return 1;
	}

	int replace(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

		void *Instance = *(void **)lua_touserdata(L, 1);
		lua_pushlightuserdata(L, (void *)Offsets::PushInstance_);
		lua_rawget(L, LUA_REGISTRYINDEX);
		lua_pushlightuserdata(L, Instance);
		lua_pushvalue(L, 2);
		lua_rawset(L, -3);
		return 0;
	}

	int cloneref(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

		void *Instance = *(void **)lua_touserdata(L, 1);
		lua_pushlightuserdata(L, (void *)Offsets::PushInstance_);
		lua_rawget(L, LUA_REGISTRYINDEX);
		lua_pushlightuserdata(L, Instance);
		lua_rawget(L, -2);
		lua_pushlightuserdata(L, Instance);
		lua_pushnil(L);
		lua_rawset(L, -4);
		Offsets::PushInstance2(L, lua_touserdata(L, 1));
		if (lua_getmetatable(L, 1))
			lua_setmetatable(L, -2); // never do ts
		lua_pushlightuserdata(L, Instance);
		lua_pushvalue(L, -3);
		lua_rawset(L, -5);
		return 1;
	}

	int compareinstances(lua_State *L)
	{
		luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
		luaL_argexpected(L, lua_isuserdata(L, 2), 2, OBF("userdata"));
		lua_pushboolean(L, *(uintptr_t *)lua_touserdata(L, 1) == *(uintptr_t *)lua_touserdata(L, 2) || lua_rawequal(L, 1, 2));
		return 1;
	}
}
