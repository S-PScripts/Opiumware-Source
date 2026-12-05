#pragma once

#include <memory>

#include "dependencies/imgui/imgui.h"
#include "dependencies/luau/VM/include/lua.h"
#include "dependencies/luau/VM/include/lualib.h"
#include "obfuscation/ObfuscateV2.h"

namespace Drawing
{
    enum class ObjectType
    {
        Line,
        Circle,
        Square,
        Quad,
        Triangle,
        Text,
        Image
    };

    enum class FontType : int
    {
        UI = 0,
        System = 1,
        Plex = 2,
        Monospace = 3
    };

    struct DrawingObject
    {
        ObjectType Type = ObjectType::Line;
        bool Exists = true;
        bool Visible = false;
        int ZIndex = 1;
        float Transparency = 1.0f;
        ImVec4 Color = ImVec4(1.f, 1.f, 1.f, 1.f);

        struct
        {
            ImVec2 From = ImVec2(0.f, 0.f);
            ImVec2 To = ImVec2(0.f, 0.f);
            float Thickness = 1.f;
        } Line;

        struct
        {
            ImVec2 Position = ImVec2(500.f, 500.f);
            float Radius = 5.f;
            int NumSides = 12;
            float Thickness = 1.f;
            bool Filled = false;
        } Circle;

        struct
        {
            ImVec2 Position = ImVec2(500.f, 500.f);
            ImVec2 Size = ImVec2(25.f, 25.f);
            float Thickness = 1.f;
            bool Filled = false;
        } Square;

        struct
        {
            ImVec2 PointA = ImVec2(0.f, 0.f);
            ImVec2 PointB = ImVec2(0.f, 0.f);
            ImVec2 PointC = ImVec2(0.f, 0.f);
            ImVec2 PointD = ImVec2(0.f, 0.f);
            float Thickness = 1.f;
            bool Filled = false;
        } Quad;

        struct
        {
            ImVec2 PointA = ImVec2(0.f, 0.f);
            ImVec2 PointB = ImVec2(0.f, 0.f);
            ImVec2 PointC = ImVec2(0.f, 0.f);
            float Thickness = 1.f;
            bool Filled = false;
        } Triangle;

        struct
        {
            std::string Text = "";
            FontType Font = FontType::UI;
            float Size = 16.f;
            ImVec2 Position = ImVec2(500.f, 500.f);
            bool Center = false;
            bool Outline = false;
            ImVec4 OutlineColor = ImVec4(0.f, 0.f, 0.f, 1.f);
            float OutlineOpacity = 1.f;
        } Text;

        struct
        {
            std::string Data;
            ImVec2 Position = ImVec2(500.f, 500.f);
            ImVec2 Size = ImVec2(64.f, 64.f);
            float Rounding = 0.f;
        } Image;
    };

    using ImageRenderCallback = bool (*)(const DrawingObject &Object, ImDrawList *DrawList, ImU32 Color);
    using FontResolveCallback = ImFont *(*)(int FontType);
    inline std::mutex DrawingMutex;
    inline std::vector<std::shared_ptr<DrawingObject>> Objects;
    inline std::unordered_map<void *, std::shared_ptr<DrawingObject>> UserdataToObject;
    inline bool WasInGame = false;
    inline ImageRenderCallback GImageRenderCallback = nullptr;
    inline FontResolveCallback GFontResolveCallback = nullptr;

    inline void ClearAllObjectsLocked()
    {
        for (const auto &Object : Objects)
        {
            if (!Object)
                continue;
            Object->Exists = false;
            Object->Visible = false;
        }
        Objects.clear();
    }

    inline void SetImageRenderCallback(ImageRenderCallback Callback)
    {
        std::lock_guard<std::mutex> lock(DrawingMutex);
        GImageRenderCallback = Callback;
    }

    inline void SetFontResolveCallback(FontResolveCallback Callback)
    {
        std::lock_guard<std::mutex> lock(DrawingMutex);
        GFontResolveCallback = Callback;
    }

    inline void ClearAllObjects()
    {
        std::lock_guard<std::mutex> lock(DrawingMutex);
        ClearAllObjectsLocked();
    }

    inline void NotifyGameState(bool InGame)
    {
        std::lock_guard<std::mutex> lock(DrawingMutex);
        if (!InGame && WasInGame)
            ClearAllObjectsLocked();
        WasInGame = InGame;
    }

    inline int AbsIndex(lua_State *L, int Index)
    {
        if (Index > 0 || Index <= LUA_REGISTRYINDEX)
            return Index;
        return lua_gettop(L) + Index + 1;
    }

    inline float Clamp01(float Value)
    {
        if (Value < 0.f)
            return 0.f;
        if (Value > 1.f)
            return 1.f;
        return Value;
    }

    inline float GetNumberField(lua_State *L, int Index, const char *Field, float Fallback)
    {
        const int Abs = AbsIndex(L, Index);
        lua_getfield(L, Abs, Field);
        float Result = Fallback;
        if (lua_isnumber(L, -1))
            Result = (float)lua_tonumber(L, -1);
        lua_pop(L, 1);
        return Result;
    }

    inline ImVec2 LuaToVector2(lua_State *L, int Index)
    {
        luaL_argexpected(L, lua_istable(L, Index) || lua_isuserdata(L, Index), Index, OBF("Vector2"));
        const float X = GetNumberField(L, Index, "X", 0.f);
        const float Y = GetNumberField(L, Index, "Y", 0.f);
        return ImVec2(X, Y);
    }

    inline ImVec4 LuaToColor3(lua_State *L, int Index)
    {
        luaL_argexpected(L, lua_istable(L, Index) || lua_isuserdata(L, Index), Index, OBF("Color3"));
        const float R = Clamp01(GetNumberField(L, Index, "R", 1.f));
        const float G = Clamp01(GetNumberField(L, Index, "G", 1.f));
        const float B = Clamp01(GetNumberField(L, Index, "B", 1.f));
        return ImVec4(R, G, B, 1.f);
    }

    inline void PushVector2(lua_State *L, const ImVec2 &Value)
    {
        const int Top = lua_gettop(L);
        lua_getglobal(L, OBF("Vector2"));
        if (lua_istable(L, -1))
        {
            int Type = lua_getfield(L, -1, OBF("new"));
            if (lua_isfunction(L, -1))
            {
                lua_pushnumber(L, Value.x);
                lua_pushnumber(L, Value.y);
                if (lua_pcall(L, 2, 1, 0) == LUA_OK)
                {
                    lua_remove(L, -2);
                    return;
                }
            }
        }
        lua_settop(L, Top);

        lua_newtable(L);
        lua_pushnumber(L, Value.x);
        lua_setfield(L, -2, "X");
        lua_pushnumber(L, Value.y);
        lua_setfield(L, -2, "Y");
    }

    inline void PushColor3(lua_State *L, const ImVec4 &Color)
    {
        const int Top = lua_gettop(L);
        lua_getglobal(L, OBF("Color3"));
        if (lua_istable(L, -1))
        {
            lua_getfield(L, -1, OBF("new"));
            if (lua_isfunction(L, -1))
            {
                lua_pushnumber(L, Color.x);
                lua_pushnumber(L, Color.y);
                lua_pushnumber(L, Color.z);
                if (lua_pcall(L, 3, 1, 0) == LUA_OK)
                {
                    lua_remove(L, -2);
                    return;
                }
            }
        }
        lua_settop(L, Top);

        lua_newtable(L);
        lua_pushnumber(L, Color.x);
        lua_setfield(L, -2, "R");
        lua_pushnumber(L, Color.y);
        lua_setfield(L, -2, "G");
        lua_pushnumber(L, Color.z);
        lua_setfield(L, -2, "B");
    }

    inline void MarkObjectDestroyedInternal(void *Userdata)
    {
        auto Iter = UserdataToObject.find(Userdata);
        if (Iter == UserdataToObject.end())
            return;

        const auto Object = Iter->second;
        if (!Object)
            return;

        Object->Exists = false;
        Object->Visible = false;
        Objects.erase(std::remove(Objects.begin(), Objects.end(), Object), Objects.end());
    }

    inline void PurgeDrawing(void *Userdata)
    {
        auto Iter = UserdataToObject.find(Userdata);
        if (Iter == UserdataToObject.end())
            return;

        const auto Object = Iter->second;
        if (Object)
        {
            Object->Exists = false;
            Object->Visible = false;
            Objects.erase(std::remove(Objects.begin(), Objects.end(), Object), Objects.end());
        }
        UserdataToObject.erase(Iter);
    }

    inline std::shared_ptr<DrawingObject> GetObject(lua_State *L, int Index)
    {
        luaL_argexpected(L, lua_isuserdata(L, Index), Index, OBF("DrawingObject"));
        void *Userdata = lua_touserdata(L, Index);
        auto Iter = UserdataToObject.find(Userdata);
        if (Iter == UserdataToObject.end())
            return nullptr;
        return Iter->second;
    }

    inline int Destroy(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("DrawingObject"));
        void *Userdata = lua_touserdata(L, 1);
        std::lock_guard<std::mutex> lock(DrawingMutex);
        MarkObjectDestroyedInternal(Userdata);
        return 0;
    }

    inline int Index(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("DrawingObject"));
        luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));

        void *Userdata = lua_touserdata(L, 1);
        const char *Key = lua_tostring(L, 2);

        if (!inline_strcmp(Key, OBF("__OBJECT_EXISTS")))
        {
            auto Iter = UserdataToObject.find(Userdata);
            const bool Exists = Iter != UserdataToObject.end() && Iter->second && Iter->second->Exists;
            lua_pushboolean(L, Exists);
            return 1;
        }

        if (!inline_strcmp(Key, OBF("Destroy")) || !inline_strcmp(Key, OBF("Remove")))
        {
            lua_pushcfunction(L, Destroy, nullptr);
            return 1;
        }

        const auto Object = GetObject(L, 1);
        if (!Object)
        {
            lua_pushnil(L);
            return 1;
        }

        if (!inline_strcmp(Key, "Visible"))
        {
            lua_pushboolean(L, Object->Visible);
            return 1;
        }
        if (!inline_strcmp(Key, "ZIndex"))
        {
            lua_pushinteger(L, Object->ZIndex);
            return 1;
        }
        if (!inline_strcmp(Key, "Transparency"))
        {
            lua_pushnumber(L, Object->Transparency);
            return 1;
        }
        if (!inline_strcmp(Key, "Color"))
        {
            PushColor3(L, Object->Color);
            return 1;
        }

        switch (Object->Type)
        {
        case ObjectType::Line:
            if (!inline_strcmp(Key, OBF("From")))
            {
                PushVector2(L, Object->Line.From);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("To")))
            {
                PushVector2(L, Object->Line.To);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                lua_pushnumber(L, Object->Line.Thickness);
                return 1;
            }
            break;
        case ObjectType::Circle:
            if (!inline_strcmp(Key, OBF("Position")))
            {
                PushVector2(L, Object->Circle.Position);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Radius")))
            {
                lua_pushnumber(L, Object->Circle.Radius);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("NumSides")))
            {
                lua_pushinteger(L, Object->Circle.NumSides);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                lua_pushnumber(L, Object->Circle.Thickness);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Filled")))
            {
                lua_pushboolean(L, Object->Circle.Filled);
                return 1;
            }
            break;
        case ObjectType::Square:
            if (!inline_strcmp(Key, OBF("Position")))
            {
                PushVector2(L, Object->Square.Position);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Size")))
            {
                PushVector2(L, Object->Square.Size);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                lua_pushnumber(L, Object->Square.Thickness);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Filled")))
            {
                lua_pushboolean(L, Object->Square.Filled);
                return 1;
            }
            break;
        case ObjectType::Quad:
            if (!inline_strcmp(Key, OBF("PointA")))
            {
                PushVector2(L, Object->Quad.PointA);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("PointB")))
            {
                PushVector2(L, Object->Quad.PointB);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("PointC")))
            {
                PushVector2(L, Object->Quad.PointC);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("PointD")))
            {
                PushVector2(L, Object->Quad.PointD);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                lua_pushnumber(L, Object->Quad.Thickness);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Filled")))
            {
                lua_pushboolean(L, Object->Quad.Filled);
                return 1;
            }
            break;
        case ObjectType::Triangle:
            if (!inline_strcmp(Key, OBF("PointA")))
            {
                PushVector2(L, Object->Triangle.PointA);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("PointB")))
            {
                PushVector2(L, Object->Triangle.PointB);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("PointC")))
            {
                PushVector2(L, Object->Triangle.PointC);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                lua_pushnumber(L, Object->Triangle.Thickness);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Filled")))
            {
                lua_pushboolean(L, Object->Triangle.Filled);
                return 1;
            }
            break;
        case ObjectType::Text:
            if (!inline_strcmp(Key, "Text"))
            {
                lua_pushstring(L, Object->Text.Text.c_str());
                return 1;
            }
            if (!inline_strcmp(Key, "Font"))
            {
                lua_pushinteger(L, (int)Object->Text.Font);
                return 1;
            }
            if (!inline_strcmp(Key, "Size"))
            {
                lua_pushnumber(L, Object->Text.Size);
                return 1;
            }
            if (!inline_strcmp(Key, "Position"))
            {
                PushVector2(L, Object->Text.Position);
                return 1;
            }
            if (!inline_strcmp(Key, "Center"))
            {
                lua_pushboolean(L, Object->Text.Center);
                return 1;
            }
            if (!inline_strcmp(Key, "Outline"))
            {
                lua_pushboolean(L, Object->Text.Outline);
                return 1;
            }
            if (!inline_strcmp(Key, "OutlineColor"))
            {
                PushColor3(L, Object->Text.OutlineColor);
                return 1;
            }
            if (!inline_strcmp(Key, "OutlineOpacity"))
            {
                lua_pushnumber(L, Object->Text.OutlineOpacity);
                return 1;
            }
            if (!inline_strcmp(Key, "TextBounds"))
            {
                ImFont *Font = ImGui::GetFont();
                const float FontSize = Object->Text.Size > 0.f ? Object->Text.Size : ImGui::GetFontSize();
                ImVec2 Bounds = Font ? Font->CalcTextSizeA(FontSize, FLT_MAX, 0.f, Object->Text.Text.c_str()) : ImGui::CalcTextSize(Object->Text.Text.c_str());
                PushVector2(L, Bounds);
                return 1;
            }
            break;
        case ObjectType::Image:
            if (!inline_strcmp(Key, OBF("Data")))
            {
                lua_pushlstring(L, Object->Image.Data.data(), Object->Image.Data.size());
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Size")))
            {
                PushVector2(L, Object->Image.Size);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Position")))
            {
                PushVector2(L, Object->Image.Position);
                return 1;
            }
            if (!inline_strcmp(Key, OBF("Rounding")))
            {
                lua_pushnumber(L, Object->Image.Rounding);
                return 1;
            }
            break;
        }

        lua_pushnil(L);
        return 1;
    }

    inline int NewIndex(lua_State *L)
    {
        luaL_argexpected(L, lua_isuserdata(L, 1), 1, OBF("DrawingObject"));
        luaL_argexpected(L, lua_isstring(L, 2), 2, OBF("string"));
        luaL_checkany(L, 3);

        const char *Key = lua_tostring(L, 2);
        const auto Object = GetObject(L, 1);
        if (!Object || !Object->Exists)
            return 0;

        if (!inline_strcmp(Key, OBF("Visible")))
        {
            Object->Visible = lua_toboolean(L, 3);
            return 0;
        }
        if (!inline_strcmp(Key, OBF("ZIndex")))
        {
            Object->ZIndex = (int)lua_tointeger(L, 3);
            return 0;
        }
        if (!inline_strcmp(Key, OBF("Transparency")))
        {
            Object->Transparency = Clamp01((float)luaL_checknumber(L, 3));
            return 0;
        }
        if (!inline_strcmp(Key, OBF("Color")))
        {
            Object->Color = LuaToColor3(L, 3);
            return 0;
        }

        switch (Object->Type)
        {
        case ObjectType::Line:
            if (!inline_strcmp(Key, OBF("From")))
            {
                Object->Line.From = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("To")))
            {
                Object->Line.To = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                Object->Line.Thickness = (float)luaL_checknumber(L, 3);
                return 0;
            }
            break;
        case ObjectType::Circle:
            if (!inline_strcmp(Key, OBF("Position")))
            {
                Object->Circle.Position = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Radius")))
            {
                Object->Circle.Radius = (float)luaL_checknumber(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("NumSides")))
            {
                Object->Circle.NumSides = (int)luaL_checkinteger(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                Object->Circle.Thickness = (float)luaL_checknumber(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Filled")))
            {
                Object->Circle.Filled = lua_toboolean(L, 3);
                return 0;
            }
            break;
        case ObjectType::Square:
            if (!inline_strcmp(Key, OBF("Position")))
            {
                Object->Square.Position = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Size")))
            {
                Object->Square.Size = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                Object->Square.Thickness = (float)luaL_checknumber(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Filled")))
            {
                Object->Square.Filled = lua_toboolean(L, 3);
                return 0;
            }
            break;
        case ObjectType::Quad:
            if (!inline_strcmp(Key, OBF("PointA")))
            {
                Object->Quad.PointA = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("PointB")))
            {
                Object->Quad.PointB = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("PointC")))
            {
                Object->Quad.PointC = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("PointD")))
            {
                Object->Quad.PointD = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                Object->Quad.Thickness = (float)luaL_checknumber(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Filled")))
            {
                Object->Quad.Filled = lua_toboolean(L, 3);
                return 0;
            }
            break;
        case ObjectType::Triangle:
            if (!inline_strcmp(Key, OBF("PointA")))
            {
                Object->Triangle.PointA = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("PointB")))
            {
                Object->Triangle.PointB = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("PointC")))
            {
                Object->Triangle.PointC = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Thickness")))
            {
                Object->Triangle.Thickness = (float)luaL_checknumber(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Filled")))
            {
                Object->Triangle.Filled = lua_toboolean(L, 3);
                return 0;
            }
            break;
        case ObjectType::Text:
            if (!inline_strcmp(Key, OBF("Text")))
            {
                Object->Text.Text = luaL_checkstring(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Font")))
            {
                Object->Text.Font = (FontType)(int)luaL_checkinteger(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Size")))
            {
                Object->Text.Size = (float)luaL_checknumber(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Position")))
            {
                Object->Text.Position = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Center")))
            {
                Object->Text.Center = lua_toboolean(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Outline")))
            {
                Object->Text.Outline = lua_toboolean(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("OutlineColor")))
            {
                Object->Text.OutlineColor = LuaToColor3(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("OutlineOpacity")))
            {
                Object->Text.OutlineOpacity = Clamp01((float)luaL_checknumber(L, 3));
                return 0;
            }
            break;
        case ObjectType::Image:
            if (!inline_strcmp(Key, OBF("Data")))
            {
                size_t Len;
                const char *Bytes = luaL_checklstring(L, 3, &Len);
                Object->Image.Data.assign(Bytes, Len);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Size")))
            {
                Object->Image.Size = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Position")))
            {
                Object->Image.Position = LuaToVector2(L, 3);
                return 0;
            }
            if (!inline_strcmp(Key, OBF("Rounding")))
            {
                Object->Image.Rounding = (float)luaL_checknumber(L, 3);
                return 0;
            }
            break;
        }

        return 0;
    }

    inline int New(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, "string");
        std::string Type = lua_tostring(L, 1);

        auto Object = std::make_shared<DrawingObject>();
        if (Type == OBF("Line"))
            Object->Type = ObjectType::Line;
        else if (Type == OBF("Circle"))
            Object->Type = ObjectType::Circle;
        else if (Type == OBF("Square"))
            Object->Type = ObjectType::Square;
        else if (Type == OBF("Quad"))
            Object->Type = ObjectType::Quad;
        else if (Type == OBF("Triangle"))
            Object->Type = ObjectType::Triangle;
        else if (Type == OBF("Text"))
            Object->Type = ObjectType::Text;
        else if (Type == OBF("Image"))
            Object->Type = ObjectType::Image;
        else
            luaL_argerror(L, 1, OBF("Invalid drawing type"));

        void *Userdata = lua_newuserdata(L, 8);
        *(uintptr_t *)Userdata = 0;

        luaL_newmetatable(L, OBF("DrawingObject"));
        lua_pushcfunction(L, Index, nullptr);
        lua_setfield(L, -2, OBF("__index"));
        lua_pushcfunction(L, NewIndex, nullptr);
        lua_setfield(L, -2, OBF("__newindex"));
        lua_pushstring(L, OBF("DrawingObject"));
        lua_setfield(L, -2, OBF("__type"));
        lua_pop(L, 1);
        luaL_getmetatable(L, OBF("DrawingObject"));
        lua_setmetatable(L, -2);

        std::lock_guard<std::mutex> lock(DrawingMutex);
        Objects.push_back(Object);
        UserdataToObject[Userdata] = Object;

        return 1;
    }

    inline int cleardrawcache(lua_State *L)
    {
        std::lock_guard<std::mutex> lock(DrawingMutex);
        ClearAllObjectsLocked();
        return 0;
    }

    inline int isrenderobj(lua_State *L)
    {
        if (!lua_isuserdata(L, 1))
        {
            lua_pushboolean(L, false);
            return 1;
        }

        void *Userdata = lua_touserdata(L, 1);
        auto Iter = UserdataToObject.find(Userdata);
        lua_pushboolean(L, Iter != UserdataToObject.end() && Iter->second->Exists);
        return 1;
    }

    inline int getrenderproperty(lua_State *L)
    {
        return Index(L);
    }

    inline int setrenderproperty(lua_State *L)
    {
        return NewIndex(L);
    }

    inline void RenderAll()
    {
        std::vector<std::shared_ptr<DrawingObject>> Snapshot;
        ImageRenderCallback ImageRenderCallback = nullptr;
        FontResolveCallback FontResolveCallback = nullptr;
        {
            std::lock_guard<std::mutex> lock(DrawingMutex);
            Snapshot = Objects;
            ImageRenderCallback = GImageRenderCallback;
            FontResolveCallback = GFontResolveCallback;
        }

        if (Snapshot.empty())
            return;

        std::stable_sort(Snapshot.begin(), Snapshot.end(), [](const auto &A, const auto &B) { return A->ZIndex < B->ZIndex; });

        ImDrawList *DrawList = ImGui::GetBackgroundDrawList();
        if (!DrawList)
            return;

        for (const auto &Object : Snapshot)
        {
            if (!Object || !Object->Exists || !Object->Visible)
                continue;

            const float Alpha = Clamp01(Object->Transparency);
            const ImU32 Color = ImColor(Object->Color.x, Object->Color.y, Object->Color.z, Alpha);

            switch (Object->Type)
            {
            case ObjectType::Line:
                DrawList->AddLine(Object->Line.From, Object->Line.To, Color, Object->Line.Thickness);
                break;
            case ObjectType::Circle:
                if (Object->Circle.Filled)
                    DrawList->AddCircleFilled(Object->Circle.Position, Object->Circle.Radius, Color, Object->Circle.NumSides);
                else
                    DrawList->AddCircle(Object->Circle.Position, Object->Circle.Radius, Color, Object->Circle.NumSides, Object->Circle.Thickness);
                break;
            case ObjectType::Square:
            {
                const ImVec2 A = Object->Square.Position;
                const ImVec2 B = ImVec2(A.x + Object->Square.Size.x, A.y + Object->Square.Size.y);
                if (Object->Square.Filled)
                    DrawList->AddRectFilled(A, B, Color);
                else
                    DrawList->AddRect(A, B, Color, 0.f, ImDrawFlags_None, Object->Square.Thickness);
                break;
            }
            case ObjectType::Quad:
                if (Object->Quad.Filled)
                    DrawList->AddQuadFilled(Object->Quad.PointA, Object->Quad.PointB, Object->Quad.PointC, Object->Quad.PointD, Color);
                else
                    DrawList->AddQuad(Object->Quad.PointA, Object->Quad.PointB, Object->Quad.PointC, Object->Quad.PointD, Color, Object->Quad.Thickness);
                break;
            case ObjectType::Triangle:
                if (Object->Triangle.Filled)
                    DrawList->AddTriangleFilled(Object->Triangle.PointA, Object->Triangle.PointB, Object->Triangle.PointC, Color);
                else
                    DrawList->AddTriangle(Object->Triangle.PointA, Object->Triangle.PointB, Object->Triangle.PointC, Color, Object->Triangle.Thickness);
                break;
            case ObjectType::Text:
            {
                ImFont *Font = nullptr;
                if (FontResolveCallback)
                    Font = FontResolveCallback((int)Object->Text.Font);
                if (!Font)
                    Font = ImGui::GetFont();
                const float FontSize = Object->Text.Size > 0.f ? Object->Text.Size : ImGui::GetFontSize();
                ImVec2 Pos = Object->Text.Position;
                const ImVec2 Size = Font ? Font->CalcTextSizeA(FontSize, FLT_MAX, 0.f, Object->Text.Text.c_str()) : ImGui::CalcTextSize(Object->Text.Text.c_str());
                if (Object->Text.Center)
                    Pos.x -= Size.x * 0.5f;

                if (Object->Text.Outline)
                {
                    const float OutlineAlpha = Clamp01(Object->Transparency * Object->Text.OutlineOpacity);
                    const ImU32 OutlineColor = ImColor(Object->Text.OutlineColor.x, Object->Text.OutlineColor.y, Object->Text.OutlineColor.z, OutlineAlpha);
                    if (Font)
                    {
                        DrawList->AddText(Font, FontSize, ImVec2(Pos.x - 1.f, Pos.y - 1.f), OutlineColor, Object->Text.Text.c_str());
                        DrawList->AddText(Font, FontSize, ImVec2(Pos.x + 1.f, Pos.y - 1.f), OutlineColor, Object->Text.Text.c_str());
                        DrawList->AddText(Font, FontSize, ImVec2(Pos.x - 1.f, Pos.y + 1.f), OutlineColor, Object->Text.Text.c_str());
                        DrawList->AddText(Font, FontSize, ImVec2(Pos.x + 1.f, Pos.y + 1.f), OutlineColor, Object->Text.Text.c_str());
                    }
                    else
                    {
                        DrawList->AddText(ImVec2(Pos.x - 1.f, Pos.y - 1.f), OutlineColor, Object->Text.Text.c_str());
                        DrawList->AddText(ImVec2(Pos.x + 1.f, Pos.y - 1.f), OutlineColor, Object->Text.Text.c_str());
                        DrawList->AddText(ImVec2(Pos.x - 1.f, Pos.y + 1.f), OutlineColor, Object->Text.Text.c_str());
                        DrawList->AddText(ImVec2(Pos.x + 1.f, Pos.y + 1.f), OutlineColor, Object->Text.Text.c_str());
                    }
                }

                if (Font)
                    DrawList->AddText(Font, FontSize, Pos, Color, Object->Text.Text.c_str());
                else
                    DrawList->AddText(Pos, Color, Object->Text.Text.c_str());
                break;
            }
            case ObjectType::Image:
            {
                if (ImageRenderCallback && ImageRenderCallback(*Object, DrawList, Color))
                    break;
                const ImVec2 A = Object->Image.Position;
                const ImVec2 B = ImVec2(A.x + Object->Image.Size.x, A.y + Object->Image.Size.y);
                DrawList->AddRect(A, B, Color, Object->Image.Rounding, ImDrawFlags_None, 1.f);
                break;
            }
            }
        }
    }
}
