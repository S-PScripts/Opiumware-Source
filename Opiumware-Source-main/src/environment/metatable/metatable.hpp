namespace Metatable
{
	int getrawmetatable(lua_State *L)
	{
		luaL_checkany(L, 1);
		if (!lua_getmetatable(L, 1))
			lua_pushnil(L);

		return 1;
	}

	int setrawmetatable(lua_State *L)
	{
		luaL_checkany(L, 1);
		luaL_checkany(L, 2);
		lua_setmetatable(L, 1);
		return 1;
	}

	int isreadonly(lua_State *L)
	{
		luaL_argexpected(L, lua_istable(L, 1), 1, OBF("table"));
		lua_pushboolean(L, lua_getreadonly(L, 1));
		return 1;
	}

	int setreadonly(lua_State *L)
	{
		luaL_argexpected(L, lua_istable(L, 1), 1, OBF("table"));
		luaL_argexpected(L, lua_isboolean(L, 2), 2, OBF("boolean"));
		lua_setreadonly(L, 1, lua_toboolean(L, 2));
		return 0;
	}

	int makereadonly(lua_State *L)
	{
		luaL_argexpected(L, lua_istable(L, 1), 1, OBF("table"));
		lua_setreadonly(L, 1, true);
		return 0;
	}

	int makewritable(lua_State *L)
	{
		luaL_argexpected(L, lua_istable(L, 1), 1, OBF("table"));
		lua_setreadonly(L, 1, false);
		return 0;
	}

	int isuntouched(lua_State *L)
	{
		luaL_argexpected(L, lua_istable(L, 1), 1, OBF("table"));
		lua_pushboolean(L, hvalue(luaA_toobject(L, 1))->safeenv);
		return 1;
	}

	int setuntouched(lua_State *L)
	{
		luaL_argexpected(L, lua_istable(L, 1) || lua_isthread(L, 1) || lua_isfunction(L, 1), 1, OBF("table, thread or function"));

		bool Touch = lua_toboolean(L, 2);

		if (lua_istable(L, 1))
		{
			LuaTable *table = hvalue(luaA_toobject(L, 1));
			table->safeenv = Touch;
		}
		else if (lua_isthread(L, 1))
		{
			lua_State *thread = lua_tothread(L, 1);
			thread->gt->safeenv = Touch;
		}
		else if (lua_isfunction(L, 1))
		{
			Closure *closure = clvalue(luaA_toobject(L, 1));
			closure->env->safeenv = Touch;
		}

		return 0;
	}
}
