#ifndef SDL_H_STUB_FOR_COMPILE_CHECKS
#define SDL_H_STUB_FOR_COMPILE_CHECKS
// ============================================================================
//  NOT A REAL SDL2. This is a declaration-only stand-in used by
//  tools/check_posix_build.sh so that the Linux/SDL sources can be parsed on a
//  machine that has no SDL2 development package (this repository's Windows
//  workstation). It is never on the include path of a real build: CMakeLists.txt
//  finds SDL2 with find_package(SDL2) and uses the headers that provides.
//
//  Everything here mirrors the public SDL 2.0.14 API - the names, the shapes of
//  the event sub-structs and the enums - but the *values* are arbitrary. Code
//  must not depend on numeric values (backends/imgui_impl_sdl2.cpp switches on
//  the enum names for exactly this reason). A passing check with this header
//  proves the ImGui-side usage is right; it cannot prove that an SDL symbol was
//  spelled correctly beyond what is written here.
// ============================================================================
#include <stddef.h>
#include <stdint.h>

typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint32_t Uint32;
typedef int32_t  Sint32;
typedef uint64_t Uint64;
typedef int64_t  Sint64;

#ifdef __cplusplus
struct SDL_Window  { int unused; };
struct SDL_Cursor  { int unused; };
struct SDL_GLContextHandle { int unused; };
typedef struct SDL_GLContextHandle* SDL_GLContext;
#else
typedef struct SDL_Window SDL_Window;
typedef struct SDL_Cursor SDL_Cursor;
typedef void* SDL_GLContext;
#endif

typedef enum
{
    SDL_FALSE = 0,
    SDL_TRUE = 1
} SDL_bool;

// ---- init flags -------------------------------------------------------------
#define SDL_INIT_VIDEO    0x00000010u
#define SDL_INIT_TIMER    0x00000100u
#define SDL_INIT_EVENTS   0x00004000u

// ---- window -----------------------------------------------------------------
#define SDL_WINDOWPOS_CENTERED        0x2FFF0000u
#define SDL_WINDOW_OPENGL             0x00000002u
#define SDL_WINDOW_SHOWN              0x00000004u
#define SDL_WINDOW_RESIZABLE          0x00000020u
#define SDL_WINDOW_ALLOW_HIGHDPI      0x00002000u

typedef enum
{
    SDL_GL_CONTEXT_PROFILE_MASK = 0x00000003,
    SDL_GL_CONTEXT_PROFILE_ES   = 0x00000004,
    SDL_GL_CONTEXT_PROFILE_CORE = 0x00000001,
    SDL_GL_CONTEXT_MAJOR_VERSION = 0x00000003,
    SDL_GL_CONTEXT_MINOR_VERSION = 0x00000004,
    SDL_GL_DOUBLEBUFFER          = 0x00000005,
    SDL_GL_DEPTH_SIZE            = 0x00000006
} SDL_GLattr;

typedef enum
{
    SDL_WINDOWEVENT_NONE,
    SDL_WINDOWEVENT_SHOWN,
    SDL_WINDOWEVENT_HIDDEN,
    SDL_WINDOWEVENT_EXPOSED,
    SDL_WINDOWEVENT_MOVED,
    SDL_WINDOWEVENT_RESIZED,
    SDL_WINDOWEVENT_SIZE_CHANGED,
    SDL_WINDOWEVENT_MINIMIZED,
    SDL_WINDOWEVENT_MAXIMIZED,
    SDL_WINDOWEVENT_RESTORED,
    SDL_WINDOWEVENT_ENTER,
    SDL_WINDOWEVENT_LEAVE,
    SDL_WINDOWEVENT_FOCUS_GAINED,
    SDL_WINDOWEVENT_FOCUS_LOST,
    SDL_WINDOWEVENT_CLOSE,
    SDL_WINDOWEVENT_TAKE_FOCUS,
    SDL_WINDOWEVENT_HIT_TEST
} SDL_WindowEventID;

// ---- events -----------------------------------------------------------------
typedef enum
{
    SDL_FIRSTEVENT = 0,
    SDL_QUIT = 0x100,
    SDL_APP_TERMINATING,
    SDL_APP_LOWMEMORY,
    SDL_APP_WILLENTERBACKGROUND,
    SDL_APP_DIDENTERBACKGROUND,
    SDL_APP_WILLENTERFOREGROUND,
    SDL_APP_DIDENTERFOREGROUND,
    SDL_WINDOWEVENT = 0x200,
    SDL_SYSWMEVENT,
    SDL_KEYDOWN = 0x300,
    SDL_KEYUP,
    SDL_TEXTEDITING,
    SDL_TEXTINPUT,
    SDL_KEYMAPCHANGED,
    SDL_MOUSEMOTION = 0x400,
    SDL_MOUSEBUTTONDOWN,
    SDL_MOUSEBUTTONUP,
    SDL_MOUSEWHEEL,
    SDL_JOYAXISMOTION = 0x600,
    SDL_DROPFILE = 0x1000,
    SDL_DROPTEXT,
    SDL_DROPBEGIN,
    SDL_DROPCOMPLETE,
    SDL_RENDER_TARGETS_RESET = 0x2000,
    SDL_LOCALECHANGED = 0x3008,
    SDL_LASTEVENT = 0xFFFF
} SDL_EventType;

typedef enum
{
    SDL_SCANCODE_UNKNOWN = 0,
    SDL_SCANCODE_A = 4,
    SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_E, SDL_SCANCODE_F,
    SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_I, SDL_SCANCODE_J, SDL_SCANCODE_K,
    SDL_SCANCODE_L, SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O, SDL_SCANCODE_P,
    SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_S, SDL_SCANCODE_T, SDL_SCANCODE_U,
    SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X, SDL_SCANCODE_Y, SDL_SCANCODE_Z,
    SDL_SCANCODE_1 = 30,
    SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6,
    SDL_SCANCODE_7, SDL_SCANCODE_8, SDL_SCANCODE_9, SDL_SCANCODE_0,
    SDL_SCANCODE_RETURN = 40,
    SDL_SCANCODE_ESCAPE = 41,
    SDL_SCANCODE_BACKSPACE = 42,
    SDL_SCANCODE_TAB = 43,
    SDL_SCANCODE_SPACE = 44,
    SDL_SCANCODE_MINUS = 45,
    SDL_SCANCODE_EQUALS = 46,
    SDL_SCANCODE_LEFTBRACKET = 47,
    SDL_SCANCODE_RIGHTBRACKET = 48,
    SDL_SCANCODE_BACKSLASH = 49,
    SDL_SCANCODE_NONUSHASH = 50,
    SDL_SCANCODE_SEMICOLON = 51,
    SDL_SCANCODE_APOSTROPHE = 52,
    SDL_SCANCODE_GRAVE = 53,
    SDL_SCANCODE_COMMA = 54,
    SDL_SCANCODE_PERIOD = 55,
    SDL_SCANCODE_SLASH = 56,
    SDL_SCANCODE_CAPSLOCK = 57,
    SDL_SCANCODE_F1 = 58,
    SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5, SDL_SCANCODE_F6,
    SDL_SCANCODE_F7, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10, SDL_SCANCODE_F11,
    SDL_SCANCODE_F12,
    SDL_SCANCODE_PRINTSCREEN = 70,
    SDL_SCANCODE_SCROLLLOCK = 71,
    SDL_SCANCODE_PAUSE = 72,
    SDL_SCANCODE_INSERT = 73,
    SDL_SCANCODE_HOME = 74,
    SDL_SCANCODE_PAGEUP = 75,
    SDL_SCANCODE_DELETE = 76,
    SDL_SCANCODE_END = 77,
    SDL_SCANCODE_PAGEDOWN = 78,
    SDL_SCANCODE_RIGHT = 79,
    SDL_SCANCODE_LEFT = 80,
    SDL_SCANCODE_DOWN = 81,
    SDL_SCANCODE_UP = 82,
    SDL_SCANCODE_NUMLOCKCLEAR = 83,
    SDL_SCANCODE_KP_DIVIDE = 84,
    SDL_SCANCODE_KP_MULTIPLY = 85,
    SDL_SCANCODE_KP_MINUS = 86,
    SDL_SCANCODE_KP_PLUS = 87,
    SDL_SCANCODE_KP_ENTER = 88,
    SDL_SCANCODE_KP_1 = 89,
    SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_3, SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_5,
    SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_9,
    SDL_SCANCODE_KP_0 = 98,
    SDL_SCANCODE_KP_PERIOD = 99,
    SDL_SCANCODE_NONUSBACKSLASH = 100,
    SDL_SCANCODE_KP_EQUALS = 103,
    SDL_SCANCODE_F13 = 104,
    SDL_SCANCODE_F14, SDL_SCANCODE_F15, SDL_SCANCODE_F16, SDL_SCANCODE_F17, SDL_SCANCODE_F18,
    SDL_SCANCODE_F19, SDL_SCANCODE_F20, SDL_SCANCODE_F21, SDL_SCANCODE_F22, SDL_SCANCODE_F23,
    SDL_SCANCODE_F24,
    SDL_SCANCODE_MENU = 153,
    SDL_SCANCODE_APPLICATION = SDL_SCANCODE_MENU,
    SDL_SCANCODE_LCTRL = 224,
    SDL_SCANCODE_LSHIFT = 225,
    SDL_SCANCODE_LALT = 226,
    SDL_SCANCODE_LGUI = 227,
    SDL_SCANCODE_RCTRL = 228,
    SDL_SCANCODE_RSHIFT = 229,
    SDL_SCANCODE_RALT = 230,
    SDL_SCANCODE_RGUI = 231,
    SDL_SCANCODE_MAX_USED_BY_THIS_STUB = 512
} SDL_Scancode;

typedef int SDL_Keycode;

typedef enum
{
    KMOD_NONE  = 0x0000,
    KMOD_LSHIFT = 0x0001,
    KMOD_RSHIFT = 0x0002,
    KMOD_LCTRL  = 0x0040,
    KMOD_RCTRL  = 0x0080,
    KMOD_LALT   = 0x0100,
    KMOD_RALT   = 0x0200,
    KMOD_LGUI   = 0x0400,
    KMOD_RGUI   = 0x0800,
    KMOD_NUM    = 0x1000,
    KMOD_CAPS   = 0x2000,
    KMOD_MODE   = 0x4000,
    KMOD_CTRL   = KMOD_LCTRL  | KMOD_RCTRL,
    KMOD_SHIFT  = KMOD_LSHIFT | KMOD_RSHIFT,
    KMOD_ALT    = KMOD_LALT   | KMOD_RALT,
    KMOD_GUI    = KMOD_LGUI   | KMOD_RGUI
} SDL_Keymod;

typedef enum
{
    SDL_BUTTON_LEFT   = 1,
    SDL_BUTTON_MIDDLE = 2,
    SDL_BUTTON_RIGHT  = 3,
    SDL_BUTTON_X1     = 4,
    SDL_BUTTON_X2     = 5
} SDL_MouseButton;

typedef struct
{
    Uint32    type;
    Uint32    timestamp;
    Uint32    windowID;
} SDL_CommonEvent;

typedef struct
{
    Uint32      type;
    Uint32      timestamp;
    Uint32      windowID;
    Uint8       event;
    Uint8       padding1, padding2, padding3;
    Sint32      data1;
    Sint32      data2;
} SDL_WindowEvent;

typedef struct
{
    Uint32      type;
    Uint32      timestamp;
    Uint32      windowID;
    Uint8       state;
    Uint8       repeat;
    Uint8       padding2, padding3;
    struct { SDL_Keycode sym; Uint16 mod; Uint32 unused; SDL_Scancode scancode; } keysym;
} SDL_KeyboardEvent;

typedef struct
{
    Uint32  type;
    Uint32  timestamp;
    Uint32  windowID;
    char    text[32];
} SDL_TextEditingEvent;

typedef struct
{
    Uint32  type;
    Uint32  timestamp;
    Uint32  windowID;
    char    text[32];
} SDL_TextInputEvent;

typedef struct
{
    Uint32   type;
    Uint32   timestamp;
    Uint32   windowID;
    Uint32   which;
    Sint32   x, y;
    Sint32   xrel, yrel;
    Uint32   state;
} SDL_MouseMotionEvent;

typedef struct
{
    Uint32  type;
    Uint32  timestamp;
    Uint32  windowID;
    Uint8   button;
    Uint8   state;
    Uint8   clicks;
    Uint8   padding1;
    Sint32  x, y;
} SDL_MouseButtonEvent;

typedef struct
{
    Uint32  type;
    Uint32  timestamp;
    Uint32  windowID;
    Sint32  x;
    Sint32  y;
    Uint32  direction;
    Sint32  preciseX;
    Sint32  preciseY;
    Sint32  mouseX;
    Sint32  mouseY;
} SDL_MouseWheelEvent;

typedef struct
{
    Uint32    type;
    Uint32    timestamp;
    Uint32    which;
    Uint32    button;
    Uint32    state;
} SDL_JoyButtonEvent;

typedef struct
{
    Uint32    type;
    Uint32    timestamp;
    Uint32    windowID;
    char*     file;
} SDL_DropEvent;

typedef struct
{
    Uint32  type;
    Uint32  timestamp;
    float   value;
} SDL_SensorEvent;

typedef union SDL_Event
{
    Uint32                type;
    SDL_CommonEvent       common;
    SDL_WindowEvent       window;
    SDL_KeyboardEvent     key;
    SDL_TextEditingEvent  edit;
    SDL_TextInputEvent    text;
    SDL_MouseMotionEvent  motion;
    SDL_MouseButtonEvent  button;
    SDL_MouseWheelEvent   wheel;
    SDL_JoyButtonEvent    jbutton;
    SDL_DropEvent         drop;
    SDL_SensorEvent       sensor;
    Uint8                 padding[56];
} SDL_Event;

// ---- cursors ----------------------------------------------------------------
typedef enum
{
    SDL_SYSTEM_CURSOR_ARROW,
    SDL_SYSTEM_CURSOR_IBEAM,
    SDL_SYSTEM_CURSOR_WAIT,
    SDL_SYSTEM_CURSOR_CROSSHAIR,
    SDL_SYSTEM_CURSOR_WAITARROW,
    SDL_SYSTEM_CURSOR_SIZENWSE,
    SDL_SYSTEM_CURSOR_SIZENESW,
    SDL_SYSTEM_CURSOR_SIZEWE,
    SDL_SYSTEM_CURSOR_SIZENS,
    SDL_SYSTEM_CURSOR_SIZEALL,
    SDL_SYSTEM_CURSOR_NO,
    SDL_SYSTEM_CURSOR_HAND,
    SDL_NUM_SYSTEM_CURSORS
} SDL_SystemCursor;

#define SDL_DISABLE  0
#define SDL_ENABLE   1
#define SDL_DEFERRED 2

// ---- functions used by the repo's SDL sources -------------------------------
#ifdef __cplusplus
extern "C" {
#endif

int             SDL_Init(Uint32 flags);
void            SDL_Quit(void);
const char*     SDL_GetError(void);
void            SDL_ClearError(void);
SDL_Window*     SDL_CreateWindow(const char* title, int x, int y, int w, int h, Uint32 flags);
void            SDL_DestroyWindow(SDL_Window* window);
void            SDL_GetWindowSize(SDL_Window* window, int* w, int* h);
void            SDL_GL_GetDrawableSize(SDL_Window* window, int* w, int* h);
SDL_GLContext   SDL_GL_CreateContext(SDL_Window* window);
void            SDL_GL_DeleteContext(SDL_GLContext context);
int             SDL_GL_MakeCurrent(SDL_Window* window, SDL_GLContext context);
int             SDL_GL_SetAttribute(int attr, int value);
int             SDL_GL_SetSwapInterval(int interval);
void            SDL_GL_SwapWindow(SDL_Window* window);
int             SDL_PollEvent(SDL_Event* event);
void            SDL_WaitEvent(SDL_Event* event);
// SDL_HasKeyboard() is deliberately absent: it arrived in SDL 3.2, so declaring
// it here would let a call survive every compile check on this machine and still
// be an undefined reference on a real Linux box. Keep this header aligned with
// the exports of an actual libSDL2-2.0.so.0.
const Uint8*    SDL_GetKeyboardState(int* numkeys);
SDL_Keymod      SDL_GetModState(void);
int             SDL_SetClipboardText(const char* text);
char*           SDL_GetClipboardText(void);
SDL_bool        SDL_HasClipboardText(void);
void*           SDL_malloc(size_t size);
void            SDL_free(void* mem);
char*           SDL_GetBasePath(void);
char*           SDL_GetPrefPath(const char* org, const char* app);
int             SDL_ShowCursor(int toggle);
SDL_Cursor*     SDL_CreateSystemCursor(SDL_SystemCursor id);
void            SDL_SetCursor(SDL_Cursor* cursor);
void            SDL_FreeCursor(SDL_Cursor* cursor);
int             SDL_StartTextInput(void);
int             SDL_StopTextInput(void);
int             SDL_IsTextInputActive(void);
int             SDL_WarpMouseInWindow(SDL_Window* window, int x, int y);
Uint32          SDL_GetTicks(void);
Uint64          SDL_GetTicks64(void);  // SDL >= 2.0.18; unused, kept for header completeness
Uint64          SDL_GetPerformanceCounter(void);
Uint64          SDL_GetPerformanceFrequency(void);
void            SDL_Delay(Uint32 ms);
int             SDL_GetNumTouchDevices(void);

#ifdef __cplusplus
}
#endif

#endif // SDL_H_STUB_FOR_COMPILE_CHECKS
