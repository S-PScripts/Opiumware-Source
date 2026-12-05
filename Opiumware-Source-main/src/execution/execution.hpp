
#pragma once

#include "dependencies/luau/Compiler/include/Luau/BytecodeBuilder.h"
#include "dependencies/luau/Compiler/include/Luau/Compiler.h"
#include "dependencies/luau/Common/include/Luau/BytecodeUtils.h"
#include "dependencies/zstd/lib/zstd.h"
#include "dependencies/xxHash/xxhash.h"
// #include "dependencies/BLAKE3/c/blake3.h"
#include "obfuscation/ObfuscateV2.h"

class BytecodeEncoder : public Luau::BytecodeEncoder
{
public:
    void encode(uint32_t *Bytecode, size_t Size)
    {
        for (size_t I = 0; I < Size;)
        {
            uint8_t Opcode = LUAU_INSN_OP(Bytecode[I]);
            const auto OpLen = Luau::getOpLength(LuauOpcode(Opcode));
            uint8_t *LookupTable = (uint8_t *)(Offsets::LuauOpcodeLookupTable);
            uint8_t FinalOpcode = Opcode * 227;
            FinalOpcode = LookupTable[FinalOpcode];

            Bytecode[I] = (FinalOpcode) | (Bytecode[I] & ~0xff);
            I += OpLen;
        }
    }
};

namespace Execution
{
    uint8_t BytecodeSignature[4] = {'R', 'S', 'B', '1'};
    uint8_t BytecodeHashMultiplier = 41;
    uint32_t BytecodeHashSeed = 42u;
    uint32_t FooterSize = 40u;
    uint32_t MagicA = 0x4C464F52;
    uint32_t MagicB = 0x946AC432;
    uint8_t KeyBytes[4] = {0x52, 0x4F, 0x46, 0x4C};

    uint8_t Rotl8(uint8_t Value, int Shift)
    {
        Shift &= 7;
        return (Value << Shift) | (Value >> (8 - Shift));
    }

    std::string Compress(std::string &Bytecode)
    {
        const auto MaxSize = CALL(&ZSTD_compressBound, Bytecode.size());
        auto Buffer = std::vector<char>(MaxSize + 8);

        CALL(&memcpy, &Buffer[0], BytecodeSignature, 4);

        const auto Size = (uint32_t)(Bytecode.size());
        CALL(&memcpy, &Buffer[4], &Size, sizeof(Size));

        const auto CompressedSize = CALL(&ZSTD_compress, &Buffer[8], MaxSize, Bytecode.data(), Bytecode.size(), CALL(&ZSTD_maxCLevel));
        if (CALL(&ZSTD_isError, CompressedSize))
            return "";

        const auto FinalSize = CompressedSize + 8;
        Buffer.resize(FinalSize);

        const auto HashKey = CALL(&XXH32, Buffer.data(), FinalSize, BytecodeHashSeed);
        const auto HashBytes = reinterpret_cast<const uint8_t *>(&HashKey);

        for (auto I = 0u; I < FinalSize; ++I)
            Buffer[I] ^= (HashBytes[I % 4] + I * BytecodeHashMultiplier) & 0xFF;

        return std::string(Buffer.data(), FinalSize);
    }

    std::string Decompress(std::string &Bytecode)
    {
        if (Bytecode.size() < 8)
            return "";

        auto CompressedData = std::vector<char>(Bytecode.begin(), Bytecode.end());
        auto HeaderBuffer = std::vector<uint8_t>(4);

        for (auto I = 0u; I < 4; ++I)
        {
            HeaderBuffer[I] = CompressedData[I] ^ BytecodeSignature[I];
            HeaderBuffer[I] = (HeaderBuffer[I] - I * BytecodeHashMultiplier);
        }

        for (auto I = 0u; I < CompressedData.size(); ++I)
        {
            const auto XorValue = (HeaderBuffer[I % 4] + I * BytecodeHashMultiplier);
            CompressedData[I] ^= XorValue;
        }

        const auto HashValue = *reinterpret_cast<const uint32_t *>(HeaderBuffer.data());
        const auto Rehash = CALL(&XXH32, CompressedData.data(), CompressedData.size(), BytecodeHashSeed);
        if (Rehash != HashValue)
            return "";

        const auto DecompressedSize = *reinterpret_cast<const uint32_t *>(&CompressedData[4]);

        auto Decompressed = std::string(DecompressedSize, '\0');
        const auto ActualSize = CALL(&ZSTD_decompress, &Decompressed[0], DecompressedSize, &CompressedData[8], CompressedData.size() - 8);

        if (CALL(&ZSTD_isError, ActualSize) || ActualSize != DecompressedSize)
            return "";

        return Decompressed;
    }
    
    static std::string CompileScript(const std::string &Source)
    {
        BytecodeEncoder Encoder;
        static const char *mutableGlobals[] = {"Game", "Workspace", "game", "plugin", "script", "shared", "workspace", nullptr};
        Luau::CompileOptions CompileOptions = Luau::CompileOptions{};
        CompileOptions.optimizationLevel = 1;
        CompileOptions.debugLevel = 1;
        CompileOptions.vectorLib = "Vector3";
        CompileOptions.vectorCtor = "new";
        CompileOptions.vectorType = "Vector3";
        CompileOptions.mutableGlobals = mutableGlobals;

        std::string Bytecode = Luau::compile(Source, CompileOptions, {}, &Encoder);
        if (Bytecode.empty())
            return {};

        return Bytecode;
    }

    bool Load(lua_State *L, const std::string &Source, const std::string &Chunkname)
    {
        std::string Script = CompileScript(Source);

        lua_setsafeenv(L, LUA_GLOBALSINDEX, false);
        SetIdentity(L, 8);
        int LoadResult = luau_load(L, Chunkname.c_str(), Script.data(), Script.size(), 0);
        if (LoadResult != LUA_OK)
            return false;

        SetProtoCapabilities(clvalue(luaA_toobject(L, -1))->l.p);
        return true;
    }

    bool Execute(lua_State *L, const std::string &Source)
    {
        std::string Script = CompileScript(Source);

        lua_State *ExecutionThread = lua_newthread(L);
        int ThreadRef = lua_ref(L, -1);
        lua_pop(L, 1);
        SetIdentity(ExecutionThread, 8);
        luaL_sandboxthread(ExecutionThread);
        OpiumwareThreads.insert(ExecutionThread->gt);
        int LoadResult = luau_load(ExecutionThread, Identifier.c_str(), Script.data(), Script.size(), 0);
        if (LoadResult != LUA_OK)
        {
            Offsets::Print(2, lua_tostring(ExecutionThread, -1));
            lua_unref(ExecutionThread, ThreadRef);
            lua_settop(ExecutionThread, 0);
            return false;
        }

        SetProtoCapabilities(clvalue(luaA_toobject(ExecutionThread, -1))->l.p);
        Offsets::Defer(ExecutionThread);
        lua_unref(ExecutionThread, ThreadRef);
        lua_settop(ExecutionThread, 0);
        return true;
    }
}
