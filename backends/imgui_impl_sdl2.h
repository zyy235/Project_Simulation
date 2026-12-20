// dear imgui: Platform Backend for SDL2 (window creation, input, clipboard)
// Written for this repository: upstream Dear ImGui ships an imgui_impl_sdl2.cpp,
// but it is not vendored here and there is no network access at build time, so
// the Linux target (src/platform/backend_sdl2_gl3.cpp) uses this implementation
// instead. It covers exactly the features that backend relies on:
//
//  [X] Platform: Clipboard support (SDL_SetClipboardText/SDL_GetClipboardText)
//  [X] Platform: Keyboard support through io.AddKeyEvent() (ImGui 1.87+ API)
//  [X] Platform: Mouse support (position, buttons, wheel, focus)
//  [X] Platform: Mouse cursor shape and visibility (HasMouseCursors)
//  [X] Platform: io.WantSetMousePos is honored (HasSetMousePos)
//  [ ] Platform: Gamepad - deliberately not implemented (the game has no
//      controller input); ImGuiBackendFlags_HasGamepad is never set.
//  [ ] Platform: Multi-viewport/docking - not implemented, so no
//      ImGuiPlatformIO monitor/viewport callbacks are provided.
//
// The event functions here take void*/opaque types so this header does not pull
// <SDL.h> into the game code; only the .cpp includes SDL.
#pragma once
#include "imgui.h"      // IMGUI_IMPL_API
#ifndef IMGUI_DISABLE

struct SDL_Window;
typedef union SDL_Event SDL_Event;

IMGUI_IMPL_API bool     ImGui_ImplSDL2_InitForOpenGL(void* window, void* sdl_gl_context);
IMGUI_IMPL_API bool     ImGui_ImplSDL2_InitForVulkan(void* window);
IMGUI_IMPL_API bool     ImGui_ImplSDL2_InitForOther(void* window);
IMGUI_IMPL_API void     ImGui_ImplSDL2_Shutdown();
IMGUI_IMPL_API void     ImGui_ImplSDL2_NewFrame();
IMGUI_IMPL_API bool     ImGui_ImplSDL2_ProcessEvent(const SDL_Event* event);

#endif // #ifndef IMGUI_DISABLE
