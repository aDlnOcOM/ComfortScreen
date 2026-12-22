#include "brightness.h"

#include <physicalmonitorenumerationapi.h>
#include <highlevelmonitorconfigurationapi.h>
#include <lowlevelmonitorconfigurationapi.h>
#include <wbemidl.h>
#include <wrl/client.h>
#include <cwchar>

namespace comfort {
namespace {
using Microsoft::WRL::ComPtr;

// Match the Windows device interface to the exact WMI instance. A laptop
// backlight must never be used as a fallback for an unrelated external screen.
std::wstring instanceName(const wchar_t* device, DWORD index) {
    DISPLAY_DEVICE item{};
    item.cb = sizeof(item);
    if (!EnumDisplayDevices(device, index, &item, EDD_GET_DEVICE_INTERFACE_NAME)) return {};
    std::wstring id(item.DeviceID);
    const auto end = id.find(L"#{");
    if (id.size() < 5 || end == std::wstring::npos || end <= 4) return {};
    id = id.substr(4, end - 4);
    std::replace(id.begin(), id.end(), L'#', L'\\');
    return id;
}

BOOL CALLBACK collect(HMONITOR handle, HDC, LPRECT, LPARAM data) {
    auto& screens = *reinterpret_cast<std::vector<Display>*>(data);
    MONITORINFOEX info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfo(handle, &info)) return TRUE;
    int number = 0;
    const auto prefix = wcsstr(info.szDevice, L"DISPLAY");
    if (prefix) number = _wtoi(prefix + 7);
    DWORD count = 0;
    if (!GetNumberOfPhysicalMonitorsFromHMONITOR(handle, &count) || !count) count = 1;
    for (DWORD i = 0; i < count; ++i)
        screens.push_back({handle, i, number, instanceName(info.szDevice, i)});
    return TRUE;
}

struct Bstr {
    BSTR value;
    explicit Bstr(const wchar_t* text) : value(SysAllocString(text)) {}
    ~Bstr() { SysFreeString(value); }
    operator BSTR() const { return value; }
};

std::wstring textProperty(IWbemClassObject* item, const wchar_t* name) {
    VARIANT v{};
    std::wstring result;
    if (SUCCEEDED(item->Get(name, 0, &v, nullptr, nullptr)) && v.vt == VT_BSTR && v.bstrVal)
        result = v.bstrVal;
    VariantClear(&v);
    return result;
}

ComPtr<IWbemClassObject> findPanel(IWbemServices* service, const std::wstring& instance, bool methods) {
    ComPtr<IEnumWbemClassObject> items;
    Bstr query(methods ? L"SELECT * FROM WmiMonitorBrightnessMethods WHERE Active=TRUE" :
                         L"SELECT * FROM WmiMonitorBrightness WHERE Active=TRUE");
    if (FAILED(service->ExecQuery(Bstr(L"WQL"), query,
               WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, nullptr, &items))) return {};
    for (;;) {
        ComPtr<IWbemClassObject> item;
        ULONG count = 0;
        if (items->Next(2000, 1, &item, &count) != S_OK || count != 1) return {};
        const auto id = textProperty(item.Get(), L"InstanceName");
        if (id.size() > instance.size() && id[instance.size()] == L'_' &&
            !_wcsnicmp(id.c_str(), instance.c_str(), instance.size())) return item;
    }
}

bool writePanel(IWbemServices* service, const std::wstring& instance, int percent) {
    const auto panel = findPanel(service, instance, true);
    if (!panel) return false;
    Bstr path(textProperty(panel.Get(), L"__RELPATH").c_str());
    Bstr method(L"WmiSetBrightness");
    ComPtr<IWbemClassObject> type, signature, args, output;
    if (FAILED(service->GetObject(Bstr(L"WmiMonitorBrightnessMethods"), 0, nullptr, &type, nullptr)) ||
        FAILED(type->GetMethod(method, 0, &signature, nullptr)) ||
        FAILED(signature->SpawnInstance(0, &args))) return false;
    VARIANT timeout{}, level{};
    timeout.vt = VT_I4;
    timeout.lVal = 0;
    level.vt = VT_UI1;
    level.bVal = static_cast<BYTE>(percent);
    // Some providers return no ReturnValue even after a successful change.
    // The caller reads CurrentBrightness back, including any device rounding.
    return SUCCEEDED(args->Put(L"Timeout", 0, &timeout, 0)) &&
           SUCCEEDED(args->Put(L"Brightness", 0, &level, 0)) &&
           SUCCEEDED(service->ExecMethod(path, method, 0, nullptr, args.Get(), &output, nullptr));
}

int internalBrightness(const std::wstring& instance, int request) {
    if (instance.empty()) return unavailable;
    ComPtr<IWbemLocator> locator;
    ComPtr<IWbemServices> service;
    if (FAILED(CoCreateInstance(CLSID_WbemLocator, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&locator))) ||
        FAILED(locator->ConnectServer(Bstr(L"ROOT\\WMI"), nullptr, nullptr, nullptr,
                                      0, nullptr, nullptr, &service)) ||
        FAILED(CoSetProxyBlanket(service.Get(), RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, nullptr,
                                 RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE,
                                 nullptr, EOAC_NONE))) return unavailable;
    if (request >= 0 && !writePanel(service.Get(), instance, request)) return unavailable;
    const auto item = findPanel(service.Get(), instance, false);
    if (!item) return unavailable;
    VARIANT value{};
    int result = unavailable;
    if (SUCCEEDED(item->Get(L"CurrentBrightness", 0, &value, nullptr, nullptr)) &&
        value.vt == VT_UI1 && value.bVal <= 100) result = value.bVal;
    VariantClear(&value);
    return result;
}

int externalBrightness(HANDLE monitor, int request) {
    constexpr BYTE luminance = 0x10;
    DWORD low = 0, current = 0, high = 0;
    const bool standard = GetMonitorBrightness(monitor, &low, &current, &high) != FALSE;
    if (!standard) {
        low = 0;
        if (!GetVCPFeatureAndVCPFeatureReply(monitor, luminance, nullptr, &current, &high))
            return unavailable;
    }
    if (brightnessPercent(low, current, high) < 0) return unavailable;
    if (request >= 0) {
        const auto raw = brightnessRaw(low, request, high);
        if (raw != current) {
            if (standard) {
                if (!SetMonitorBrightness(monitor, raw) ||
                    !GetMonitorBrightness(monitor, &low, &current, &high)) return unavailable;
            } else {
                if (!SetVCPFeature(monitor, luminance, raw) ||
                    !GetVCPFeatureAndVCPFeatureReply(monitor, luminance, nullptr, &current, &high))
                    return unavailable;
            }
        }
    }
    return brightnessPercent(low, current, high);
}
} // namespace

std::vector<Display> enumerateDisplays() {
    std::vector<Display> result;
    EnumDisplayMonitors(nullptr, nullptr, collect, reinterpret_cast<LPARAM>(&result));
    std::sort(result.begin(), result.end(), [](const Display& a, const Display& b) {
        return a.number != b.number ? a.number < b.number : a.index < b.index;
    });
    int next = 1;
    for (const auto& screen : result) next = std::max(next, screen.number + 1);
    for (auto& screen : result)
        if (screen.index || !screen.number) screen.number = next++;
    return result;
}

int monitorBrightness(const Display& display, int request) {
    MONITORINFOEX info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfo(display.handle, &info) ||
        instanceName(info.szDevice, display.index) != display.instance) return unavailable;
    DWORD count = 0;
    if (GetNumberOfPhysicalMonitorsFromHMONITOR(display.handle, &count) && display.index < count) {
        std::vector<PHYSICAL_MONITOR> handles(count);
        if (GetPhysicalMonitorsFromHMONITOR(display.handle, count, handles.data())) {
            const int value = externalBrightness(handles[display.index].hPhysicalMonitor, request);
            DestroyPhysicalMonitors(count, handles.data());
            if (value >= 0) return value;
        }
    }
    return internalBrightness(display.instance, request);
}

Brightness::~Brightness() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    ready_.notify_one();
    if (thread_.joinable()) thread_.join();
}

void Brightness::refresh(HWND window, std::vector<Display> displays) {
    window_ = window;
    displays_ = std::move(displays);
    rows_.clear();
    tickets_.assign(displays_.size(), 0);
    if (!thread_.joinable()) thread_ = std::thread(&Brightness::process, this);
    for (int i = 0; i < int(displays_.size()); ++i) {
        rows_.push_back({displays_[i].number});
        queue(i, -1);
    }
}

bool Brightness::set(int row, int value) {
    if (row < 0 || row >= count() || rows_[row].value < 0) return false;
    value = std::clamp(value, 0, 100);
    if (rows_[row].value == value) return false;
    rows_[row].value = value;
    queue(row, value);
    return true;
}

bool Brightness::receive(UINT_PTR ticket, int result) {
    for (int i = 0; i < count(); ++i) {
        if (ticket && tickets_[i] == ticket) {
            rows_[i].value = result >= 0 && result <= 100 ? result : unavailable;
            tickets_[i] = 0;
            return true;
        }
    }
    return false;
}

void Brightness::queue(int row, int value) {
    const auto previous = tickets_[row];
    tickets_[row] = ++sequence_;
    {
        std::lock_guard lock(mutex_);
        // A long drag keeps at most one pending write per output.
        jobs_.erase(std::remove_if(jobs_.begin(), jobs_.end(), [previous](const Job& job) {
            return job.ticket == previous;
        }), jobs_.end());
        jobs_.push_back({window_, displays_[row], sequence_, value});
    }
    ready_.notify_one();
}

void Brightness::process() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (;;) {
        std::unique_lock lock(mutex_);
        ready_.wait(lock, [&] { return stopping_ || !jobs_.empty(); });
        if (jobs_.empty()) break;
        const auto job = std::move(jobs_.front());
        jobs_.erase(jobs_.begin());
        lock.unlock();
        const int value = access_(job.display, job.request);
        PostMessage(job.window, updated, job.ticket, value);
    }
    if (SUCCEEDED(com)) CoUninitialize();
}

} // namespace comfort
