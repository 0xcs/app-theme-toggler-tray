// SPDX-License-Identifier: MIT
// These tests never write the real Windows personalization key. Writes use a
// fault-injected in-memory registry; lifecycle tests mock only the Shell icon.
#include <windows.h>
#include <shellapi.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cstdarg>
#include <vector>

static std::atomic<int> shellAdds{0}, shellVersions{0}, shellDeletes{0};
static std::atomic<bool> shellAvailable{true};
static std::atomic<int> eventNumber{0}, failEvent{0};
static bool elevatedTestToken = false;
static std::atomic<int> messageFilterCalls{0};
static bool failMessageFilter = false;
static int failures = 0;
static int assertions = 0;
static wchar_t lastTrayTooltip[128]{};
static std::atomic<int> trayIdentityErrors{0};
static GUID observedTrayGuid{};
static constexpr GUID emptyTrayGuid{};

void TestLog(PCWSTR format, ...) {
    wchar_t buffer[1024];
    va_list args;
    va_start(args, format);
    vswprintf_s(buffer, format, args);
    va_end(args);
    std::printf("  log: %ls\n", buffer);
}
int TestIntSetting(PCWSTR) { return 0; } // Scheduling is disabled for lifecycle tests.
PCWSTR TestStringSetting(PCWSTR name) {
    return wcscmp(name, L"light_at") == 0 ? L"07:00" : L"19:00";
}
void TestFreeString(PCWSTR) {}
BOOL WINAPI TestNotifyIcon(DWORD operation, PNOTIFYICONDATAW data) {
    if (!data || data->cbSize != sizeof(*data)) return FALSE;
    if (!(data->uFlags & NIF_GUID) || IsEqualGUID(data->guidItem, emptyTrayGuid) ||
        (!IsEqualGUID(observedTrayGuid, emptyTrayGuid) &&
         !IsEqualGUID(data->guidItem, observedTrayGuid))) {
        ++trayIdentityErrors;
        return FALSE;
    }
    observedTrayGuid = data->guidItem;
    if (!shellAvailable.load()) return FALSE;
    if (operation == NIM_ADD || operation == NIM_MODIFY)
        wcscpy_s(lastTrayTooltip, data->szTip);
    if (operation == NIM_ADD) ++shellAdds;
    if (operation == NIM_SETVERSION) {
        if (data->uVersion != NOTIFYICON_VERSION_4) return FALSE;
        ++shellVersions;
    }
    if (operation == NIM_DELETE) ++shellDeletes;
    return TRUE;
}
HANDLE WINAPI TestCreateEvent(LPSECURITY_ATTRIBUTES sa, BOOL manual, BOOL initial, LPCWSTR name) {
    if (++eventNumber == failEvent.load()) {
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        return nullptr;
    }
    return CreateEventW(sa, manual, initial, name);
}
BOOL WINAPI TestTokenInformation(HANDLE, TOKEN_INFORMATION_CLASS kind, LPVOID info,
                                DWORD size, PDWORD returned) {
    if (kind != TokenElevation || size < sizeof(TOKEN_ELEVATION)) return FALSE;
    static_cast<TOKEN_ELEVATION*>(info)->TokenIsElevated = elevatedTestToken;
    *returned = sizeof(TOKEN_ELEVATION);
    return TRUE;
}
BOOL WINAPI TestMessageFilter(HWND window, UINT message, DWORD action, PCHANGEFILTERSTRUCT filter) {
    ++messageFilterCalls;
    if (failMessageFilter) { SetLastError(ERROR_ACCESS_DENIED); return FALSE; }
    return ChangeWindowMessageFilterEx(window, message, action, filter);
}

#define THEME_TRAY_TEST
#define Wh_Log TestLog
#define Wh_GetIntSetting TestIntSetting
#define Wh_GetStringSetting TestStringSetting
#define Wh_FreeStringSetting TestFreeString
#define Shell_NotifyIconW TestNotifyIcon
#define CreateEventW TestCreateEvent
#define GetTokenInformation TestTokenInformation
#define ChangeWindowMessageFilterEx TestMessageFilter
#include "../mods/app-theme-toggler-tray.wh.cpp"
#undef Shell_NotifyIconW
#undef CreateEventW
#undef GetTokenInformation
#undef ChangeWindowMessageFilterEx

using namespace ThemeTray;

void Check(bool result, const char* what, int line) {
    ++assertions;
    if (!result) { ++failures; std::printf("FAIL line %d: %s (last error %lu)\n", line, what, GetLastError()); }
}
#define CHECK(expression) Check(!!(expression), #expression, __LINE__)

struct FakeRegistry {
    DWORD values[2]{1, 1};
    DWORD types[2]{REG_DWORD, REG_DWORD};
    DWORD sizes[2]{sizeof(DWORD), sizeof(DWORD)};
    LSTATUS errors[2]{ERROR_SUCCESS, ERROR_SUCCESS};
    unsigned failWrites = 0;
    int queries = 0, writes = 0, systemQueries = 0, systemWrites = 0;
    int failQuery = 0;
    int mutateAtQuery = 0, mutateIndex = 0;
    DWORD mutation = 0;
} fake;

LSTATUS WINAPI QueryFake(HKEY, LPCWSTR name, LPDWORD, LPDWORD type, LPBYTE data, LPDWORD size) {
    int i = wcscmp(name, kApps) == 0 ? 0 : 1;
    if (i) ++fake.systemQueries;
    if (++fake.queries == fake.mutateAtQuery) fake.values[fake.mutateIndex] = fake.mutation;
    if (fake.queries == fake.failQuery) return ERROR_ACCESS_DENIED;
    if (fake.errors[i] != ERROR_SUCCESS) return fake.errors[i];
    *type = fake.types[i];
    if (*size < fake.sizes[i]) { *size = fake.sizes[i]; return ERROR_MORE_DATA; }
    *size = fake.sizes[i];
    memcpy(data, &fake.values[i], std::min<DWORD>(*size, sizeof(DWORD)));
    return ERROR_SUCCESS;
}

LSTATUS WINAPI SetFake(HKEY, LPCWSTR name, DWORD, DWORD type, const BYTE* value, DWORD size) {
    int i = wcscmp(name, kApps) == 0 ? 0 : 1;
    CHECK(wcscmp(name, kApps) == 0); // Any attempted Windows-mode write fails the suite.
    if (i) ++fake.systemWrites;
    ++fake.writes;
    if (fake.failWrites & (1u << fake.writes)) return ERROR_ACCESS_DENIED;
    CHECK(type == REG_DWORD && size == sizeof(DWORD));
    memcpy(&fake.values[i], value, size);
    return ERROR_SUCCESS;
}

void TestWrites() {
    RegistryIo io{QueryFake, SetFake};
    // Mixed modes must toggle from APPS, and every explicit/menu/schedule request
    // must preserve Windows mode. Catch attempted writes, not just final values.
    for (DWORD system : {0u, 1u}) for (DWORD apps : {0u, 1u}) {
        for (int requested : {-1, 0, 1}) {
            fake = {}; fake.values[0] = apps; fake.values[1] = system;
            auto r = WriteAppMode(io, nullptr, requested);
            DWORD target = requested == -1 ? 1 - apps : static_cast<DWORD>(requested);
            CHECK(r.error == ERROR_SUCCESS && r.target == target);
            CHECK(r.touched == (apps != target));
            CHECK(fake.values[0] == target && fake.values[1] == system);
            CHECK(fake.writes == (apps != target ? 1 : 0));
            CHECK(fake.systemWrites == 0 && fake.systemQueries == 0);
        }
    }
    for (int requested : {-2, 2}) {
        fake = {};
        CHECK(WriteAppMode(io, nullptr, requested).error == ERROR_INVALID_PARAMETER);
        CHECK(fake.writes == 0);
    }
    fake = {}; fake.errors[0] = ERROR_FILE_NOT_FOUND;
    CHECK(WriteAppMode(io, nullptr, 0).error == ERROR_FILE_NOT_FOUND);
    CHECK(fake.writes == 0);
    fake = {}; fake.types[0] = REG_SZ;
    CHECK(WriteAppMode(io, nullptr, 0).error == ERROR_INVALID_DATA);
    CHECK(fake.writes == 0);
    fake = {}; fake.sizes[0] = 2;
    CHECK(WriteAppMode(io, nullptr, 0).error == ERROR_INVALID_DATA);
    fake = {}; fake.values[0] = 2;
    CHECK(WriteAppMode(io, nullptr, 0).error == ERROR_INVALID_DATA);
    fake = {}; fake.sizes[0] = 8;
    CHECK(WriteAppMode(io, nullptr, 0).error == ERROR_MORE_DATA);
    CHECK(fake.writes == 0);

    // Windows-mode availability/type must not block app-only switching.
    for (LSTATUS error : {ERROR_FILE_NOT_FOUND, ERROR_ACCESS_DENIED}) {
        fake = {}; fake.errors[1] = error;
        CHECK(WriteAppMode(io, nullptr, -1).error == ERROR_SUCCESS);
        CHECK(fake.values[0] == 0 && fake.values[1] == 1 && fake.systemQueries == 0);
    }
    fake = {}; fake.types[1] = REG_SZ; fake.values[1] = 7;
    CHECK(WriteAppMode(io, nullptr, -1).error == ERROR_SUCCESS);
    CHECK(fake.values[1] == 7 && fake.systemWrites == 0);

    fake = {}; fake.failWrites = 1u << 1;
    auto r = WriteAppMode(io, nullptr, 0);
    CHECK(r.error == ERROR_ACCESS_DENIED && !r.touched && fake.writes == 1);
    CHECK(fake.values[0] == 1 && fake.values[1] == 1);
    fake = {}; fake.failQuery = 2;
    r = WriteAppMode(io, nullptr, 0);
    CHECK(r.error == ERROR_ACCESS_DENIED && r.touched && fake.writes == 1);
    CHECK(fake.values[0] == 0 && fake.values[1] == 1);
    fake = {}; fake.mutateAtQuery = 2; fake.mutateIndex = 0; fake.mutation = 1;
    r = WriteAppMode(io, nullptr, 0); // readback detects competing app writer
    CHECK(r.error == ERROR_RETRY && r.touched);
    CHECK(fake.values[0] == 1 && fake.values[1] == 1 && fake.writes == 1);
    fake = {}; fake.mutateAtQuery = 2; fake.mutateIndex = 1; fake.mutation = 0;
    r = WriteAppMode(io, nullptr, 0); // external Windows change is never restored
    CHECK(r.error == ERROR_SUCCESS && fake.values[1] == 0 && fake.systemWrites == 0);

    Theme theme;
    fake = {}; fake.errors[1] = ERROR_FILE_NOT_FOUND;
    CHECK(ReadTheme(io, nullptr, theme) == ERROR_SUCCESS && !theme.systemKnown);
    CHECK(theme.apps == 1);
    fake = {}; fake.values[1] = 0;
    CHECK(ReadTheme(io, nullptr, theme) == ERROR_SUCCESS && theme.systemKnown);
    CHECK(theme.apps == 1 && theme.system == 0);
    fake.errors[0] = ERROR_FILE_NOT_FOUND;
    CHECK(ReadTheme(io, nullptr, theme) == ERROR_FILE_NOT_FOUND);
    std::puts("Checked app-only writes in all mixed modes, Windows-mode preservation, failures, and competing edits.");
}

void TestTrayAppMode() {
    for (DWORD system : {0u, 1u}) for (DWORD apps : {0u, 1u}) {
        State s;
        s.valid = true;
        s.theme = {apps, system, true};
        UpdateTray(s);
        CHECK(s.iconAdded && s.icon);
        CHECK(wcsstr(lastTrayTooltip, L"App Theme Toggler Tray\n"));
        CHECK(wcsstr(lastTrayTooltip, apps ? L"Apps: Light" : L"Apps: Dark"));
        CHECK(wcsstr(lastTrayTooltip, apps ? L"Click for Dark apps" : L"Click for Light apps"));
        CHECK(wcsstr(lastTrayTooltip, L"(unchanged)"));
        // Inspect actual rendered alpha: the sun's center is opaque, whereas
        // the moon's cutout includes the center, independently of Windows mode.
        ICONINFO iconInfo{};
        CHECK(GetIconInfo(s.icon, &iconInfo));
        BITMAP bitmap{};
        CHECK(GetObjectW(iconInfo.hbmColor, sizeof(bitmap), &bitmap));
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = bitmap.bmWidth;
        info.bmiHeader.biHeight = -bitmap.bmHeight;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        std::vector<DWORD> pixels(bitmap.bmWidth * bitmap.bmHeight);
        HDC dc = CreateCompatibleDC(nullptr);
        CHECK(GetDIBits(dc, iconInfo.hbmColor, 0, bitmap.bmHeight,
                       pixels.data(), &info, DIB_RGB_COLORS) == bitmap.bmHeight);
        const DWORD alpha = pixels[(bitmap.bmHeight / 2) * bitmap.bmWidth + bitmap.bmWidth / 2] >> 24;
        CHECK(apps ? alpha == 255 : alpha == 0);
        DeleteDC(dc);
        DeleteObject(iconInfo.hbmColor); DeleteObject(iconInfo.hbmMask);
        DestroyIcon(s.icon);
    }
    std::puts("Checked actual tray icon shape and tooltip follow app mode across all Windows/app combinations.");
}

SYSTEMTIME Date(int year, int month, int day, int hour, int minute) {
    SYSTEMTIME st{};
    st.wYear = static_cast<WORD>(year); st.wMonth = static_cast<WORD>(month);
    st.wDay = static_cast<WORD>(day); st.wHour = static_cast<WORD>(hour);
    st.wMinute = static_cast<WORD>(minute);
    return st;
}
ULONGLONG DateTicks(int year, int month, int day, int hour, int minute) {
    SYSTEMTIME st = Date(year, month, day, hour, minute);
    FILETIME ft{};
    CHECK(SystemTimeToFileTime(&st, &ft));
    return Ticks(ft);
}

void TestSchedule() {
    int minute = -1;
    CHECK(ParseTime(L"00:00", minute) && minute == 0);
    CHECK(ParseTime(L"23:59", minute) && minute == 1439);
    for (PCWSTR bad : {L"7:00", L"24:00", L"12:60", L"01:00 ", L"-1:00", L"ab:cd", L""})
        CHECK(!ParseTime(bad, minute));
    CHECK(!ParseTime(nullptr, minute));
    DYNAMIC_TIME_ZONE_INFORMATION zone{}; // fixed UTC
    wcscpy_s(zone.TimeZoneKeyName, L"UTC");
    DWORD mode = 99;
    ULONGLONG next = 0;
    CHECK(ScheduleAt(zone, Date(2026, 12, 3, 6, 59), 420, 1140, mode, next));
    CHECK(mode == 0 && next == DateTicks(2026, 12, 3, 7, 0));
    CHECK(ScheduleAt(zone, Date(2026, 12, 3, 7, 0), 420, 1140, mode, next));
    CHECK(mode == 1 && next == DateTicks(2026, 12, 3, 19, 0));
    CHECK(ScheduleAt(zone, Date(2026, 12, 3, 19, 0), 420, 1140, mode, next));
    CHECK(mode == 0 && next == DateTicks(2026, 12, 4, 7, 0));
    CHECK(ScheduleAt(zone, Date(2028, 2, 28, 23, 0), 1140, 420, mode, next));
    CHECK(mode == 1 && next == DateTicks(2028, 2, 29, 7, 0));
    CHECK(ScheduleAt(zone, Date(2026, 12, 31, 23, 59), 0, 720, mode, next));
    CHECK(mode == 0 && next == DateTicks(2027, 1, 1, 0, 0));
    CHECK(!ScheduleAt(zone, Date(2026, 12, 3, 7, 0), 420, 420, mode, next));

    zone.Bias = 480; zone.DaylightBias = -60;
    wcscpy_s(zone.TimeZoneKeyName, L"Pacific Standard Time");
    zone.DaylightDate.wMonth = 3; zone.DaylightDate.wDay = 2; zone.DaylightDate.wHour = 2;
    zone.StandardDate.wMonth = 11; zone.StandardDate.wDay = 1; zone.StandardDate.wHour = 2;
    CHECK(ScheduleAt(zone, Date(2026, 3, 8, 9, 59), 150, 1140, mode, next));
    CHECK(mode == 0 && next == DateTicks(2026, 3, 8, 10, 0)); // skipped 02:30 -> 03:00
    CHECK(ScheduleAt(zone, Date(2026, 3, 8, 10, 0), 150, 1140, mode, next));
    CHECK(mode == 1 && next == DateTicks(2026, 3, 9, 2, 0));
    CHECK(ScheduleAt(zone, Date(2026, 11, 1, 8, 29), 90, 1140, mode, next));
    CHECK(mode == 0 && next == DateTicks(2026, 11, 1, 8, 30));
    CHECK(ScheduleAt(zone, Date(2026, 11, 1, 9, 15), 90, 1140, mode, next));
    CHECK(mode == 1 && next == DateTicks(2026, 11, 2, 3, 0)); // don't revert during fold
    std::puts("Checked local schedules, overnight intervals, leap/year rollover, and DST gap/fold.");
}

void TestIcons() {
    HICON warmup = MakeIcon(16, true, RGB(255, 255, 255));
    if (warmup) DestroyIcon(warmup);
    DWORD before = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    for (int size : {16, 20, 24, 32, 48, 64}) for (bool light : {false, true}) {
        for (int repeat = 0; repeat < 20; ++repeat) {
            HICON icon = MakeIcon(size, light, RGB(225, 232, 248));
            CHECK(icon != nullptr);
            if (!icon) continue;
            ICONINFO ii{};
            CHECK(GetIconInfo(icon, &ii));
            BITMAP bm{};
            CHECK(GetObjectW(ii.hbmColor, sizeof(bm), &bm) == sizeof(bm));
            CHECK(bm.bmWidth == size && bm.bmHeight == size && bm.bmBitsPixel == 32);
            DeleteObject(ii.hbmColor); DeleteObject(ii.hbmMask);
            DestroyIcon(icon);
        }
    }
    DWORD after = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    std::printf("  GDI objects before=%lu after=%lu\n", before, after);
    CHECK(after == before);
    std::puts("Checked 240 sun/moon icons at six sizes and GDI resource cleanup.");
}

bool WaitCount(const std::atomic<int>& counter, int expected) {
    ULONGLONG deadline = GetTickCount64() + 3000;
    while (counter.load() < expected && GetTickCount64() < deadline) Sleep(10);
    return counter.load() >= expected;
}

void TestLifecycle() {
    elevatedTestToken = true;
    int addedElevated = shellAdds.load();
    CHECK(WhTool_ModInit());
    CHECK(WaitCount(shellAdds, addedElevated + 1));
    CHECK(g_hostElevated && messageFilterCalls.load() == 2);
    WhTool_ModUninit();
    CHECK(!g_thread && !g_ownerWindow.load());
    failMessageFilter = true;
    CHECK(!WhTool_ModInit());
    CHECK(!g_thread && !g_stop && !g_ownerWindow.load());
    failMessageFilter = false;
    elevatedTestToken = false; // exercise worker lifecycle without elevating anything
    DWORD before = 0, after = 0;
    GetProcessHandleCount(GetCurrentProcess(), &before);
    for (int fail = 1; fail <= 5; ++fail) {
        eventNumber = 0; failEvent = fail;
        CHECK(!WhTool_ModInit());
        WhTool_ModSettingsChanged(); // also safe after failed init
        WhTool_ModUninit();
        CHECK(!g_thread && !g_stop && !g_ready && !g_settings && !g_ownerWindow.load());
    }
    failEvent = 0;
    for (int i = 0; i < 5; ++i) {
        int add = shellAdds.load(), version = shellVersions.load(), deleted = shellDeletes.load();
        BOOL initialized = WhTool_ModInit();
        CHECK(initialized);
        if (!initialized) return;
        CHECK(WaitCount(shellAdds, add + 1));
        CHECK(WaitCount(shellVersions, version + 1));
        HWND owner = g_ownerWindow.load();
        CHECK(owner != nullptr && !IsWindowVisible(owner));
        CHECK(GetAncestor(owner, GA_ROOT) == owner);
        // Simulates the documented shell broadcast; Explorer is never restarted.
        CHECK(PostMessageW(owner, RegisterWindowMessageW(L"TaskbarCreated"), 0, 0));
        CHECK(WaitCount(shellAdds, add + 2));
        CHECK(WaitCount(shellVersions, version + 2));
        WhTool_ModSettingsChanged();
        WhTool_ModUninit();
        CHECK(shellDeletes.load() == deleted + 1);
        CHECK(!g_ownerWindow.load() && !g_thread);
    }
    // Initial absence of shell is recoverable. Mock fails add/modify, then permits
    // a bounded retry; no icon is actually installed by this test executable.
    shellAvailable = false;
    int added = shellAdds.load();
    CHECK(WhTool_ModInit());
    CHECK(shellAdds.load() == added);
    shellAvailable = true;
    CHECK(WaitCount(shellAdds, added + 1));
    WhTool_ModUninit();
    GetProcessHandleCount(GetCurrentProcess(), &after);
    // First use of user32/theme facilities can retain process-wide handles. The
    // repeated loop below compares only warm steady state.
    before = after;
    for (int i = 0; i < 8; ++i) { CHECK(WhTool_ModInit()); WhTool_ModUninit(); }
    GetProcessHandleCount(GetCurrentProcess(), &after);
    CHECK(after <= before);
    std::puts("Checked initialization failure cleanup, settings/unload, simulated TaskbarCreated, retries, and handle cleanup (Shell mocked).");
}

LRESULT CALLBACK HungWindowProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
    if (message == WM_SETTINGCHANGE) { Sleep(750); return 0; }
    return DefWindowProcW(window, message, wp, lp);
}

int HungHelper(DWORD parent) {
    wchar_t readyName[96], stopName[96];
    swprintf_s(readyName, L"Local\\ThemeTrayTest.Ready.%lu", parent);
    swprintf_s(stopName, L"Local\\ThemeTrayTest.Stop.%lu", parent);
    HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, readyName);
    HANDLE stop = OpenEventW(SYNCHRONIZE, FALSE, stopName);
    if (!ready || !stop) return 2;
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"ThemeTrayTest.HungReceiver";
    wc.lpfnWndProc = HungWindowProc;
    if (!RegisterClassW(&wc)) return 3;
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr);
    if (!window) return 4;
    SetEvent(ready);
    const ULONGLONG deadline = GetTickCount64() + 15000;
    while (GetTickCount64() < deadline) {
        DWORD wait = MsgWaitForMultipleObjectsEx(1, &stop, 1000, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wait == WAIT_OBJECT_0 || wait == WAIT_FAILED) break;
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
    }
    DestroyWindow(window);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    CloseHandle(ready); CloseHandle(stop);
    return 0;
}

struct FindHelperWindow { DWORD pid; HWND window; };
BOOL CALLBACK FindHelperWindowCallback(HWND window, LPARAM parameter) {
    auto* find = reinterpret_cast<FindHelperWindow*>(parameter);
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (pid == find->pid) { find->window = window; return FALSE; }
    return TRUE;
}

void TestNotificationTimeout() {
    wchar_t readyName[96], stopName[96], path[MAX_PATH], command[MAX_PATH + 96];
    swprintf_s(readyName, L"Local\\ThemeTrayTest.Ready.%lu", GetCurrentProcessId());
    swprintf_s(stopName, L"Local\\ThemeTrayTest.Stop.%lu", GetCurrentProcessId());
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, readyName);
    HANDLE stop = CreateEventW(nullptr, TRUE, FALSE, stopName);
    CHECK(ready && stop);
    GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    swprintf_s(command, L"\"%s\" --hung-window %lu", path, GetCurrentProcessId());
    STARTUPINFOW si{};
    si.cb = sizeof(si); si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    BOOL started = CreateProcessW(path, command, nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                                  nullptr, nullptr, &si, &pi);
    CHECK(started);
    if (!started) { CloseHandle(ready); CloseHandle(stop); return; }
    CHECK(WaitForSingleObject(ready, 5000) == WAIT_OBJECT_0);
    FindHelperWindow find{pi.dwProcessId, nullptr};
    EnumWindows(FindHelperWindowCallback, reinterpret_cast<LPARAM>(&find));
    CHECK(find.window != nullptr);
    if (find.window) {
        g_stop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        State s;
        Broadcast timed{&s, GetTickCount64()};
        CHECK(NotifyWindow(find.window, reinterpret_cast<LPARAM>(&timed)));
        CHECK(timed.failed == 1 && timed.sent == 0);
        CHECK(GetTickCount64() - timed.start < 700); // recipient sleeps 750 ms
        SetEvent(g_stop);
        Broadcast canceled{&s, GetTickCount64()};
        CHECK(!NotifyWindow(find.window, reinterpret_cast<LPARAM>(&canceled)));
        CHECK(canceled.interrupted && !canceled.sent && !canceled.failed);
        ResetEvent(g_stop);
        Broadcast expired{&s, GetTickCount64() - 3000};
        CHECK(!NotifyWindow(find.window, reinterpret_cast<LPARAM>(&expired)));
        CHECK(expired.interrupted && !expired.sent && !expired.failed);
        CloseHandle(g_stop); g_stop = nullptr;
    }
    SetEvent(stop);
    DWORD wait = WaitForSingleObject(pi.hProcess, 5000);
    CHECK(wait == WAIT_OBJECT_0);
    if (wait != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 5); // this test child only
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    CloseHandle(ready); CloseHandle(stop);
    std::puts("Checked native timeout against a hidden test child, cancellation, and exhausted notification budget; no desktop broadcast.");
}

int main(int argc, char** argv) {
    if (argc == 3 && strcmp(argv[1], "--hung-window") == 0)
        return HungHelper(static_cast<DWORD>(strtoul(argv[2], nullptr, 10)));
    setvbuf(stdout, nullptr, _IONBF, 0);
    std::puts("Starting isolated theme tray tests.");
    TestWrites();
    TestSchedule();
    TestIcons();
    TestTrayAppMode();
    TestLifecycle();
    TestNotificationTimeout();
    CHECK(trayIdentityErrors == 0);
    std::printf("%d assertions, %d failures. No real theme writes or Explorer restarts.\n", assertions, failures);
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
