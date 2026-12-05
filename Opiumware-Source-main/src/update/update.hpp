#pragma once
#include <string>
#include <regex>
#include <unordered_set>
#include <mach-o/dyld.h>
#include "../decl/structs.hpp"
#include "dependencies/luau/VM/src/lobject.h"
#include "obfuscation/ObfuscateV1.h"
#include "obfuscation/ObfuscateV2.h"

// #define ARM64V

#if defined(ARM64V)
#pragma message("offsets are compiling for ARM64")
#else
#pragma message("offsets are compiling for x86")
#endif

template <typename T>
struct VMValue0
{
private:
  T storage;

public:
  operator const T() const
  {
    return storage;
  }

  void operator=(const T &value)
  {
    storage = value;
  }

  const T operator->() const
  {
    return operator const T();
  }

  T get()
  {
    return operator const T();
  }

  void set(const T &value)
  {
    operator=(value);
  }
};

template <typename T>
struct VMValue1
{
private:
  T Storage;

public:
  operator const T() const
  {
    return (T)((uintptr_t)this->Storage - (uintptr_t)this);
  }

  void operator=(const T &Value)
  {
    this->Storage = (T)((uintptr_t)Value + (uintptr_t)this);
  }

  const T operator->() const
  {
    return operator const T();
  }

  T Get()
  {
    return operator const T();
  }

  void Set(const T &Value)
  {
    operator=(Value);
  }
};

template <typename T>
struct VMValue2
{
private:
  T Storage;

public:
  operator const T() const
  {
    return (T)((uintptr_t)this - (uintptr_t)this->Storage);
  }

  void operator=(const T &Value)
  {
    this->Storage = (T)((uintptr_t)this - (uintptr_t)Value);
  }

  const T operator->() const
  {
    return operator const T();
  }

  T Get()
  {
    return operator const T();
  }

  void Set(const T &Value)
  {
    operator=(Value);
  }
};

template <typename T>
struct VMValue3
{
private:
  T Storage;

public:
  operator const T() const
  {
    return (T)((uintptr_t)this ^ (uintptr_t)this->Storage);
  }

  void operator=(const T &Value)
  {
    this->Storage = (T)((uintptr_t)Value ^ (uintptr_t)this);
  }

  const T operator->() const
  {
    return operator const T();
  }

  T Get()
  {
    return operator const T();
  }

  void Set(const T &Value)
  {
    operator=(Value);
  }
};

template <typename T>
struct VMValue4
{
private:
  T Storage;

public:
  operator const T() const
  {
    return (T)((uintptr_t)this + (uintptr_t)this->Storage);
  }

  void operator=(const T &Value)
  {
    this->Storage = (T)((uintptr_t)Value - (uintptr_t)this);
  }

  const T operator->() const
  {
    return operator const T();
  }

  T Get()
  {
    return operator const T();
  }

  void Set(const T &Value)
  {
    operator=(Value);
  }
};

static std::string StripError(const std::string &message)
{
  static const std::regex Callstack(OBF(R"(^[^:]+:\d+:\s*)"), std::regex::optimize | std::regex::icase);

  return std::regex_replace(message, Callstack, "");
}

struct RegistryFree
{
private:
  int _value = 0;

public:
  RegistryFree &operator=(const RegistryFree &value)
  {
    _value = value._value;
    return *this;
  }

  RegistryFree &operator=(int value)
  {
    int high = _value & 0xF0000000;

    _value = (value & 0x0FFFFFFF) | high;
    return *this;
  }

  operator int() const
  {
    return _value & 0x0FFFFFFF;
  }

  bool operator==(int value) const
  {
    return (_value & 0x0FFFFFFF) == (value & 0x0FFFFFFF);
  }

  bool operator!=(int value) const
  {
    return !(*this == value);
  }
};

// clang-format off
typedef struct SharedES {
    uintptr_t padding0a[5]; // 0x0, 0x8, 0x10, 0x18, 0x20
    uintptr_t ScriptContext; // 0x28
} SharedES;

typedef struct ExtraSpace
{
    ExtraSpace* next;  // 0x0
    uintptr_t padding0a; // 0x8
    ExtraSpace* prev;  // 0x10
    struct SharedES *SharedExtraSpace; // 0x18
    uintptr_t padding0b[8]; // 0x20, 0x28, 0x30, 0x38, 0x40, 0x48, 0x50, 0x58
    uintptr_t identity; // 0x60
    uintptr_t padding0c[2]; // 0x68, 0x70
    uintptr_t capabilities; // 0x78
    std::weak_ptr<uintptr_t> script;
    uintptr_t actor;
} ExtraSpace;

/*
	sub_103F0E808("task.desynchronize() may only be called from a script that is a descendant of an Actor");	
  	v3 = sub_100E50C92(a1); <--

    __int64 __fastcall sub_100E50C92(__int64 a1)
    {
        return *(_QWORD *)(*(_QWORD *)(getthreaddata(a1) + 0x18) + 0x20LL);
        0x18 -> struct SharedES *SharedExtraSpace;  // 0x18
        0x20 -> uintptr_t ScriptContext;
    }
------------------------------------------------------------
in ScriptContextResume (top) ([FLog::ScriptContext] Resuming script: %p)
 udata = getthreaddata(*(_QWORD *)(*(_QWORD *)a3 + 8LL));
  v13 = **(_QWORD **)(udata + 0x18);
  *(_OWORD *)v59 = 0LL;
  v62 = udata;
  v14 = *(std::__shared_weak_count **)(udata + 0x88);
  if ( v14 )
  {
    v59[1] = std::__shared_weak_count::lock(v14);
    if ( v59[1] )
      v59[0] = *(std::__shared_weak_count **)(v62 + 0x80); <- std::weak_ptr<uintptr_t> script; 
  }

in Script Start
    sub_100E6C80A(v141, v16, "Script Start");
    v161[0] = sub_10352C8DB(v16);
    sub_100E6BEB4(v142, v16, 1LL);
    v18 = v161[0];
    v19 = v160[1];
    v150 = *(_OWORD *)v160;
    if ( v160[1] )
      _InterlockedIncrement64(&v160[1]->__shared_owners_);
    v125[0] = 0;
    v125[24] = 0;
    sub_100E98F60(v18, &v146, &v150, v125); <- go in here

    *(_QWORD *)(v7 + 0x40) = *(_QWORD *)(a2 + 16);
    *(_OWORD *)(v7 + 0x30) = *(_OWORD *)a2; <- identity
    *(_QWORD *)(v7 + 0x40) = *(_QWORD *)(*(_QWORD *)(v7 + 0x18) + 0x20LL);

    *(_QWORD *)(v7 + 0x50) = result; <-- capabilities
    return result;
    -------
      v3 = *(std::__shared_weak_count **)(v2 + 0x88); 
  if ( !v3 || (v34 = std::__shared_weak_count::lock(v3)) == 0 || (v4 = *(_QWORD *)(v2 + 0x80), (v33 = v4) == 0) )// userdata->script
    sub_103DD1050("Function Event.ConnectParallel can only be used inside scripts");
  v5 = *(_QWORD *)(v4 + 0x18);
  v6 = sub_10105AA04();
  if ( *(unsigned __int16 *)(v5 + 0x4EA) - (unsigned int)*(unsigned __int16 *)(v6 + 0x4EA) > *(unsigned __int16 *)(v6 + 0x4EC) )
  {
    v7 = sub_100DE0D6C(v4);
    v29 = 0;
    v30 = 0;
    v8 = *(std::__shared_weak_count **)(v2 + 0x98); 
        if ( v8 )
    {
      v9 = std::__shared_weak_count::lock(v8);
      v30 = v9;
      if ( v9 )
      {
        v10 = *(_QWORD *)(v2 + 0x90); userdata->actor
        v29 = v10;
        goto LABEL_17;
*/
// clang-format on

// isyieldable -> close -> last func
#define LSTATE_STACKSIZE_ENC VMValue2
/*
  if ( (((_DWORD)a1 + 0x58) ^ *(_DWORD *)(a1 + 88)) == 0x2D
    || (result = (_DWORD *)sub_103536B18(a1, 40LL, 0LL, 45LL), v4 = *(_DWORD *)(a1 + 0x58) ^ (a1 + 0x58), v4 > 0) )
*/
// v7 = L + 0x10 - *(DWORD*)(L + 0x10) -> vmvalue2

// "ipairs"
#define CLOSURE_CONT_ENC VMValue3
#define CLOSURE_DEBUGNAME_ENC VMValue1

#define UDATA_META_ENC VMValue3
/*
      if ( a3 + 8 != *(_QWORD *)(a3 + 8) )
      {
        fwrite(",\"metatable\":", 0xDuLL, 1uLL, a1);
        fprintf(a1, "\"%p\"", a3 + 8 - *(_QWORD *)(a3 + 8)); VMValue2
      }
*/

/* see luau_load
                    v95 = (__int64)__src;
              v149 = 16LL * (_QWORD)__src;
              *(_QWORD *)(v148 + v149) = v142;
              *(_DWORD *)(v148 + v149 + 12) = 6;
              v122 = v247;
              v123 = (_QWORD *)v250;
              break;
            case 6u:
              v150 = v95;
              v151 = 0;
              v152 = 0;
              do
              {
                v153 = v6[v124++];
                v152 |= (v153 & 0x7F) << v151;
                v151 += 7;
              }
              while ( v153 < 0 );
              v47 = *(unsigned __int8 *)(*(_QWORD *)(*(_QWORD *)(v122 + 32) + 8LL * v152) + 7LL);
              v154 = sub_10305BFBB(v123, v47, v241, *(double *)si128.i64, *(double *)a4.i64, *(double *)a5.i64);
              *(_BYTE *)(v154 + 6) = *(_BYTE *)(v154 + 4) != 0;
              v111 = v249;
              v155 = *(_QWORD *)(v249 + 32);
              v95 = v150;
              v156 = 16 * v150;
              *(_QWORD *)(v155 + v156) = v154;
              *(_DWORD *)(v155 + v156 + 12) = 7;
              break;
            case 7u:
              si128 = _mm_cvtsi32_si128(*(_DWORD *)&v6[v62 + 9]);
              v157 = *(_QWORD *)(v111 + 32);
              v158 = 16 * v95;
              a4.i64[0] = *(_QWORD *)&v6[v62 + 1];
              v126 = v62 + 17;
              *(_QWORD *)(v157 + v158) = a4.i64[0];
              *(_DWORD *)(v157 + v158 + 8) = _mm_cvtsi128_si32(si128);
              *(_DWORD *)(v157 + v158 + 12) = 4;
LABEL_127:
              v124 = v126;
              break;
            default:
              break;
          }
          ++v95;
          v62 = v124;
        }
        while ( v95 < *(int *)(v111 + 148) );
      }
      else
      {
        v124 = v62;
      }
      LODWORD(v106) = 0;
      v162 = 0;
      do
      {
        v163 = v6[v124];
        v109 = (unsigned __int8)(v163 & 0x7F) << v106;
        ++v124;
        v162 |= v109;
        v106 = (unsigned int)(v106 + 7);
      }
      while ( v163 < 0 );
      if ( v162 < 0 )
LABEL_210:
        sub_1030603A8(v250, v47, v109, v106, v95, v96);
      v164 = luam_new(v250, 8LL * (unsigned int)v162, *(_BYTE *)v111);
      v96 = v249;
      *(_QWORD *)(v249 + 24) = v164;            // p and sizep (after the switch cases lbc_constnat_wtv
                                                // )
      *(_DWORD *)(v96 + 152) = v162;
      if ( v162 )
      {
        v165 = 0LL;
        v95 = v247;
        do
        {
          v166 = 0;
          v167 = 0;
          do
          {
            v168 = v6[v124++];
            v167 |= (v168 & 0x7F) << v166;
            v166 += 7;
          }
          while ( v168 < 0 );
          *(_QWORD *)(*(_QWORD *)(v96 + 24) + 8 * v165++) = *(_QWORD *)(*(_QWORD *)(v95 + 32) + 8LL * v167);
        }
        while ( v165 != v162 );
      }
      v169 = v124 + 2;
      v170 = v124 + 3;
      v171 = 0;
      v172 = 0;
      do
      {
        v173 = v169;
        v174 = v170;
        v175 = v6[v124++];
        v172 |= (v175 & 0x7F) << v171;
        v171 += 7;
        ++v169;
        ++v170;
      }
      while ( v175 < 0 );
      *(_DWORD *)(v96 + 168) = v172;            // linedefined
      v176 = 0;
      v177 = 0;
      do
      {
        v178 = v6[v173 - 1];
        v47 = (unsigned __int8)(v178 & 0x7F) << v176;
        v177 |= v47;
        v176 += 7;
        ++v173;
        ++v174;
      }
      while ( v178 < 0 );
      if ( v177 )
        v179 = *(_QWORD *)(*(_QWORD *)(v247 + 8) + 8LL * (unsigned int)(v177 - 1));
      else
        v179 = 0LL;
      *(_QWORD *)(v96 + 96) = v96 + 96 - v179;  // debugname (proto)
      if ( v6[v173 - 1] )
      {
        v180 = v6[v173];
        *(_DWORD *)(v96 + 140) = v180;          // linegaplog2
                                                //
        v181 = *(int *)(v96 + 160);
        v182 = ((int)v181 - 1) >> v180;
        v183 = (v181 + 3) & 0xFFFFFFFFFFFFFFFCLL;
        v184 = v183 + 4 * v182 + 4;
        v47 = v184;
        __src = (void *)v184;
        v185 = luam_new(v250, v184, *(_BYTE *)v96);
        v96 = v249;
        v186 = v249 + 88;
        *(_QWORD *)(v249 + 88) = (v249 + 88) ^ v185;// lineinfo
        *(_DWORD *)(v96 + 144) = (_DWORD)__src; // sizelineinfo
        *(_QWORD *)(v96 + 72) = v185 + v183 - (v96 + 72); // abslineinfo
        if ( *(int *)(v96 + 160) <= 0 )         // sizecode
                                                //
        {
          ++v173;
        }
        else
        {
          v47 = (__int64)&v6[v174];
          v187 = 0LL;
          v188 = 0;
          do
          {
            v188 += *(_BYTE *)(v47 + v187);
            *(_BYTE *)((v186 ^ *(_QWORD *)(v96 + 88)) + v187++) = v188;
            v95 = *(int *)(v96 + 160);
          }
          while ( v187 < v95 );
          v173 = v187 + v174;
        }
        if ( v182 >= 0 )
        {
          v189 = *(_QWORD *)(v96 + 72) + v96 + 72; // another abslineinfo, but get version
          v190 = (unsigned int)(v182 + 1);
          v191 = &v6[v173];
          v192 = -v173;
          v193 = 0LL;
          LODWORD(v47) = 0;
          do
          {
            v47 = (unsigned int)(*(_DWORD *)&v191[4 * v193] + v47);
            *(_DWORD *)(v189 + 4 * v193++) = v47;
            v192 -= 4LL;
          }
          while ( v190 != v193 );
          v173 = -v192;
        }
      }
      v14 = v173 + 1;
      if ( !v6[v173] )
        goto LABEL_184;
      LODWORD(v106) = 0;
      v194 = 0;
      do
      {
        v195 = v6[v14];
        v109 = (unsigned __int8)(v195 & 0x7F) << v106;
        ++v14;
        v194 |= v109;
        v106 = (unsigned int)(v106 + 7);
      }
      while ( v195 < 0 );
      if ( v194 < 0 )
        goto LABEL_210;
      v196 = (unsigned int)v194;
      v47 = 24LL * (unsigned int)v194;
      v197 = v96;
      v198 = luam_new(v250, v47, *(_BYTE *)v96);
      *(_QWORD *)(v197 + 64) = v197 + 64 - v198; // locvars
      *(_DWORD *)(v197 + 156) = v194;           // sizelocvars
      if ( v194 )
      {
        v199 = *(_QWORD *)(v247 + 8);
        v47 = 0LL;
        do
        {
          v200 = v14 + 3;
          v201 = &v6[v14 + 2];
          v202 = 0;
          v203 = v14;
          v204 = 0;
          do
          {
            v205 = v200;
            v206 = v201;
            v207 = v6[v203++];
            v204 |= (v207 & 0x7F) << v202;
            v202 += 7;
            ++v200;
            ++v201;
          }
          while ( v207 < 0 );
          if ( v204 )
            v208 = *(_QWORD *)(v199 + 8LL * (unsigned int)(v204 - 1));
          else
            v208 = 0LL;
          v95 = 3 * v47;
          *(_QWORD *)(v198 + 24 * v47) = v208;
          v209 = 0;
          v210 = 0;
          do
          {
            v14 = v205;
            v211 = v206;
            v212 = v6[v203++];
            v210 |= (v212 & 0x7F) << v209;
            v209 += 7;
            ++v205;
            ++v206;
          }
          while ( v212 < 0 );
          *(_DWORD *)(v198 + 24 * v47 + 8) = v210;
          v213 = 0;
          v214 = 0;
          do
          {
            v96 = *v211;
            v214 |= (*v211 & 0x7F) << v213;
            v213 += 7;
            ++v14;
            ++v211;
          }
          while ( (v96 & 0x80u) != 0LL );
          *(_DWORD *)(v198 + 24 * v47 + 12) = v214;
          *(_BYTE *)(v198 + 24 * v47++ + 16) = *v211;
        }
        while ( v47 != v196 );
      }
      LODWORD(v106) = 0;
      v215 = 0;
      do
      {
        v216 = v6[v14];
        v109 = (unsigned __int8)(v216 & 0x7F) << v106;
        ++v14;
        v215 |= v109;
        v106 = (unsigned int)(v106 + 7);
      }
      while ( v216 < 0 );
      if ( v215 < 0 )
        goto LABEL_210;
      v217 = (unsigned int)v215;
      v47 = 8LL * (unsigned int)v215;
      v218 = luam_new(v250, v47, *(_BYTE *)v249);
      v96 = v249;
      *(_QWORD *)(v249 + 56) = v249 + v218 + 56; // upvalues
      *(_DWORD *)(v96 + 136) = v215; // sizeupvalues
      if ( v215 )
      {
        v219 = 0LL;
        v220 = v247;
        do
        {
          v221 = 0;
          v222 = 0;
          do
          {
            v223 = v6[v14++];
            v222 |= (v223 & 0x7F) << v221;
            v221 += 7;
          }
          while ( v223 < 0 );
          if ( v222 )
            v224 = *(_QWORD *)(*(_QWORD *)(v220 + 8) + 8LL * (unsigned int)(v222 - 1));
          else
            v224 = 0LL;
          v47 = *(_QWORD *)(v96 + 56) - (v96 + 56);
          *(_QWORD *)(v47 + 8 * v219++) = v224;
        }
        while ( v219 != v217 );
      }
      else
      {
LABEL_184:
        v220 = v247;
      }
      *(_QWORD *)(*(_QWORD *)(v220 + 32) + 8 * v237) = v96;
      v48 = v237 + 1;
    }
    while ( v237 + 1 != v240 );
  }
  v229 = (char *)&v6[v14];
  v230 = 0;
  v231 = 0;
  do
  {
    v232 = *v229;
    v231 |= (*v229 & 0x7F) << v230;
    v230 += 7;
    ++v229;*/

/*
the vmvalues
          SET                                 GET
VMValue0: Data = Value                     || Value = Data
VMValue1: Data = (Value + (Data + Offset)) || Value = (Data - (Value + Offset))
VMValue2: Data = ((Data + Offset) - Value) || Value = ((Value + Offset) - Data)
VMValue3: Data = (Value ^ (Data + Offset)) || Value = ((Value + Offset) ^ Data)
VMValue4: Data = (Value - (Data + Offset)) || Value = ((Value + Offset) + Data)
*/

#define PROTO_USERDATA_ENC VMValue4 // loadstring() is not enabled last call
/*
__int64 __fastcall sub_100E6AFC5(__int64 a1, __int64 a2)
{
  __int64 result; // rax
  __int64 v3; // r15

  result = a2 ^ (a1 + 0x30);
  *(_QWORD *)(a1 + 0x30) = result;
  if ( *(int *)(a1 + 164) > 0 )
  {
    v3 = 0LL;
    do
    {
      sub_100E6AFC5(*(_QWORD *)(*(_QWORD *)(a1 + 56) + 8 * v3++), a2);
      result = *(int *)(a1 + 164);
    }
    while ( v3 < result );
  }
  return result;
}
*/

// also update DecryptLuaState and proto->code

#define TSTRING_HASH_ENC VMValue3
// newproto -> 1st xref of that only call in newproto -> first call in func (luaM_toobig) -> 6th xref -> 1 func down (luas_bufstart)
// *(_DWORD *)(a2 + 0x10) = v13 - (a2 + 0x10);
//     *(_DWORD *)(a2 + 0x10) = v6 - (a2 + 0x10); -> vmvalue4
//   *(_DWORD *)(a2 + 0x10) = v13 - (a2 + 0x10); -> vmvalue4

#define PROTO_SOURCE_ENC VMValue3
// *(_QWORD *)(v49 + 0x28) = v49 + 0x28 - v240;
/*
luau-load
newproto(L)
*(_QWORD *)(v48 + 0x38) = v48 + v239 + 0x38; source
*(_DWORD *)(v48 + 136) = v47; bytecodeid
*/
#define PROTO_TYPEINFO_ENC VMValue1
// *(_QWORD *)(v250 + 0x70) = v55 + v250 + 0x70; VMValue1
/*
luau-load
@ newproto(L);

     v34 = ((__int64 (__fastcall *)(lua_State *))newproto)(a1);
      v35 = v34;
      *(_QWORD *)(v34 + 0x38) = v205 - (v34 + 0x38);
      *(_DWORD *)(v34 + 164) = v33;
      *(_BYTE *)(v34 + 7) = v4[v13];
      *(_BYTE *)(v34 + 4) = v4[v13 + 1];
      *(_BYTE *)(v34 + 5) = v4[v13 + 2];
      v36 = v13 + 4;
      *(_BYTE *)(v34 + 3) = v4[v13 + 3];
      v207 = v33;
      if ( v8 >= 4 )
      {
        v37 = v4[v36];
        v36 = v13 + 5;
        *(_BYTE *)(v34 + 6) = v37;
        if ( v202 == 1 )
        {
          v38 = 0;
          LODWORD(v39) = 0;
          do
          {
            v40 = v4[v36++];
            v39 = ((v40 & 0x7F) << v38) | (unsigned int)v39;
            v38 += 7;
          }
          while ( (v40 & 0x80) != 0 );
          if ( (_DWORD)v39 )
          {
            if ( (unsigned int)v39 <= 0x7F )
              v41 = 3;
            else
              v41 = 4;
            v42 = (_BYTE *)sub_1033515D4(a1, v41 + (unsigned int)v39, *(unsigned __int8 *)(v34 + 2));
            v43 = (_QWORD *)(v35 + 0x40);
            *(_QWORD *)(v35 + 0x40) = v35 + 0x40 - (_QWORD)v42; <- typeinfo
            *(_DWORD *)(v35 + 144) = v41 + v39;
*/

#define PROTO_DEBUGISN_ENC VMValue2
// v6 = *(_QWORD *)(a2 + 0x60) - (a2 + 0x60); VMvalue1
/*
hard!
luam_new_t -> 4 functions down to luaM_free_ -> 2nd xref of that func (GET)
@freeproto
  v6 = *(_QWORD *)(a2 + 0x60) - (a2 + 0x60);
  if ( v6 )
    sub_10353C42D(a1, v6, *(int *)(a2 + 152), *(_BYTE *)(a2 + 2));
  if ( *(_QWORD *)(a2 + 120) )
    (*(void (__fastcall **)(__int64, __int64))(*(_QWORD *)(a1 + 72) + 3384LL))(a1, a2);
*/
/*
the vmvalues
          SET                                 GET
VMValue0: Data = Value                     || Value = Data
VMValue1: Data = (Value + (Data + Offset)) || Value = (Data - (Value + Offset))
VMValue2: Data = ((Data + Offset) - Value) || Value = ((Value + Offset) - Data)
VMValue3: Data = (Value ^ (Data + Offset)) || Value = ((Value + Offset) ^ Data)
VMValue4: Data = (Value - (Data + Offset)) || Value = ((Value + Offset) + Data)
*/
#define PROTO_DEBUGNAME_ENC VMValue3
// *(_QWORD *)(v163 + 0x68) = v179 - (v163 + 0x68); 4

#define PROTO_LINEINFO_ENC VMValue2
// *(_QWORD *)(v35 + 0x80) = v157 + (v35 + 0x80);

#define PROTO_ABSLINEINFO_ENC VMValue1
// *(_QWORD *)(v35 + 8) = v157 + v155 + v35 + 8; vmvalue1
//     *(_QWORD *)(v163 + 0x48) = v185 + v183 - (v163 + 0x48); //  vmvalue4 idfk getline crash
// *(_QWORD *)(v96 + 0x48) = v96 - (v185 + v183) + 0x48; (this is vmvalue2 for sm reason)
//      *(_QWORD *)(v163 + 0x58) = (v163 + 0x58) ^ (v185 + v183); vmvalue3
#define PROTO_LOCVAR_ENC VMValue4
//  *(_QWORD *)(v35 + 0x60) = v168 + v35 + 0x60;
#define PROTO_UPVALUES_ENC VMValue3

inline uintptr_t GetSlide()
{
  const struct mach_header_64 *header = (const struct mach_header_64 *)CALL(&_dyld_get_image_header, 0);
  uintptr_t base = (uintptr_t)header;

  const struct load_command *cmd = (const struct load_command *)(header + 1);
  for (uint32_t i = 0; i < header->ncmds; ++i)
  {
    if (cmd->cmd == LC_SEGMENT_64)
    {
      const struct segment_command_64 *seg = (const struct segment_command_64 *)cmd;
      if (inline_strcmp(seg->segname, OBFUSCATE("__TEXT")) == 0)
      {
        return base - seg->vmaddr;
      }
    }
    cmd = (const struct load_command *)((const char *)cmd + cmd->cmdsize);
  }
  return 0;
}

inline uintptr_t REBASE(uintptr_t x)
{
  return (uintptr_t)(GetSlide() + x);
}

namespace Offsets
{
  // if ( dword_105E06EC8 < 240 ) 
     /*
     if ( dword_105D61C88 < 1 )
 {
   v8 = *(double *)(a1 + 0xB8);
 }
 else
 {
   if ( (byte_105D61C70 & 1) != 0 && (unsigned int)dword_105D61C88 >= 0xF0 )
     v7 = 240;
   v8 = 1.0 / (double)v7;
 }
   */
  inline uintptr_t FPS = OBFC(0xB8);  //setfpscap/getfpscap
  // ExclusiveTasks
  inline uintptr_t RenderSteppedCallbacksStart = OBFC(0x150);    // getrendersteppedlist
  inline uintptr_t RenderSteppedCallbacksEnd = OBFC(0x158);      // getrendersteppedlist
  // fireBindToRenderStepCallbacks
  inline uintptr_t RetInstr = OBFC(65556);                 // debug.getproto(s) print(getinstructions(function() end)[1])
  inline uintptr_t LocalScriptBytecode = OBFC(0x198);        // getscriptbytecode
  inline uintptr_t ModuleScriptBytecode = OBFC(0x140);       // getscriptbytecode
  inline uintptr_t ReflectionTypeBinaryString = OBFC(0x1E);  // hidden properties
  inline uintptr_t ReflectionTypeSharedString = OBFC(0x3F);  // hidden properties
  inline uintptr_t ReflectionTypeSystemAddress = OBFC(0x1D); // hidden properties
  inline uintptr_t PropertyType = OBFC(8);                   // getcallbackvalue
  inline uintptr_t Primitive = OBFC(0x138);                  // FTI
  inline uintptr_t Overlap = OBFC(488);                      // FTI
  inline uintptr_t ObjectDescriptor = OBFC(0x60);            // hidden properties
  inline uintptr_t ReflectionType = OBFC(0x30);              // hidden properties
  inline uintptr_t PropertyDescriptorOffset = OBFC(0x88);    // hidden properties
  inline uintptr_t GetImpl = OBFC(0x20);                     // gethiddenproperty
  inline uintptr_t SetImpl = OBFC(0x28);                     // sethiddenproperty
  inline uintptr_t Scriptable = OBFC(0x87);                  // properties
  inline uintptr_t IsScriptableBit = OBFC(0x10);             // properties
  inline uintptr_t DescriptorSignature = OBFC(0x40);         // replicatesignal
  inline uintptr_t DescriptorIterator = OBFC(0x70);          // replicatesignal
  inline uintptr_t ClassName = (OBFC(0x8));
  inline uintptr_t ClassDescriptor = (OBFC(0x18)); 
  inline uintptr_t Parent = (OBFC(0x70));
  inline uintptr_t Workspace = (OBFC(0x320));
  inline uintptr_t PlaceId = (OBFC(0x188));
  inline uintptr_t Name = (OBFC(0xB0));
  inline uintptr_t StateOffset = OBFC(0x140);               // Script Start
  inline uintptr_t DefaultStateOffset = OBFC(0x1F0);        // Script Start
  inline uintptr_t EncryptedStateOffset = OBFC(0x200);      // 0x138 + 0x118 // Nested Script Start
  inline uintptr_t ActorContainerStartOffset = OBFC(0); // Nested Script Start 
  inline uintptr_t ActorContainerEndOffset = OBFC(8);   // always ahead 8 bytes ❤️‍🩹
  inline uintptr_t ActorMapOffset = OBFC(0x18);            // Nested Script Start (start offset + 0x18 -> map)
  inline uintptr_t ScriptContextHelperOffset = OBFC(0x7A0); // Cannot require a non-RobloxScript module from a RobloxScript
  inline uintptr_t RequireBypass = OBFC(0x39);          // Cannot require a non-RobloxScript module from a RobloxScript
                                                            // if ( (sub_13E46BC(v34) & 1) == 0 )
  inline int EncryptedType = 1;
/*
1 - High to low
2 - Low to high
3 - xor
4 - add
*/

/*
  sub_10404B941(*(_QWORD *)&dword_105984EF8, qword_105984F00, "[FLog::CloseDataModel] Closing Script Context", 0);
    sub_1015C2548(v4);
  }
  v5 = *(_QWORD *)(a1 + 0x320); <- Workspace

      // 0x320 dm->workspace World Steps this Iteration: %d xref func xref func (8 = sub_102136DA4(v6, v7); v6 param is the workspace)
    // 0x390 world World Steps this Iteration: %d xref func
    // 0xA4
  
  (in getglobalstate func)
  v10 = a1 + 72LL * booleanifuwanttogointocorescriptenvironment + 0x30;
  v11 = sub_100437468(v10, &v26); <-- ActorMapOffset
  if ( v11 )
    return *(_QWORD *)(v11 + 24); <-- actor.hpp:137
  */

  // scr + parent 0x68 at the actor getrootinstance shit in script start if yk what i mean the ancestor stuf
  // i tihnk classdescriptor too
  // name offset at 0xB0
  /*
     sub_1015821AC(v105, v56, "Script Start");
      v104 = sub_1032AB188(v56);
      sub_10158170C((__int64)v103, v56, 1);
      v58 = v104;
      v59 = (std::__shared_weak_count *)*((_QWORD *)&v115 + 1);
      *(_OWORD *)v93 = v115;
      if ( *((_QWORD *)&v115 + 1) )
        atomic_fetch_add_explicit((atomic_ullong *volatile)(*((_QWORD *)&v115 + 1) + 8LL), 1u, memory_order_relaxed);
      v102[0] = 0;
      v102[24] = 0;
      sub_1015AD0AC(v58, &v113, (__int64 *)v93, (__int64)v102);
      if ( v59 && !atomic_fetch_add(&v59->__shared_owners_, 0xFFFFFFFFFFFFFFFFLL) )
      {
        ((void (__fastcall *)(std::__shared_weak_count *))v59->__on_zero_shared)(v59);
        std::__shared_weak_count::__release_weak(v59);
      }
      sub_1015BCF20(a1 + 1392, v104, *(_QWORD *)(v115 + 0xB0), 0); <- here
      sub_1015E5A98(v93, v104); 

    sub_10020236C("Game", "PlaceID", v53, 0, 0); PlaceID last xref
    if ( SHIBYTE(v66.__r_.__value_.__r.__words[2]) < 0 )
      sub_103E0BFDC();
    if ( *(_QWORD *)(a3 + 0x188) )
    {
  */
  /*
        EventInstance 11th xref or

        sub_10131623E( <---
        qword_10684F1E0,
        (__int64)sub_1011CD46C,
        0LL,
        (__int64)"GetMarkerReachedSignal",
        (__int64)"name",
        0LL,
        0LL,
        0LL,
        (__int64)&v13);

        __int64 __fastcall sub_10131623E(
            _QWORD *a1,
            __int64 a2,
            __int64 a3,
            __int64 a4,
            __int64 a5,
            __int64 a6,
            __int64 a7,
            __int64 a8,
            __int64 a9)
        {
        __int64 v12; // rax

        v12 = sub_1013145D0();
        sub_103A99014(a1, v12, a4, a6, a7, a8);
        *a1 = off_105356810;
        a1[15] = a2;
        a1[16] = a3;
        a1[17] = 0LL;
        return REPLICATESIGNAL_SHIT((__int64)a1, a5, a9); <--
        }

        __int64 __fastcall REPLICATESIGNAL_SHIT(__int64 a1, __int64 a2, __int64 a3)
        {
        __int64 v5; // r14
        __int64 *v6; // rsi
        __int64 v7; // rdi
        __int64 v8; // r15
        __int64 v9; // r12
        const std::string *v10; // rbx
        __int64 v13; // [rsp+10h] [rbp-80h] BYREF
        _QWORD v14[9]; // [rsp+18h] [rbp-78h] BYREF

        v5 = a1 + 0x40; <-- signature
        v6 = eventinst();
        sub_103A9F3FC((_QWORD *)(a1 + 0x40), (__int64)v6, 0LL);
        v7 = a2;
        v8 = ((__int64 (__fastcall *)(__int64))sub_103E2E564)(a2);
        v9 = ((__int64 (*)(__int64, const char *, ...))sub_103A9DE54)(a2, (const char *)v6);
        v10 = *(const std::string **)(a1 + 0x88);
        if ( v10 )
        {
          v13 = ((__int64 (*)(__int64, const char *, ...))sub_103A9DE54)(v7, (const char *)v6);
          v14[0] = 0LL;
          sub_101590F98(v14, v10);
        }
        else
        {
          v13 = sub_103A9D824();
          memset(v14, 0, sizeof(v14));
        }
        sub_103A9F380(v5, v8, v9, (__int64)&v13, 0LL); <-- 0x70
        if ( v14[0] )
          (*(void (__fastcall **)(_QWORD *))(v14[0] + 16LL))(&v14[1]);
        sub_103A9F52C(v5, a3);
        return __stack_chk_guard;
        }

        __int64 __fastcall sub_103A9F52C(__int64 a1, __int64 a2)
        {
          __int64 v2; // rax
          __int64 v3; // rcx
          __int64 v4; // r15
          unsigned __int64 v5; // r12
          __int64 v6; // r13
          __int64 result; // rax
          __int64 v8; // rcx
          __int64 v9; // r15
          __int64 v10; // r12
          unsigned __int64 v11; // r13

          v2 = *(_QWORD *)a2;
          v3 = *(_QWORD *)(a2 + 8);
          if ( v3 != *(_QWORD *)a2 )
          {
            v4 = 8LL;
            v5 = 0LL;
            v6 = 8LL;
            do
            {
            if ( *(_BYTE *)(v2 + v6) )
            {
              *(_QWORD *)(*(_QWORD *)(a1 + 0x18) + v4) = sub_103E2E564();
              v2 = *(_QWORD *)a2;
              v3 = *(_QWORD *)(a2 + 8);
            }
            ++v5;
            v6 += 16LL;
            v4 += 24LL;
            }
            while ( v5 < (v3 - v2) >> 4 );
          }
          result = *(_QWORD *)(a2 + 0x18);
          v8 = *(_QWORD *)(a2 + 0x20);
          if ( v8 != result )
          {
            v9 = 8LL;
            v10 = 0x10LL;
            v11 = 0LL;
            do
            {
            if ( *(_BYTE *)(result + v9) )
            {
              *(_QWORD *)(*(_QWORD *)a1 + v10) = sub_103E2E564();
              result = *(_QWORD *)(a2 + 0x18);
              v8 = *(_QWORD *)(a2 + 0x20);
            }
            ++v11;
            v9 += 0x10LL;
            v10 += 0x70LL;
            }
            while ( v11 < (v8 - result) >> 4 );
          }
          return result;
        }
      */
  // ----------------------------------------------------------
  /*
         else
      v105 = (const char *)(v104 + 1);
    sub_10397DC6A("Unable to assign property %s. It is not scriptable", v105);
    }
    v14 = *(int **)(*(_QWORD *)(*(_QWORD *)(*(_QWORD *)&v134 + 8LL) + 24LL) + 888LL);
    if ( !v14 )
    v14 = &dword_104FC5DE0;
    v130 = sub_103978B82((unsigned int)*v14);
    if ( !*(_BYTE *)(sub_1030384A6(a2) + 145)
    || (v15 = a2,
      v16 = *(_QWORD *)(*(_QWORD *)&v134 + 8LL),
      v17 = *(_QWORD *)(v16 + 24),
      v18 = sub_10135B994(),
      v19 = *(unsigned __int16 *)(v17 + 882) - *(unsigned __int16 *)(v18 + 882),
      a2 = v15,
      v19 > *(unsigned __int16 *)(v18 + 884))
    || (v20 = sub_100CD6320(v16)) == 0
    || !(unsigned __int8)sub_100D2256A(v20, v15, v16, v7) )
    {
    switch ( *(_DWORD *)(*(_QWORD *)(v7 + 0x58) + 0x40LL) ) <-
      */
  // ----------------------------------------------------------
  /*
  if ( *((_BYTE *)v63 + 13152) )
     a2 = (__int64 *)"PhysicalConfigData";
     v62 = sub_100199DC0(*(_QWORD *)(v37 + 8), "PhysicalConfigData");
     v37 = *(_QWORD *)(v17 + 24);
   }
   else
   {
     v62 = 0;
   }
   }
   else
   {
   v62 = 0;
   v38 = v64;
   }
   v39 = v38[231];
   v40 = *(_QWORD *)(v37 + 80);
   if ( v40 == sub_1013902E8() ) // SharedString
   {
   (*(void (__fastcall **)(__int64 **, _QWORD, __int64))(**(_QWORD **)(v37 + 0x98) + 0x20LL))(
     &v65,
     *(_QWORD *)(v37 + 0x98),
     v39);
   a2 = (__int64 *)&v65;
   */
#ifdef ARM64V
  inline uintptr_t ActorLookup_ = REBASE(OBFC(0x1004C6604));
  /*
  (in getglobalstate func)
  v12 = (__int64)sub_100408366((_QWORD *)v11, v28.i64); <- ts
  if ( v12 )
    return *(_QWORD *)(v12 + 0x18);
  */
  inline uintptr_t luaO_nilobject = REBASE(OBFC(0x1053A7AC8));    // no value, up 1 func
  inline uintptr_t Print_ = REBASE(OBFC(0x1001E33F0));              // Current identity is %d
  inline uintptr_t IdentityPropagator_ = REBASE(OBFC(0x10173EA98)); // (0x18, 0x30)
  inline uintptr_t IdentityToCapabilities_ = REBASE(OBFC(0x103F33718));
  inline uintptr_t Defer_ = REBASE(OBFC(0x101699394)); // task.desynchronize
  inline uintptr_t Spawn_ = REBASE(OBFC(0x101699778)); // desync, defer, spawn, delay, wait is function order (task.spawn and task.defer strings just dont exist as ida corrupts that part while analyzing.)
  inline uintptr_t GetObject_ = REBASE(OBFC(0x1000FE7E0)); // accepts weakobjectref, arg2 output as struct, returns sharedweakcount
  // inline uintptr_t LuaVMLoad_ = REBASE(OBFC(0x100DEE4E0)); // loadstring() is not available
  inline uintptr_t LuauLoad_ = REBASE(OBFC(0x103F21F60));             // loadstring() is not available
  inline uintptr_t LuauTimestampCheck = REBASE(OBFC(0x1016F6680));    // luau_load
  inline uintptr_t LuauBytecodeCheck = REBASE(OBFC(0x1016F97A0));     // luau_load
  inline uintptr_t LuauOpcodeLookupTable = REBASE(OBFC(0x1053A7D01)); // luau_load
  inline uintptr_t UpdaterFunction = REBASE(OBFC(0x101EB270C));           // [FLog::AppUpdate] checkforUpdate(): No adapter set, so responding NotSupported
  inline uintptr_t TaskScheduler = REBASE(OBFC(0x106A32308));         // FrameTime
  // inline uintptr_t TaskScheduler2 = REBASE(OBFC(0x0));        // FrameTime
  // inline uintptr_t UseFirstScheduler_ = REBASE(OBFC(0x0)); // FrameTime
  inline uintptr_t dummynode = REBASE(OBFC(0x1053A7C88));        // {\"type\":\"table\",\"cat\":%d,\"size\":%d
  inline uintptr_t luaC_stepfunc_ = REBASE(OBFC(0x103F09ADC));        // collectgarbage must be called with 'count'; use gcinfo() -> lua_gc in do loop
  inline uintptr_t luau_executefunc_ = REBASE(OBFC(0x103F18FE0));     // __tostring 3rd xref lua call -> inside -> inside 3 arg func -> sub_1031AFF68
  inline uintptr_t GetProperty_ = REBASE(OBFC(0x1042D5FCC));   // Could not find property descriptor
  inline uintptr_t PropertyList_ = REBASE(OBFC(0x100726F94));             // Could not find property descriptor
  /*
  v17[0] = sub_103F790BC(a3);
      v13 = (__int64 *)sub_1006EDDA0(v12 + 0x248);
  */
  inline uintptr_t PropertyDescriptor = OBFC(0x248);
  inline uintptr_t SharedStringInitializer_ = REBASE(OBFC(0x10437606C)); // Cannot convert from %s to SharedString
  /*
  sub_104083740(v15, v16);
  (*(void (__fastcall **)(_QWORD, __int64, _BYTE *))(**(_QWORD **)(a1 + 136) + 40LL))(*(_QWORD *)(a1 + 136), a2, v15);
  */
  inline uintptr_t IsLegalSendEvent_ = REBASE(OBFC(0x100512A88)); // signalName or (instanceName 2nd xref) -> 1st xref of that func
  inline uintptr_t Filter = OBFC(0x2D10); // getsignalwhitelist
  inline uintptr_t AssignLuaCallback = REBASE(OBFC(0x1016DB0A4));
  inline uintptr_t ToFunction_ = REBASE(OBFC(0x1017A5608)); // nested
  inline uintptr_t RaknetSend = REBASE(OBFC(0x102C162E4)); // RakPeer (22, 24, 25) _ZTSN6RakNet7RakPeerE
  inline uintptr_t RaknetSendShared = REBASE(OBFC(0x102C1691C)); // RakPeer (22, 24, 25)
  inline uintptr_t RaknetSendSharedPtr = REBASE(OBFC(0x102C16AE8)); // RakPeer (22, 24, 25)
  inline uintptr_t DTCFlag = REBASE(OBFC(0x101741DB8)); // AverageFPS 2nd last xref
  inline uintptr_t HackFlag = REBASE(OBFC(0x0));            // xrefs of the thing in luavmload
  inline uintptr_t whsj = REBASE(OBFC(0x1017836D8)); // WaitingHybridScriptsJob
  inline uintptr_t TeleportSucceeded = REBASE(OBFC(0x10036AB44)); // [FLog::GameJoinUtil] Default handler, teleport succeeded.
  inline uintptr_t GetVMStateMap_ = REBASE(OBFC(0x1016FBEF8)); // oldresult
  inline uintptr_t GetFFlag_ = REBASE(OBFC(0x104346C3C)); // Flag %s does not exist v12 = sub_103661635(v33, &v30, 1LL);
  inline uintptr_t SetFFlag_ = REBASE(OBFC(0x104346B9C)); // StudioLuauNonStrictByDefault
  inline uintptr_t PushInstanceAddr_ = OBFC(0x1016DC83C); // PluginManager 2nd,   pushinstance(a1, (__int64)v8); (last call in func)
  inline uintptr_t PushInstance_ = REBASE(PushInstanceAddr_);
  inline uintptr_t FTI_ = REBASE(OBFC(0x102523F9C)); // new overlap in different world, 488 0x138LL
  inline uintptr_t FPP_ = REBASE(OBFC(0x101E91CBC)); // ProximityPrompt_Triggered
  inline uintptr_t GetArguments_ = REBASE(OBFC(0x10169C234)); // Argument %d missing or nil
  inline uintptr_t CastInt_ = REBASE(OBFC(0x1001FA9BC));   // Depth has to be checked before descending -> case 2 -> castint wrapper at bottom ->  if ( !byte_105DD0E38 || !byte_1058395F0 ) return sub_10154E5C0(a1);
  inline uintptr_t CastInt64_ = REBASE(OBFC(0x100081490)); //  Depth has to be checked before descending -> case 3 -> castint64 wrapper at bottom -> if ( !byte_105DD0E38 || !byte_1058395F0 ) return sub_10154F060(a1);
  inline uintptr_t CastFloat_ = REBASE(OBFC(0x1001FAA84)); // Depth has to be checked before descending -> case 4 -> castfloat wrapper at bottom -> if ( !byte_105DD0E38 || !byte_1058395F0 ) return sub_1015503C0(a1);
  inline uintptr_t FCD_ = REBASE(OBFC(0x101E8E4E4));       // MouseClick 0
  inline uintptr_t FCD3_ = REBASE(OBFC(0x101E8E674));      // RightMouseClick 3
  inline uintptr_t FCD1_ = REBASE(OBFC(0x101E8F1B8));      // MouseHoverEnter 1
  inline uintptr_t FCD2_ = REBASE(OBFC(0x101E8F2BC));      // MouseHoverLeave 2
#else
   inline uintptr_t ActorLookup_ = REBASE(OBFC(0x10049A5E0));
  /*
  (in getglobalstate func)
  v12 = (__int64)sub_100408366((_QWORD *)v11, v28.i64); <- ts
  if ( v12 )
    return *(_QWORD *)(v12 + 0x18);
  */
  inline uintptr_t luaO_nilobject = REBASE(OBFC(0x10532A820));    // no value, up 1 func
  inline uintptr_t Print_ = REBASE(OBFC(0x1001CDC08));              // Current identity is %d
  inline uintptr_t IdentityPropagator_ = REBASE(OBFC(0x1017C3791)); // (0x18, 0x30)
  inline uintptr_t IdentityToCapabilities_ = REBASE(OBFC(0x10408A730));
  inline uintptr_t Defer_ = REBASE(OBFC(0x101721924)); // task.desynchronize
  inline uintptr_t Spawn_ = REBASE(OBFC(0x101721CF2)); // desync, defer, spawn, delay, wait is function order (task.spawn and task.defer strings just dont exist as ida corrupts that part while analyzing.)
  inline uintptr_t GetObject_ = REBASE(OBFC(0x1017FC740)); // accepts weakobjectref, arg2 output as struct, returns sharedweakcount
  // inline uintptr_t LuaVMLoad_ = REBASE(OBFC(0x100DEE4E0)); // loadstring() is not available
  inline uintptr_t LuauLoad_ = REBASE(OBFC(0x104077DBB));             // loadstring() is not available
  inline uintptr_t LuauTimestampCheck = REBASE(OBFC(0x10177AB92));    // luau_load
  inline uintptr_t LuauBytecodeCheck = REBASE(OBFC(0x10177D86B));     // luau_load
  inline uintptr_t LuauOpcodeLookupTable = REBASE(OBFC(0x10532A980)); // luau_load
  inline uintptr_t UpdaterFunction = REBASE(OBFC(0x101F113D0));           // [FLog::AppUpdate] checkforUpdate(): No adapter set, so responding NotSupported
  inline uintptr_t TaskScheduler = REBASE(OBFC(0x106CCE5C8));         // FrameTime
  // inline uintptr_t TaskScheduler2 = REBASE(OBFC(0x10692F1C0));        // FrameTime
  // inline uintptr_t UseFirstScheduler_ = REBASE(OBFC(0x10411FD11)); // FrameTime
  inline uintptr_t dummynode = REBASE(OBFC(0x10532A940));        // {\"type\":\"table\",\"cat\":%d,\"size\":%d
  inline uintptr_t luaC_stepfunc_ = REBASE(OBFC(0x10405F8C6));        // collectgarbage must be called with 'count'; use gcinfo() -> lua_gc in do loop
  inline uintptr_t luau_executefunc_ = REBASE(OBFC(0x10406E502));     // __tostring 3rd xref lua call -> inside -> inside 3 arg func -> sub_1031AFF68
  // inline uintptr_t KTable_ = REBASE(OBFC(0x105D9B1E0));               
  inline uintptr_t GetProperty_ = REBASE(OBFC(0x10445895A));   //Could not find class descriptor
  inline uintptr_t PropertyList_ = REBASE(OBFC(0x1016C1D58));          // Could not find class descriptor
  /*
  v17[0] = sub_103F790BC(a3);
  v13 = (__int64 *)sub_1006EDDA0(v12 + 0x248);
  */
  inline uintptr_t PropertyDescriptor = OBFC(0x248);
  inline uintptr_t SharedStringInitializer_ = REBASE(OBFC(0x1044FBE7C)); // Cannot convert from %s to SharedString
    /*
  sub_104083740(v15, v16);
  (*(void (__fastcall **)(_QWORD, __int64, _BYTE *))(**(_QWORD **)(a1 + 136) + 40LL))(*(_QWORD *)(a1 + 136), a2, v15);
  */
  inline uintptr_t Filter = OBFC(0x2D40); // getsignalwhitelist
  inline uintptr_t IsLegalSendEvent_ = REBASE(OBFC(0x1004E6110)); // signalName or (instanceName 2nd xref) -> 1st xref of that func
  inline uintptr_t AssignLuaCallback = REBASE(OBFC(0x101760A0A));
  inline uintptr_t ToFunction_ = REBASE(OBFC(0x10182E03F));       // not inside (, 7)
  inline uintptr_t Raknet_ = REBASE(OBFC(0x0)); // nested
  inline uintptr_t DTCFlag = REBASE(OBFC(0x1017C6824)); // AverageFPS 2nd last xref
  inline uintptr_t HackFlag = REBASE(OBFC(0x0));            // xrefs of the thing in luavmload
  inline uintptr_t whsj = REBASE(OBFC(0x10180C882)); // WaitingHybridScriptsJob
  inline uintptr_t TeleportSucceeded = REBASE(OBFC(0x1003467AC)); // [FLog::GameJoinUtil] Default handler, teleport succeeded.
  inline uintptr_t GetVMStateMap_ = REBASE(OBFC(0x1017803C6)); // oldresult
  inline uintptr_t GetFFlag_ = REBASE(OBFC(0x1044CBD97)); // Flag %s does not exist v12 = sub_103661635(v33, &v30, 1LL);
  inline uintptr_t SetFFlag_ = REBASE(OBFC(0x1044CBCF6)); // StudioLuauNonStrictByDefault
  inline uintptr_t PushInstanceAddr_ = OBFC(0x10176217A); // PluginManager 2nd,   pushinstance(a1, (__int64)v8); (last call in func)
  inline uintptr_t PushInstance_ = REBASE(PushInstanceAddr_);
  inline uintptr_t FTI_ = REBASE(OBFC(0x1025C8416)); // new overlap in different world, 488 0x138LL
  inline uintptr_t FPP_ = REBASE(OBFC(0x101EF0D90)); // ProximityPrompt_Triggered
  inline uintptr_t GetArguments_ = REBASE(OBFC(0x101724464)); // Argument %d missing or nil
  inline uintptr_t CastInt_ = REBASE(OBFC(0x1001E5150));   // Depth has to be checked before descending -> case 2 -> castint wrapper at bottom ->  if ( !byte_105DD0E38 || !byte_1058395F0 ) return sub_10154E5C0(a1);
  inline uintptr_t CastInt64_ = REBASE(OBFC(0x1001E50F4)); //  Depth has to be checked before descending -> case 3 -> castint64 wrapper at bottom -> if ( !byte_105DD0E38 || !byte_1058395F0 ) return sub_10154F060(a1);
  inline uintptr_t CastFloat_ = REBASE(OBFC(0x1001E5208)); // Depth has to be checked before descending -> case 4 -> castfloat wrapper at bottom -> if ( !byte_105DD0E38 || !byte_1058395F0 ) return sub_1015503C0(a1);
  inline uintptr_t FCD_ = REBASE(OBFC(0x101EED2A4));       // MouseClick 0
  inline uintptr_t FCD3_ = REBASE(OBFC(0x101EED404));      // RightMouseClick 3
  inline uintptr_t FCD1_ = REBASE(OBFC(0x101EEDFE6));      // MouseHoverEnter 1
  inline uintptr_t FCD2_ = REBASE(OBFC(0x101EEE0CA));      // MouseHoverLeave 2
#endif
  inline bool (*SetFFlag)(const std::string &, std::string &, int, int, int) = reinterpret_cast<bool (*)(const std::string &, std::string &, int, int, int)>(SetFFlag_);
  inline bool (*GetFFlag)(const std::string &, std::string &, bool) = reinterpret_cast<bool (*)(const std::string &, std::string &, bool)>(GetFFlag_);
  inline void (*PushInstance)(lua_State *, uintptr_t *) = reinterpret_cast<void (*)(lua_State *, uintptr_t *)>(PushInstance_);
  inline void (*PushInstance2)(lua_State *, void *) = reinterpret_cast<void (*)(lua_State *, void *)>(PushInstance_);
  inline void (*PushInstance3)(lua_State *, std::shared_ptr<uintptr_t>) = reinterpret_cast<void (*)(lua_State *, std::shared_ptr<uintptr_t>)>(PushInstance_);
  inline void (*luau_executefunc)(lua_State *) = reinterpret_cast<void (*)(lua_State *)>(luau_executefunc_);
  inline size_t (*luaC_stepfunc)(lua_State *, bool) = reinterpret_cast<size_t (*)(lua_State *, bool)>(luaC_stepfunc_);
  // inline unsigned int (*UseFirstScheduler)() = reinterpret_cast<unsigned int (*)()>(UseFirstScheduler_);
  inline uintptr_t (*IdentityToCapabilities)(uint32_t *) = reinterpret_cast<uintptr_t (*)(uint32_t *)>(IdentityToCapabilities_);
  inline uintptr_t (*IdentityPropagator)(lua_State *) = reinterpret_cast<uintptr_t (*)(lua_State *)>(IdentityPropagator_);
  inline uintptr_t (*GetVMStateMap)(uintptr_t, lua_State *) = reinterpret_cast<uintptr_t (*)(uintptr_t, lua_State *)>(GetVMStateMap_);
  inline void (*SharedStringInitializer)(Structures::SharedString *, std::string *) = reinterpret_cast<void (*)(Structures::SharedString *, std::string *)>(SharedStringInitializer_);
  inline bool (*IsLegalSendEvent)(uintptr_t Replicator, uintptr_t Instance, uintptr_t EventDescriptor) = reinterpret_cast<bool (*)(uintptr_t Replicator, uintptr_t Instance, uintptr_t EventDescriptor)>(IsLegalSendEvent_);
  inline uintptr_t (*GetProperty)(const char *) = reinterpret_cast<uintptr_t (*)(const char *)>(GetProperty_);
  inline std::__shared_weak_count *(*GetObject)(Structures::ObjectRef *, Structures::WeakObjectRef *) = reinterpret_cast<std::__shared_weak_count *(*)(Structures::ObjectRef *, Structures::WeakObjectRef *)>(GetObject_);
  // inline int (*LuaVMLoad)(lua_State *, std::string *, const char *, int) = reinterpret_cast<int (*)(lua_State *, std::string *, const char *, int)>(LuaVMLoad_);
  inline int (*LuauLoad)(lua_State *, const char *, const char *, size_t, int) = reinterpret_cast<int (*)(lua_State *, const char *, const char *, size_t, int)>(LuauLoad_);
  inline void (*Print)(int, const char *, ...) = reinterpret_cast<void (*)(int, const char *, ...)>(Print_);
  inline lua_State *(*Defer)(lua_State *) = reinterpret_cast<lua_State *(*)(lua_State *)>(Defer_);
  inline lua_State *(*Spawn)(lua_State *) = reinterpret_cast<lua_State *(*)(lua_State *)>(Spawn_);
  inline void (*GetArguments)(lua_State *, unsigned int, Structures::Variant *, bool, int) = reinterpret_cast<void (*)(lua_State *, unsigned int, Structures::Variant *, bool, int)>(GetArguments_);
  inline void (*FTI)(uintptr_t, uintptr_t, uintptr_t, char) = reinterpret_cast<void (*)(uintptr_t, uintptr_t, uintptr_t, char)>(FTI_);
  inline void (*FCD)(uintptr_t, uintptr_t, float) = reinterpret_cast<void (*)(uintptr_t, uintptr_t, float)>(FCD_);
  inline void (*FCD1)(uintptr_t, uintptr_t) = reinterpret_cast<void (*)(uintptr_t, uintptr_t)>(FCD1_);
  inline void (*FCD2)(uintptr_t, uintptr_t) = reinterpret_cast<void (*)(uintptr_t, uintptr_t)>(FCD2_);
  inline void (*FCD3)(uintptr_t, uintptr_t, float) = reinterpret_cast<void (*)(uintptr_t, uintptr_t, float)>(FCD3_);
  inline void (*FPP)(uintptr_t) = reinterpret_cast<void (*)(uintptr_t)>(FPP_);
  inline uintptr_t *(*ActorLookup)(uintptr_t *, uintptr_t *) = reinterpret_cast<uintptr_t *(*)(uintptr_t *, uintptr_t *)>(ActorLookup_);
  inline uintptr_t (*PropertyList)(uintptr_t, uintptr_t *) = reinterpret_cast<uintptr_t (*)(uintptr_t, uintptr_t *)>(PropertyList_);
  // inline void (*ScriptContextResume)(int *, uintptr_t, uintptr_t, int, int, const char *) = reinterpret_cast<void (*)(int *, uintptr_t, uintptr_t, int, int, const char *)>(ScriptContextResume_);
  // inline void (*ScriptContextResumeARM)(uintptr_t, uintptr_t, int, int, const char *, int *) = reinterpret_cast<void (*)(uintptr_t, uintptr_t, int, int, const char *, int *)>(ScriptContextResume_);
}

static lua_State *DecryptLuaState(uintptr_t EncryptedState)
{
  uintptr_t A = EncryptedState + Offsets::DefaultStateOffset;
  uint32_t low = 0;
  uint32_t high = 0;
  switch (Offsets::EncryptedType) {
    case 1:
      low = (uint32_t)(*(uint32_t *)A - A);
      high = (uint32_t)(*(uint32_t *)(A + 4) - A); // A + 4 high part
      break;
    case 2:
      low = (uint32_t)(A - *(uint32_t *)A);
      high = (uint32_t)(A - *(uint32_t *)(A + 4)); // A + 4 high part
      break;
    case 3:
      low = (uint32_t)(*(uint32_t *)A ^ A);
      high = (uint32_t)(*(uint32_t *)(A + 4) ^ A); // A + 4 high part
      break;
    case 4:
      low = (uint32_t)(*(uint32_t *)A + A);
      high = (uint32_t)(*(uint32_t *)(A + 4) + A); // A + 4 high part
      break;
    default:
      break;
  }
	uint64_t result = ((uint64_t)high << 32) | low;
	return (lua_State *)result;
}

/*
  sub_100C96EFC(&unk_1064C1400, "RunContext", "Behavior", sub_100C9592C, 0, sub_100C95934, 0, v1, 0, 1);
  void __fastcall sub_100C95934(__int64 a1, int context)
{
  if ( ((*(__int64 (__fastcall **)(__int64))(*(_QWORD *)a1 + 0x20LL))(a1) & 1) == 0 && *(_DWORD *)(a1 + 8) != context )
  {
    *(_DWORD *)(a1 + 8) = context;
    (*(void (__fastcall **)(__int64))(*(_QWORD *)a1 + 0x18LL))(a1);
    raisePropertyChanged((_QWORD *)(a1 - 304), (__int64)&unk_1064C1400);
  }
}
  if ever need smth idk
  */
