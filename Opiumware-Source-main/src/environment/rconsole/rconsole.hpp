#include <stdexcept>

struct Color
{
    int R, G, B;
};

namespace RConsole
{   
    inline int Clamp(int Value)
    {
        if (Value < 0)
            return 0;
        if (Value > 255)
            return 255;
        return Value;
    }

    std::string SanitizeNewlines(const std::string &Input)
    {
        std::string Out;
        Out.reserve(Input.size());
        for (char C : Input)
        {
            if (C == '\n' || C == '\r')
                Out += ' ';
            else
                Out += C;
        }
        return Out;
    }

    std::string EscapeJsonString(const std::string &Input)
    {
        std::string Out;
        Out.reserve(Input.size() + 8);

        for (const unsigned char C : Input)
        {
            switch (C)
            {
            case '\"':
                Out += "\\\"";
                break;
            case '\\':
                Out += "\\\\";
                break;
            case '\b':
                Out += "\\b";
                break;
            case '\f':
                Out += "\\f";
                break;
            case '\n':
                Out += "\\n";
                break;
            case '\r':
                Out += "\\r";
                break;
            case '\t':
                Out += "\\t";
                break;
            default:
                if (C < 0x20)
                {
                    char Buf[7];
                    snprintf(Buf, sizeof(Buf), "\\u%04x", (unsigned int)C);
                    Out += Buf;
                }
                else
                {
                    Out += static_cast<char>(C);
                }
                break;
            }
        }

        return Out;
    }

    std::string BuildConsoleBody(const std::string &Type, const std::string &Message)
    {
        const std::string SafeMessage = EscapeJsonString(SanitizeNewlines(Message));
        const std::string SafeType = EscapeJsonString(Type);
        return OBF("{\"name\":\"") + SafeType + OBF("\",\"message\":\"") + SafeMessage + OBF("\"}");
    }

    std::string GetClosestColor(int R, int G, int B)
    {
        static const std::unordered_map<std::string, Color> Colors = {{OBF("black"), {0, 0, 0}}, {OBF("red"), {255, 0, 0}}, {OBF("green"), {0, 255, 0}}, {OBF("yellow"), {255, 255, 0}}, {OBF("blue"), {0, 0, 255}}, {OBF("magenta"), {255, 0, 255}}, {OBF("cyan"), {0, 255, 255}}, {OBF("white"), {255, 255, 255}}, {OBF("light_gray"), {211, 211, 211}}, {OBF("dark_gray"), {169, 169, 169}}, {OBF("light_red"), {255, 102, 102}}, {OBF("light_green"), {102, 255, 102}}, {OBF("light_blue"), {102, 102, 255}}, {OBF("light_magenta"), {255, 102, 255}}, {OBF("light_cyan"), {102, 255, 255}}, {OBF("orange"), {255, 165, 0}}, {OBF("pink"), {255, 192, 203}}, {OBF("purple"), {128, 0, 128}}, {OBF("brown"), {165, 42, 42}}, {OBF("light_yellow"), {255, 255, 224}}};

        static const std::unordered_map<std::string, std::string> AnsiCodes = {{OBF("black"), OBF("\033[0;30m")}, {OBF("red"), OBF("\033[0;31m")}, {OBF("green"), OBF("\033[0;32m")}, {OBF("yellow"), OBF("\033[0;33m")}, {OBF("blue"), OBF("\033[0;34m")}, {OBF("magenta"), OBF("\033[0;35m")}, {OBF("cyan"), OBF("\033[0;36m")}, {OBF("white"), OBF("\033[0;37m")}, {OBF("light_gray"), OBF("\033[0;37m")}, {OBF("dark_gray"), OBF("\033[1;30m")}, {OBF("light_red"), OBF("\033[1;31m")}, {OBF("light_green"), OBF("\033[1;32m")}, {OBF("light_blue"), OBF("\033[1;34m")}, {OBF("light_magenta"), OBF("\033[1;35m")}, {OBF("light_cyan"), OBF("\033[1;36m")}, {OBF("orange"), OBF("\033[0;33m")}, {OBF("pink"), OBF("\033[1;35m")}, {OBF("purple"), OBF("\033[0;35m")}, {OBF("brown"), OBF("\033[0;33m")}, {OBF("light_yellow"), OBF("\033[1;33m")}};

        std::string Closest = OBF("white");
        double MinDist = std::numeric_limits<double>::max();
        for (const auto &[name, color] : Colors)
        {
            double Dist = std::pow(R - color.R, 2) + std::pow(G - color.G, 2) + std::pow(B - color.B, 2);
            if (Dist < MinDist)
            {
                MinDist = Dist;
                Closest = name;
            }
        }
        return AnsiCodes.at(Closest);
    }

    int SendConsoleMessage(lua_State *L, const std::string &Type, const std::string &Message)
    {
        std::string Body = BuildConsoleBody(Type, Message);

        return Yielding::Yield(L, [Body]() -> Yielding::YieldingFunction
        { 
            Structures::WebResponse Request = RequestC(OBF("http://127.0.0.1:3002"), OBF("POST"), Body, {{OBF("Content-Type"), OBF("application/json")}}, {});
            if (!Request.Success)
                throw std::runtime_error(OBF("failed to send message to rconsole"));
            return [](lua_State *L) -> int { return 0; };
        });
    }

    int SendConsoleMessageArg(lua_State *L, const std::string &Type)
    {
        const int ArgCount = lua_gettop(L);
        std::string Message;
        for (int i = 1; i <= ArgCount; ++i)
        {
            size_t Size = 0;
            const char *Part = luaL_tolstring(L, i, &Size);
            if (!Part)
            {
                lua_pop(L, 1);
                continue;
            }
            if (!Message.empty())
                Message.append(OBF(" "));
            Message.append(Part, Size);
            lua_pop(L, 1);
        }
        return SendConsoleMessage(L, Type, Message);
    }

    int rconsoleprint(lua_State *L)
    {
        return SendConsoleMessageArg(L, OBF("rconsoleprint"));
    }

    int rconsolewarn(lua_State *L)
    {
        return SendConsoleMessageArg(L, OBF("rconsolewarn"));
    }

    int rconsoleinfo(lua_State *L)
    {
        return SendConsoleMessageArg(L, OBF("rconsoleinfo"));
    }

    int rconsoleerror(lua_State *L)
    {
        return SendConsoleMessageArg(L, OBF("rconsoleerror"));
    }

    int rconsoleclear(lua_State *L)
    {
        return SendConsoleMessage(L, OBF("rconsoleclear"), OBF("norb"));
    }

    int rconsoleinput(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        size_t Size;
        const char *Msg = lua_tolstring(L, 1, &Size);

        const char *Home = CALL(&getenv, OBF("HOME"));
        if (!Home)
            return 0;

        const std::string FilePath = std::string(Home) + OBF("/Opiumware/modules/rconsoleinput.txt");
        std::filesystem::remove(FilePath);

        const std::string Body = BuildConsoleBody(OBF("rconsoleinput"), std::string(Msg, Size));

        return Yielding::Yield(L, [Body, FilePath]() -> Yielding::YieldingFunction
        {
            Structures::WebResponse Request = RequestC(OBF("http://127.0.0.1:3002"), OBF("POST"), Body, {{OBF("Content-Type"), OBF("application/json")}}, {});
            if (!Request.Success)
            {
                Offsets::Print(2, OBF("failed to send message to rconsole"));
                return [](lua_State *L) { return 0; };
            }

            const auto Deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
            while (!std::filesystem::exists(FilePath))
            {
                if (std::chrono::steady_clock::now() >= Deadline)
                {
                    Offsets::Print(2, OBF("rconsoleinput: timed out waiting for input"));
                    return [](lua_State *L) { return 0; };
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }

            std::ifstream File(FilePath, std::ios::binary);
            if (!File.is_open())
            {
                Offsets::Print(2, OBF("rconsoleinput: file not found"));
                return [](lua_State *L) { return 0; };
            }

            std::string Content((std::istreambuf_iterator<char>(File)), {});
            File.close();

            return [Content](lua_State *L) -> int {
                lua_pushlstring(L, Content.c_str(), Content.size());
                return 1;
            };
        });
    }

    int printconsole(lua_State *L)
    {
        luaL_argexpected(L, lua_isstring(L, 1), 1, OBF("string"));
        luaL_argexpected(L, lua_isuserdata(L, 2), 2, OBF("userdata"));

        size_t Size;
        const char *Msg = lua_tolstring(L, 1, &Size);

        lua_getfield(L, 2, OBF("R"));
        double R = lua_tonumber(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, 2, OBF("G"));
        double G = lua_tonumber(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, 2, OBF("B"));
        double B = lua_tonumber(L, -1);
        lua_pop(L, 1);

        const int Rr = Clamp((int)(R * 255));
        const int Gg = Clamp((int)(G * 255));
        const int Bb = Clamp((int)(B * 255));
        const std::string Color = GetClosestColor(Rr, Gg, Bb);
        const std::string Body = BuildConsoleBody(OBF("rconsoleprint"), std::string(Msg, Size) + OBF(":") + Color);

        return Yielding::Yield(L, [Body]() -> Yielding::YieldingFunction
        { 
            Structures::WebResponse Request = RequestC(OBF("http://127.0.0.1:3002"), OBF("POST"), Body, {{OBF("Content-Type"), OBF("application/json")}}, {});
            if (!Request.Success)
                throw std::runtime_error(OBF("failed to send message to rconsole"));
            return [](lua_State *L) -> int { return 0; };
        });
    }
}
