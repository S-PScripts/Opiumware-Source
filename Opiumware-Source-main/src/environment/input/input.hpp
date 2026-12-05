int WinVKToMacKeycode(int Vk) {
	switch (Vk) {
		case 0x41: return 0;   // A
		case 0x53: return 1;   // S
		case 0x44: return 2;   // D
		case 0x46: return 3;   // F
		case 0x48: return 4;   // H
		case 0x47: return 5;   // G
		case 0x5A: return 6;   // Z
		case 0x58: return 7;   // X
		case 0x43: return 8;   // C
		case 0x56: return 9;   // V
		case 0x42: return 11;  // B
		case 0x51: return 12;  // Q
		case 0x57: return 13;  // W
		case 0x45: return 14;  // E
		case 0x52: return 15;  // R
		case 0x59: return 16;  // Y
		case 0x54: return 17;  // T
		case 0x31: return 18;  // 1
		case 0x32: return 19;  // 2
		case 0x33: return 20;  // 3
		case 0x34: return 21;  // 4
		case 0x36: return 22;  // 6
		case 0x35: return 23;  // 5
		case 0x3D: return 24;  // =
		case 0x39: return 25;  // 9
		case 0x37: return 26;  // 7
		case 0x2D: return 27;  // -
		case 0x38: return 28;  // 8
		case 0x30: return 29;  // 0
		case 0x5D: return 30;  // ]
		case 0x4F: return 31;  // O
		case 0x55: return 32;  // U
		case 0x5B: return 33;  // [
		case 0x49: return 34;  // I
		case 0x50: return 35;  // P
		case 0x0D: return 36;  // Enter / VK_RETURN
		case 0x4C: return 37;  // L
		case 0x4A: return 38;  // J
		case 0xDE: return 39;  // ' (apostrophe)
		case 0x4B: return 40;  // K
		case 0xBA: return 41;  // ; (semicolon)
		case 0xDC: return 42;  // \ (backslash)
		case 0xBC: return 43;  // ,
		case 0xBF: return 44;  // /
		case 0x4E: return 45;  // N
		case 0x4D: return 46;  // M
		case 0xBE: return 47;  // .
		case 0x09: return 48;  // Tab
		case 0x20: return 49;  // Space
		case 0x1B: return 53;  // Escape
		case 0xA0: return 56;  // Left Shift
		case 0xA2: return 59;  // Left Control
		case 0xA1: return 60;  // Right Shift
		case 0xA3: return 62;  // Right Control
		case 0x25: return 123; // Left Arrow
		case 0x27: return 124; // Right Arrow
		case 0x28: return 125; // Down Arrow
		case 0x26: return 126; // Up Arrow
		case 0x08: return 51;  // Backspace (Delete on Mac)

		default: return -1;    // Unmapped or unknown
	}
}

void keypresswinC(int Vk) {
	if (!Active()) return;
	int MacKey = WinVKToMacKeycode(Vk);
	if (MacKey == -1) return;
	CGEventRef Event = CALL(&CGEventCreateKeyboardEvent, nullptr, MacKey, true);
	CALL(&CGEventPost, kCGHIDEventTap, Event);
	CALL(&CFRelease, Event);
}

void keyreleasewinC(int Vk) {
	if (!Active()) return;
	int MacKey = WinVKToMacKeycode(Vk);
	if (MacKey == -1) return;
	CGEventRef Event = CALL(&CGEventCreateKeyboardEvent, nullptr, MacKey, false);
	CALL(&CGEventPost, kCGHIDEventTap, Event);
	CALL(&CFRelease, Event);
}

void keytapwinC(int Vk) {
	if (!Active()) return;
	keypresswinC(Vk);
	keyreleasewinC(Vk);
}

void keypressC(int Keycode)
{
	if (!Active()) return;
	CGEventRef Event = CALL(&CGEventCreateKeyboardEvent, nullptr, Keycode, true);
	CALL(&CGEventPost, kCGHIDEventTap, Event);
	CALL(&CFRelease, Event);
}

void keyreleaseC(int Keycode)
{
	if (!Active()) return;
	CGEventRef Event = CALL(&CGEventCreateKeyboardEvent, nullptr, Keycode, false);
	CALL(&CGEventPost, kCGHIDEventTap, Event);
	CALL(&CFRelease, Event);
}

void keytapC(int Keycode)
{
	if (!Active()) return;
	keypressC(Keycode);
	keyreleaseC(Keycode);
}

void mouse1clickC()
{
    if (!Active()) return;
    CGEventRef Cur = CALL(&CGEventCreate, nullptr);
    CGPoint Pos = CALL(&CGEventGetLocation, Cur);
    CALL(&CFRelease, Cur);

    CGEventRef Down = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventLeftMouseDown, Pos, kCGMouseButtonLeft);
    CALL(&CGEventPost, kCGHIDEventTap, Down);
    CALL(&CFRelease, Down);

    CGEventRef Up = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventLeftMouseUp, Pos, kCGMouseButtonLeft);
    CALL(&CGEventPost, kCGHIDEventTap, Up);
    CALL(&CFRelease, Up);
}

void mouse1pressC()
{
    if (!Active()) return;
    CGEventRef Cur = CALL(&CGEventCreate, nullptr);
    CGPoint Pos = CALL(&CGEventGetLocation, Cur);
    CALL(&CFRelease, Cur);

    CGEventRef Event = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventLeftMouseDown, Pos, kCGMouseButtonLeft);
    CALL(&CGEventPost, kCGHIDEventTap, Event);
    CALL(&CFRelease, Event);
}

void mouse1releaseC()
{
    if (!Active()) return;
    CGEventRef Cur = CALL(&CGEventCreate, nullptr);
    CGPoint Pos = CALL(&CGEventGetLocation, Cur);
    CALL(&CFRelease, Cur);

    CGEventRef Event = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventLeftMouseUp, Pos, kCGMouseButtonLeft);
    CALL(&CGEventPost, kCGHIDEventTap, Event);
    CALL(&CFRelease, Event);
}

void mouse2clickC()
{
    if (!Active()) return;
    CGEventRef Cur = CALL(&CGEventCreate, nullptr);
    CGPoint Pos = CALL(&CGEventGetLocation, Cur);
    CALL(&CFRelease, Cur);

    CGEventRef Down = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventRightMouseDown, Pos, kCGMouseButtonRight);
    CALL(&CGEventPost, kCGHIDEventTap, Down);
    CALL(&CFRelease, Down);

    CGEventRef Up = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventRightMouseUp, Pos, kCGMouseButtonRight);
    CALL(&CGEventPost, kCGHIDEventTap, Up);
    CALL(&CFRelease, Up);
}

void mouse2pressC()
{
    if (!Active()) return;
    CGEventRef Cur = CALL(&CGEventCreate, nullptr);
    CGPoint Pos = CALL(&CGEventGetLocation, Cur);
    CALL(&CFRelease, Cur);

    CGEventRef Event = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventRightMouseDown, Pos, kCGMouseButtonRight);
    CALL(&CGEventPost, kCGHIDEventTap, Event);
    CALL(&CFRelease, Event);
}

void mouse2releaseC()
{
    if (!Active()) return;
    CGEventRef Cur = CALL(&CGEventCreate, nullptr);
    CGPoint Pos = CALL(&CGEventGetLocation, Cur);
    CALL(&CFRelease, Cur);

    CGEventRef Event = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventRightMouseUp, Pos, kCGMouseButtonRight);
    CALL(&CGEventPost, kCGHIDEventTap, Event);
    CALL(&CFRelease, Event);
}

void mousemoveabsC(float X, float Y)
{
    if (!Active()) return;
    CGPoint Pos = CGPointMake(X, Y);
    CGEventRef Move = CALL(&CGEventCreateMouseEvent, nullptr, kCGEventMouseMoved, Pos, kCGMouseButtonLeft);
    CALL(&CGEventPost, kCGHIDEventTap, Move);
    CALL(&CFRelease, Move);
}

void mousemoverelC(float X, float Y)
{
    if (!Active()) return;
    CGEventRef Cur = CALL(&CGEventCreate, nullptr);
    CGPoint Current = CALL(&CGEventGetLocation, Cur);
    CALL(&CFRelease, Cur);

    mousemoveabsC(Current.x + X, Current.y + Y);
}

void mousescrollC(int Pixels)
{
    if (!Active()) return;
    CGEventRef Event = CALL(&CGEventCreateScrollWheelEvent, nullptr, kCGScrollEventUnitPixel, 1, Pixels);
    CALL(&CGEventPost, kCGHIDEventTap, Event);
    CALL(&CFRelease, Event);
}

namespace Input
{
	int isrbxactive(lua_State *L)
	{
		lua_pushboolean(L, Active());
		return 1;
	}

	int mouse1click(lua_State *L)
	{
		mouse1clickC();
		return 0;
	}

	int mouse1press(lua_State *L)
	{
		mouse1pressC();
		return 0;
	}

	int mouse1release(lua_State *L)
	{
		mouse1releaseC();
		return 0;
	}

	int mouse2click(lua_State *L)
	{
		mouse2clickC();
		return 0;
	}

	int mouse2press(lua_State *L)
	{
		mouse2pressC();
		return 0;
	}

	int mouse2release(lua_State *L)
	{
		mouse2releaseC();
		return 0;
	}

	int mousemoveabs(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));;
		mousemoveabsC((float)lua_tonumber(L, 1), (float)lua_tonumber(L, 2));
		return 0;
	}

	int mousemoverel(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		luaL_argexpected(L, lua_isnumber(L, 2), 2, OBF("number"));
		mousemoverelC((float)lua_tonumber(L, 1), (float)lua_tonumber(L, 2));
		return 0;
	}

	int mousescroll(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		mousescrollC(lua_tointeger(L, 1));
		return 0;
	}

	int keypress(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		keypresswinC(lua_tointeger(L, 1));
		return 0;
	}

	int keyrelease(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		keyreleasewinC(lua_tointeger(L, 1));
		return 0;
	}

	int keytap(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		keytapwinC(lua_tointeger(L, 1));
		return 0;
	}

	int keypressmac(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		keypressC(lua_tointeger(L, 1));
		return 0;
	}

	int keyreleasemac(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		keyreleaseC(lua_tointeger(L, 1));
		return 0;
	}

	int keytapmac(lua_State *L)
	{
		luaL_argexpected(L, lua_isnumber(L, 1), 1, OBF("number"));
		keytapC(lua_tointeger(L, 1));
		return 0;
	}
}
