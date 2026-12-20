// dear imgui: Platform Backend for SDL2 - implementation for this repository.
// See imgui_impl_sdl2.h for which features are covered.
//
// Why this file exists: the Linux build (PLF_TARGET=SDL, see CMakeLists.txt)
// needs an ImGui platform backend for SDL2. Upstream ships one, but it is not
// vendored here and nothing can be downloaded at build time, so the plf facade
// drives this implementation instead. It targets this repository's Dear ImGui
// 1.93 core (the io.AddKeyEvent() input model) and the SDL 2.0.14+ API.
//
// Thread/timing model: passive. This backend never pumps events itself;
// src/platform/backend_sdl2_gl3.cpp calls SDL_PollEvent() and forwards every
// SDL_Event here, so the game loop keeps ownership of the window.

#include "imgui.h"
#ifndef IMGUI_DISABLE
#include "imgui_impl_sdl2.h"
#include "imgui_internal.h"

#include <SDL.h>

#include <cstring>          // strlen, strncpy

// ---------------------------------------------------------------------
// Backend state
// ---------------------------------------------------------------------
struct ImGui_ImplSDL2_Data
{
    SDL_Window*   Window = nullptr;
    int           WindowWidth = 0;
    int           WindowHeight = 0;
    float         MouseScale = 1.0f;   // drawable pixels per SDL event coordinate
    bool          MouseLastValid = false;
    SDL_Cursor*   SdlCursors[ImGuiMouseCursor_COUNT] = {};
    int           MouseCursorLast = -1;

    ImGui_ImplSDL2_Data() = default;
};

static ImGui_ImplSDL2_Data* ImGui_ImplSDL2_GetBackendData()
{
    return ImGui::GetCurrentContext() ? (ImGui_ImplSDL2_Data*)ImGui::GetIO().BackendPlatformUserData : nullptr;
}

// ---------------------------------------------------------------------
// Scancode -> ImGuiKey
//
// A switch over the enum constants rather than a table indexed by their numeric
// value: the mapping then stays correct whatever order SDL picks for
// SDL_Scancode.
// ---------------------------------------------------------------------
static ImGuiKey ImGui_ImplSDL2_ScancodeToImGuiKey(SDL_Scancode sc)
{
    switch (sc)
    {
    case SDL_SCANCODE_TAB:                return ImGuiKey_Tab;
    case SDL_SCANCODE_LEFT:               return ImGuiKey_LeftArrow;
    case SDL_SCANCODE_RIGHT:              return ImGuiKey_RightArrow;
    case SDL_SCANCODE_UP:                 return ImGuiKey_UpArrow;
    case SDL_SCANCODE_DOWN:               return ImGuiKey_DownArrow;
    case SDL_SCANCODE_PAGEUP:             return ImGuiKey_PageUp;
    case SDL_SCANCODE_PAGEDOWN:           return ImGuiKey_PageDown;
    case SDL_SCANCODE_HOME:               return ImGuiKey_Home;
    case SDL_SCANCODE_END:                return ImGuiKey_End;
    case SDL_SCANCODE_INSERT:             return ImGuiKey_Insert;
    case SDL_SCANCODE_DELETE:             return ImGuiKey_Delete;
    case SDL_SCANCODE_BACKSPACE:          return ImGuiKey_Backspace;
    case SDL_SCANCODE_SPACE:              return ImGuiKey_Space;
    case SDL_SCANCODE_RETURN:             return ImGuiKey_Enter;
    case SDL_SCANCODE_ESCAPE:             return ImGuiKey_Escape;
    case SDL_SCANCODE_APOSTROPHE:         return ImGuiKey_Apostrophe;
    case SDL_SCANCODE_COMMA:              return ImGuiKey_Comma;
    case SDL_SCANCODE_MINUS:              return ImGuiKey_Minus;
    case SDL_SCANCODE_PERIOD:             return ImGuiKey_Period;
    case SDL_SCANCODE_SLASH:              return ImGuiKey_Slash;
    case SDL_SCANCODE_SEMICOLON:          return ImGuiKey_Semicolon;
    case SDL_SCANCODE_EQUALS:             return ImGuiKey_Equal;
    case SDL_SCANCODE_LEFTBRACKET:        return ImGuiKey_LeftBracket;
    case SDL_SCANCODE_BACKSLASH:          return ImGuiKey_Backslash;
    case SDL_SCANCODE_RIGHTBRACKET:       return ImGuiKey_RightBracket;
    case SDL_SCANCODE_GRAVE:              return ImGuiKey_GraveAccent;
    case SDL_SCANCODE_CAPSLOCK:           return ImGuiKey_CapsLock;
    case SDL_SCANCODE_SCROLLLOCK:         return ImGuiKey_ScrollLock;
    case SDL_SCANCODE_NUMLOCKCLEAR:       return ImGuiKey_NumLock;
    case SDL_SCANCODE_PRINTSCREEN:        return ImGuiKey_PrintScreen;
    case SDL_SCANCODE_PAUSE:              return ImGuiKey_Pause;
    case SDL_SCANCODE_LCTRL:              return ImGuiKey_LeftCtrl;
    case SDL_SCANCODE_LSHIFT:             return ImGuiKey_LeftShift;
    case SDL_SCANCODE_LALT:               return ImGuiKey_LeftAlt;
    case SDL_SCANCODE_LGUI:               return ImGuiKey_LeftSuper;
    case SDL_SCANCODE_RCTRL:              return ImGuiKey_RightCtrl;
    case SDL_SCANCODE_RSHIFT:             return ImGuiKey_RightShift;
    case SDL_SCANCODE_RALT:               return ImGuiKey_RightAlt;
    case SDL_SCANCODE_RGUI:               return ImGuiKey_RightSuper;
    case SDL_SCANCODE_APPLICATION:        return ImGuiKey_Menu;
    case SDL_SCANCODE_0:                  return ImGuiKey_0;
    case SDL_SCANCODE_1:                  return ImGuiKey_1;
    case SDL_SCANCODE_2:                  return ImGuiKey_2;
    case SDL_SCANCODE_3:                  return ImGuiKey_3;
    case SDL_SCANCODE_4:                  return ImGuiKey_4;
    case SDL_SCANCODE_5:                  return ImGuiKey_5;
    case SDL_SCANCODE_6:                  return ImGuiKey_6;
    case SDL_SCANCODE_7:                  return ImGuiKey_7;
    case SDL_SCANCODE_8:                  return ImGuiKey_8;
    case SDL_SCANCODE_9:                  return ImGuiKey_9;
    case SDL_SCANCODE_A:                  return ImGuiKey_A;
    case SDL_SCANCODE_B:                  return ImGuiKey_B;
    case SDL_SCANCODE_C:                  return ImGuiKey_C;
    case SDL_SCANCODE_D:                  return ImGuiKey_D;
    case SDL_SCANCODE_E:                  return ImGuiKey_E;
    case SDL_SCANCODE_F:                  return ImGuiKey_F;
    case SDL_SCANCODE_G:                  return ImGuiKey_G;
    case SDL_SCANCODE_H:                  return ImGuiKey_H;
    case SDL_SCANCODE_I:                  return ImGuiKey_I;
    case SDL_SCANCODE_J:                  return ImGuiKey_J;
    case SDL_SCANCODE_K:                  return ImGuiKey_K;
    case SDL_SCANCODE_L:                  return ImGuiKey_L;
    case SDL_SCANCODE_M:                  return ImGuiKey_M;
    case SDL_SCANCODE_N:                  return ImGuiKey_N;
    case SDL_SCANCODE_O:                  return ImGuiKey_O;
    case SDL_SCANCODE_P:                  return ImGuiKey_P;
    case SDL_SCANCODE_Q:                  return ImGuiKey_Q;
    case SDL_SCANCODE_R:                  return ImGuiKey_R;
    case SDL_SCANCODE_S:                  return ImGuiKey_S;
    case SDL_SCANCODE_T:                  return ImGuiKey_T;
    case SDL_SCANCODE_U:                  return ImGuiKey_U;
    case SDL_SCANCODE_V:                  return ImGuiKey_V;
    case SDL_SCANCODE_W:                  return ImGuiKey_W;
    case SDL_SCANCODE_X:                  return ImGuiKey_X;
    case SDL_SCANCODE_Y:                  return ImGuiKey_Y;
    case SDL_SCANCODE_Z:                  return ImGuiKey_Z;
    case SDL_SCANCODE_F1:                 return ImGuiKey_F1;
    case SDL_SCANCODE_F2:                 return ImGuiKey_F2;
    case SDL_SCANCODE_F3:                 return ImGuiKey_F3;
    case SDL_SCANCODE_F4:                 return ImGuiKey_F4;
    case SDL_SCANCODE_F5:                 return ImGuiKey_F5;
    case SDL_SCANCODE_F6:                 return ImGuiKey_F6;
    case SDL_SCANCODE_F7:                 return ImGuiKey_F7;
    case SDL_SCANCODE_F8:                 return ImGuiKey_F8;
    case SDL_SCANCODE_F9:                 return ImGuiKey_F9;
    case SDL_SCANCODE_F10:                return ImGuiKey_F10;
    case SDL_SCANCODE_F11:                return ImGuiKey_F11;
    case SDL_SCANCODE_F12:                return ImGuiKey_F12;
    case SDL_SCANCODE_KP_ENTER:           return ImGuiKey_KeypadEnter;
    case SDL_SCANCODE_KP_0:               return ImGuiKey_Keypad0;
    case SDL_SCANCODE_KP_1:               return ImGuiKey_Keypad1;
    case SDL_SCANCODE_KP_2:               return ImGuiKey_Keypad2;
    case SDL_SCANCODE_KP_3:               return ImGuiKey_Keypad3;
    case SDL_SCANCODE_KP_4:               return ImGuiKey_Keypad4;
    case SDL_SCANCODE_KP_5:               return ImGuiKey_Keypad5;
    case SDL_SCANCODE_KP_6:               return ImGuiKey_Keypad6;
    case SDL_SCANCODE_KP_7:               return ImGuiKey_Keypad7;
    case SDL_SCANCODE_KP_8:               return ImGuiKey_Keypad8;
    case SDL_SCANCODE_KP_9:               return ImGuiKey_Keypad9;
    case SDL_SCANCODE_KP_PERIOD:          return ImGuiKey_KeypadDecimal;
    case SDL_SCANCODE_KP_DIVIDE:          return ImGuiKey_KeypadDivide;
    case SDL_SCANCODE_KP_MULTIPLY:        return ImGuiKey_KeypadMultiply;
    case SDL_SCANCODE_KP_MINUS:           return ImGuiKey_KeypadSubtract;
    case SDL_SCANCODE_KP_PLUS:            return ImGuiKey_KeypadAdd;
    case SDL_SCANCODE_KP_EQUALS:          return ImGuiKey_KeypadEqual;
    default:                              return ImGuiKey_None;
    }
}

// SDL_KEY* events carry the modifier state in keysym.mod *and* arrive as their
// own key events; reporting both keeps ImGui's modifiers correct when a
// modifier is let go while the window is unfocused.
static void ImGui_ImplSDL2_UpdateKeyModifiers(SDL_Keymod sdl_key_mods)
{
    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl,  (sdl_key_mods & KMOD_CTRL)  != 0);
    io.AddKeyEvent(ImGuiMod_Shift, (sdl_key_mods & KMOD_SHIFT) != 0);
    io.AddKeyEvent(ImGuiMod_Alt,   (sdl_key_mods & KMOD_ALT)   != 0);
    io.AddKeyEvent(ImGuiMod_Super, (sdl_key_mods & KMOD_GUI)   != 0);
}

// ---------------------------------------------------------------------
// Clipboard
// ---------------------------------------------------------------------
static void ImGui_ImplSDL2_SetClipboardTextFn(void*, const char* text)
{
    SDL_SetClipboardText(text);
}

// ImGui keeps the returned pointer until the next call, so the text is copied
// out of SDL's buffer into a static one rather than SDL_free()d right away.
static const char* ImGui_ImplSDL2_GetClipboardTextFn(void*)
{
    static char cached[8192];
    char* sdl_text = SDL_GetClipboardText();
    if (!sdl_text)
        return "";
    strncpy(cached, sdl_text, sizeof(cached) - 1);
    cached[sizeof(cached) - 1] = '\0';
    SDL_free(sdl_text);
    return cached;
}

// ---------------------------------------------------------------------
// Mouse cursor shapes
// ---------------------------------------------------------------------
static SDL_SystemCursor ImGui_ImplSDL2_ToSystemCursor(ImGuiMouseCursor imgui_cursor)
{
    switch (imgui_cursor)
    {
    case ImGuiMouseCursor_TextInput:  return SDL_SYSTEM_CURSOR_IBEAM;
    case ImGuiMouseCursor_ResizeAll:  return SDL_SYSTEM_CURSOR_SIZEALL;
    case ImGuiMouseCursor_ResizeNS:   return SDL_SYSTEM_CURSOR_SIZENS;
    case ImGuiMouseCursor_ResizeEW:   return SDL_SYSTEM_CURSOR_SIZEWE;
    case ImGuiMouseCursor_ResizeNESW: return SDL_SYSTEM_CURSOR_SIZENESW;
    case ImGuiMouseCursor_ResizeNWSE: return SDL_SYSTEM_CURSOR_SIZENWSE;
    case ImGuiMouseCursor_Hand:       return SDL_SYSTEM_CURSOR_HAND;
    case ImGuiMouseCursor_NotAllowed: return SDL_SYSTEM_CURSOR_NO;
    default:                          return SDL_SYSTEM_CURSOR_ARROW;
    }
}

static void ImGui_ImplSDL2_UpdateMouseCursor()
{
    ImGui_ImplSDL2_Data* bd = ImGui_ImplSDL2_GetBackendData();
    ImGuiIO& io = ImGui::GetIO();
    if (io.ConfigFlags & ImGuiConfigFlags_NoMouseCursorChange)
        return;

    const ImGuiMouseCursor imgui_cursor = ImGui::GetMouseCursor();
    if (imgui_cursor == ImGuiMouseCursor_None || io.MouseDrawCursor)
    {
        // Either ImGui draws the cursor itself, or the game asked for none.
        SDL_ShowCursor(SDL_DISABLE);
        bd->MouseCursorLast = -1;
        return;
    }

    SDL_ShowCursor(SDL_ENABLE);
    if (bd->MouseCursorLast == (int)imgui_cursor)
        return;
    if (bd->SdlCursors[imgui_cursor] == nullptr)
        bd->SdlCursors[imgui_cursor] = SDL_CreateSystemCursor(ImGui_ImplSDL2_ToSystemCursor(imgui_cursor));
    if (bd->SdlCursors[imgui_cursor])
        SDL_SetCursor(bd->SdlCursors[imgui_cursor]);
    bd->MouseCursorLast = (int)imgui_cursor;
}

// ---------------------------------------------------------------------
// Internals behind the public entry points
// ---------------------------------------------------------------------
static bool ImGui_ImplSDL2_Init(void* window)
{
    ImGuiIO& io = ImGui::GetIO();
    IM_ASSERT(io.BackendPlatformUserData == nullptr && "Already initialized a platform backend!");

    ImGui_ImplSDL2_Data* bd = IM_NEW(ImGui_ImplSDL2_Data)();
    io.BackendPlatformUserData = (void*)bd;
    io.BackendPlatformName = "imgui_impl_sdl2";
    io.BackendFlags |= ImGuiBackendFlags_HasMouseCursors;
    io.BackendFlags |= ImGuiBackendFlags_HasSetMousePos;

    bd->Window = (SDL_Window*)window;
    if (bd->Window == nullptr)
        return false;

    int drawable_w = 0, drawable_h = 0;
    int window_w = 0, window_h = 0;
    SDL_GL_GetDrawableSize(bd->Window, &drawable_w, &drawable_h);
    SDL_GetWindowSize(bd->Window, &window_w, &window_h);
    if (window_w > 0 && drawable_w > 0)
        bd->MouseScale = (float)drawable_w / (float)window_w;
    bd->WindowWidth = drawable_w;
    bd->WindowHeight = drawable_h;

    io.DisplaySize = ImVec2((float)drawable_w, (float)drawable_h);
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

    io.SetClipboardTextFn = ImGui_ImplSDL2_SetClipboardTextFn;
    io.GetClipboardTextFn = ImGui_ImplSDL2_GetClipboardTextFn;
    io.ClipboardUserData = nullptr;

    // SDL_TEXTINPUT events only arrive while text input is enabled, and the
    // game has editable InputText fields.
    SDL_StartTextInput();
    return true;
}

static void ImGui_ImplSDL2_ShutdownImpl()
{
    ImGui_ImplSDL2_Data* bd = ImGui_ImplSDL2_GetBackendData();
    if (bd == nullptr)
        return;
    ImGuiIO& io = ImGui::GetIO();

    for (int i = 0; i < ImGuiMouseCursor_COUNT; i++)
        if (bd->SdlCursors[i])
        {
            SDL_FreeCursor(bd->SdlCursors[i]);
            bd->SdlCursors[i] = nullptr;
        }

    io.SetClipboardTextFn = nullptr;
    io.GetClipboardTextFn = nullptr;
    io.ClipboardUserData = nullptr;
    io.BackendPlatformUserData = nullptr;
    io.BackendPlatformName = nullptr;
    io.BackendFlags &= ~(ImGuiBackendFlags_HasMouseCursors | ImGuiBackendFlags_HasSetMousePos
                         | ImGuiBackendFlags_HasGamepad);
    IM_DELETE(bd);
}

static void ImGui_ImplSDL2_UpdateDisplaySize()
{
    ImGui_ImplSDL2_Data* bd = ImGui_ImplSDL2_GetBackendData();
    ImGuiIO& io = ImGui::GetIO();

    // Queried every frame: the window is resizable and a HiDPI or scale change
    // can alter the drawable size without an event this backend would see.
    int drawable_w = 0, drawable_h = 0;
    int window_w = 0, window_h = 0;
    SDL_GL_GetDrawableSize(bd->Window, &drawable_w, &drawable_h);
    SDL_GetWindowSize(bd->Window, &window_w, &window_h);
    if (window_w > 0 && drawable_w > 0)
        bd->MouseScale = (float)drawable_w / (float)window_w;
    if (drawable_w <= 0 || drawable_h <= 0)
        return;                     // minimized: keep the last usable size
    bd->WindowWidth = drawable_w;
    bd->WindowHeight = drawable_h;
    io.DisplaySize = ImVec2((float)drawable_w, (float)drawable_h);
    io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);
}

bool ImGui_ImplSDL2_ProcessEvent(const SDL_Event* event)
{
    ImGuiIO& io = ImGui::GetIO();
    ImGui_ImplSDL2_Data* bd = ImGui_ImplSDL2_GetBackendData();
    if (bd == nullptr)
        return false;

    switch (event->type)
    {
    case SDL_MOUSEWHEEL:
        // SDL reports horizontal in .x and vertical in .y, the same order
        // io.AddMouseWheelEvent() takes.
        io.AddMouseWheelEvent((float)event->wheel.x, (float)event->wheel.y);
        break;

    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:
    {
        int imgui_button;
        switch (event->button.button)
        {
        case SDL_BUTTON_LEFT:   imgui_button = ImGuiMouseButton_Left;   break;
        case SDL_BUTTON_RIGHT:  imgui_button = ImGuiMouseButton_Right;  break;
        case SDL_BUTTON_MIDDLE: imgui_button = ImGuiMouseButton_Middle; break;
        case SDL_BUTTON_X1:     imgui_button = 3; break;
        case SDL_BUTTON_X2:     imgui_button = 4; break;
        default: return false;
        }
        io.AddMouseButtonEvent(imgui_button, event->type == SDL_MOUSEBUTTONDOWN);
        io.AddMousePosEvent((float)event->button.x * bd->MouseScale,
                            (float)event->button.y * bd->MouseScale);
        bd->MouseLastValid = true;
        break;
    }

    case SDL_MOUSEMOTION:
        io.AddMousePosEvent((float)event->motion.x * bd->MouseScale,
                            (float)event->motion.y * bd->MouseScale);
        bd->MouseLastValid = true;
        break;

    case SDL_KEYDOWN:
    case SDL_KEYUP:
    {
        ImGui_ImplSDL2_UpdateKeyModifiers((SDL_Keymod)event->key.keysym.mod);
        ImGuiKey key = ImGui_ImplSDL2_ScancodeToImGuiKey(event->key.keysym.scancode);
        if (key == ImGuiKey_None)
            return false;
        io.AddKeyEvent(key, event->type == SDL_KEYDOWN);
        io.SetKeyEventNativeData(key, (int)event->key.keysym.sym,
                                 (int)event->key.keysym.scancode,
                                 (int)event->key.keysym.scancode);
        break;
    }

    case SDL_TEXTINPUT:
    {
        // event->text.text is UTF-8; ImGui wants one code point at a time.
        const char* text = event->text.text;
        const char* text_end = text + strlen(text);
        while (text < text_end)
        {
            unsigned int c = 0;
            const int consumed = ImTextCharFromUtf8(&c, text, text_end);
            if (consumed <= 0)
                break;
            if (c != 0)
                io.AddInputCharacter(c);
            text += consumed;
        }
        break;
    }

    case SDL_WINDOWEVENT:
        switch (event->window.event)
        {
        case SDL_WINDOWEVENT_FOCUS_GAINED:
            io.AddFocusEvent(true);
            SDL_StartTextInput();
            break;
        case SDL_WINDOWEVENT_FOCUS_LOST:
            io.AddFocusEvent(false);
            SDL_StopTextInput();
            bd->MouseLastValid = false;
            break;
        case SDL_WINDOWEVENT_RESIZED:
        case SDL_WINDOWEVENT_SIZE_CHANGED:
            // UpdateDisplaySize() re-reads it next frame; dropping the cached
            // position keeps a stale coordinate from hovering the wrong widget.
            bd->MouseLastValid = false;
            break;
        default:
            break;
        }
        break;

    case SDL_APP_WILLENTERBACKGROUND:
    case SDL_APP_DIDENTERBACKGROUND:
        io.AddFocusEvent(false);
        break;
    case SDL_APP_DIDENTERFOREGROUND:
        io.AddFocusEvent(true);
        break;

    default:
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------
// Public entry points
// ---------------------------------------------------------------------
bool ImGui_ImplSDL2_InitForOpenGL(void* window, void* /*sdl_gl_context*/)
{
    return ImGui_ImplSDL2_Init(window);
}

bool ImGui_ImplSDL2_InitForVulkan(void* window)
{
    return ImGui_ImplSDL2_Init(window);
}

bool ImGui_ImplSDL2_InitForOther(void* window)
{
    return ImGui_ImplSDL2_Init(window);
}

void ImGui_ImplSDL2_Shutdown()
{
    ImGui_ImplSDL2_ShutdownImpl();
}

void ImGui_ImplSDL2_NewFrame()
{
    ImGui_ImplSDL2_Data* bd = ImGui_ImplSDL2_GetBackendData();
    IM_ASSERT(bd != nullptr && "Missing platform backend: call ImGui_ImplSDL2_InitForOpenGL() first.");

    ImGui_ImplSDL2_UpdateDisplaySize();
    ImGui_ImplSDL2_UpdateMouseCursor();

    ImGuiIO& io = ImGui::GetIO();
    if (io.WantSetMousePos)
    {
        // Rarely requested (ImGui uses it to warp the cursor onto a widget),
        // but SDL can do it, so HasSetMousePos is honest.
        SDL_WarpMouseInWindow(bd->Window,
                              (int)(io.MousePos.x / bd->MouseScale),
                              (int)(io.MousePos.y / bd->MouseScale));
        bd->MouseLastValid = true;
    }
}

#endif // #ifndef IMGUI_DISABLE
