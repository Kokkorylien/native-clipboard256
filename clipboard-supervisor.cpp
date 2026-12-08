#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <strsafe.h>
#include "clipboard-paths.h"

static constexpr wchar_t kRoot[] = CLIPBOARD_ROOT;
static constexpr wchar_t kEngine[] = CLIPBOARD_ROOT L"\\windhawk.exe";
static constexpr wchar_t kStop[] = L"Local\\NativeClipboard256.Supervisor.Stop";

static bool IsResidentEngine(HANDLE process) {
    // All managed resident instances use -tray-only. The same executable also
    // implements short-lived -exit/-restart commands; never wait on those.
    using QueryProcess = LONG (NTAPI*)(HANDLE, ULONG, void*, ULONG, ULONG*);
    auto query = reinterpret_cast<QueryProcess>(GetProcAddress(
        GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationProcess"));
    if (!query) return false;
    alignas(void*) BYTE data[16384]{};
    struct CommandLine { USHORT length, maximumLength; PWSTR buffer; };
    ULONG returned;
    // ProcessCommandLineInformation is available on this Windows 11 system.
    if (query(process, 60, data, sizeof(data), &returned) < 0) return false;
    auto command = reinterpret_cast<CommandLine*>(data);
    return command->buffer && wcsstr(command->buffer, L" -tray-only");
}

static void Log(wchar_t const* action, DWORD pid, DWORD code) {
    SYSTEMTIME time;
    GetLocalTime(&time);
    wchar_t line[320];
    StringCchPrintfW(line, ARRAYSIZE(line),
        L"%04u-%02u-%02uT%02u:%02u:%02u action=%ls pid=%lu code=0x%08lX\r\n",
        time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute,
        time.wSecond, action, pid, code);
    char bytes[640];
    int length = WideCharToMultiByte(CP_UTF8, 0, line, -1, bytes, sizeof(bytes), nullptr, nullptr);
    HANDLE file = CreateFileW(
        CLIPBOARD_ROOT L"\\AppData\\Supervisor.log",
        FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE) {
        DWORD written;
        if (length > 1) WriteFile(file, bytes, length - 1, &written, nullptr);
        CloseHandle(file);
    }
}

// Search only on startup or after an observed exit. Normal operation waits on
// kernel handles; it does not poll the process list or read clipboard contents.
static HANDLE FindEngine(DWORD* pid) {
    DWORD ourSession;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &ourSession)) return nullptr;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return nullptr;
    PROCESSENTRY32W entry{sizeof(entry)};
    HANDLE result = nullptr;
    for (BOOL more = Process32FirstW(snapshot, &entry); more;
         more = Process32NextW(snapshot, &entry)) {
        if (CompareStringOrdinal(entry.szExeFile, -1, L"windhawk.exe", -1, TRUE) != CSTR_EQUAL)
            continue;
        DWORD session;
        if (!ProcessIdToSessionId(entry.th32ProcessID, &session) || session != ourSession)
            continue;
        HANDLE process = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION,
                                     FALSE, entry.th32ProcessID);
        if (!process) continue;
        wchar_t path[32768];
        DWORD length = ARRAYSIZE(path);
        if (QueryFullProcessImageNameW(process, 0, path, &length) &&
            CompareStringOrdinal(path, -1, kEngine, -1, TRUE) == CSTR_EQUAL &&
            IsResidentEngine(process) &&
            WaitForSingleObject(process, 0) == WAIT_TIMEOUT) {
            *pid = entry.th32ProcessID;
            result = process;
            break;
        }
        CloseHandle(process);
    }
    CloseHandle(snapshot);
    return result;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int) {
    if (arguments && CompareStringOrdinal(arguments, -1, L"--stop", -1, TRUE) == CSTR_EQUAL) {
        HANDLE stop = OpenEventW(EVENT_MODIFY_STATE, FALSE, kStop);
        if (stop) { SetEvent(stop); CloseHandle(stop); }
        return 0;
    }
    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\NativeClipboard256.Supervisor");
    if (!mutex) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(mutex); return 0; }
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, kStop);
    if (!stop) { CloseHandle(mutex); return 2; }
    Log(L"supervisor-start", GetCurrentProcessId(), 0);
    int result = 0;
    unsigned shortRuns = 0;
    while (WaitForSingleObject(stop, 0) == WAIT_TIMEOUT) {
        DWORD pid = 0;
        HANDLE process = FindEngine(&pid);
        if (process) {
            Log(L"engine-attached", pid, 0);
        } else {
            wchar_t command[] = L"\"" CLIPBOARD_ROOT L"\\windhawk.exe\" -tray-only";
            STARTUPINFOW startup{sizeof(startup)};
            startup.dwFlags = STARTF_USESHOWWINDOW;
            startup.wShowWindow = SW_HIDE;
            PROCESS_INFORMATION info{};
            if (!CreateProcessW(kEngine, command, nullptr, nullptr, FALSE,
                                CREATE_NO_WINDOW, nullptr, kRoot, &startup, &info)) {
                Log(L"engine-start-failed", 0, GetLastError());
                if (WaitForSingleObject(stop, 10000) != WAIT_TIMEOUT) break;
                continue;
            }
            CloseHandle(info.hThread);
            process = info.hProcess;
            pid = info.dwProcessId;
            Log(L"engine-started", pid, 0);
        }
        ULONGLONG started = GetTickCount64();
        HANDLE waits[] = {stop, process};
        DWORD wait = WaitForMultipleObjects(ARRAYSIZE(waits), waits, FALSE, INFINITE);
        if (wait == WAIT_OBJECT_0 + 1) {
            DWORD exitCode = 0;
            GetExitCodeProcess(process, &exitCode);
            Log(L"engine-exited", pid, exitCode);
            CloseHandle(process);
            shortRuns = GetTickCount64() - started < 5000 ? shortRuns + 1 : 0;
            // Back off only after repeated immediate exits, so a broken launch
            // cannot create a busy restart loop.
            DWORD delay = shortRuns > 2 ? 30000 : 1000;
            if (WaitForSingleObject(stop, delay) != WAIT_TIMEOUT) break;
            continue;
        }
        CloseHandle(process);
        if (wait == WAIT_FAILED) { Log(L"wait-failed", pid, GetLastError()); result = 3; }
        break;
    }
    Log(L"supervisor-stop", GetCurrentProcessId(), result);
    CloseHandle(stop);
    CloseHandle(mutex);
    return result;
}
