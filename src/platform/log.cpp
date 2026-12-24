#include <cstdarg>
#include <cstdio>
#include "win.h"

namespace dc {
static FILE* g_log = nullptr;

void enableLog(const std::wstring& path) {
    if (!g_log) _wfopen_s(&g_log, path.c_str(), L"w, ccs=UTF-8");
}

void logLine(const wchar_t* format, ...) {
    if (!g_log) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fwprintf(g_log, L"%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list args;
    va_start(args, format);
    vfwprintf(g_log, format, args);
    va_end(args);
    fputwc(L'\n', g_log);
    fflush(g_log);
}
}  // namespace dc
