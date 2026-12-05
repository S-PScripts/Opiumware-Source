namespace Scripts
{
    int getgenv(lua_State *L)
    {
        lua_pushvalue(L, LUA_ENVIRONINDEX);
        return 1;
    }

    int getregistry(lua_State *L)
    {
        lua_pushvalue(L, LUA_REGISTRYINDEX);
        return 1;
    }

    int gcstop(lua_State *L)
    {
        lua_gc(L, LUA_GCSTOP, 0);
        return 0;
    }

    int gcstart(lua_State *L)
    {
        lua_gc(L, LUA_GCRESTART, 0);
        return 0;
    }

    // clang-format off
    int getgc(lua_State *L)
    {
        bool CollectTables = luaL_optboolean(L, 1, false);

        struct CollectGarbage
        {
            lua_State *L;
            bool CollectTables;
            int Count = 1;
        } gc = {L, CollectTables};

        lua_newtable(L);
        lua_newtable(L);
        lua_pushstring(L, OBF("kvs"));
        lua_setfield(L, -2, OBF("__mode"));
        lua_setmetatable(L, -2);
        luaM_visitgco(L, &gc, +[](void *pctx, lua_Page *page, GCObject *gco) -> bool
        {
            CollectGarbage* gc = (CollectGarbage*)pctx;
            if (isdead(gc->L->global, gco))
                return false;

            int tt = gco->gch.tt;
            if (tt == LUA_TFUNCTION || (gc->CollectTables && (tt == LUA_TLIGHTUSERDATA || tt == LUA_TUSERDATA || tt == LUA_TTABLE)))
            {
                lua_rawcheckstack(gc->L, 1);
                TValue* v = gc->L->top;
                v->value.gc = gco;
                v->tt = tt;
                gc->L->top++;
                lua_rawseti(gc->L, -2, gc->Count++);
            }
            return false; 
        });
        return 1;
    }
    // clang-format on

    int getrenv(lua_State *L)
    {
        LuaTable *Table = L->global->mainthread->gt;
        LuaTable *ClonedTable = luaH_clone(L, Table);
        TValue v;
        sethvalue(L, &v, ClonedTable);
        luaA_pushobject(L, &v);
        lua_getref(L, 2);
        lua_setfield(L, -2, OBF("_G"));
        lua_getref(L, 4);
        lua_setfield(L, -2, OBF("shared"));
        lua_newtable(L);
        TValue v2;
        sethvalue(L, &v2, Table);
        luaA_pushobject(L, &v2);
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, OBF("__index"));
        lua_pushvalue(L, -1);
        lua_setfield(L, -3, OBF("__newindex"));
        lua_pop(L, 1);
        lua_setmetatable(L, -2);
        return 1;
    }

    int getloadedmodules(lua_State *L)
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
            if (!RawInst || !IsValidPointer(RawInst))
                continue;
            const char *ClassName = GetClassName((uintptr_t)RawInst);

            if (ClassName && !inline_strcmp(ClassName, OBF("ModuleScript")))
            {
                uintptr_t Result = Offsets::GetVMStateMap((uintptr_t)RawInst, L->global->mainthread);
                unsigned int Loaded = *(unsigned int *)Result;
                if (Loaded != 3)
                    continue;

                Offsets::PushInstance3(L, Inst);
                lua_rawseti(L, -2, Count++);
            }
        }

        return 1;
    }

    int getmodules(lua_State *L)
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
            const char *ClassName = GetClassName((uintptr_t)RawInst);

            if (ClassName && !inline_strcmp(ClassName, OBF("ModuleScript")))
            {
                Offsets::PushInstance3(L, Inst);
                lua_rawseti(L, -2, Count++);
            }
        }

        return 1;
    }
    
    // int getrunningscripts(lua_State* L)
    // {
    //     lua_newtable(L);

	// 	struct CollectGarbage
	// 	{
	// 		lua_State *L;
	// 		std::vector<std::weak_ptr<uintptr_t>> scripts;
	// 	} gc{L};
    //     luaM_visitgco(L, &gc, +[](void* pctx, lua_Page* page, GCObject* gco) -> bool
    //     {
    //         CollectGarbage* gc = (CollectGarbage*)pctx;
            
    //         if (isdead(gc->L->global, gco)) 
    //             return false;
    //         if (gco->gch.tt == LUA_TTHREAD) {

    //     return 1;
    // }

    int getscripts(lua_State *L)
    {
        std::vector<std::weak_ptr<uintptr_t>> Instances = GetInstances(L);
        lua_newtable(L);

        lua_getglobal(L, OBF("Enum"));
        lua_getfield(L, -1, OBF("RunContext"));
        lua_getfield(L, -1, OBF("Client"));
        lua_remove(L, -2);
        lua_remove(L, -2);
        uintptr_t ClientContext = *(uintptr_t *)lua_touserdata(L, -1);
        lua_pop(L, 1);
        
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
            const char *ClassName = GetClassName((uintptr_t)RawInst);

            if (ClassName && (!inline_strcmp(ClassName, OBF("Script")) || !inline_strcmp(ClassName, OBF("LocalScript")) || !inline_strcmp(ClassName, OBF("ModuleScript"))))
            {
                Offsets::PushInstance3(L, Instance.lock());
                if (!inline_strcmp(ClassName, OBF("Script")))
                {
                    lua_getfield(L, -1, OBF("RunContext"));
                    uintptr_t RunContext = *(uintptr_t *)lua_touserdata(L, -1);
                    lua_pop(L, 1);
                    if (RunContext == ClientContext) // Client
                    {
                        lua_rawseti(L, -2, Count++);
                    }
                    else
                    {
                        lua_pop(L, 1);
                    }
                }
                else
                {
                    lua_rawseti(L, -2, Count++);
                }
            }
        }

        return 1;
    }

    int getsenv(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

        // uintptr_t Target = *(uintptr_t *)lua_touserdata(L, 1);
        // lua_pushvalue(L, LUA_REGISTRYINDEX);
        // lua_pushnil(L);

        // while (lua_next(L, -2))
        // {
        //     if (lua_isthread(L, -1))
        //     {
        //         lua_State *Thread = lua_tothread(L, -1);
        //         if (Thread->userdata && !Thread->userdata->script.expired() && Thread->userdata->script.lock())
        //         {
        //             Offsets::PushInstance3(L, Thread->userdata->script.lock());
        //             uintptr_t userdata = *(uintptr_t *)lua_touserdata(L, -1);
        //             lua_pop(L, 1);
        //             if (userdata == Target)
        //             {
        //                 TValue v;
        //                 sethvalue(L, &v, Thread->gt);
        //                 luaA_pushobject(L, &v);
        //                 return 1;
        //             }
        //         }
        //     }
        //     lua_pop(L, 1);
        // }

        // lua_settop(L, 0);
        // struct CollectGarbage
        // {
        //     lua_State *L;
        //     uintptr_t Target;
        //     bool Found = false;
        // } gc = {L, Target, false};

        // // clang-format off
        // luaM_visitgco(L, &gc, +[](void *pctx, lua_Page *page, GCObject *gco) -> bool
        // {
        //     CollectGarbage* gc = (CollectGarbage*)pctx;
        //     global_State* g = gc->L->global;

        //     if (isdead(g, gco)) return false;

        //     int tt = gco->gch.tt;
        //     if (tt == LUA_TFUNCTION) {
        //         sethvalue(gc->L, gc->L->top, gco2cl(gco)->env);
        //         gc->L->top++;

        //         if (lua_istable(gc->L, -1)) {
        //             int type = lua_getfield(gc->L, -1, OBF("script"));
        //             if (type == LUA_TUSERDATA) {
        //                 uintptr_t userdata = *(uintptr_t *)lua_touserdata(gc->L, -1);
        //                 lua_pop(gc->L, 1);
        //                 if (userdata == gc->Target) {
        //                     sethvalue(gc->L, gc->L->top, gco2cl(gco)->env);
        //                     gc->L->top++;
        //                     gc->Found = true;
        //                     return true;
        //                 }
        //             }
        //             lua_pop(gc->L, 1);
        //         }
        //         lua_pop(gc->L, 1);
        //     }

        //     return false;
        // });
        // clang-format on
        return 1;
    }

    int getscriptclosure(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));
        if (lua_gettop(L) > 1)
            lua_settop(L, 1);

        uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
        const char *ClassName = GetClassName(Instance);
        std::string Compressed;

        if (!inline_strcmp(ClassName, OBF("LocalScript")) || !inline_strcmp(ClassName, OBF("Script")))
            Compressed = *(std::string *)(*(uintptr_t *)(Instance + Offsets::LocalScriptBytecode) + 0x10);
        else if (!inline_strcmp(ClassName, OBF("ModuleScript")))
            Compressed = *(std::string *)(*(uintptr_t *)(Instance + Offsets::ModuleScriptBytecode) + 0x10);
        else
        {
            lua_pushnil(L);
            return 1;
        }

        if (Compressed.empty())
        {
            lua_pushnil(L);
            return 1;
        }

        std::string Source = Execution::Decompress(Compressed);
        // std::string Sign = Execution::SignBytecode(Source);
        lua_setsafeenv(L, LUA_GLOBALSINDEX, false);
        int LoadResult = Offsets::LuauLoad(L, Identifier.c_str(), Source.data(), Source.size(), 0);
        if (LoadResult != LUA_OK)
        {
            lua_pushnil(L);
            return 1;
        }

        SetProtoCapabilities(clvalue(luaA_toobject(L, -1))->l.p);
        return 1;
    }

    int getscriptbytecode(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

        uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
        const char *ClassName = GetClassName(Instance);
        std::string Compressed;

        if (!inline_strcmp(ClassName, OBF("LocalScript")) || !inline_strcmp(ClassName, OBF("Script")))
            Compressed = *(std::string *)(*(uintptr_t *)(Instance + Offsets::LocalScriptBytecode) + 0x10);
        else if (!inline_strcmp(ClassName, OBF("ModuleScript")))
            Compressed = *(std::string *)(*(uintptr_t *)(Instance + Offsets::ModuleScriptBytecode) + 0x10);
        else
        {
            lua_pushnil(L);
            return 1;
        }

        if (Compressed.empty())
        {
            lua_pushnil(L);
            return 1;
        }

        std::string Bytecode = Execution::Decompress(Compressed);
        if (Bytecode.empty())
        {
            lua_pushnil(L);
            return 1;
        }

        lua_pushlstring(L, Bytecode.data(), Bytecode.size());
        return 1;
        // uintptr_t range;
        // uintptr_t base;
        // uintptr_t type;

        // if (!inline_strcmp(ClassName, OBF("Script")) || !inline_strcmp(ClassName, OBF("LocalScript")))
        // {
        // 	if (LocalScriptBytecode)
        // 	{
        // 		std::string CompressedBytecode = *(std::string *)(*(uintptr_t *)(Instance + LocalScriptBytecode) + 0x10);
        // 		if (CanDecompress(CompressedBytecode))
        // 		{
        // 			std::string bytecode = Decompress(CompressedBytecode);
        // 			if (bytecode.empty())
        // 			{
        // 				Functions::Error(OBF("invalid bytecode"));
        // 				return 0;
        // 			}

        // 			lua_pushlstring(L, bytecode.c_str(), bytecode.size());
        // 			return 1;
        // 		}
        // 	}
        // 	type = 1;
        // 	base = 0x150;
        // 	range = 0x250;
        // }
        // else if (!inline_strcmp(ClassName, OBF("ModuleScript")))
        // {
        // 	if (ModuleScriptBytecode)
        // 	{
        // 		std::string CompressedBytecode = *(std::string *)(*(uintptr_t *)(Instance + ModuleScriptBytecode) + 0x10);
        // 		if (CanDecompress(CompressedBytecode))
        // 		{
        // 			std::string bytecode = Decompress(CompressedBytecode);
        // 			if (bytecode.empty())
        // 			{
        // 				Functions::Error(OBF("invalid bytecode"));
        // 				return 0;
        // 			}

        // 			Functions::PushLString(L, bytecode.c_str(), bytecode.size());
        // 			return 1;
        // 		}
        // 	}
        // 	type = 2;
        // 	base = 0x130; // 0x140 crashes vro
        // 	range = 0x170;
        // }

        // for (uintptr_t offset = base; offset <= (uintptr_t)range; offset += 0x8)
        // {
        // 	try
        // 	{
        // 		printf("Trying offset: 0x%lx\n", offset); <- run ts to get the script bytecode
        // 		uintptr_t test_address = Instance + (uintptr_t)offset;
        // 		if (test_address)
        // 		{
        // 			uintptr_t str = *(uintptr_t *)(test_address);
        // 			if (str != 0)
        // 			{
        // 				std::string CompressedBytecode;
        // 				if (ReadMemoryString(str + 0x10, CompressedBytecode))
        // 				{
        // 					if (CanDecompress(CompressedBytecode))
        // 					{
        // 						std::string bytecode = Decompress(CompressedBytecode);
        // 						if (bytecode.empty())
        // 						{
        // 							Functions::Error(OBF("invalid bytecode"));
        // 							return 0;
        // 						}

        // 						if (type == 2)
        // 						{
        // 							ModuleScriptBytecode = (uintptr_t)offset;
        // 						}
        // 						else if (type == 1)
        // 						{
        // 							LocalScriptBytecode = (uintptr_t)offset;
        // 						}

        // 						lua_pushlstring(L, bytecode.c_str(), bytecode.size());
        // 						return 1;
        // 					}
        // 				}
        // 			}
        // 		}
        // 	}
        // 	catch (...)
        // 	{
        // 		continue;
        // 	}
        // }
        // return 1;
    }

    int getscripthash(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("userdata"));

        uintptr_t Instance = *(uintptr_t *)lua_touserdata(L, 1);
        const char *ClassName = GetClassName(Instance);
        std::string Compressed;

        if (!inline_strcmp(ClassName, OBF("LocalScript")) || !inline_strcmp(ClassName, OBF("Script")))
            Compressed = *(std::string *)(*(uintptr_t *)(Instance + Offsets::LocalScriptBytecode) + 0x10);
        else if (!inline_strcmp(ClassName, OBF("ModuleScript")))
            Compressed = *(std::string *)(*(uintptr_t *)(Instance + Offsets::ModuleScriptBytecode) + 0x10);
        else
        {
            lua_pushnil(L);
            return 1;
        }

        if (Compressed.empty())
        {
            lua_pushnil(L);
            return 1;
        }

        std::string Bytecode = Execution::Decompress(Compressed);
        if (Bytecode.empty())
        {
            lua_pushnil(L);
            return 1;
        }

        unsigned char Hash[SHA384_DIGEST_LENGTH];
        SHA384((const unsigned char *)(Bytecode.data()), Bytecode.size(), Hash);

        std::ostringstream HexStream;
        HexStream << std::hex << std::setfill('0');
        for (int i = 0; i < SHA384_DIGEST_LENGTH; ++i)
        {
            HexStream << std::setw(2) << (int)Hash[i];
        }

        std::string ScriptHash = HexStream.str();
        lua_pushlstring(L, ScriptHash.data(), ScriptHash.size());
        return 1;
    }

    int getnamecallmethod(lua_State *L)
    {
        if (L->namecall && L->namecall->data[0] != '\0')
        {
            lua_pushstring(L, getstr(L->namecall));
        }
        else
        {
            lua_pushnil(L);
        }
        return 1;
    }
}
