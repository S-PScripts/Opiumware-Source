
static bool isFastCall(LuauOpcode op)
{
    switch (int(op))
    {
    case LOP_FASTCALL:
    case LOP_FASTCALL1:
    case LOP_FASTCALL2:
    case LOP_FASTCALL2K:
    case LOP_FASTCALL3:
        return true;

    default:
        return false;
    }
}

static bool isJumpD(LuauOpcode op)
{
    switch (int(op))
    {
    case LOP_JUMP:
    case LOP_JUMPIF:
    case LOP_JUMPIFNOT:
    case LOP_JUMPIFEQ:
    case LOP_JUMPIFLE:
    case LOP_JUMPIFLT:
    case LOP_JUMPIFNOTEQ:
    case LOP_JUMPIFNOTLE:
    case LOP_JUMPIFNOTLT:
    case LOP_FORNPREP:
    case LOP_FORNLOOP:
    case LOP_FORGPREP:
    case LOP_FORGLOOP:
    case LOP_FORGPREP_INEXT:
    case LOP_FORGPREP_NEXT:
    case LOP_JUMPBACK:
    case LOP_JUMPXEQKNIL:
    case LOP_JUMPXEQKB:
    case LOP_JUMPXEQKN:
    case LOP_JUMPXEQKS:
        return true;

    default:
        return false;
    }
}

static bool isSkipC(LuauOpcode op)
{
    switch (int(op))
    {
    case LOP_LOADB:
        return true;

    default:
        return false;
    }
}

static void AppendByte(std::string &out, uint8_t value)
{
    out.push_back(static_cast<char>(value));
}

static void AppendVarInt(std::string &out, uint32_t value)
{
    do
    {
        uint8_t byte = static_cast<uint8_t>(value & 0x7F);
        value >>= 7;
        if (value != 0)
            byte |= 0x80;
        AppendByte(out, byte);
    } while (value != 0);
}

template <typename T>
static void AppendPod(std::string &out, const T &value)
{
    const char *bytes = reinterpret_cast<const char *>(&value);
    out.append(bytes, bytes + sizeof(T));
}

struct BytecodeSerializeContext
{
    std::vector<Proto *> Protos;
    std::unordered_map<Proto *, uint32_t> ProtoIds;
    std::vector<TString *> Strings;
    std::unordered_map<TString *, uint32_t> StringIds;
    LuaTable *Environment = nullptr;
    std::unordered_map<Proto *, std::unordered_map<int, uint32_t>> ProtoImportIds;
    TString *SyntheticImportNamespace = nullptr;
    uint32_t SyntheticImportCounter = 0;
};

struct ImportPath
{
    uint8_t Count = 0;
    TString *Parts[3] = {nullptr, nullptr, nullptr};
};

static void CollectProtoGraph(Proto *proto, BytecodeSerializeContext &ctx)
{
    if (!proto || ctx.ProtoIds.find(proto) != ctx.ProtoIds.end())
        return;

    for (int i = 0; i < proto->sizep; ++i)
        CollectProtoGraph(proto->p[i], ctx);

    for (int i = 0; i < proto->sizek; ++i)
    {
        const TValue *kv = &proto->k[i];
        if (ttisfunction(kv))
        {
            Closure *closure = clvalue(kv);
            if (!closure->isC)
                CollectProtoGraph(closure->l.p, ctx);
        }
    }

    const uint32_t id = static_cast<uint32_t>(ctx.Protos.size());
    ctx.Protos.push_back(proto);
    ctx.ProtoIds[proto] = id;
}

static uint32_t GetStringId(BytecodeSerializeContext &ctx, TString *stringValue)
{
    if (!stringValue)
        return 0;

    auto it = ctx.StringIds.find(stringValue);
    if (it != ctx.StringIds.end())
        return it->second;

    const uint32_t id = static_cast<uint32_t>(ctx.Strings.size()) + 1;
    ctx.Strings.push_back(stringValue);
    ctx.StringIds[stringValue] = id;
    return id;
}

static bool StringEquals(TString *lhs, TString *rhs)
{
    return lhs == rhs || (lhs && rhs && lhs->len == rhs->len && memcmp(getstr(lhs), getstr(rhs), lhs->len) == 0);
}

static bool EncodeImportId(const int *ids, uint8_t count, uint32_t &importId)
{
    if (count < 1 || count > 3)
        return false;

    for (uint8_t i = 0; i < count; ++i)
    {
        if (ids[i] < 0 || ids[i] >= 1024)
            return false;
    }

    switch (count)
    {
    case 1:
        importId = (1u << 30) | (static_cast<uint32_t>(ids[0]) << 20);
        return true;

    case 2:
        importId = (2u << 30) | (static_cast<uint32_t>(ids[0]) << 20) | (static_cast<uint32_t>(ids[1]) << 10);
        return true;

    case 3:
        importId = (3u << 30) | (static_cast<uint32_t>(ids[0]) << 20) | (static_cast<uint32_t>(ids[1]) << 10) | static_cast<uint32_t>(ids[2]);
        return true;

    default:
        return false;
    }
}

static bool BuildImportIdFromPath(Proto *proto, const ImportPath &path, uint32_t &importId)
{
    if (path.Count < 1 || path.Count > 3)
        return false;

    int ids[3] = {-1, -1, -1};
    for (uint8_t part = 0; part < path.Count; ++part)
    {
        for (int i = 0; i < proto->sizek; ++i)
        {
            const TValue *kv = &proto->k[i];
            if (ttisstring(kv) && StringEquals(tsvalue(kv), path.Parts[part]))
            {
                ids[part] = i;
                break;
            }
        }

        if (ids[part] < 0)
            return false;
    }

    return EncodeImportId(ids, path.Count, importId);
}

static bool FindImportPathInTableExact(
    lua_State *L,
    int tableIndex,
    const TValue *target,
    ImportPath &path,
    int depth,
    int TargetDepth,
    LuaTable **visited,
    int visitedCount)
{
    if (depth >= TargetDepth || !target)
        return false;

    const TValue *tableValue = luaA_toobject(L, tableIndex);
    if (!tableValue || !ttistable(tableValue))
        return false;

    LuaTable *table = hvalue(tableValue);
    for (int i = 0; i < visitedCount; ++i)
    {
        if (visited[i] == table)
            return false;
    }
    visited[visitedCount++] = table;

    lua_pushnil(L);
    while (lua_next(L, tableIndex))
    {
        const TValue *key = luaA_toobject(L, -2);
        const TValue *value = luaA_toobject(L, -1);

        if (ttisstring(key))
        {
            path.Parts[depth] = tsvalue(key);

            if (depth + 1 == TargetDepth)
            {
                if (luaO_rawequalObj(value, target))
                {
                    path.Count = static_cast<uint8_t>(TargetDepth);
                    lua_pop(L, 2);
                    return true;
                }
            }
            else if (ttistable(value) && FindImportPathInTableExact(L, lua_gettop(L), target, path, depth + 1, TargetDepth, visited, visitedCount))
            {
                lua_pop(L, 2);
                return true;
            }
        }

        lua_pop(L, 1);
    }

    path.Parts[depth] = nullptr;
    return false;
}

static bool FindImports(lua_State *L, LuaTable *env, const TValue *target, ImportPath &path);

[[maybe_unused]] static bool FindImports(lua_State *L, LuaTable *env, Closure *target, ImportPath &path)
{
    if (!L || !env || !target)
        return false;

    TValue targetValue;
    setclvalue(L, &targetValue, target);
    return FindImports(L, env, &targetValue, path);
}

static bool FindImports(lua_State *L, LuaTable *env, const TValue *target, ImportPath &path)
{
    if (!L || !env || !target)
        return false;

    TValue v;
    sethvalue(L, &v, env);
    luaA_pushobject(L, &v);
    const int Index = lua_gettop(L);

    for (int TargetDepth = 1; TargetDepth <= 3; ++TargetDepth)
    {
        ImportPath candidate{};
        LuaTable *visited[3] = {};
        if (FindImportPathInTableExact(L, Index, target, candidate, 0, TargetDepth, visited, 0))
        {
            path = candidate;
            lua_pop(L, 1);
            return true;
        }
    }

    lua_pop(L, 1);
    return false;
}

static uint64_t NextSyntheticImportNamespaceId()
{
    static uint64_t Counter = 0;
    return ++Counter;
}

static bool StashSyntheticImport(lua_State *L, BytecodeSerializeContext &ctx, const TValue *target, ImportPath &path)
{
    if (!L || !ctx.Environment || !target)
        return false;

    const char *syntheticroot = OBF("_bytecodeimports");

    TValue envValue;
    sethvalue(L, &envValue, ctx.Environment);
    luaA_pushobject(L, &envValue);
    const int index = lua_gettop(L);

    if (lua_rawgetfield(L, index, syntheticroot) != LUA_TTABLE)
    {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_rawsetfield(L, index, syntheticroot);
    }
    const int rootIndex = lua_gettop(L);

    if (!ctx.SyntheticImportNamespace)
    {
        const std::string key = std::string(OBF("__capture_")) + std::to_string(NextSyntheticImportNamespaceId());
        ctx.SyntheticImportNamespace = luaS_new(L, key.c_str());
    }

    const char *key = getstr(ctx.SyntheticImportNamespace);
    if (lua_rawgetfield(L, rootIndex, key) != LUA_TTABLE)
    {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_rawsetfield(L, rootIndex, key);
    }
    const int ind = lua_gettop(L);

    const std::string valueKey = std::string(OBF("__value_")) + std::to_string(ctx.SyntheticImportCounter++);
    luaA_pushobject(L, target);
    lua_rawsetfield(L, ind, valueKey.c_str());

    path.Count = 3;
    path.Parts[0] = luaS_new(L, syntheticroot);
    path.Parts[1] = ctx.SyntheticImportNamespace;
    path.Parts[2] = luaS_new(L, valueKey.c_str());

    lua_pop(L, 3);
    return true;
}

static bool FindOrCreateImportPath(lua_State *L, BytecodeSerializeContext &ctx, const TValue *target, ImportPath &path)
{
    if (FindImports(L, ctx.Environment, target, path))
        return true;

    return StashSyntheticImport(L, ctx, target, path);
}

static uint8_t DecodeOpcode(uint8_t finalOpcode);

static void CollectImportMetadataFromProto(Proto *proto, BytecodeSerializeContext &ctx)
{
    std::unordered_map<int, uint32_t> importIds;

    for (int i = 0; i < proto->sizecode;)
    {
        const uint32_t insn = proto->code[i];
        const uint8_t Final = LUAU_INSN_OP(insn);
        const uint8_t Raw = DecodeOpcode(Final);
        const LuauOpcode opcode = LuauOpcode(Raw);
        const int opLen = Luau::getOpLength(opcode);

        if (opcode == LOP_GETIMPORT && i + 1 < proto->sizecode)
        {
            const int constantIndex = LUAU_INSN_D(insn);
            const uint32_t importId = proto->code[i + 1];

            if (constantIndex >= 0 && constantIndex < proto->sizek)
                importIds.emplace(constantIndex, importId);
        }

        i += opLen;
    }

    if (!importIds.empty())
        ctx.ProtoImportIds[proto] = std::move(importIds);
}

static void AppendImportConstant(std::string &out, uint32_t importId)
{
    AppendByte(out, LBC_CONSTANT_IMPORT);
    AppendPod<uint32_t>(out, importId);
}

static bool TryGetImportIdForProtoConstant(lua_State *L, Proto *proto, const TValue *kv, BytecodeSerializeContext &ctx, uint32_t &importId)
{
    if (!proto || !kv)
        return false;

    const int constantIndex = static_cast<int>(kv - proto->k);
    auto protoImportIt = ctx.ProtoImportIds.find(proto);
    if (protoImportIt != ctx.ProtoImportIds.end())
    {
        auto importIt = protoImportIt->second.find(constantIndex);
        if (importIt != protoImportIt->second.end())
        {
            importId = importIt->second;
            return true;
        }
    }

    ImportPath path{};
    if (!FindImports(L, ctx.Environment, kv, path))
        return false;

    return BuildImportIdFromPath(proto, path, importId);
}

static bool CanSerializeStandaloneConstant(const TValue *kv, const BytecodeSerializeContext &ctx)
{
    switch (ttype(kv))
    {
    case LUA_TNIL:
    case LUA_TBOOLEAN:
    case LUA_TNUMBER:
    case LUA_TSTRING:
    case LUA_TVECTOR:
        return true;

    case LUA_TFUNCTION:
    {
        Closure *closure = clvalue(kv);
        return !closure->isC && ctx.ProtoIds.find(closure->l.p) != ctx.ProtoIds.end();
    }

    default:
        return false;
    }
}

static void CollectStringsFromProto(Proto *proto, BytecodeSerializeContext &ctx)
{
    GetStringId(ctx, proto->debugname);

    for (int i = 0; i < proto->sizek; ++i)
    {
        const TValue *kv = &proto->k[i];
        if (ttisstring(kv))
            GetStringId(ctx, tsvalue(kv));
    }

    for (int i = 0; i < proto->sizelocvars; ++i)
        GetStringId(ctx, proto->locvars[i].varname);

    for (int i = 0; i < proto->sizeupvalues; ++i)
        GetStringId(ctx, proto->upvalues[i]);
}

static int FindConstantIndex(Proto *proto, const TValue *value)
{
    for (int i = 0; i < proto->sizek; ++i)
    {
        if (luaO_rawequalObj(&proto->k[i], value))
            return i;
    }
    return -1;
}

static bool SerializeTableConstant(lua_State *L, Proto *proto, LuaTable *table, std::string &out, std::string &error)
{
    std::vector<uint32_t> Indexes;
    Indexes.reserve(16);

    TValue tableValue;
    sethvalue(L, &tableValue, table);
    luaA_pushobject(L, &tableValue);
    lua_pushnil(L);

    while (lua_next(L, -2))
    {
        const TValue *keyValue = luaA_toobject(L, -2);
        int keyIndex = FindConstantIndex(proto, keyValue);
        if (keyIndex < 0)
        {
            // Preserve serializer progress even when runtime table keys are no longer
            // representable by the proto constant table.
            lua_pop(L, 1);
            continue;
        }

        Indexes.push_back(static_cast<uint32_t>(keyIndex));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);

    AppendVarInt(out, static_cast<uint32_t>(Indexes.size()));
    for (uint32_t keyIndex : Indexes)
        AppendVarInt(out, keyIndex);

    return true;
}

static bool SerializeConstant(lua_State *L, Proto *proto, const TValue *kv, BytecodeSerializeContext &ctx, std::string &out, std::string &error)
{
    uint32_t importId = 0;
    if (proto)
    {
        const int constantIndex = static_cast<int>(kv - proto->k);
        auto protoImportIt = ctx.ProtoImportIds.find(proto);
        if (protoImportIt != ctx.ProtoImportIds.end())
        {
            auto importIt = protoImportIt->second.find(constantIndex);
            if (importIt != protoImportIt->second.end())
            {
                AppendImportConstant(out, importIt->second);
                return true;
            }
        }
    }

    switch (ttype(kv))
    {
    case LUA_TNIL:
        AppendByte(out, LBC_CONSTANT_NIL);
        return true;

    case LUA_TBOOLEAN:
        AppendByte(out, LBC_CONSTANT_BOOLEAN);
        AppendByte(out, static_cast<uint8_t>(bvalue(kv) ? 1 : 0));
        return true;

    case LUA_TNUMBER:
        AppendByte(out, LBC_CONSTANT_NUMBER);
        AppendPod<double>(out, nvalue(kv));
        return true;

    case LUA_TSTRING:
        AppendByte(out, LBC_CONSTANT_STRING);
        AppendVarInt(out, GetStringId(ctx, tsvalue(kv)));
        return true;

    case LUA_TVECTOR:
    {
        AppendByte(out, LBC_CONSTANT_VECTOR);
        const float *v = vvalue(kv);
        AppendPod<float>(out, v[0]);
        AppendPod<float>(out, v[1]);
        AppendPod<float>(out, v[2]);
        AppendPod<float>(out, v[3]);
        return true;
    }

    case LUA_TTABLE:
        AppendByte(out, LBC_CONSTANT_TABLE);
        return SerializeTableConstant(L, proto, hvalue(kv), out, error);

    case LUA_TFUNCTION:
    {
        Closure *closure = clvalue(kv);
        if (closure->isC)
        {
            if (!TryGetImportIdForProtoConstant(L, proto, kv, ctx, importId))
            {
                error = OBF("unsupported C closure constant");
                return false;
            }

            AppendImportConstant(out, importId);
            return true;
        }

        auto it = ctx.ProtoIds.find(closure->l.p);
        if (it == ctx.ProtoIds.end())
        {
            error = OBF("failed to resolve closure constant proto");
            return false;
        }

        AppendByte(out, LBC_CONSTANT_CLOSURE);
        AppendVarInt(out, it->second);
        return true;
    }

    default:
        error = OBF("unsupported constant type");
        return false;
    }
}

struct SyntheticCaptureValue
{
    TValue Value;
    UpVal *SourceUpvalue;
    bool IsFromUpvalue;
    bool IsOpenUpvalue;
};

static bool SerializeStandaloneConstant(const TValue *kv, BytecodeSerializeContext &ctx, std::string &out, std::string &error)
{
    switch (ttype(kv))
    {
    case LUA_TNIL:
        AppendByte(out, LBC_CONSTANT_NIL);
        return true;

    case LUA_TBOOLEAN:
        AppendByte(out, LBC_CONSTANT_BOOLEAN);
        AppendByte(out, static_cast<uint8_t>(bvalue(kv) ? 1 : 0));
        return true;

    case LUA_TNUMBER:
        AppendByte(out, LBC_CONSTANT_NUMBER);
        AppendPod<double>(out, nvalue(kv));
        return true;

    case LUA_TSTRING:
        AppendByte(out, LBC_CONSTANT_STRING);
        AppendVarInt(out, GetStringId(ctx, tsvalue(kv)));
        return true;

    case LUA_TVECTOR:
    {
        AppendByte(out, LBC_CONSTANT_VECTOR);
        const float *v = vvalue(kv);
        AppendPod<float>(out, v[0]);
        AppendPod<float>(out, v[1]);
        AppendPod<float>(out, v[2]);
        AppendPod<float>(out, v[3]);
        return true;
    }

    case LUA_TFUNCTION:
    {
        Closure *captured = clvalue(kv);
        if (captured->isC)
        {
            error = OBF("unsupported captured C closure constant");
            return false;
        }

        auto it = ctx.ProtoIds.find(captured->l.p);
        if (it == ctx.ProtoIds.end())
        {
            error = OBF("failed to resolve captured closure proto");
            return false;
        }

        AppendByte(out, LBC_CONSTANT_CLOSURE);
        AppendVarInt(out, it->second);
        return true;
    }

    default:
        error = OBF("unsupported captured upvalue constant type");
        return false;
    }
}

static uint16_t *GetOpcodeReverseMap()
{
    static uint16_t ReverseMap[256];
    static bool Init = false;

    if (!Init)
    {
        uint8_t *Encoder = (uint8_t *)(Offsets::LuauOpcodeLookupTable);
        for (size_t i = 0; i < 256; i++)
        {
            uint8_t val = Encoder[i];
            ReverseMap[val] = (uint16_t)i;
        }
        Init = true;
    }

    return ReverseMap;
}

static uint8_t DecodeOpcode(uint8_t finalOpcode)
{
    uint16_t *reverseMap = GetOpcodeReverseMap();
    const uint8_t caseOpcode = static_cast<uint8_t>(reverseMap[finalOpcode]);
    return static_cast<uint8_t>(caseOpcode * 203); // modular inverse of 227 in uint8
}

static uint8_t RawOpcodeToCaseOpcode(uint8_t Raw)
{
    return static_cast<uint8_t>(Raw * 227);
}

static uint8_t VmFinalOpcodeToCaseOpcode(uint8_t finalOpcode)
{
    uint16_t *reverseMap = GetOpcodeReverseMap();
    return static_cast<uint8_t>(reverseMap[finalOpcode]);
}

static uint32_t EncodeABC(LuauOpcode op, uint8_t a, uint8_t b, uint8_t c)
{
    const uint8_t caseOpcode = RawOpcodeToCaseOpcode(static_cast<uint8_t>(op));
    return static_cast<uint32_t>(caseOpcode) | (static_cast<uint32_t>(a) << 8) | (static_cast<uint32_t>(b) << 16) | (static_cast<uint32_t>(c) << 24);
}

static uint32_t EncodeAD(LuauOpcode op, uint8_t a, int16_t d)
{
    const uint8_t caseOpcode = RawOpcodeToCaseOpcode(static_cast<uint8_t>(op));
    return static_cast<uint32_t>(caseOpcode) | (static_cast<uint32_t>(a) << 8) | (static_cast<uint32_t>(static_cast<uint16_t>(d)) << 16);
}

static bool SerializeSyntheticRootProto(
    lua_State *L,
    BytecodeSerializeContext &ctx,
    const std::vector<SyntheticCaptureValue> &capturedUpvalues,
    uint32_t childGlobalProtoId,
    std::string &out,
    std::string &error)
{
    const size_t upvalueCount = capturedUpvalues.size();
    if (upvalueCount > 255)
    {
        error = OBF("too many upvalues to serialize");
        return false;
    }

    const Proto *childProto = (childGlobalProtoId < ctx.Protos.size()) ? ctx.Protos[childGlobalProtoId] : nullptr;

    struct SyntheticCaptureOp
    {
        uint8_t CaptureKind;
        uint8_t SourceIndex;
    };

    struct SyntheticConstantEntry
    {
        enum class Kind : uint8_t
        {
            Value,
            Import,
        };

        Kind EntryKind = Kind::Value;
        TValue Value{};
        uint32_t ImportId = 0;
    };

    std::vector<SyntheticConstantEntry> syntheticConstants;
    syntheticConstants.reserve(upvalueCount);

    std::vector<uint32_t> registerDebugNames;
    registerDebugNames.reserve(upvalueCount);

    std::vector<SyntheticCaptureOp> captureOps;
    captureOps.reserve(upvalueCount);

    std::unordered_map<UpVal *, uint8_t> openUpvalueRegisters;
    std::unordered_map<UpVal *, uint8_t> closedUpvalueSlots;

    std::vector<uint8_t> wrapperUpvalueInitRegisters;
    std::vector<uint32_t> wrapperUpvalueDebugNames;

    auto getCaptureNameId = [&](size_t index) -> uint32_t
    {
        if (!childProto || index >= static_cast<size_t>(childProto->sizeupvalues))
            return 0;
        return GetStringId(ctx, childProto->upvalues[index]);
    };

    auto pushSyntheticConstant = [&](const SyntheticConstantEntry &entry, uint32_t nameId, uint8_t &outReg) -> bool
    {
        if (syntheticConstants.size() >= 255)
        {
            error = OBF("synthetic wrapper exceeded register budget");
            return false;
        }
        outReg = static_cast<uint8_t>(syntheticConstants.size());
        syntheticConstants.push_back(entry);
        registerDebugNames.push_back(nameId);
        return true;
    };

    auto allocateRegister = [&](const TValue &value, uint32_t nameId, uint8_t &outReg) -> bool
    {
        if (CanSerializeStandaloneConstant(&value, ctx))
        {
            SyntheticConstantEntry valueEntry{};
            valueEntry.EntryKind = SyntheticConstantEntry::Kind::Value;
            valueEntry.Value = value;
            return pushSyntheticConstant(valueEntry, nameId, outReg);
        }

        ImportPath path{};
        if (FindOrCreateImportPath(L, ctx, &value, path))
        {
            int ids[3] = {-1, -1, -1};
            for (uint8_t part = 0; part < path.Count; ++part)
            {
                SyntheticConstantEntry stringEntry{};
                stringEntry.EntryKind = SyntheticConstantEntry::Kind::Value;
                setsvalue(L, &stringEntry.Value, path.Parts[part]);

                uint8_t stringReg = 0;
                if (!pushSyntheticConstant(stringEntry, 0, stringReg))
                    return false;

                ids[part] = stringReg;
            }

            uint32_t importId = 0;
            if (!EncodeImportId(ids, path.Count, importId))
            {
                error = OBF("unsupported captured upvalue constant type");
                return false;
            }

            SyntheticConstantEntry importEntry{};
            importEntry.EntryKind = SyntheticConstantEntry::Kind::Import;
            importEntry.ImportId = importId;
            return pushSyntheticConstant(importEntry, nameId, outReg);
        }

        error = ttisfunction(&value) && clvalue(&value)->isC
                    ? OBF("unsupported captured C closure constant")
                    : OBF("unsupported captured upvalue constant type");
        return false;
    };

    auto updateRegisterName = [&](uint8_t reg, uint32_t nameId)
    {
        if (nameId == 0)
            return;
        if (reg < registerDebugNames.size() && registerDebugNames[reg] == 0)
            registerDebugNames[reg] = nameId;
    };

    for (size_t i = 0; i < upvalueCount; ++i)
    {
        const SyntheticCaptureValue &capture = capturedUpvalues[i];
        const uint32_t captureNameId = getCaptureNameId(i);

        if (capture.IsFromUpvalue && capture.SourceUpvalue)
        {
            if (capture.IsOpenUpvalue)
            {
                uint8_t reg = 0;
                auto it = openUpvalueRegisters.find(capture.SourceUpvalue);
                if (it == openUpvalueRegisters.end())
                {
                    if (!allocateRegister(capture.Value, captureNameId, reg))
                        return false;
                    openUpvalueRegisters[capture.SourceUpvalue] = reg;
                }
                else
                {
                    reg = it->second;
                    updateRegisterName(reg, captureNameId);
                }

                captureOps.push_back({static_cast<uint8_t>(LCT_REF), reg});
                continue;
            }

            auto it = closedUpvalueSlots.find(capture.SourceUpvalue);
            uint8_t upvalueSlot = 0;
            if (it == closedUpvalueSlots.end())
            {
                uint8_t reg = 0;
                if (!allocateRegister(capture.Value, captureNameId, reg))
                    return false;

                if (wrapperUpvalueInitRegisters.size() >= 255)
                {
                    error = OBF("too many synthetic wrapper upvalues");
                    return false;
                }

                upvalueSlot = static_cast<uint8_t>(wrapperUpvalueInitRegisters.size());
                wrapperUpvalueInitRegisters.push_back(reg);
                wrapperUpvalueDebugNames.push_back(captureNameId);
                closedUpvalueSlots[capture.SourceUpvalue] = upvalueSlot;
            }
            else
            {
                upvalueSlot = it->second;
                if (upvalueSlot < wrapperUpvalueDebugNames.size() && wrapperUpvalueDebugNames[upvalueSlot] == 0)
                    wrapperUpvalueDebugNames[upvalueSlot] = captureNameId;
            }

            captureOps.push_back({static_cast<uint8_t>(LCT_UPVAL), upvalueSlot});
            continue;
        }

        uint8_t reg = 0;
        if (!allocateRegister(capture.Value, captureNameId, reg))
            return false;

        captureOps.push_back({static_cast<uint8_t>(LCT_VAL), reg});
    }

    const uint8_t closureReg = static_cast<uint8_t>(syntheticConstants.size());
    const uint8_t numUpvalues = static_cast<uint8_t>(wrapperUpvalueInitRegisters.size());

    uint8_t maxStack = static_cast<uint8_t>(closureReg + 1);
    if (childProto && childProto->maxstacksize > maxStack)
        maxStack = childProto->maxstacksize;

    const uint8_t numParams = childProto ? childProto->numparams : 0;
    const uint8_t isVarArg = childProto ? static_cast<uint8_t>(childProto->is_vararg) : 0;
    const uint8_t protoFlags = childProto ? childProto->flags : 0;

    const uint32_t typeInfoSize = (childProto && childProto->typeinfo && childProto->sizetypeinfo > 0) ? static_cast<uint32_t>(childProto->sizetypeinfo) : 0;

    AppendByte(out, maxStack);    // maxstacksize
    AppendByte(out, numParams);   // numparams
    AppendByte(out, numUpvalues); // nups
    AppendByte(out, isVarArg);    // is_vararg
    AppendByte(out, protoFlags);  // flags
    AppendVarInt(out, typeInfoSize);
    if (typeInfoSize > 0)
    {
        const uint8_t *typeInfoData = childProto->typeinfo;
        out.append(reinterpret_cast<const char *>(typeInfoData), typeInfoSize);
    }

    const uint32_t loadInstructionCount = static_cast<uint32_t>(syntheticConstants.size());
    const uint32_t setupvalueInstructionCount = static_cast<uint32_t>(wrapperUpvalueInitRegisters.size());
    const uint32_t captureInstructionCount = static_cast<uint32_t>(captureOps.size());
    const uint32_t instructionCount = loadInstructionCount + setupvalueInstructionCount + 1 + captureInstructionCount + 1;
    AppendVarInt(out, instructionCount);

    for (size_t i = 0; i < syntheticConstants.size(); ++i)
        AppendPod<uint32_t>(out, EncodeAD(LOP_LOADK, static_cast<uint8_t>(i), static_cast<int16_t>(i)));

    for (size_t i = 0; i < wrapperUpvalueInitRegisters.size(); ++i)
        AppendPod<uint32_t>(out, EncodeABC(LOP_SETUPVAL, wrapperUpvalueInitRegisters[i], static_cast<uint8_t>(i), 0));

    const uint16_t closureConstIndex = static_cast<uint16_t>(syntheticConstants.size());
    AppendPod<uint32_t>(out, EncodeAD(LOP_DUPCLOSURE, closureReg, static_cast<int16_t>(closureConstIndex)));

    for (const SyntheticCaptureOp &captureOp : captureOps)
        AppendPod<uint32_t>(out, EncodeABC(LOP_CAPTURE, captureOp.CaptureKind, captureOp.SourceIndex, 0));

    AppendPod<uint32_t>(out, EncodeABC(LOP_RETURN, closureReg, 2, 0)); // return closure

    AppendVarInt(out, static_cast<uint32_t>(syntheticConstants.size() + 1)); // constants (+ root closure constant)
    for (const SyntheticConstantEntry &captured : syntheticConstants)
    {
        if (captured.EntryKind == SyntheticConstantEntry::Kind::Import)
        {
            AppendImportConstant(out, captured.ImportId);
        }
        else if (!SerializeStandaloneConstant(&captured.Value, ctx, out, error))
        {
            return false;
        }
    }
    AppendByte(out, LBC_CONSTANT_CLOSURE);
    AppendVarInt(out, childGlobalProtoId);

    // DUPCLOSURE references the root closure through constants, so synthetic wrapper
    // does not require child proto references.
    AppendVarInt(out, 0);

    const uint32_t lineDefined = childProto ? static_cast<uint32_t>(childProto->linedefined) : 0;
    const uint32_t debugNameId = GetStringId(ctx, childProto ? childProto->debugname : nullptr);

    AppendVarInt(out, lineDefined);
    AppendVarInt(out, debugNameId);

    bool emitLineInfo = childProto && instructionCount > 0;
    std::vector<uint8_t> encodedSmallLineInfo;
    std::vector<int32_t> encodedAbsLineInfo;
    uint8_t lineGapLog2 = childProto ? childProto->linegaplog2 : 0;

    if (emitLineInfo)
    {
        if (instructionCount <= 1)
            lineGapLog2 = 0;

        while (lineGapLog2 > 0 && (1u << lineGapLog2) > instructionCount)
            --lineGapLog2;

        auto getChildLineForPc = [&](int pc) -> int32_t
        {
            if (!childProto)
                return 0;
            if (childProto->sizecode <= 0)
                return static_cast<int32_t>(childProto->linedefined);
            if (!(childProto->sizelineinfo > 0 && childProto->lineinfo && childProto->abslineinfo))
                return static_cast<int32_t>(childProto->linedefined);

            if (pc < 0)
                pc = 0;
            if (pc >= childProto->sizecode)
                pc = childProto->sizecode - 1;

            const int interval = pc >> childProto->linegaplog2;
            return static_cast<int32_t>(childProto->abslineinfo[interval]) + static_cast<int32_t>(childProto->lineinfo[pc]);
        };

        std::vector<int32_t> syntheticLines(instructionCount, getChildLineForPc(0));

        if (instructionCount > 1)
        {
            const int32_t firstLine = getChildLineForPc(0);
            const int32_t lastLine = getChildLineForPc(childProto->sizecode - 1);
            const int64_t lineRange = static_cast<int64_t>(lastLine) - static_cast<int64_t>(firstLine);

            for (uint32_t i = 0; i < instructionCount; ++i)
            {
                const int64_t interp = static_cast<int64_t>(firstLine) + (lineRange * static_cast<int64_t>(i)) / static_cast<int64_t>(instructionCount - 1);
                syntheticLines[i] = static_cast<int32_t>(interp);
            }
        }

        auto encodeLineinfo = [&](uint8_t gap) -> bool
        {
            const uint32_t intervals = ((instructionCount - 1) >> gap) + 1;
            std::vector<int32_t> baselines(intervals, 0);

            for (uint32_t interval = 0; interval < intervals; ++interval)
            {
                const uint32_t start = interval << gap;
                uint32_t end = start + (1u << gap);
                if (end > instructionCount)
                    end = instructionCount;

                int32_t minLine = syntheticLines[start];
                int32_t maxLine = syntheticLines[start];

                for (uint32_t pc = start + 1; pc < end; ++pc)
                {
                    const int32_t line = syntheticLines[pc];
                    if (line < minLine)
                        minLine = line;
                    if (line > maxLine)
                        maxLine = line;
                }

                baselines[interval] = minLine + ((maxLine - minLine) / 2);
            }

            std::vector<int8_t> offsets(instructionCount, 0);
            for (uint32_t pc = 0; pc < instructionCount; ++pc)
            {
                const int32_t baseline = baselines[pc >> gap];
                const int32_t offset = syntheticLines[pc] - baseline;
                if (offset < -128 || offset > 127)
                    return false;
                offsets[pc] = static_cast<int8_t>(offset);
            }

            encodedSmallLineInfo.clear();
            encodedSmallLineInfo.reserve(instructionCount);

            int32_t lastOffset = 0;
            for (uint32_t pc = 0; pc < instructionCount; ++pc)
            {
                const int32_t currentOffset = static_cast<int32_t>(offsets[pc]);
                const int32_t delta = currentOffset - lastOffset;
                if (delta < -128 || delta > 127)
                    return false;

                encodedSmallLineInfo.push_back(static_cast<uint8_t>(static_cast<int8_t>(delta)));
                lastOffset = currentOffset;
            }

            encodedAbsLineInfo.clear();
            encodedAbsLineInfo.reserve(intervals);

            int32_t lastLine = 0;
            for (uint32_t interval = 0; interval < intervals; ++interval)
            {
                const int32_t baseline = baselines[interval];
                encodedAbsLineInfo.push_back(baseline - lastLine);
                lastLine = baseline;
            }

            return true;
        };

        while (!encodeLineinfo(lineGapLog2))
        {
            if (lineGapLog2 == 0)
            {
                emitLineInfo = false;
                encodedSmallLineInfo.clear();
                encodedAbsLineInfo.clear();
                break;
            }
            --lineGapLog2;
        }
    }

    AppendByte(out, emitLineInfo ? 1 : 0);
    if (emitLineInfo)
    {
        AppendByte(out, lineGapLog2);

        for (uint8_t delta : encodedSmallLineInfo)
            AppendByte(out, delta);

        for (int32_t delta : encodedAbsLineInfo)
            AppendPod<int32_t>(out, delta);
    }

    struct SyntheticDebugLocal
    {
        uint32_t nameId;
        uint32_t startPc;
        uint32_t endPc;
        uint8_t reg;
    };

    std::vector<SyntheticDebugLocal> syntheticLocals;
    syntheticLocals.reserve(registerDebugNames.size() + 1);

    for (size_t reg = 0; reg < registerDebugNames.size(); ++reg)
    {
        syntheticLocals.push_back({
            registerDebugNames[reg],
            0,
            instructionCount,
            static_cast<uint8_t>(reg),
        });
    }

    syntheticLocals.push_back({
        GetStringId(ctx, childProto ? childProto->debugname : nullptr),
        0,
        instructionCount,
        closureReg,
    });

    std::vector<uint32_t> syntheticUpvalues = wrapperUpvalueDebugNames;
    if (syntheticUpvalues.size() < static_cast<size_t>(numUpvalues))
        syntheticUpvalues.resize(numUpvalues, 0);

    const bool emitDebugInfo = !syntheticLocals.empty() || numUpvalues > 0;
    AppendByte(out, emitDebugInfo ? 1 : 0);
    if (emitDebugInfo)
    {
        const uint32_t localCount = static_cast<uint32_t>(syntheticLocals.size());
        const uint32_t upvalueCountDbg = static_cast<uint32_t>(numUpvalues);

        AppendVarInt(out, localCount);
        for (const SyntheticDebugLocal &local : syntheticLocals)
        {
            AppendVarInt(out, local.nameId);
            AppendVarInt(out, local.startPc);
            AppendVarInt(out, local.endPc);
            AppendByte(out, local.reg);
        }

        AppendVarInt(out, upvalueCountDbg);
        for (uint32_t i = 0; i < upvalueCountDbg; ++i)
        {
            const uint32_t upvalueNameId = (i < syntheticUpvalues.size()) ? syntheticUpvalues[i] : 0;
            AppendVarInt(out, upvalueNameId);
        }
    }
    return true;
}

static bool SerializeProto(lua_State *L, Proto *proto, BytecodeSerializeContext &ctx, std::string &out, std::string &error)
{
    AppendByte(out, proto->maxstacksize);
    AppendByte(out, proto->numparams);
    AppendByte(out, proto->nups);
    AppendByte(out, static_cast<uint8_t>(proto->is_vararg));
    AppendByte(out, proto->flags);

    const uint32_t typeInfoSize = (proto->typeinfo && proto->sizetypeinfo > 0) ? static_cast<uint32_t>(proto->sizetypeinfo) : 0;
    AppendVarInt(out, typeInfoSize);
    if (typeInfoSize > 0)
    {
        const uint8_t *typeInfoData = proto->typeinfo;
        out.append(reinterpret_cast<const char *>(typeInfoData), typeInfoSize);
    }

    AppendVarInt(out, static_cast<uint32_t>(proto->sizecode));
    for (int i = 0; i < proto->sizecode;)
    {
        const uint32_t insn = proto->code[i];
        const uint8_t Final = LUAU_INSN_OP(insn);
        const uint8_t Raw = DecodeOpcode(Final);
        const uint8_t caseOpcode = VmFinalOpcodeToCaseOpcode(Final);
        const LuauOpcode opcode = LuauOpcode(Raw);
        const int opLen = Luau::getOpLength(opcode);

        const uint32_t remappedInsn = (insn & ~uint32_t(0xff)) | static_cast<uint32_t>(caseOpcode);
        AppendPod<uint32_t>(out, remappedInsn);

        for (int j = 1; j < opLen && i + j < proto->sizecode; ++j)
            AppendPod<uint32_t>(out, proto->code[i + j]);

        i += opLen;
    }

    AppendVarInt(out, static_cast<uint32_t>(proto->sizek));
    for (int i = 0; i < proto->sizek; ++i)
    {
        if (!SerializeConstant(L, proto, &proto->k[i], ctx, out, error))
            return false;
    }

    AppendVarInt(out, static_cast<uint32_t>(proto->sizep));
    for (int i = 0; i < proto->sizep; ++i)
    {
        auto it = ctx.ProtoIds.find(proto->p[i]);
        if (it == ctx.ProtoIds.end())
        {
            error = OBF("failed to resolve child proto id");
            return false;
        }
        AppendVarInt(out, it->second);
    }

    AppendVarInt(out, static_cast<uint32_t>(proto->linedefined));
    AppendVarInt(out, GetStringId(ctx, proto->debugname));

    const bool emitLineInfo = proto->sizelineinfo > 0 && proto->lineinfo && proto->abslineinfo && proto->sizecode > 0;
    AppendByte(out, emitLineInfo ? 1 : 0);
    if (emitLineInfo)
    {
        AppendByte(out, proto->linegaplog2);

        uint8_t lastOffset = 0;
        for (int i = 0; i < proto->sizecode; ++i)
        {
            const uint8_t currentOffset = proto->lineinfo[i];
            const uint8_t delta = static_cast<uint8_t>(currentOffset - lastOffset);
            AppendByte(out, delta);
            lastOffset = currentOffset;
        }

        const int intervals = ((proto->sizecode - 1) >> proto->linegaplog2) + 1;
        int32_t lastLine = 0;
        for (int i = 0; i < intervals; ++i)
        {
            const int32_t currentLine = proto->abslineinfo[i];
            AppendPod<int32_t>(out, currentLine - lastLine);
            lastLine = currentLine;
        }
    }

    const bool emitDebugInfo = proto->sizelocvars > 0 || proto->sizeupvalues > 0;
    AppendByte(out, emitDebugInfo ? 1 : 0);
    if (emitDebugInfo)
    {
        AppendVarInt(out, static_cast<uint32_t>(proto->sizelocvars));
        for (int i = 0; i < proto->sizelocvars; ++i)
        {
            const LocVar &local = proto->locvars[i];
            AppendVarInt(out, GetStringId(ctx, local.varname));
            AppendVarInt(out, static_cast<uint32_t>(local.startpc));
            AppendVarInt(out, static_cast<uint32_t>(local.endpc));
            AppendByte(out, local.reg);
        }

        AppendVarInt(out, static_cast<uint32_t>(proto->sizeupvalues));
        for (int i = 0; i < proto->sizeupvalues; ++i)
            AppendVarInt(out, GetStringId(ctx, proto->upvalues[i]));
    }
    return true;
}

static bool serialize(lua_State *L, Closure *closure, std::string &out, std::string &error)
{
    BytecodeSerializeContext ctx;
    ctx.Environment = closure->env;
    CollectProtoGraph(closure->l.p, ctx);

    if (ctx.Protos.empty())
    {
        error = OBF("failed to collect proto graph");
        return false;
    }

    for (Proto *proto : ctx.Protos)
        CollectStringsFromProto(proto, ctx);

    std::vector<SyntheticCaptureValue> capturedUpvalues;
    capturedUpvalues.reserve(closure->nupvalues);
    for (int i = 0; i < closure->nupvalues; ++i)
    {
        TValue *upref = &closure->l.uprefs[i];
        SyntheticCaptureValue captureValue{};
        captureValue.IsFromUpvalue = ttisupval(upref);
        captureValue.SourceUpvalue = captureValue.IsFromUpvalue ? upvalue(upref) : nullptr;
        captureValue.IsOpenUpvalue = captureValue.SourceUpvalue ? upisopen(captureValue.SourceUpvalue) : false;

        TValue *captured = captureValue.IsFromUpvalue ? captureValue.SourceUpvalue->v : upref;
        captureValue.Value = *captured;
        capturedUpvalues.push_back(captureValue);

        if (ttisstring(captured))
            GetStringId(ctx, tsvalue(captured));
        else if (ttisfunction(captured))
        {
            Closure *capturedClosure = clvalue(captured);
            if (!capturedClosure->isC)
                CollectProtoGraph(capturedClosure->l.p, ctx);
        }
    }
    for (Proto *proto : ctx.Protos)
        CollectStringsFromProto(proto, ctx);
    for (Proto *proto : ctx.Protos)
        CollectImportMetadataFromProto(proto, ctx);

    out.clear();
    out.reserve(256);

    AppendByte(out, static_cast<uint8_t>(LBC_VERSION_TARGET));
    AppendByte(out, static_cast<uint8_t>(LBC_TYPE_VERSION_TARGET));

    AppendVarInt(out, static_cast<uint32_t>(ctx.Strings.size()));
    for (TString *stringValue : ctx.Strings)
    {
        AppendVarInt(out, static_cast<uint32_t>(stringValue->len));
        out.append(getstr(stringValue), stringValue->len);
    }

    if (LBC_TYPE_VERSION_TARGET == 3)
        AppendByte(out, 0);

    const bool needsSyntheticRoot = !capturedUpvalues.empty();
    const uint32_t baseProtoCount = static_cast<uint32_t>(ctx.Protos.size());
    const uint32_t totalProtoCount = baseProtoCount + (needsSyntheticRoot ? 1u : 0u);
    AppendVarInt(out, totalProtoCount);
    for (Proto *proto : ctx.Protos)
    {
        if (!SerializeProto(L, proto, ctx, out, error))
            return false;
    }

    auto rootIt = ctx.ProtoIds.find(closure->l.p);
    if (rootIt == ctx.ProtoIds.end())
    {
        error = OBF("failed to resolve root proto id");
        return false;
    }

    uint32_t mainProtoId = rootIt->second;
    if (needsSyntheticRoot)
    {
        if (!SerializeSyntheticRootProto(L, ctx, capturedUpvalues, rootIt->second, out, error))
            return false;
        mainProtoId = baseProtoCount;
    }

    AppendVarInt(out, mainProtoId);
    return true;
}

void dumpConstant(Proto *proto, std::string &result, int k)
{
    TValue *kv = &proto->k[k];
    switch (kv->tt)
    {
    case LUA_TNIL:
        kv = &proto->k[k];
        Luau::formatAppend(result, "nil");
        break;

    case LUA_TSTRING:
        Luau::formatAppend(result, "\"%s\"", svalue(kv));
        break;

    case LUA_TNUMBER:
        Luau::formatAppend(result, "%f", nvalue(kv));
        break;

    case LUA_TBOOLEAN:
        Luau::formatAppend(result, bvalue(kv) ? "true" : "false");
        break;

    case LUA_TTABLE:
        Luau::formatAppend(result, "table");
        break;

    case LUA_TFUNCTION:
    {
        Closure *closure = clvalue(kv);
        if (closure->isC && closure->c.debugname)
        {
            Luau::formatAppend(result, "%s", (const char *)closure->c.debugname);
        }
        else if (!closure->isC && closure->l.p->debugname)
        {
            Luau::formatAppend(result, "%s", getstr(closure->l.p->debugname));
        }
        else
        {
            Luau::formatAppend(result, "%s", OBF("unknown function"));
        }
        break;
    }
    default:
        Luau::formatAppend(result, "unk type: %i\n", kv->tt);
        break;
    }
}

void dumpInstruction(const uint32_t *code, std::string &result, int targetLabel, Proto *proto)
{
    uint32_t insn = *code++;

    uint8_t Opcode = LUAU_INSN_OP(insn);
    static uint8_t ReverseLookup[256];
    static bool Init = false;

    if (!Init)
    {
        uint8_t *Encoder = (uint8_t *)Offsets::LuauOpcodeLookupTable;
        for (size_t i = 0; i < 256; i++)
            ReverseLookup[Encoder[i]] = (uint8_t)i;
        Init = true;
    }

    uint8_t Final = ReverseLookup[Opcode] * 203;
    switch (Final)
    {
    case LOP_LOADNIL:
        Luau::formatAppend(result, "LOADNIL R%d\n", LUAU_INSN_A(insn));
        break;

    case LOP_LOADB:
        if (LUAU_INSN_C(insn))
            Luau::formatAppend(result, "LOADB R%d %d +%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        else
            Luau::formatAppend(result, "LOADB R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        break;

    case LOP_LOADN:
        Luau::formatAppend(result, "LOADN R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_D(insn));
        break;

    case LOP_LOADK:
        Luau::formatAppend(result, "LOADK R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_D(insn));
        dumpConstant(proto, result, LUAU_INSN_D(insn));
        result.append("]\n");
        break;

    case LOP_MOVE:
        Luau::formatAppend(result, "MOVE R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        break;

    case LOP_GETGLOBAL:
        Luau::formatAppend(result, "GETGLOBAL R%d K%d [", LUAU_INSN_A(insn), *code);
        dumpConstant(proto, result, *code);
        result.append("]\n");
        code++;
        break;

    case LOP_SETGLOBAL:
        Luau::formatAppend(result, "SETGLOBAL R%d K%d [", LUAU_INSN_A(insn), *code);
        dumpConstant(proto, result, *code);
        result.append("]\n");
        code++;
        break;

    case LOP_GETUPVAL:
        Luau::formatAppend(result, "GETUPVAL R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        break;

    case LOP_SETUPVAL:
        Luau::formatAppend(result, "SETUPVAL R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        break;

    case LOP_CLOSEUPVALS:
        Luau::formatAppend(result, "CLOSEUPVALS R%d\n", LUAU_INSN_A(insn));
        break;

    case LOP_GETIMPORT:
        Luau::formatAppend(result, "GETIMPORT R%d %d [", LUAU_INSN_A(insn), LUAU_INSN_D(insn));
        dumpConstant(proto, result, LUAU_INSN_D(insn));
        result.append("]\n");
        code++; // AUX
        break;

    case LOP_GETTABLE:
        Luau::formatAppend(result, "GETTABLE R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_SETTABLE:
        Luau::formatAppend(result, "SETTABLE R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_GETTABLEKS:
        Luau::formatAppend(result, "GETTABLEKS R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), *code);
        dumpConstant(proto, result, *code);
        result.append("]\n");
        code++;
        break;

    case LOP_SETTABLEKS:
        Luau::formatAppend(result, "SETTABLEKS R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), *code);
        dumpConstant(proto, result, *code);
        result.append("]\n");
        code++;
        break;

    case LOP_GETTABLEN:
        Luau::formatAppend(result, "GETTABLEN R%d R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn) + 1);
        break;

    case LOP_SETTABLEN:
        Luau::formatAppend(result, "SETTABLEN R%d R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn) + 1);
        break;

    case LOP_NEWCLOSURE:
        Luau::formatAppend(result, "NEWCLOSURE R%d P%d\n", LUAU_INSN_A(insn), LUAU_INSN_D(insn));
        break;

    case LOP_NAMECALL:
        Luau::formatAppend(result, "NAMECALL R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), *code);
        dumpConstant(proto, result, *code);
        result.append("]\n");
        code++;
        break;

    case LOP_CALL:
        Luau::formatAppend(result, "CALL R%d %d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn) - 1, LUAU_INSN_C(insn) - 1);
        break;

    case LOP_RETURN:
        Luau::formatAppend(result, "RETURN R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn) - 1);
        break;

    case LOP_JUMP:
        Luau::formatAppend(result, "JUMP L%d\n", targetLabel);
        break;

    case LOP_JUMPIF:
        Luau::formatAppend(result, "JUMPIF R%d L%d\n", LUAU_INSN_A(insn), targetLabel);
        break;

    case LOP_JUMPIFNOT:
        Luau::formatAppend(result, "JUMPIFNOT R%d L%d\n", LUAU_INSN_A(insn), targetLabel);
        break;

    case LOP_JUMPIFEQ:
        Luau::formatAppend(result, "JUMPIFEQ R%d R%d L%d\n", LUAU_INSN_A(insn), *code++, targetLabel);
        break;

    case LOP_JUMPIFLE:
        Luau::formatAppend(result, "JUMPIFLE R%d R%d L%d\n", LUAU_INSN_A(insn), *code++, targetLabel);
        break;

    case LOP_JUMPIFLT:
        Luau::formatAppend(result, "JUMPIFLT R%d R%d L%d\n", LUAU_INSN_A(insn), *code++, targetLabel);
        break;

    case LOP_JUMPIFNOTEQ:
        Luau::formatAppend(result, "JUMPIFNOTEQ R%d R%d L%d\n", LUAU_INSN_A(insn), *code++, targetLabel);
        break;

    case LOP_JUMPIFNOTLE:
        Luau::formatAppend(result, "JUMPIFNOTLE R%d R%d L%d\n", LUAU_INSN_A(insn), *code++, targetLabel);
        break;

    case LOP_JUMPIFNOTLT:
        Luau::formatAppend(result, "JUMPIFNOTLT R%d R%d L%d\n", LUAU_INSN_A(insn), *code++, targetLabel);
        break;

    case LOP_ADD:
        Luau::formatAppend(result, "ADD R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_SUB:
        Luau::formatAppend(result, "SUB R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_MUL:
        Luau::formatAppend(result, "MUL R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_DIV:
        Luau::formatAppend(result, "DIV R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_IDIV:
        Luau::formatAppend(result, "IDIV R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_MOD:
        Luau::formatAppend(result, "MOD R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_POW:
        Luau::formatAppend(result, "POW R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_ADDK:
        Luau::formatAppend(result, "ADDK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_SUBK:
        Luau::formatAppend(result, "SUBK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_MULK:
        Luau::formatAppend(result, "MULK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_DIVK:
        Luau::formatAppend(result, "DIVK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_IDIVK:
        Luau::formatAppend(result, "IDIVK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_MODK:
        Luau::formatAppend(result, "MODK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_POWK:
        Luau::formatAppend(result, "POWK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_SUBRK:
        Luau::formatAppend(result, "SUBRK R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        dumpConstant(proto, result, LUAU_INSN_B(insn));
        Luau::formatAppend(result, "] R%d\n", LUAU_INSN_C(insn));
        break;

    case LOP_DIVRK:
        Luau::formatAppend(result, "DIVRK R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        dumpConstant(proto, result, LUAU_INSN_B(insn));
        Luau::formatAppend(result, "] R%d\n", LUAU_INSN_C(insn));
        break;

    case LOP_AND:
        Luau::formatAppend(result, "AND R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_OR:
        Luau::formatAppend(result, "OR R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_ANDK:
        Luau::formatAppend(result, "ANDK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_ORK:
        Luau::formatAppend(result, "ORK R%d R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        dumpConstant(proto, result, LUAU_INSN_C(insn));
        result.append("]\n");
        break;

    case LOP_CONCAT:
        Luau::formatAppend(result, "CONCAT R%d R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn));
        break;

    case LOP_NOT:
        Luau::formatAppend(result, "NOT R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        break;

    case LOP_MINUS:
        Luau::formatAppend(result, "MINUS R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        break;

    case LOP_LENGTH:
        Luau::formatAppend(result, "LENGTH R%d R%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn));
        break;

    case LOP_NEWTABLE:
        Luau::formatAppend(result, "NEWTABLE R%d %d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn) == 0 ? 0 : 1 << (LUAU_INSN_B(insn) - 1), *code++);
        break;

    case LOP_DUPTABLE:
        Luau::formatAppend(result, "DUPTABLE R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_D(insn));
        break;

    case LOP_SETLIST:
        Luau::formatAppend(result, "SETLIST R%d R%d %d [%d]\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), LUAU_INSN_C(insn) - 1, *code++);
        break;

    case LOP_FORNPREP:
        Luau::formatAppend(result, "FORNPREP R%d L%d\n", LUAU_INSN_A(insn), targetLabel);
        break;

    case LOP_FORNLOOP:
        Luau::formatAppend(result, "FORNLOOP R%d L%d\n", LUAU_INSN_A(insn), targetLabel);
        break;

    case LOP_FORGPREP:
        Luau::formatAppend(result, "FORGPREP R%d L%d\n", LUAU_INSN_A(insn), targetLabel);
        break;

    case LOP_FORGLOOP:
        Luau::formatAppend(result, "FORGLOOP R%d L%d %d%s\n", LUAU_INSN_A(insn), targetLabel, uint8_t(*code), int(*code) < 0 ? " [inext]" : "");
        code++;
        break;

    case LOP_FORGPREP_INEXT:
        Luau::formatAppend(result, "FORGPREP_INEXT R%d L%d\n", LUAU_INSN_A(insn), targetLabel);
        break;

    case LOP_FORGPREP_NEXT:
        Luau::formatAppend(result, "FORGPREP_NEXT R%d L%d\n", LUAU_INSN_A(insn), targetLabel);
        break;

    case LOP_GETVARARGS:
        Luau::formatAppend(result, "GETVARARGS R%d %d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn) - 1);
        break;

    case LOP_DUPCLOSURE:
        Luau::formatAppend(result, "DUPCLOSURE R%d K%d [", LUAU_INSN_A(insn), LUAU_INSN_D(insn));
        dumpConstant(proto, result, LUAU_INSN_D(insn));
        result.append("]\n");
        break;

    case LOP_BREAK:
        Luau::formatAppend(result, "BREAK\n");
        break;

    case LOP_JUMPBACK:
        Luau::formatAppend(result, "JUMPBACK L%d\n", targetLabel);
        break;

    case LOP_LOADKX:
        Luau::formatAppend(result, "LOADKX R%d K%d [", LUAU_INSN_A(insn), *code);
        dumpConstant(proto, result, *code);
        result.append("]\n");
        code++;
        break;

    case LOP_JUMPX:
        Luau::formatAppend(result, "JUMPX L%d\n", targetLabel);
        break;

    case LOP_FASTCALL:
        Luau::formatAppend(result, "FASTCALL %d L%d\n", LUAU_INSN_A(insn), targetLabel);
        break;

    case LOP_FASTCALL1:
        Luau::formatAppend(result, "FASTCALL1 %d R%d L%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), targetLabel);
        break;

    case LOP_FASTCALL2:
        Luau::formatAppend(result, "FASTCALL2 %d R%d R%d L%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), *code, targetLabel);
        code++;
        break;

    case LOP_FASTCALL2K:
        Luau::formatAppend(result, "FASTCALL2K %d R%d K%d L%d [", LUAU_INSN_A(insn), LUAU_INSN_B(insn), *code, targetLabel);
        dumpConstant(proto, result, *code);
        result.append("]\n");
        code++;
        break;

    case LOP_FASTCALL3:
        Luau::formatAppend(result, "FASTCALL3 %d R%d R%d R%d L%d\n", LUAU_INSN_A(insn), LUAU_INSN_B(insn), *code & 0xff, (*code >> 8) & 0xff, targetLabel);
        code++;
        break;

    case LOP_COVERAGE:
        Luau::formatAppend(result, "COVERAGE\n");
        break;

    case LOP_CAPTURE:
        Luau::formatAppend(
            result,
            "CAPTURE %s %c%d\n",
            LUAU_INSN_A(insn) == LCT_UPVAL ? "UPVAL"
            : LUAU_INSN_A(insn) == LCT_REF ? "REF"
            : LUAU_INSN_A(insn) == LCT_VAL ? "VAL"
                                           : "",
            LUAU_INSN_A(insn) == LCT_UPVAL ? 'U' : 'R',
            LUAU_INSN_B(insn));
        break;

    case LOP_JUMPXEQKNIL:
        Luau::formatAppend(result, "JUMPXEQKNIL R%d L%d%s\n", LUAU_INSN_A(insn), targetLabel, *code >> 31 ? " NOT" : "");
        code++;
        break;

    case LOP_JUMPXEQKB:
        Luau::formatAppend(result, "JUMPXEQKB R%d %d L%d%s\n", LUAU_INSN_A(insn), *code & 1, targetLabel, *code >> 31 ? " NOT" : "");
        code++;
        break;

    case LOP_JUMPXEQKN:
        Luau::formatAppend(result, "JUMPXEQKN R%d K%d L%d%s [", LUAU_INSN_A(insn), *code & 0xffffff, targetLabel, *code >> 31 ? " NOT" : "");
        dumpConstant(proto, result, *code & 0xffffff);
        result.append("]\n");
        code++;
        break;

    case LOP_JUMPXEQKS:
        Luau::formatAppend(result, "JUMPXEQKS R%d K%d L%d%s [", LUAU_INSN_A(insn), *code & 0xffffff, targetLabel, *code >> 31 ? " NOT" : "");
        dumpConstant(proto, result, *code & 0xffffff);
        result.append("]\n");
        code++;
        break;

    default:
        LUAU_ASSERT(!"Unsupported opcode");
    }
}

Proto *DisableReturnValues(lua_State *L, Proto *proto)
{
    Proto *clone = luaF_newproto(L);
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
    clone->sizecode = 1;
    if (proto->debuginsn)
    {
        clone->debuginsn = luaM_newarray(L, 1, uint8_t, proto->memcat);
        clone->debuginsn[0] = LUAU_INSN_OP(Offsets::RetInstr);
    }
    clone->code = luaM_newarray(L, 1, Instruction, proto->memcat);
    clone->code[0] = Offsets::RetInstr;
    clone->codeentry = clone->code;

    clone->sizek = proto->sizek;
    luaM_clonearray(L, clone, clone->k, proto->k, proto->sizek, TValue);
    clone->sizep = proto->sizep;
    luaM_clonearray(L, clone, clone->p, proto->p, proto->sizep, Proto *);
    for (int i = 0; i < proto->sizep; ++i)
        clone->p[i] = DisableReturnValues(L, proto->p[i]);

    return clone;
}

namespace Debug
{
    int getfunctionbytecode(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));

        std::string bytecode;
        std::string error;

        if (!serialize(L, closure, bytecode, error))
            luaL_error(L, "%s", error.c_str());

        lua_pushlstring(L, bytecode.data(), bytecode.size());
        return 1;
    }

    int getinfo(lua_State *L)
    {
        luaL_argexpected(L, lua_isnumber(L, 1) || lua_isfunction(L, 1), 1, OBF("function or number"));
        luaL_argcheck(L, lua_tonumber(L, 1) >= 0, 1, OBF("level must be non-negative"));
        std::string What = luaL_optlstring(L, 2, OBF("slnafu"), nullptr);

        std::string ValidFlags = OBF("slnafu");
        std::transform(What.begin(), What.end(), What.begin(), ::tolower);

        luaL_argcheck(L, What.find_first_of(ValidFlags) != std::string::npos, 2, OBF("invalid options"));

        int Level;
        if (lua_isnumber(L, 1))
        {
            Level = lua_tonumber(L, 1);
        }
        else if (lua_isfunction(L, 1))
        {
            Level = -lua_gettop(L);
        }

        lua_Debug ar;
        if (!lua_getinfo(L, Level, OBF("slnafu"), &ar))
            luaL_error(L, "%s", OBF("invalid level provided"));

        if (!lua_isfunction(L, -1))
            luaL_error(L, "%s", OBF("level does not point to a function"));

        lua_newtable(L);

        if (What.find('s') != std::string::npos)
        {
            lua_pushstring(L, ar.what);
            lua_setfield(L, -2, OBF("what"));
        }

        if (What.find('l') != std::string::npos)
        {
            lua_pushnumber(L, ar.linedefined);
            lua_setfield(L, -2, OBF("linedefined"));
            lua_pushnumber(L, ar.currentline);
            lua_setfield(L, -2, OBF("currentline"));
        }

        if (What.find('n') != std::string::npos)
        {
            if (ar.name)
            {
                lua_pushstring(L, ar.name);
                lua_setfield(L, -2, OBF("name"));
            }
            if (ar.short_src)
            {
                lua_pushstring(L, ar.short_src);
                lua_setfield(L, -2, OBF("short_src"));
            }
            if (ar.source)
            {
                lua_pushstring(L, ar.source);
                lua_setfield(L, -2, OBF("source"));
            }
        }

        if (What.find('a') != std::string::npos)
        {
            lua_pushnumber(L, ar.nparams);
            lua_setfield(L, -2, OBF("numparams"));
            lua_pushnumber(L, ar.isvararg);
            lua_setfield(L, -2, OBF("is_vararg"));
        }

        if (What.find('f') != std::string::npos)
        {
            lua_pushvalue(L, -2);
            lua_setfield(L, -2, OBF("func"));
        }

        if (What.find('u') != std::string::npos)
        {
            lua_pushnumber(L, ar.nupvals);
            lua_setfield(L, -2, OBF("nups"));
        }

        return 1;
    }

    int getupvalue(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        luaL_argcheck(L, closure->nupvalues != 0, 1, OBF("closure has no upvalues"));
        int UpvalueIndex = lua_tointeger(L, 2);
        luaL_argcheck(L, UpvalueIndex <= closure->nupvalues && UpvalueIndex >= 0, 2, OBF("upvalue index out of range"));

        if (lua_getupvalue(L, 1, UpvalueIndex))
            return 1;

        lua_pushnil(L);
        return 1;
    }

    int getupvalues(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));

        lua_newtable(L);
        for (int i = 1; i <= closure->nupvalues; ++i)
        {
            lua_getupvalue(L, 1, i);
            lua_rawseti(L, -2, i);
        }

        return 1;
    }

    int makeprotoinactive(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));
        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        int Index = lua_tointeger(L, 2);
        Proto *proto = closure->l.p;
        luaL_argcheck(L, Index >= 1 && Index <= proto->sizep, 2, OBF("proto index out of range"));
        Proto *SubProto = proto->p[Index - 1];
        if (SubProto->code[0] == Offsets::RetInstr)
            luaL_error(L, "%s", OBF("proto is already inactive"));

        const Proto *NewProto = DisableReturnValues(L, SubProto);
        closure->l.p[Index - 1] = *NewProto;
        return 0;
    }

    int makeallprotosinactive(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        Proto *proto = closure->l.p;

        for (int i = 0; i < proto->sizep; ++i)
        {
            Proto *SubProto = proto->p[i];
            if (SubProto->code[0] != Offsets::RetInstr)
            {
                proto->p[i] = DisableReturnValues(L, SubProto);
            }
        }
        return 0;
    }

    // clang-format off
	int getproto(lua_State *L)
	{
		luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
		luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));
		bool Active = luaL_optboolean(L, 3, false);
		Closure *closure = clvalue(luaA_toobject(L, 1));
		luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
		int Index = lua_tointeger(L, 2);
		Proto *proto = closure->l.p;
		luaL_argcheck(L, Index >= 1 && Index <= proto->sizep, 2, OBF("proto index out of range"));
		Proto *SubProto = proto->p[Index - 1];

		if (!Active)
		{
			Proto *NewProto = DisableReturnValues(L, SubProto);
			Closure *SubClosure = luaF_newLclosure(L, closure->nupvalues, closure->env, NewProto);
            lua_rawcheckstack(L, 1);
			setclvalue(L, L->top, SubClosure);
			L->top++;
			return 1;
		}

		struct CollectGarbage
		{
			lua_State *L;
			Proto *SubProto;
		} gc{L, SubProto};

		lua_newtable(L);
        lua_newtable(L);
        lua_pushstring(L, OBF("kvs"));
        lua_setfield(L, -2, OBF("__mode"));
        lua_setmetatable(L, -2);
		luaM_visitgco(L, &gc, +[](void* pctx, lua_Page* page, GCObject* gco) -> bool
		{
			CollectGarbage *gc = (CollectGarbage *)pctx;
			if (!isdead(gc->L->global, gco) && gco->gch.tt == LUA_TFUNCTION) {
				Closure *closure = gco2cl(gco);
				if (!closure->isC && closure->l.p == gc->SubProto)
				{
                    lua_rawcheckstack(gc->L, 1);
					setclvalue(gc->L, gc->L->top, closure);
					gc->L->top++;
					lua_rawseti(gc->L, -2, 1);
					return true;
				}
			}
			return false; 
		});
		return 1;
	}
    // clang-format on

    int getprotos(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        bool Active = luaL_optboolean(L, 2, false);

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));

        Proto *proto = closure->l.p;

        lua_newtable(L);
        for (int i = 0; i < proto->sizep; ++i)
        {
            Proto *SubProto = proto->p[i];

            if (!Active)
                SubProto = DisableReturnValues(L, SubProto);

            Closure *SubClosure = luaF_newLclosure(L, closure->nupvalues, closure->env, SubProto);

            lua_rawcheckstack(L, 1);
            setclvalue(L, L->top, SubClosure);
            L->top++;

            lua_rawseti(L, -2, i + 1);
        }

        return 1;
    }

    int disassemblefunction(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        Proto *proto = closure->l.p;

        static uint8_t ReverseLookup[256];
        static bool Init = false;

        if (!Init)
        {
            uint8_t *Encoder = (uint8_t *)Offsets::LuauOpcodeLookupTable;
            for (size_t i = 0; i < 256; i++)
            {
                ReverseLookup[Encoder[i]] = (uint8_t)i;
            }
            Init = true;
        }

        lua_newtable(L);

        std::string result;
        for (int i = 0; i < proto->sizecode;)
        {
            Instruction insn = proto->code[i];
            const uint32_t *code = &proto->code[i];
            uint8_t DecodedOpcode = ReverseLookup[LUAU_INSN_OP(insn)] * 203;
            LuauOpcode Opcode = LuauOpcode(DecodedOpcode);
            int targetLabel = -1;

            if (isJumpD(Opcode))
                targetLabel = int(i + LUAU_INSN_D(insn) + 1);
            else if (isFastCall(Opcode))
                targetLabel = int(i + LUAU_INSN_C(insn) + 2);
            else if (isSkipC(Opcode) && LUAU_INSN_C(insn))
                targetLabel = int(i + LUAU_INSN_C(insn) + 1);
            else if (Opcode == LOP_JUMPX)
                targetLabel = int(i + LUAU_INSN_E(insn) + 1);

            dumpInstruction(code, result, targetLabel, proto);

            i += Luau::getOpLength(Opcode);
        }
        lua_pushlstring(L, result.c_str(), result.size());
        lua_rawseti(L, -2, 1);
        return 1;
    }

    int getinstructions(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        Proto *proto = closure->l.p;

        lua_newtable(L);
        for (int i = 0; i < proto->sizecode; i++)
        {
            lua_pushnumber(L, proto->code[i]);
            lua_rawseti(L, -2, i + 1);
        }
        return 1;
    }

    int getstack(lua_State *L)
    {
        luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
        int Level = lua_tointeger(L, 1);
        luaL_argcheck(L, Level > 0 && Level < lua_stackdepth(L), 1, OBF("level out of range"));

        lua_Debug ar;
        if (!lua_getinfo(L, Level, "f", &ar))
            luaL_error(L, "%s", OBF("invalid getstack level"));

        if (!lua_isfunction(L, -1))
            luaL_error(L, "%s", OBF("level does not point to a valid function"));

        if (iscfunction(luaA_toobject(L, -1)))
            luaL_error(L, "%s", OBF("debug.getstack does not accept C functions"));

        lua_pop(L, 1);

        CallInfo ci = L->ci[-Level];

        if (lua_isnumber(L, 2))
        {
            int index = lua_tointeger(L, 2) - 1;

            if (index >= cast_int(ci.top - ci.base) || index < 0)
                luaL_error(L, "%s", OBF("invalid getstack index"));

            TValue *Value = ci.base + index;
            luaA_pushobject(L, Value);
        }
        else
        {
            int i = 1;
            lua_newtable(L);

            for (TValue *Value = ci.base; Value < ci.top; Value++)
            {
                luaA_pushobject(L, Value);
                lua_rawseti(L, -2, i++);
            }
        }
        return 1;
    }

    int setstack(lua_State *L)
    {
        luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
        luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));

        int Level = lua_tointeger(L, 1);
        int Index = lua_tointeger(L, 2) - 1;
        luaL_argcheck(L, Level > 0 && Level < lua_stackdepth(L), 1, OBF("level out of range"));

        lua_Debug ar;
        if (!lua_getinfo(L, Level, "f", &ar))
            luaL_error(L, "%s", OBF("invalid setstack level"));

        if (!lua_isfunction(L, -1))
            luaL_error(L, "%s", OBF("level does not point to a valid function"));

        if (iscfunction(luaA_toobject(L, -1)))
            luaL_error(L, "%s", OBF("debug.setstack does not accept C functions"));

        lua_pop(L, 1);

        CallInfo ci = L->ci[-Level];

        if (Index >= cast_int(ci.top - ci.base) || Index < 0)
            luaL_error(L, "%s", OBF("index out of range"));

        if ((ci.base + Index)->tt != luaA_toobject(L, 3)->tt)
            luaL_error(L, "%s", OBF("source type must match target type"));

        setobj2s(L, (ci.base + Index), luaA_toobject(L, 3));
        return 0;
    }

    int setconstant(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        int Index = lua_tointeger(L, 2) - 1;
        Proto *proto = closure->l.p;
        luaL_argcheck(L, Index >= 0 && Index < proto->sizek, 2, OBF("constant index out of range"));
        TValue *Target = &proto->k[Index];
        if (Target->tt != LUA_TFUNCTION && Target->tt != LUA_TTABLE)
        {
            const TValue *Source = luaA_toobject(L, 3);
            if (Target->tt == Source->tt)
                setobj2s(L, Target, Source);
        }
        return 0;
    }

    int getconstant(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        int Index = lua_tointeger(L, 2) - 1;
        Proto *proto = closure->l.p;
        luaL_argcheck(L, Index >= 0 && Index < proto->sizek, 2, OBF("constant index out of range"));
        TValue *Target = &proto->k[Index];
        if (Target->tt == LUA_TFUNCTION || Target->tt == LUA_TTABLE || Target->tt == LUA_TNIL)
        {
            lua_pushnil(L);
        }
        else
        {
            luaA_pushobject(L, Target);
        }

        return 1;
    }

    int getconstants(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        lua_newtable(L);
        Proto *proto = closure->l.p;
        for (int i = 0; i < proto->sizek; i++)
        {
            TValue *Target = &proto->k[i];
            if (Target->tt == LUA_TFUNCTION || Target->tt == LUA_TTABLE || Target->tt == LUA_TNIL)
            {
                lua_pushnil(L);
            }
            else
            {
                luaA_pushobject(L, Target);
            }
            lua_rawseti(L, -2, i + 1);
        }
        return 1;
    }

    int isvalidlevel(lua_State *L)
    {
        luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));

        lua_getglobal(L, OBF("getfenv"));
        lua_pushvalue(L, 1);
        lua_pushboolean(L, lua_pcall(L, 1, 0, 0) == LUA_OK);
        return 1;
    }

    int setupvalueC(lua_State *L)
    {
        luaL_argexpected(L, lua_isfunction(L, 1), 1, OBF("function"));
        luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));

        Closure *closure = clvalue(luaA_toobject(L, 1));
        luaL_argcheck(L, !closure->isC, 1, OBF("LClosure expected, got CClosure"));
        int Index = lua_tointeger(L, 2);
        luaL_argcheck(L, Index > 0 && Index <= closure->nupvalues, 2, OBF("upvalue index out of range"));
        lua_pushvalue(L, 3);
        lua_setupvalue(L, 1, Index);
        return 0;
    }

    int getcallstack(lua_State* L)
    {
        lua_newtable(L);
        lua_State* thread = L;
        int arg = 1;
        lua_Debug ar;
        
        if (lua_type(L, arg) == LUA_TTHREAD)
        {
            thread = lua_tothread(L, arg);
            arg++;
        }
        
        int level = (thread == L) ? 0 : 1;
        int index = 1;

        if (lua_type(L, arg) == LUA_TNUMBER)
        {
            level = lua_tointeger(L, arg);
            if (level < 0)
                level = 0;
        }

        while (lua_getinfo(thread, level, "slnf", &ar))
        {
            if (thread != L)
                lua_xmove(thread, L, 1); 

            lua_newtable(L);

            lua_pushvalue(L, -2);
            lua_setfield(L, -2, OBF("func"));

            if (ar.name)
                lua_pushstring(L, ar.name);
            else
                lua_pushstring(L, OBF("anonymous"));
            lua_setfield(L, -2, OBF("name"));

            if (ar.short_src)
                lua_pushstring(L, ar.short_src);
            else
                lua_pushstring(L, OBF("?"));
            lua_setfield(L, -2, OBF("source"));

            lua_pushinteger(L, ar.currentline);
            lua_setfield(L, -2, OBF("line"));

            lua_remove(L, -2);

            lua_rawseti(L, -2, index++);

            level++;
        }

        return 1;
    }
}
