/* Minimal Win32 declarations for a freestanding i686 build (no SDK). */
#pragma once
#include <stdint.h>
#include <stddef.h>

#define WINAPI __stdcall
#define CALLBACK __stdcall
#define IMP __declspec(dllimport)

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef long LONG;
typedef unsigned int UINT;
typedef void* HANDLE;
typedef void* HMODULE;
typedef void* HINSTANCE;
typedef void* HWND;
typedef void* HICON;
typedef void* HCURSOR;
typedef void* HBRUSH;
typedef void* HMENU;
typedef void* HKEY;
typedef void* HDC;
typedef intptr_t LRESULT;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef uint16_t WCHAR;
typedef int64_t LONGLONG;
typedef uintptr_t SIZE_T;
typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef DWORD (WINAPI *LPTHREAD_START_ROUTINE)(void*);
typedef void* FARPROC;

#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)

typedef struct { DWORD cbSize; UINT style; WNDPROC lpfnWndProc; int cbClsExtra; int cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; const WCHAR* lpszMenuName; const WCHAR* lpszClassName; HICON hIconSm; } WNDCLASSEXW;
typedef struct { LONG x, y; } POINT;
typedef struct { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG;
typedef struct { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct { DWORD nLength; void* lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES;
typedef struct { DWORD cb; WCHAR* lpReserved; WCHAR* lpDesktop; WCHAR* lpTitle; DWORD dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags; WORD wShowWindow, cbReserved2; BYTE* lpReserved2; HANDLE hStdInput, hStdOutput, hStdError; } STARTUPINFOW;
typedef struct { HANDLE hProcess; HANDLE hThread; DWORD dwProcessId; DWORD dwThreadId; } PROCESS_INFORMATION;
typedef struct { void* BaseAddress; void* AllocationBase; DWORD AllocationProtect; SIZE_T RegionSize; DWORD State; DWORD Protect; DWORD Type; } MEMORY_BASIC_INFORMATION;
typedef struct { void* DebugInfo; LONG LockCount; LONG RecursionCount; HANDLE OwningThread; HANDLE LockSemaphore; uintptr_t SpinCount; } CRITICAL_SECTION;

/* XInput */
typedef struct { WORD wButtons; BYTE bLeftTrigger; BYTE bRightTrigger; short sThumbLX, sThumbLY, sThumbRX, sThumbRY; } XINPUT_GAMEPAD;
typedef struct { DWORD dwPacketNumber; XINPUT_GAMEPAD Gamepad; } XINPUT_STATE;
#define XI_DPAD_UP 0x0001
#define XI_DPAD_DOWN 0x0002
#define XI_DPAD_LEFT 0x0004
#define XI_DPAD_RIGHT 0x0008
#define XI_START 0x0010
#define XI_BACK 0x0020
#define XI_LTHUMB 0x0040
#define XI_RTHUMB 0x0080
#define XI_LSHOULDER 0x0100
#define XI_RSHOULDER 0x0200
#define XI_A 0x1000
#define XI_B 0x2000
#define XI_X 0x4000
#define XI_Y 0x8000

#define PAGE_READWRITE 0x04
#define PAGE_EXECUTE_READWRITE 0x40
#define MEM_COMMIT 0x1000
#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_END 2
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFF
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define STARTF_USESTDHANDLES 0x100
#define STARTF_USESHOWWINDOW 0x1
#define CREATE_NO_WINDOW 0x08000000
#define HANDLE_FLAG_INHERIT 1
#define INFINITE 0xFFFFFFFF
#define WAIT_OBJECT_0 0

#define WM_DESTROY 0x0002
#define WM_CLOSE 0x0010
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_CHAR 0x0102
#define WM_SYSKEYDOWN 0x0104
#define WM_SYSKEYUP 0x0105
#define WM_SYSCHAR 0x0106
#define WM_TIMER 0x0113
#define WM_SYSCOMMAND 0x0112
#define WM_ACTIVATE 0x0006
#define WM_SETFOCUS 0x0007
#define SC_KEYMENU 0xF100
#define SC_CLOSE 0xF060
__declspec(dllimport) BOOL WINAPI PostMessageW(HWND, UINT, WPARAM, LPARAM);
__declspec(dllimport) void WINAPI PostQuitMessage(int);
#define PM_REMOVE 1
#define GWL_WNDPROC (-4)
#define SW_SHOW 5
#define SW_SHOWNORMAL 1
#define WS_OVERLAPPEDWINDOW 0x00CF0000
#define WS_VISIBLE 0x10000000
#define WS_POPUP 0x80000000
#define WS_EX_TOPMOST 0x8
#define WS_EX_APPWINDOW 0x40000
#define CW_USEDEFAULT ((int)0x80000000)
#define KEYEVENTF_KEYUP 2
#define VK_MENU 0x12

#ifdef __cplusplus
extern "C" {
#endif
IMP HMODULE WINAPI GetModuleHandleW(const WCHAR*);
IMP DWORD WINAPI GetModuleFileNameW(HMODULE, WCHAR*, DWORD);
IMP FARPROC WINAPI GetProcAddress(HMODULE, const char*);
IMP HMODULE WINAPI LoadLibraryW(const WCHAR*);
IMP BOOL WINAPI VirtualProtect(void*, SIZE_T, DWORD, DWORD*);
IMP SIZE_T WINAPI VirtualQuery(const void*, MEMORY_BASIC_INFORMATION*, SIZE_T);
IMP UINT WINAPI GetSystemDirectoryW(WCHAR*, UINT);
IMP HANDLE WINAPI CreateFileW(const WCHAR*, DWORD, DWORD, void*, DWORD, DWORD, HANDLE);
IMP BOOL WINAPI WriteFile(HANDLE, const void*, DWORD, DWORD*, void*);
IMP BOOL WINAPI ReadFile(HANDLE, void*, DWORD, DWORD*, void*);
IMP BOOL WINAPI CloseHandle(HANDLE);
IMP DWORD WINAPI SetFilePointer(HANDLE, LONG, LONG*, DWORD);
IMP DWORD WINAPI GetFileSize(HANDLE, DWORD*);
IMP BOOL WINAPI CreateDirectoryW(const WCHAR*, void*);
IMP DWORD WINAPI GetFileAttributesW(const WCHAR*);
IMP BOOL WINAPI DeleteFileW(const WCHAR*);
IMP BOOL WINAPI FlushFileBuffers(HANDLE);
IMP void WINAPI GetLocalTime(SYSTEMTIME*);
IMP DWORD WINAPI GetTickCount(void);
IMP void WINAPI Sleep(DWORD);
IMP HANDLE WINAPI CreateThread(void*, SIZE_T, LPTHREAD_START_ROUTINE, void*, DWORD, DWORD*);
IMP DWORD WINAPI GetCurrentThreadId(void);
IMP DWORD WINAPI GetCurrentProcessId(void);
IMP BOOL WINAPI CreatePipe(HANDLE*, HANDLE*, SECURITY_ATTRIBUTES*, DWORD);
IMP BOOL WINAPI SetHandleInformation(HANDLE, DWORD, DWORD);
IMP BOOL WINAPI CreateProcessW(const WCHAR*, WCHAR*, void*, void*, BOOL, DWORD, void*, const WCHAR*, STARTUPINFOW*, PROCESS_INFORMATION*);
IMP DWORD WINAPI WaitForSingleObject(HANDLE, DWORD);
IMP BOOL WINAPI GetExitCodeProcess(HANDLE, DWORD*);
IMP HANDLE WINAPI GetProcessHeap(void);
IMP void* WINAPI HeapAlloc(HANDLE, DWORD, SIZE_T);
IMP void* WINAPI HeapReAlloc(HANDLE, DWORD, void*, SIZE_T);
IMP BOOL WINAPI HeapFree(HANDLE, DWORD, void*);
IMP int WINAPI MultiByteToWideChar(UINT, DWORD, const char*, int, WCHAR*, int);
IMP int WINAPI WideCharToMultiByte(UINT, DWORD, const WCHAR*, int, char*, int, const char*, BOOL*);
IMP DWORD WINAPI GetEnvironmentVariableW(const WCHAR*, WCHAR*, DWORD);
IMP void WINAPI InitializeCriticalSection(CRITICAL_SECTION*);
IMP void WINAPI EnterCriticalSection(CRITICAL_SECTION*);
IMP void WINAPI LeaveCriticalSection(CRITICAL_SECTION*);
IMP BOOL WINAPI FlushInstructionCache(HANDLE, const void*, SIZE_T);
IMP HANDLE WINAPI GetCurrentProcess(void);
IMP BOOL WINAPI DisableThreadLibraryCalls(HMODULE);
IMP void WINAPI OutputDebugStringA(const char*);
IMP BOOL WINAPI PeekNamedPipe(HANDLE, void*, DWORD, DWORD*, DWORD*, DWORD*);
IMP BOOL WINAPI TerminateProcess(HANDLE, UINT);
IMP DWORD WINAPI GetLastError(void);
IMP BOOL WINAPI QueryPerformanceCounter(LONGLONG*);
IMP BOOL WINAPI QueryPerformanceFrequency(LONGLONG*);
IMP BOOL WINAPI CopyFileW(const WCHAR*, const WCHAR*, BOOL);

IMP short WINAPI GetAsyncKeyState(int);
IMP HWND WINAPI GetForegroundWindow(void);
IMP DWORD WINAPI GetWindowThreadProcessId(HWND, DWORD*);
IMP LONG WINAPI SetWindowLongW(HWND, int, LONG);
IMP LONG WINAPI GetWindowLongW(HWND, int);
IMP LRESULT WINAPI CallWindowProcW(WNDPROC, HWND, UINT, WPARAM, LPARAM);
IMP LRESULT WINAPI DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
IMP WORD WINAPI RegisterClassExW(const WNDCLASSEXW*);
IMP HWND WINAPI CreateWindowExW(DWORD, const WCHAR*, const WCHAR*, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, void*);
IMP BOOL WINAPI DestroyWindow(HWND);
IMP BOOL WINAPI ShowWindow(HWND, int);
IMP BOOL WINAPI UpdateWindow(HWND);
IMP BOOL WINAPI SetForegroundWindow(HWND);
IMP BOOL WINAPI BringWindowToTop(HWND);
IMP HWND WINAPI SetFocus(HWND);
IMP HWND WINAPI SetActiveWindow(HWND);
IMP BOOL WINAPI AttachThreadInput(DWORD, DWORD, BOOL);
IMP BOOL WINAPI PeekMessageW(MSG*, HWND, UINT, UINT, UINT);
IMP BOOL WINAPI TranslateMessage(const MSG*);
IMP LRESULT WINAPI DispatchMessageW(const MSG*);
IMP void WINAPI keybd_event(BYTE, BYTE, DWORD, uintptr_t);
IMP int WINAPI GetClassNameW(HWND, WCHAR*, int);
IMP BOOL WINAPI IsWindow(HWND);
IMP BOOL WINAPI IsWindowVisible(HWND);
IMP HWND WINAPI GetParent(HWND);
IMP DWORD WINAPI MsgWaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD, DWORD);
IMP void* WINAPI AddVectoredExceptionHandler(DWORD, void*);
IMP BOOL WINAPI MoveFileExW(const WCHAR*, const WCHAR*, DWORD);
IMP long WINAPI CoInitializeEx(void*, DWORD);
IMP long WINAPI CoCreateInstance(const void*, void*, DWORD, const void*, void**);
IMP void* WINAPI ShellExecuteW(HWND, const WCHAR*, const WCHAR*, const WCHAR*, const WCHAR*, int);
#ifdef __cplusplus
}
#endif
