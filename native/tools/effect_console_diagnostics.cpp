// Read-only collector. No AE automation, project access, crash dump, registry
// modification or networking. Output uses an allowlist, never raw log lines.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winevt.h>
#include <shlobj.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <charconv>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#pragma comment(lib,"wevtapi.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"ole32.lib")

namespace {
namespace fs = std::filesystem;
using std::string;
using std::wstring;

string stamp(SYSTEMTIME t) {
    char s[40]{};
    std::snprintf(s, sizeof(s), "%04u-%02u-%02u %02u:%02u:%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    return s;
}

// Fields are deliberately rigid: unknown versions or arbitrary host messages
// never become an opportunity to copy a path, name or free-form message.
bool digits(const string& value, bool version = false) {
    return !value.empty() && value.size() <= 20 &&
        value.find_first_not_of(version ? "0123456789." : "0123456789") == string::npos;
}
string summarize(const string& line) {
    if (line.size() < 21 || line.size() > 4096 || line[19] != ' ') return {};
    for (size_t i = 0; i < 19; ++i) {
        const char c = "0000-00-00 00:00:00"[i];
        if (c == '0' ? line[i] < '0' || line[i] > '9' : line[i] != c) return {};
    }
    std::istringstream in(line.substr(20));
    string kind, pair; in >> kind;
    const bool apply = kind == "apply-queued" || kind == "apply-begin" || kind == "apply-end" || kind == "apply-cancel";
    if (!apply && kind != "plugin-loaded" && kind != "execute-begin" && kind != "execute-end" &&
        kind != "native-apply" && kind != "probe-unavailable" && kind != "probe-unsupported" && kind != "probe-error") return {};
    string result = line.substr(0, 20) + kind;
    if (kind == "execute-begin" || kind == "native-apply") return result;
    while (in >> pair) {
        const auto eq = pair.find('=');
        if (eq == string::npos) break;
        const string key = pair.substr(0, eq), value = pair.substr(eq + 1);
        if (key == "msg") break;
        if ((key == "version" && digits(value, true)) ||
            ((key == "pid" || key == "id" || key == "age" || key == "ms" || key == "attempt" ||
              key == "command" || key == "adbe" || key == "targets" || key == "count" || key == "err") && digits(value)) ||
            (key == "kind" && (value == "style" || value == "effect" || value == "preset" || value == "other")) ||
            (key == "result" && (value == "retry" || value == "ok" || value == "partial" || value == "error" ||
                value == "unsupported" || value == "selection-error" || value == "expired" || value == "blocked" || value == "changed")) ||
            (key == "reason" && value == "closed")) result += " " + pair;
    }
    if (kind == "execute-end" &&
        (((line.find("模式对话框") != string::npos || line.find("模态对话框") != string::npos) &&
          (line.find("无法运行脚本") != string::npos || line.find("无法执行脚本") != string::npos)) ||
         (line.find("modal dialog") != string::npos && line.find("cannot run a script") != string::npos)))
        result += " modal-refusal";
    return result;
}

void recent(std::ostream& out, const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return;
    in.seekg(0, std::ios::end);
    const auto size = in.tellg();
    if (size < 0) return;
    string row, version; std::deque<string> tail;
    if (size > std::streamoff(1024*1024)) { in.seekg(-1024*1024, std::ios::end); std::getline(in, row); }
    else in.seekg(0);
    while (std::getline(in, row)) {
        auto safe = summarize(row);
        if (safe.empty()) continue;
        if (safe.find("plugin-loaded") != string::npos) version = safe;
        tail.push_back(std::move(safe));
        if (tail.size() > 60) tail.pop_front();
    }
    if (tail.empty()) return;
    out << "\n控制台记录（本机时间，最多 60 条）\n";
    if (!version.empty()) out << "最近加载：" << version << "\n";
    for (const auto& entry : tail) out << entry << "\n";
}

struct Event {
    EVT_HANDLE handle{};
    ~Event() { if (handle) EvtClose(handle); }
};

// Query only AE failures. Render specific event fields, never descriptions,
// paths, Windows account/computer names, project contents or memory dumps.
string field(const EVT_VARIANT& item, bool module = false) {
    wstring value;
    if (item.Type == EvtVarTypeString && item.StringVal) value = item.StringVal;
    else if (item.Type == EvtVarTypeAnsiString && item.AnsiStringVal) {
        for (auto p = item.AnsiStringVal; *p && value.size() <= 96; ++p) value += static_cast<unsigned char>(*p);
    } else return "?";
    if (value.empty() || value.size() > 96) return "?";
    if (module) {
        auto ext = fs::path(value).extension().wstring();
        if (_wcsicmp(ext.c_str(), L".dll") && _wcsicmp(ext.c_str(), L".aex") && _wcsicmp(ext.c_str(), L".exe")) return "?";
        if (value.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ._()-+") != wstring::npos) return "?";
    } else if (value.size() > 24 || value.find_first_not_of(L"0123456789.aAbBcCdDeEfFxX") != wstring::npos) return "?";
    string ascii;
    for (auto ch : value) ascii += static_cast<char>(ch);
    return ascii;
}

// Windows can expose the same event field as an integer or text. Normalize
// the PID to decimal so it can be compared with the console trace.
string process_id(const EVT_VARIANT& item) {
    switch (item.Type) {
    case EvtVarTypeUInt32: case EvtVarTypeHexInt32: return std::to_string(item.UInt32Val);
    case EvtVarTypeUInt64: case EvtVarTypeHexInt64: return std::to_string(item.UInt64Val);
    default: break;
    }
    const string text = field(item);
    if (text == "?") return text;
    const bool hex = text.starts_with("0x") || text.starts_with("0X");
    unsigned long pid = 0;
    const auto [end, ec] = std::from_chars(text.data() + (hex ? 2 : 0), text.data() + text.size(), pid, hex ? 16 : 10);
    return ec == std::errc{} && end == text.data() + text.size() ? std::to_string(pid) : "?";
}

void events(std::ostream& out) {
    out << "近 14 天 AE 异常（本机时间，1000=崩溃，1002=无响应）\n";
    const wchar_t* xpath = L"*[System[(EventID=1000 or EventID=1002) and TimeCreated[timediff(@SystemTime) <= 1209600000]]"
        L" and EventData[Data[@Name='AppName']='AfterFX.exe' or Data[@Name='AppName']='AfterFX.EXE' or Data[@Name='AppName']='afterfx.exe']]";
    Event query{EvtQuery(nullptr, L"Application", xpath, EvtQueryChannelPath | EvtQueryReverseDirection)};
    const wchar_t* columns[] = {L"Event/System/TimeCreated/@SystemTime", L"Event/System/EventID",
        L"Event/EventData/Data[@Name='AppVersion']", L"Event/EventData/Data[@Name='ModuleName']",
        L"Event/EventData/Data[@Name='ModuleVersion']", L"Event/EventData/Data[@Name='ExceptionCode']",
        L"Event/EventData/Data[@Name='FaultingOffset']", L"Event/EventData/Data[@Name='ProcessId']"};
    Event context{EvtCreateRenderContext(static_cast<DWORD>(std::size(columns)), columns, EvtRenderContextValues)};
    if (!query.handle || !context.handle) { out << "无法读取 Windows 事件。\n"; return; }
    for (int i = 0; i < 12; ++i) {
        Event e; DWORD returned = 0;
        if (!EvtNext(query.handle, 1, &e.handle, 1500, 0, &returned)) {
            if (GetLastError() != ERROR_NO_MORE_ITEMS) out << "Windows 查询未完成。\n";
            else if (!i) out << "未找到匹配的 AE 事件（不能据此排除崩溃）。\n";
            break;
        }
        alignas(EVT_VARIANT) unsigned char data[16384]{}; DWORD used = 0, count = 0;
        if (!EvtRender(context.handle, e.handle, EvtRenderEventValues, sizeof(data), data, &used, &count) || count != std::size(columns)) {
            out << "此条事件无法解析。\n"; continue;
        }
        auto v = reinterpret_cast<const EVT_VARIANT*>(data);
        if (v[0].Type == EvtVarTypeFileTime) {
            FILETIME ft{}; std::memcpy(&ft, &v[0].FileTimeVal, sizeof(ft));
            SYSTEMTIME utc{}, local{};
            if (FileTimeToSystemTime(&ft, &utc) && SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) out << stamp(local);
        }
        out << " event=" << (v[1].Type == EvtVarTypeUInt16 ? std::to_string(v[1].UInt16Val) : field(v[1]))
            << " AE=" << field(v[2]) << " module=" << field(v[3], true) << " moduleVersion=" << field(v[4])
            << " code=" << field(v[5]) << " offset=" << field(v[6]) << " pid=" << process_id(v[7]) << "\n";
    }
}

fs::path folder(REFKNOWNFOLDERID id) {
    PWSTR raw = nullptr;
    const auto hr = SHGetKnownFolderPath(id, KF_FLAG_DONT_VERIFY, nullptr, &raw);
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> ptr(raw, CoTaskMemFree);
    if (FAILED(hr) || !raw) return {};
    const fs::path path(raw);
    return path.is_absolute() ? path : fs::path{};
}


string report() {
    std::ostringstream out;
    SYSTEMTIME local{}; GetLocalTime(&local);
    out << "效果控制台 · 故障摘要 1.5.87  " << stamp(local) << "\n"
        << "仅在本地读取已有记录，不需要重新触发故障。\n"
        << "故障模块是排查线索，不等于根因；缺少结束记录不等于发生崩溃。\n\n";
    events(out);
    std::wstring path(32768, L'\0');
    const auto n = GetEnvironmentVariableW(L"XFX_NATIVE_DATA_DIR", path.data(), static_cast<DWORD>(path.size()));
    const fs::path custom = n && n < path.size() ? path.c_str() : L"";
    const auto localData = folder(FOLDERID_LocalAppData);
    const auto docs = folder(FOLDERID_Documents);
    const auto& base = docs.empty() ? localData : docs;
    if (custom.is_absolute()) recent(out, custom / L"effect-console.log");
    else if (!base.empty()) recent(out, base/L"LoYoi"/L"XFXNative"/L"effect-console.log");
    if (!localData.empty()) recent(out, localData/L"XFXConsole"/L"effect-console.log");
    return out.str();
}

bool self_test() {
    const string time = "2026-01-01 00:00:00 ";
    EVT_VARIANT pid{}; pid.Type = EvtVarTypeHexInt32; pid.UInt32Val = 1234;
    if (process_id(pid) != "1234") return false;
    pid.Type = EvtVarTypeString; pid.StringVal = L"0x1390";
    if (process_id(pid) != "5008") return false;
    EVT_VARIANT module{}; module.Type = EvtVarTypeString; module.StringVal = L"C:\\Users\\private.dll";
    if (field(module, true) != "?") return false;
    module.StringVal = L"Vendor Fx.aex";
    return field(module, true) == "Vendor Fx.aex" && summarize(time + "prompt=secret").empty() &&
        summarize(time + "native-apply match=private") == time + "native-apply" &&
        summarize(time + "apply-begin id=4 kind=effect pid=11 path=private") == time + "apply-begin id=4 kind=effect pid=11" &&
        summarize(time + "apply-end result=unsupported path=private") == time + "apply-end result=unsupported" &&
        summarize(time + "execute-end err=0 ms=1141 msg=当模式对话框正在等待回应时，无法运行脚本。 private") == time + "execute-end err=0 ms=1141 modal-refusal" &&
        summarize(time + "apply-end result=secret count=secret") == time + "apply-end";
}
} // namespace

int wmain(int argc, wchar_t** argv) {
    try {
        if (!self_test()) return 2;
        if (argc == 2 && std::wstring_view(argv[1]) == L"--self-test") { std::cout << "PASS diagnostic allowlist\n"; return 0; }
        if (argc == 2 && std::wstring_view(argv[1]) == L"--stdout") { std::cout << report(); return 0; }
        if (argc != 1) return 2;
        const string text = "\xef\xbb\xbf" + report();
        wchar_t name[32768]{};
        const auto length = GetModuleFileNameW(nullptr, name, static_cast<DWORD>(std::size(name)));
        if (!length || length >= std::size(name)) return 3;
        auto dest = fs::path(name).parent_path() / (L"EffectConsole-Report-" + std::to_wstring(GetTickCount64()) + L".txt");
        HANDLE file = CreateFileW(dest.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD done = 0;
            bool ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &done, nullptr) && done == text.size();
            if (!CloseHandle(file)) ok = false;
            if (ok) {
                const auto message = L"已生成摘要，未联网。请先查看，再把这份文本发回来：\n\n" + dest.wstring();
                MessageBoxW(nullptr, message.c_str(), L"效果控制台 · 诊断完成", MB_OK | MB_ICONINFORMATION);
                return 0;
            }
        }
    } catch (...) {}
    MessageBoxW(nullptr, L"无法生成摘要。请把工具放到可写的本地文件夹后再试。", L"效果控制台", MB_OK | MB_ICONERROR);
    return 1;
}
