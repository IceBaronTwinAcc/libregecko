#pragma once

#include <cstddef>
#include <cstdint>

#if defined(_WIN32)
#define GEX_WINAPI __stdcall
#define GEX_WINIMPORT __declspec(dllimport)
#else
#define GEX_WINAPI
#define GEX_WINIMPORT
#endif

#if !defined(_WINDEF_) && !defined(_MINWINDEF_)
typedef std::uint32_t DWORD;
typedef std::uintptr_t DWORD_PTR;
typedef std::uint32_t UINT;
typedef std::int32_t LONG;
typedef char CHAR;
typedef std::int32_t BOOL;
typedef void *HANDLE;
typedef void *HWND;
typedef void *HDC;
typedef void *HKEY;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef void *LPVOID;
typedef std::int32_t HRESULT;
typedef std::uintptr_t WPARAM;
typedef std::intptr_t LPARAM;
typedef std::intptr_t LRESULT;

typedef struct RECT {
    std::int32_t left;
    std::int32_t top;
    std::int32_t right;
    std::int32_t bottom;
} RECT;

typedef struct POINT {
    std::int32_t x;
    std::int32_t y;
} POINT;

typedef struct WINDOWPLACEMENT {
    UINT length;
    UINT flags;
    UINT showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;
#endif

#if !defined(_INC_COMMCTRL) && !defined(_COMMCTRL_) && !defined(__COMMCTRL_H__) && !defined(_COMMCTRL_H_)
typedef struct NMHDR {
    void *hwndFrom;
    std::uintptr_t idFrom;
    std::int32_t code;
} NMHDR;
#endif

struct GexMciGenericParameters {
    DWORD_PTR dwCallback;
};

static_assert(sizeof(RECT) == 16, "Win32 RECT must be 16 bytes");
static_assert(sizeof(POINT) == 8, "Win32 POINT must be 8 bytes");
static_assert(sizeof(DWORD) == 4, "DWORD must be 32-bit");
static_assert(sizeof(UINT) == 4, "UINT must be 32-bit");
static_assert(sizeof(BOOL) == 4, "BOOL must be 32-bit");
static_assert(sizeof(WPARAM) == sizeof(void *), "WPARAM must be pointer-sized");
static_assert(sizeof(LPARAM) == sizeof(void *), "LPARAM must be pointer-sized");
static_assert(sizeof(LRESULT) == sizeof(void *), "LRESULT must be pointer-sized");
static_assert(sizeof(WINDOWPLACEMENT) == 44, "WINDOWPLACEMENT must be 44 bytes");
static_assert(offsetof(WINDOWPLACEMENT, rcNormalPosition) == 28, "WINDOWPLACEMENT RECT offset");
