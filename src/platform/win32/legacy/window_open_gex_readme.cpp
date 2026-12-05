typedef void *HANDLE;
typedef struct STARTUPINFOA {
    unsigned long cb;
    char *lpReserved;
    char *lpDesktop;
    char *lpTitle;
    unsigned long dwX, dwY, dwXSize, dwYSize, dwXCountChars, dwYCountChars, dwFillAttribute, dwFlags;
    unsigned short wShowWindow, cbReserved2;
    unsigned char *lpReserved2;
    HANDLE hStdInput, hStdOutput, hStdError;
} STARTUPINFOA;
typedef struct PROCESS_INFORMATION {
    HANDLE hProcess;
    HANDLE hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;
extern "C" {
void *memset(void *dst, int value, unsigned int count);
GEX_WINIMPORT int GEX_WINAPI CreateProcessA(const char *application, char *commandLine, void *processAttributes,
    void *threadAttributes, int inheritHandles, unsigned long flags, void *environment, const char *directory,
    STARTUPINFOA *startup, PROCESS_INFORMATION *process);
GEX_WINIMPORT int GEX_WINAPI CloseHandle(HANDLE handle);
GEX_WINIMPORT int GEX_WINAPI MessageBoxA(void *window, const char *text, const char *caption, unsigned int type);
extern char STR_0045172C[];
extern char D_00487520[];
extern char D_00487C60[];
void window_open_gex_readme(void)
{
    PROCESS_INFORMATION process;
    STARTUPINFOA startup;
    memset(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (CreateProcessA(0, STR_0045172C, 0, 0, 0, 0, 0, 0, &startup, &process)) {
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    } else
        MessageBoxA(0, D_00487520, D_00487C60, 0x30);
}
}

