#include "../../execution/execution.hpp"

size_t calculateProtoBytesSize(const Proto *proto)
{
	size_t size = 2 * sizeof(std::byte);

	for (auto i = 0; i < proto->sizek; i++)
	{
		switch (const auto currentConstant = &proto->k[i]; currentConstant->tt)
		{
		case LUA_TNIL:
			size += 1;
			break;
		case LUA_TSTRING:
		{
			const auto currentConstantString = &currentConstant->value.gc->ts;
			size += currentConstantString->len;
			break;
		}
		case LUA_TNUMBER:
		{
			size += sizeof(lua_Number);
			break;
		}
		case LUA_TBOOLEAN:
			size += sizeof(int);
			break;
		case LUA_TVECTOR:
			size += sizeof(float) * 3;
			break;
		case LUA_TTABLE:
		{
			const auto currentConstantTable = &currentConstant->value.gc->h;
			if (currentConstantTable->node != dummynode)
			{
				for (int nodeI = 0; nodeI < sizenode(currentConstantTable); nodeI++)
				{
					const auto currentNode = &currentConstantTable->node[nodeI];
					if (currentNode->key.tt != LUA_TSTRING)
						continue;
					const auto nodeString = &currentNode->key.value.gc->ts;
					size += nodeString->len;
				}
			}
			break;
		}
		case LUA_TFUNCTION:
		{
			const auto constantFunction = &currentConstant->value.gc->cl;
			if (constantFunction->isC)
			{
				size += 1;
				break;
			}
			size += calculateProtoBytesSize(constantFunction->l.p);
			break;
		}
		default:
			break;
		}
	}

	for (int i = 0; i < proto->sizep; i++)
		size += calculateProtoBytesSize(proto->p[i]);

	size += proto->sizecode * sizeof(Instruction);

	return size;
}

std::vector<unsigned char> getProtoBytes(const Proto *proto)
{
	std::vector<unsigned char> protoBytes{};
	auto protoBytesSize = calculateProtoBytesSize(proto);
	protoBytes.reserve(protoBytesSize);
	protoBytes.push_back(proto->is_vararg);
	protoBytes.push_back(proto->numparams);

	for (int i = 0; i < proto->sizek; i++)
	{
		switch (const auto currentConstant = &proto->k[i]; currentConstant->tt)
		{
		case LUA_TNIL:
			protoBytes.push_back(0);
			break;
		case LUA_TSTRING:
		{
			const auto currentConstantString = &currentConstant->value.gc->ts;
			protoBytes.insert(protoBytes.end(),
							  reinterpret_cast<const char *>(currentConstantString->data),
							  reinterpret_cast<const char *>(currentConstantString->data) + currentConstantString->len);
			break;
		}
		case LUA_TNUMBER:
		{
			const lua_Number *n = &currentConstant->value.n;
			protoBytes.insert(protoBytes.end(),
							  reinterpret_cast<const char *>(n),
							  reinterpret_cast<const char *>(n) + sizeof(lua_Number));
			break;
		}
		case LUA_TBOOLEAN:
			protoBytes.push_back(currentConstant->value.b);
			break;
		case LUA_TVECTOR:
			protoBytes.push_back(reinterpret_cast<int *>(currentConstant->value.v)[0] & 0xff000000);
			protoBytes.push_back(reinterpret_cast<int *>(currentConstant->value.v)[0] & 0x00ff0000);
			protoBytes.push_back(reinterpret_cast<int *>(currentConstant->value.v)[0] & 0x0000ff00);
			protoBytes.push_back(reinterpret_cast<int *>(currentConstant->value.v)[0] & 0x000000ff);
			protoBytes.push_back(reinterpret_cast<int *>(currentConstant->value.v)[1] & 0xff000000);
			protoBytes.push_back(reinterpret_cast<int *>(currentConstant->value.v)[1] & 0x00ff0000);
			protoBytes.push_back(reinterpret_cast<int *>(currentConstant->value.v)[1] & 0x0000ff00);
			protoBytes.push_back(reinterpret_cast<int *>(currentConstant->value.v)[1] & 0x000000ff);
			protoBytes.push_back(currentConstant->extra[0] & 0xff000000);
			protoBytes.push_back(currentConstant->extra[0] & 0x00ff0000);
			protoBytes.push_back(currentConstant->extra[0] & 0x0000ff00);
			protoBytes.push_back(currentConstant->extra[0] & 0x000000ff);
			break;
		case LUA_TTABLE:
		{
			const auto currentConstantTable = &currentConstant->value.gc->h;
			if (currentConstantTable->node != dummynode)
			{
				for (int nodeI = 0; nodeI < sizenode(currentConstantTable); nodeI++)
				{
					const auto currentNode = &currentConstantTable->node[nodeI];
					if (currentNode->key.tt != LUA_TSTRING)
						continue;
					const auto nodeString = &currentNode->key.value.gc->ts;
					protoBytes.insert(protoBytes.end(),
									  reinterpret_cast<const char *>(nodeString->data),
									  reinterpret_cast<const char *>(nodeString->data) + nodeString->len);
				}
			}
			break;
		}
		case LUA_TFUNCTION:
		{
			const auto constantFunction = &currentConstant->value.gc->cl;
			if (constantFunction->isC)
			{
				protoBytes.push_back('C');
				break;
			}

			std::vector<unsigned char> functionBytes = getProtoBytes(constantFunction->l.p);
			protoBytes.insert(protoBytes.end(), functionBytes.data(), functionBytes.data() + functionBytes.size());
			break;
		}
		default:
			break;
		}
	}

	for (int i = 0; i < proto->sizep; i++)
	{
		std::vector<unsigned char> currentProtoBytes = getProtoBytes(proto->p[i]);

		protoBytes.insert(protoBytes.end(), currentProtoBytes.data(),
						  currentProtoBytes.data() + currentProtoBytes.size());
	}

	const Instruction *code = static_cast<const Instruction *>(proto->code);
	const size_t codeSize = static_cast<size_t>(proto->sizecode) * sizeof(Instruction);

	protoBytes.insert(
		protoBytes.end(),
		reinterpret_cast<const unsigned char *>(code),
		reinterpret_cast<const unsigned char *>(code) + codeSize);

	return protoBytes;
}

int NewCCHandler(lua_State *L)
{
	const int nargs = lua_gettop(L);
	Closure *key = curr_func(L);
	auto it = NewCClosureMap.find(key);
	if (it == NewCClosureMap.end() || !it->second)
		return 0;

	Closure *target = it->second;

	lua_rawcheckstack(L, 1);
	setclvalue(L, L->top, target);
	L->top++;
	lua_insert(L, 1);

	L->ci->flags |= LUA_CALLINFO_HANDLE;
	// L->baseCcalls++;
	int status = lua_pcall(L, nargs, LUA_MULTRET, 0);
	// L->baseCcalls--;
	if (status != LUA_OK)
	{
		if (lua_isstring(L, -1))
		{
			if (status == LUA_ERRRUN)
			{
				if (!inline_strcmp(lua_tostring(L, -1), OBF("attempt to yield across metamethod/C-call boundary")))
					return lua_yield(L, 0);
			}
			std::string stripped = StripError(lua_tostring(L, -1));
			lua_rawcheckstack(L, 1);
			lua_pushlstring(L, stripped.c_str(), stripped.size());
		}
		lua_error(L);
	}

	if (status == LUA_OK && isyielded(L))
		return C_CALL_YIELD;

	return lua_gettop(L);
};

int NewCCContinuation(lua_State *L, int status)
{
	if (!status)
		return lua_gettop(L);

	std::string stripped = StripError(lua_tostring(L, -1));
	lua_rawcheckstack(L, 1);
	lua_pushlstring(L, stripped.c_str(), stripped.size());
	lua_error(L);
	return 0;
};

ClosureType GetClosureType(Closure *Closure)
{
	if (Closure->isC && Closure->c.f == NewCCHandler)
		return ClosureType::NewCClosure;
	else if (Closure->isC)
		return ClosureType::CClosure;
	return ClosureType::LClosure;
}

namespace Closures
{
	int loadstring(lua_State *L)
	{
		luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
		std::string Source = lua_tostring(L, 1);
		std::string Chunkname = luaL_optlstring(L, 2, Identifier.c_str(), nullptr);

		if (!Execution::Load(L, Source, Chunkname))
		{
			lua_pushnil(L);
			lua_insert(L, -2);
			return 2;
		}

		return 1;
	}

	int checkcaller(lua_State *L)
	{
		lua_pushboolean(L, OurThreadCaller(L));
		return 1;
	}

	int getcallingscript(lua_State *L)
	{
		if (!L->userdata || L->userdata->script.expired() || L->userdata->script.lock() == nullptr)
		{
			lua_pushnil(L);
			return 1;
		}

		Offsets::PushInstance3(L, L->userdata->script.lock());
		return 1;
	}

	int newlclosure(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));

		Closure *closure = clvalue(luaA_toobject(L, 1));

		lua_newtable(L);
		lua_newtable(L);

		lua_rawcheckstack(L, 2);
		sethvalue(L, L->top, closure->env);
		L->top++;
		lua_setfield(L, -2, OBF("__index"));
		sethvalue(L, L->top, closure->env);
		L->top++;
		lua_setfield(L, -2, OBF("__newindex"));
		lua_setreadonly(L, -1, true);
		lua_setmetatable(L, -2);

		std::string WrapperName = GenerateRandomString(16);
		lua_pushvalue(L, -2);
		lua_setfield(L, -2, WrapperName.c_str());

		std::string Script = OBF("return ") + WrapperName + OBF("(...)");
		std::string Bytecode = Execution::CompileScript(Script);
		lua_setsafeenv(L, LUA_GLOBALSINDEX, false);
		int LoadResult = luau_load(L, Identifier.c_str(), Bytecode.data(), Bytecode.size(), -1);
		if (LoadResult == LUA_OK)
		{
			SetProtoCapabilities(clvalue(luaA_toobject(L, -1))->l.p);
			return 1;
		}

		luaL_error(L, "%s", OBF("newlclosure failed to wrap closure"));
		return 0;
	}

	int newcclosure(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		const char *NewCCName = luaL_optlstring(L, 2, nullptr, nullptr);

		Closure *closure = clvalue(luaA_toobject(L, 1));

		if (closure->isC)
		{
			lua_pushvalue(L, 1);
			return 1;
		}

		lua_ref(L, 1);
		lua_pushcclosurek(L, NewCCHandler, NewCCName, 0, NewCCContinuation);
		lua_ref(L, -1);

		NewCClosureMap[clvalue(luaA_toobject(L, -1))] = closure;
		return 1;
	}

	int clonefunction(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));

		lua_ref(L, 1);
		Closure *closure = clvalue(luaA_toobject(L, 1));
		ClosureType Type = GetClosureType(closure);
		if (Type == ClosureType::CClosure)
		{
			lua_clonecfunction(L, 1);
		}
		else if (Type == ClosureType::LClosure)
		{
			lua_clonefunction(L, 1);
		}
		else if (Type == NewCClosure)
		{
			auto it = NewCClosureMap.find(closure);
			Closure *Wrapped = (it != NewCClosureMap.end()) ? it->second : nullptr;

			if (Wrapped)
			{
				lua_pushcclosurek(L, NewCCHandler, nullptr, 0, NewCCContinuation);
				lua_ref(L, -1);
				NewCClosureMap[clvalue(luaA_toobject(L, -1))] = Wrapped;
			}
			else
			{
				lua_pushnil(L);
			}
		}

		return 1;
	}

	int iscclosure(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		lua_pushboolean(L, iscfunction(luaA_toobject(L, 1)));
		return 1;
	}

	int islclosure(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		lua_pushboolean(L, isLfunction(luaA_toobject(L, 1)));
		return 1;
	}

	int isnewcclosure(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		lua_pushboolean(L, NewCClosureMap.find(clvalue(luaA_toobject(L, 1))) != NewCClosureMap.end());
		return 1;
	}

	int getfunctionhash(lua_State *L)
	{
		luaL_argexpected(L, lua_isLfunction(L, 1), 1, OBF("LClosure"));

		Proto *proto = clvalue(luaA_toobject(L, 1))->l.p;
		std::vector<unsigned char> SerializedBytes = getProtoBytes(proto);

		unsigned char Hash[SHA384_DIGEST_LENGTH];
		CALL(&SHA384, SerializedBytes.data(), SerializedBytes.size(), Hash);

		std::stringstream HexStream;
		for (int i = 0; i < SHA384_DIGEST_LENGTH; ++i)
			HexStream << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(Hash[i]);

		std::string HexResult = HexStream.str();
		lua_pushlstring(L, HexResult.c_str(), HexResult.size());
		return 1;
	}

	int comparefunction(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		luaL_argexpected(L, lua_isfunction(L, 2), 2, OBF("function"));

		Closure *Closure1 = clvalue(luaA_toobject(L, 1));
		Closure *Closure2 = clvalue(luaA_toobject(L, 2));

		ClosureType Type = GetClosureType(Closure1);
		ClosureType Type2 = GetClosureType(Closure2);

		if (Type != Type2)
		{
			lua_pushboolean(L, false);
			return 1;
		}

		if (Type == ClosureType::LClosure)
		{
			lua_pushcfunction(L, getfunctionhash, nullptr);
			lua_pushvalue(L, 1);
			int status = lua_pcall(L, 1, 1, 0);
			if (status != LUA_OK)
			{
				lua_pushboolean(L, false);
				return 1;
			}
			const char *Hash = lua_tostring(L, -1);
			lua_pop(L, 1);

			lua_pushcfunction(L, getfunctionhash, nullptr);
			lua_pushvalue(L, 2);
			int status2 = lua_pcall(L, 1, 1, 0);
			if (status2 != LUA_OK)
			{
				lua_pushboolean(L, false);
				return 1;
			}
			const char *Hash2 = lua_tostring(L, -1);
			lua_pop(L, 1);

			lua_pushboolean(L, Hash == Hash2);
			return 1;
		}
		else if (Type == ClosureType::CClosure)
		{
			lua_pushboolean(L, Closure1->c.f == Closure2->c.f && Closure1->c.cont == Closure2->c.cont);
			return 1;
		}
		else if (Type == ClosureType::NewCClosure)
		{
			if (!NewCClosureMap.contains(Closure1) || !NewCClosureMap.contains(Closure2))
			{
				lua_pushboolean(L, false);
				return 1;
			}

			lua_pushboolean(L, NewCClosureMap.at(Closure1) == NewCClosureMap.at(Closure2));
			return 1;
		}

		lua_pushboolean(L, false);
		return 1;
	}

	int isexecutorclosure(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));

		Closure *closure = clvalue(luaA_toobject(L, 1));
		ClosureType Type = GetClosureType(closure);
		if (Type == ClosureType::LClosure)
		{
			void *userdata = closure->l.p->userdata;
			TString *source = closure->l.p->source;
			char chunkbuf[LUA_IDSIZE];
			const char *chunkid = luaO_chunkid(chunkbuf, sizeof(chunkbuf), getstr(source), source->len);
			lua_pushboolean(L, userdata == (void *)&MaxCapabilities || !inline_strcmp(chunkid, Identifier.c_str()));
		}
		else if (Type == ClosureType::CClosure)
		{
			lua_pushboolean(L, CClosures.contains(closure));
		}
		else if (Type == ClosureType::NewCClosure)
		{
			lua_pushboolean(L, closure->c.f == NewCCHandler || closure->c.cont == NewCCContinuation);
		}
		else
		{
			lua_pushboolean(L, NewCClosureMap.contains(closure) || ClosureHookMap.contains(closure));
		}
		return 1;
	}

	int hookproto(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));
		luaL_argexpected(L, lua_isfunction(L, 3), 3, OBF("function"));
		if (!lua_isnoneornil(L, 4))
			luaL_argexpected(L, lua_isnumber(L, 4), 4, OBF("number"));

		Closure *Function = clvalue(luaA_toobject(L, 1));
		int TargetFunctionIndex = lua_tointeger(L, 2);
		Closure *Hook = clvalue(luaA_toobject(L, 3));
		int TargetHookIndex = lua_isnoneornil(L, 4) ? 0 : lua_tointeger(L, 4);

		if (Function == Hook)
			return 0;

		if (GetClosureType(Function) != ClosureType::LClosure || GetClosureType(Hook) != ClosureType::LClosure)
			luaL_error(L, "%s", OBF("LClosure expected for both arguments"));

		if (TargetFunctionIndex < 1 || TargetFunctionIndex > Function->l.p->sizep)
			luaL_error(L, "%s", OBF("target proto index out of range"));
		if (TargetHookIndex != 0 && (TargetHookIndex < 1 || TargetHookIndex > Hook->l.p->sizep))
			luaL_error(L, "%s", OBF("hook proto index out of range"));

		Proto *clone = Function->l.p->p[TargetFunctionIndex - 1];
		Proto *proto = TargetHookIndex == 0 ? Hook->l.p : Hook->l.p->p[TargetHookIndex - 1];

		if (!clone || !proto)
			luaL_error(L, "%s", OBF("invalid function proto"));

		clone->nups = proto->nups;
		clone->numparams = proto->numparams;
		clone->is_vararg = proto->is_vararg;
		clone->maxstacksize = proto->maxstacksize;
		clone->flags = proto->flags;
		clone->execdata = proto->execdata;
		clone->exectarget = proto->exectarget;
		luaM_clonearray(L, clone, clone->lineinfo, proto->lineinfo, proto->sizelineinfo, uint8_t);
		clone->abslineinfo = proto->abslineinfo;
		luaM_clonearray(L, clone, clone->locvars, proto->locvars, proto->sizelocvars, LocVar);
		luaM_clonearray(L, clone, clone->upvalues, proto->upvalues, proto->sizeupvalues, TString *);

		if (proto->source && proto->source->len > 0)
		{
			clone->source = luaS_new(L, getstr(proto->source));
			luaS_fix(clone->source);
		}

		if (proto->debugname && proto->debugname->len > 0)
		{
			clone->debugname = luaS_new(L, getstr(proto->debugname));
			luaS_fix(clone->debugname);
		}

		clone->gclist = proto->gclist;
		clone->userdata = proto->userdata;
		clone->sizelocvars = proto->sizelocvars;
		clone->sizeupvalues = proto->sizeupvalues;
		clone->sizelineinfo = proto->sizelineinfo;
		clone->linegaplog2 = proto->linegaplog2;
		clone->linedefined = proto->linedefined;
		clone->bytecodeid = proto->bytecodeid;
		clone->sizetypeinfo = proto->sizetypeinfo;
		luaM_clonearray(L, clone, clone->typeinfo, proto->typeinfo, proto->sizetypeinfo, uint8_t);
		if (proto->debuginsn)
			clone->debuginsn = proto->debuginsn;
		clone->sizek = proto->sizek;
		luaM_clonearray(L, clone, clone->k, proto->k, proto->sizek, TValue);
		clone->sizep = proto->sizep;
		luaM_clonearray(L, clone, clone->p, proto->p, proto->sizep, Proto *);

		Function->l.p->p[TargetFunctionIndex - 1] = clone;

		Closure *closure = luaF_newLclosure(L, Hook->nupvalues, Hook->env, proto);
		setclvalue(L, L->top, closure);
		L->top++;

		return 1;
	}

	int hookfunction(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		luaL_argexpected(L, lua_isfunction(L, 2), 1, OBF("function"));

		Closure *Function = clvalue(luaA_toobject(L, 1));
		Closure *Hook = clvalue(luaA_toobject(L, 2));
		const char *OldFunctionName = nullptr;
		if (!Function->isC && Function->l.p->debugname)
			OldFunctionName = getstr(Function->l.p->debugname);

		if (Function == Hook)
			return 0;

		lua_ref(L, 1);
		lua_ref(L, 2);

		ClosureType FunctionType = GetClosureType(Function);
		ClosureType HookType = GetClosureType(Hook);

		lua_pushcfunction(L, clonefunction, nullptr);
		lua_pushvalue(L, 1);
		if (lua_pcall(L, 1, 1, 0) != LUA_OK)
			return 0;

		Closure *Cloned = clvalue(luaA_toobject(L, -1));
		lua_pop(L, 1);

		switch (FunctionType)
		{
		case ClosureType::CClosure:
			switch (HookType)
			{
			case ClosureType::CClosure:
			{
				Closure *HookFunc = Hook;
				if (Hook->nupvalues > Function->nupvalues)
					luaL_error(L, "%s", OBF("hook has more upvalues than function"));
				Function->c.f = [](lua_State *) -> int
				{ return 0; };
				for (int i = 0; i < HookFunc->nupvalues; ++i)
					setobj2n(L, &Function->c.upvals[i], &HookFunc->c.upvals[i]);

				Function->env = HookFunc->env;
				Function->stacksize = HookFunc->stacksize;
				Function->preload = HookFunc->preload;
				Function->nupvalues = HookFunc->nupvalues;
				Function->c.cont = (lua_Continuation)HookFunc->c.cont;
				Function->c.f = HookFunc->c.f;

				lua_rawcheckstack(L, 1);
				setclvalue(L, L->top, Cloned);
				L->top++;
				if (ClosureHookMap.find(Function) == ClosureHookMap.end())
					ClosureHookMap[Function] = Cloned;
				return 1;
			}
			case ClosureType::LClosure:
				Function->c.f = NewCCHandler;
				Function->c.cont = NewCCContinuation;
				NewCClosureMap[Function] = Hook;
				lua_rawcheckstack(L, 1);
				setclvalue(L, L->top, Cloned);
				L->top++;
				if (ClosureHookMap.find(Function) == ClosureHookMap.end())
					ClosureHookMap[Function] = Cloned;
				return 1;

			case ClosureType::NewCClosure:
				if (NewCClosureMap.find(Hook) == NewCClosureMap.end())
					luaL_error(L, "%s", OBF("hook could not be found"));
				{
					auto NonWrapped = NewCClosureMap.at(Hook);
					Function->c.f = NewCCHandler;
					Function->c.cont = NewCCContinuation;
					NewCClosureMap[Function] = NonWrapped;

					lua_rawcheckstack(L, 1);
					setclvalue(L, L->top, Cloned);
					L->top++;
					if (ClosureHookMap.find(Function) == ClosureHookMap.end())
						ClosureHookMap[Function] = Cloned;
					return 1;
				}

			default:
				break;
			}
			break;

		case ClosureType::LClosure:
			switch (HookType)
			{
			case ClosureType::LClosure:
				Function->env = Hook->env;
				Function->nupvalues = Hook->nupvalues;
				Function->stacksize = Hook->stacksize;
				Function->preload = Hook->preload;
				for (int i = 0; i < Hook->nupvalues; ++i)
					setobj2n(L, &Function->l.uprefs[i], &Hook->l.uprefs[i]);
				Function->l.p = Hook->l.p;

				setclvalue(L, L->top, Cloned);
				L->top++;
				if (ClosureHookMap.find(Function) == ClosureHookMap.end())
					ClosureHookMap[Function] = Cloned;
				return 1;

			case ClosureType::CClosure:
			{
				lua_pushcfunction(L, newlclosure, nullptr);
				lua_pushvalue(L, 2);
				int status = lua_pcall(L, 1, 1, 0);
				if (status != LUA_OK)
					luaL_error(L, "%s", OBF("failed to wrap closure"));
				lua_ref(L, -1);
				Closure *closure = clvalue(luaA_toobject(L, -1));
				lua_pop(L, 1);

				Function->env = closure->env;
				Function->nupvalues = closure->nupvalues;
				Function->stacksize = closure->stacksize;
				Function->preload = closure->preload;
				for (int i = 0; i < closure->nupvalues; ++i)
					setobj2n(L, &Function->l.uprefs[i], &closure->l.uprefs[i]);
				Function->l.p = closure->l.p;

				setclvalue(L, L->top, Cloned);
				L->top++;
				if (ClosureHookMap.find(Function) == ClosureHookMap.end())
					ClosureHookMap[Function] = Cloned;
				return 1;
			}

			case ClosureType::NewCClosure:
			{
				if (NewCClosureMap.find(Hook) == NewCClosureMap.end())
					luaL_error(L, "%s", OBF("hook could not be found"));
				auto NonWrapped = NewCClosureMap.at(Hook);
				lua_pushcfunction(L, newlclosure, nullptr);
				lua_pushvalue(L, 2);
				int status = lua_pcall(L, 1, 1, 0);
				if (status != LUA_OK)
					luaL_error(L, "%s", OBF("failed to wrap closure"));
				lua_ref(L, -1);

				Closure *closure = clvalue(luaA_toobject(L, -1));
				lua_pop(L, 1);

				Function->env = closure->env;
				Function->nupvalues = closure->nupvalues;
				Function->stacksize = closure->stacksize;
				Function->preload = closure->preload;
				for (int i = 0; i < closure->nupvalues; ++i)
					setobj2n(L, &Function->l.uprefs[i], &closure->l.uprefs[i]);
				Function->l.p = closure->l.p;
				if (OldFunctionName)
				{
					Function->l.p->debugname = luaS_new(L, OldFunctionName);
					luaS_fix(Function->l.p->debugname);
				}

				setclvalue(L, L->top, Cloned);
				L->top++;
				if (ClosureHookMap.find(Function) == ClosureHookMap.end())
					ClosureHookMap[Function] = Cloned;
				return 1;
			}

			default:
				break;
			}
			break;

		case ClosureType::NewCClosure:
			switch (HookType)
			{
			case ClosureType::NewCClosure:
				if (NewCClosureMap.find(Hook) == NewCClosureMap.end())
					luaL_error(L, "%s", OBF("hook could not be found"));

				NewCClosureMap[Function] = NewCClosureMap.at(Hook);
				setclvalue(L, L->top, Cloned);
				L->top++;
				if (ClosureHookMap.find(Function) == ClosureHookMap.end())
					ClosureHookMap[Function] = Cloned;
				return 1;

			case ClosureType::LClosure:
				if (NewCClosureMap.find(Function) == NewCClosureMap.end())
					luaL_error(L, "%s", OBF("hook could not be found"));

				NewCClosureMap[Function] = Hook;
				setclvalue(L, L->top, Cloned);
				L->top++;
				if (ClosureHookMap.find(Function) == ClosureHookMap.end())
					ClosureHookMap[Function] = Cloned;
				return 1;

			case ClosureType::CClosure:
				if (NewCClosureMap.find(Function) == NewCClosureMap.end())
					luaL_error(L, "%s", OBF("hook could not be found"));

				NewCClosureMap[Function] = Hook;
				setclvalue(L, L->top, Cloned);
				L->top++;
				if (ClosureHookMap.find(Function) == ClosureHookMap.end())
					ClosureHookMap[Function] = Cloned;
				return 1;

			default:
				break;
			}
			break;

		default:
			break;
		}

		luaL_error(L, "%s", OBF("provided hooking pair is not supported"));
	}

	int restorefunction(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));

		Closure *Original = clvalue(luaA_toobject(L, 1));
		lua_ref(L, 1);

		if (ClosureHookMap.find(Original) == ClosureHookMap.end())
			luaL_error(L, "%s", OBF("function is not hooked"));

		Closure *Hook = ClosureHookMap.at(Original);
		ClosureHookMap.erase(Original);

		ClosureType FunctionType = GetClosureType(Original);
		ClosureType HookType = GetClosureType(Hook);

		if (FunctionType == ClosureType::CClosure && HookType == ClosureType::CClosure)
		{
			Closure *Hooked = Hook;
			if (Hook->nupvalues > Original->nupvalues)
				luaL_error(L, "%s", OBF("hook has more upvalues than function"));
			Original->c.f = [](lua_State *) -> int
			{ return 0; };

			for (int i = 0; i < Hooked->nupvalues; ++i)
				setobj2n(L, &Original->c.upvals[i], &Hooked->c.upvals[i]);

			Original->env = Hooked->env;
			Original->stacksize = Hooked->stacksize;
			Original->preload = Hooked->preload;
			Original->c.cont = (lua_Continuation)Hooked->c.cont;
			Original->c.f = Hooked->c.f;
		}
		else if (FunctionType == ClosureType::CClosure && HookType == ClosureType::LClosure)
		{
			Original->c.f = NewCCHandler;
			Original->c.cont = NewCCContinuation;
			NewCClosureMap[Original] = Hook;
		}
		else if (FunctionType == ClosureType::LClosure && HookType == ClosureType::LClosure)
		{
			Original->env = Hook->env;
			Original->nupvalues = Hook->nupvalues;
			Original->stacksize = Hook->stacksize;
			Original->preload = Hook->preload;

			for (int i = 0; i < Hook->nupvalues; ++i)
				setobj2n(L, &Original->l.uprefs[i], &Hook->l.uprefs[i]);

			Original->l.p = Hook->l.p;
		}
		else if (FunctionType == ClosureType::LClosure && HookType == ClosureType::CClosure)
		{
			lua_pushcfunction(L, newlclosure, nullptr);
			lua_pushvalue(L, 1);
			int status = lua_pcall(L, 1, 1, 0);
			if (status != LUA_OK)
				luaL_error(L, "%s", OBF("failed to wrap closure"));
			lua_ref(L, -1);
			Closure *closure = clvalue(luaA_toobject(L, -1));
			lua_pop(L, 1);

			Original->env = closure->env;
			Original->nupvalues = closure->nupvalues;
			Original->stacksize = closure->stacksize;
			Original->preload = closure->preload;
			for (int i = 0; i < closure->nupvalues; ++i)
				setobj2n(L, &Original->l.uprefs[i], &closure->l.uprefs[i]);
			Original->l.p = closure->l.p;
		}
		else if (FunctionType == ClosureType::NewCClosure && HookType == ClosureType::NewCClosure)
		{
			if (NewCClosureMap.find(Hook) == NewCClosureMap.end())
				luaL_error(L, "%s", OBF("hook could not be found"));
			NewCClosureMap[Original] = NewCClosureMap.at(Hook);
		}
		else if (FunctionType == ClosureType::NewCClosure && (HookType == ClosureType::LClosure || HookType == ClosureType::CClosure))
		{
			if (NewCClosureMap.find(Original) == NewCClosureMap.end())
				luaL_error(L, "%s", OBF("hook could not be found"));
			NewCClosureMap[Original] = Hook;
		}
		else if (FunctionType == ClosureType::CClosure && HookType == ClosureType::NewCClosure)
		{
			if (NewCClosureMap.find(Hook) == NewCClosureMap.end())
				luaL_error(L, "%s", OBF("hook could not be found"));
			Original->c.f = NewCCHandler;
			Original->c.cont = NewCCContinuation;
			NewCClosureMap[Original] = NewCClosureMap.at(Hook);
		}
		else
		{
			luaL_error(L, "%s", OBF("failed to restore function"));
		}

		return 0;
	}

	int isfunctionhooked(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		lua_pushboolean(L, ClosureHookMap.find(clvalue(luaA_toobject(L, 1))) != ClosureHookMap.end());
		return 1;
	}

	int hookmetamethod(lua_State *L)
	{
		luaL_argexpected(L, (lua_isuserdata(L, 1) || lua_istable(L, 1)), 1, OBF("userdata or table"));
		luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
		luaL_argexpected(L, lua_isfunction(L, 3), 3, OBF("function"));
		luaL_argcheck(L, lua_getmetatable(L, 1), 1, OBF("invalid metatable provided"));
		lua_ref(L, 3);
		const char *MetatableName = lua_tostring(L, 2);

		int type = lua_getfield(L, -1, MetatableName);
		if (type == LUA_TNIL)
			luaL_error(L, "%s", OBF("invalid metamethod provided"));
		lua_setreadonly(L, -2, false);
		lua_pushcclosure(L, Closures::hookfunction, nullptr, 0);
		lua_pushvalue(L, -2);
		lua_pushvalue(L, 3);
		int status = lua_pcall(L, 2, 1, 0);
		if (status != LUA_OK)
			luaL_error(L, "%s", OBF("failed to hook closure"));
		lua_setreadonly(L, -3, true);
		return 1;
	}

	int setstackhidden(lua_State *L)
	{
		return 0;
	}
}
