#include "NativeWindows.h"

#ifdef _WIN32

#ifndef NOMINMAX
 #define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mbox::nativewindows
{

bool canKeepAbove() { return true; }

void keepAbove (void* window, void* inside)
{
    const auto handle = static_cast<HWND> (window);
    const auto owner = GetAncestor (static_cast<HWND> (inside), GA_ROOT);
    // For a top-level window, GWLP_HWNDPARENT is its owner, not a parent.
    if (handle != nullptr && owner != nullptr && owner != handle && GetWindow (handle, GW_OWNER) != owner)
        SetWindowLongPtrW (handle, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR> (owner));
}

bool isShown (void* window) { return window == nullptr || IsWindowVisible (static_cast<HWND> (window)) != FALSE; }

} // namespace mbox::nativewindows

#else

namespace mbox::nativewindows
{

bool canKeepAbove() { return false; }
void keepAbove (void*, void*) {}
bool isShown (void*) { return true; }

} // namespace mbox::nativewindows

#endif
