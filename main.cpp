#define _CRT_RAND_S
#include "main.hpp"
#include "models/player.hpp"
#include "models/terrain.hpp"

#include <commctrl.h>
#include <d3dcompiler.h>
#include <iphlpapi.h>
#include <mmsystem.h>
#include <netfw.h>
#include <oleauto.h>
#include <psapi.h>
#include <shellapi.h>
#include <winhttp.h>

#include <DirectXMath.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {

constexpr wchar_t kGameClass[] = L"Project1GameWindow";
constexpr wchar_t kMemoryClass[] = L"Project1LocalMemoryView";

constexpr int kScopeLabelId = 3001;
constexpr int kRefreshButtonId = 3002;
constexpr int kRegionListId = 3003;
constexpr int kHexPreviewId = 3004;

constexpr UINT kAmdVendor = 0x1002;
constexpr UINT kIntelVendor = 0x8086;

constexpr float kWalkSpeed = 1.4f;
constexpr float kSprintBonus = 5.0f;
constexpr float kGravity = 9.8f;
constexpr float kJumpSpeed = 4.6f;
constexpr float kFloorHalf = kTerrainHalf;
constexpr float kPlayerSize = 1.0f;
constexpr float kPlayerHalf = kPlayerSize * 0.5f;
constexpr float kPlayerHeight = 1.0f;
constexpr float kBlockWidth = kPlayerSize * 2.0f;
constexpr float kBlockDepth = kPlayerSize;
constexpr float kBlockHeight = kPlayerHeight * 0.25f;
constexpr unsigned kMaxBlocks = 512;
constexpr unsigned kBlockVertexCapacity = kMaxBlocks * 36;
constexpr unsigned kOutlineVertexCapacity = 24;
constexpr float kCrouchHeight = kPlayerHeight * 0.5f;
constexpr float kShoulderBack = 2.6f;
constexpr float kShoulderRight = 0.72f;
constexpr float kShoulderLift = 0.18f;
constexpr float kFovY = 1.22173048f;

const char kShaderSource[] = R"(
cbuffer Frame : register(b0) {
    row_major float4x4 viewProj;
    float3 camForward;
    float sky;
    float3 camRight;
    float aspectTan;
    float3 camUp;
    float tanHalf;
    float3 sunDir;
    float sunPad;
};

struct VSIn {
    float3 pos : POSITION;
    float3 color : COLOR;
};

struct VSOut {
    float4 pos : SV_Position;
    float3 color : COLOR0;
};

VSOut VSMain(VSIn input) {
    VSOut o;
    if (sky > 1.5) {
        o.pos = float4(input.pos.xy, 0.0, 1.0);
        o.color = input.color;
    } else if (sky > 0.5) {
        o.pos = float4(input.pos.xy, 1.0, 1.0);
        o.color = camForward + camRight * (input.pos.x * aspectTan) + camUp * (input.pos.y * tanHalf);
    } else {
        o.pos = mul(float4(input.pos, 1.0), viewProj);
        o.color = input.color;
    }
    return o;
}

float4 PSMain(VSOut input) : SV_Target {
    if (sky > 1.5) {
        return float4(input.color, 1.0);
    }
    if (sky > 0.5) {
        float3 dir = normalize(input.color);
        float3 horizon = float3(0.66, 0.83, 0.98);
        float3 zenith = float3(0.15, 0.38, 0.86);
        float3 below = float3(0.07, 0.18, 0.42);
        float3 color = dir.y >= 0.0
            ? lerp(horizon, zenith, saturate(dir.y))
            : lerp(horizon, below, saturate(-dir.y));
        float sunAmount = saturate(dot(dir, sunDir));
        float sun = sunAmount * sunAmount;
        sun *= sun;
        color += float3(1.0, 0.86, 0.55) * sun * sunAmount;
        color += float3(1.0, 0.72, 0.32) * sun * 0.18;
        return float4(color, 1.0);
    }
    return float4(input.color, 1.0);
}
)";

struct FrameCB {
    DirectX::XMFLOAT4X4 viewProj;
    DirectX::XMFLOAT3 camForward;
    float sky;
    DirectX::XMFLOAT3 camRight;
    float aspectTan;
    DirectX::XMFLOAT3 camUp;
    float tanHalf;
    DirectX::XMFLOAT3 sunDir;
    float sunPad;
};

static_assert(sizeof(FrameCB) % 16 == 0, "frame constant buffer alignment");

bool keyDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

Microsoft::WRL::ComPtr<ID3D11Buffer> makeStaticVB(ID3D11Device* device, const Vertex* vertices, UINT count) {
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth = sizeof(Vertex) * count;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = vertices;
    Microsoft::WRL::ComPtr<ID3D11Buffer> buffer;
    if (FAILED(device->CreateBuffer(&desc, &data, &buffer))) {
        return nullptr;
    }
    return buffer;
}

void enableDpiAwareness() {
    if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
        SetProcessDPIAware();
    }
}

bool isProcessElevated() {
    BOOL elevated = FALSE;
    HANDLE token = nullptr;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        TOKEN_ELEVATION elevation{};
        DWORD size = 0;
        if (GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size)) {
            elevated = elevation.TokenIsElevated;
        }
        CloseHandle(token);
    }
    return elevated == TRUE;
}

bool sameExePath(BSTR application, const wchar_t* exePath) {
    if (!application || !exePath) {
        return false;
    }
    wchar_t fullApp[MAX_PATH] = {};
    wchar_t fullExe[MAX_PATH] = {};
    if (!GetFullPathNameW(application, MAX_PATH, fullApp, nullptr)) {
        wcsncpy_s(fullApp, application, _TRUNCATE);
    }
    if (!GetFullPathNameW(exePath, MAX_PATH, fullExe, nullptr)) {
        wcsncpy_s(fullExe, exePath, _TRUNCATE);
    }
    return _wcsicmp(fullApp, fullExe) == 0;
}

bool gameFirewallAllowsOutside() {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INetFwPolicy2* policy = nullptr;
    INetFwRules* rules = nullptr;
    IUnknown* unknown = nullptr;
    IEnumVARIANT* enumerator = nullptr;
    bool allowed = false;
    bool blocked = false;

    if (FAILED(CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&policy))) ||
        FAILED(policy->get_Rules(&rules)) ||
        FAILED(rules->get__NewEnum(&unknown)) ||
        FAILED(unknown->QueryInterface(__uuidof(IEnumVARIANT), reinterpret_cast<void**>(&enumerator)))) {
        if (enumerator) {
            enumerator->Release();
        }
        if (unknown) {
            unknown->Release();
        }
        if (rules) {
            rules->Release();
        }
        if (policy) {
            policy->Release();
        }
        if (SUCCEEDED(init)) {
            CoUninitialize();
        }
        return false;
    }

    VARIANT item;
    VariantInit(&item);
    while (enumerator->Next(1, &item, nullptr) == S_OK) {
        if (item.vt == VT_DISPATCH && item.pdispVal) {
            INetFwRule* rule = nullptr;
            if (SUCCEEDED(item.pdispVal->QueryInterface(__uuidof(INetFwRule), reinterpret_cast<void**>(&rule)))) {
                BSTR application = nullptr;
                VARIANT_BOOL enabled = VARIANT_FALSE;
                NET_FW_RULE_DIRECTION direction = NET_FW_RULE_DIR_IN;
                NET_FW_ACTION action = NET_FW_ACTION_BLOCK;
                long profiles = 0;
                long protocol = NET_FW_IP_PROTOCOL_ANY;
                rule->get_ApplicationName(&application);
                rule->get_Enabled(&enabled);
                rule->get_Direction(&direction);
                rule->get_Action(&action);
                rule->get_Profiles(&profiles);
                rule->get_Protocol(&protocol);
                if (enabled == VARIANT_TRUE && direction == NET_FW_RULE_DIR_IN && sameExePath(application, exePath)) {
                    if (action == NET_FW_ACTION_BLOCK) {
                        blocked = true;
                    }
                    if (action == NET_FW_ACTION_ALLOW &&
                        (protocol == NET_FW_IP_PROTOCOL_TCP || protocol == NET_FW_IP_PROTOCOL_ANY) &&
                        (profiles & NET_FW_PROFILE2_PUBLIC) != 0 &&
                        (profiles & NET_FW_PROFILE2_PRIVATE) != 0) {
                        allowed = true;
                    }
                }
                if (application) {
                    SysFreeString(application);
                }
                rule->Release();
            }
        }
        VariantClear(&item);
    }

    enumerator->Release();
    unknown->Release();
    rules->Release();
    policy->Release();
    if (SUCCEEDED(init)) {
        CoUninitialize();
    }
    return allowed && !blocked;
}

bool addFirewallAllowRule(INetFwRules* rules, const wchar_t* exePath, const wchar_t* name, long protocol) {
    INetFwRule* rule = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(NetFwRule), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwRule), reinterpret_cast<void**>(&rule)))) {
        return false;
    }
    BSTR existing = SysAllocString(name);
    rules->Remove(existing);
    SysFreeString(existing);
    BSTR ruleName = SysAllocString(name);
    BSTR application = SysAllocString(exePath);
    BSTR description = SysAllocString(L"Allow outside network connections for the game.");
    rule->put_Name(ruleName);
    rule->put_Description(description);
    rule->put_ApplicationName(application);
    rule->put_Protocol(protocol);
    rule->put_Direction(NET_FW_RULE_DIR_IN);
    rule->put_Action(NET_FW_ACTION_ALLOW);
    rule->put_Profiles(NET_FW_PROFILE2_ALL);
    rule->put_Enabled(VARIANT_TRUE);
    rule->put_EdgeTraversal(VARIANT_TRUE);
    const HRESULT added = rules->Add(rule);
    SysFreeString(ruleName);
    SysFreeString(application);
    SysFreeString(description);
    rule->Release();
    return SUCCEEDED(added);
}

bool authorizeGameFirewall() {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);

    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INetFwPolicy2* policy = nullptr;
    INetFwRules* rules = nullptr;
    IUnknown* unknown = nullptr;
    IEnumVARIANT* enumerator = nullptr;
    bool ok = false;

    if (FAILED(CoCreateInstance(__uuidof(NetFwPolicy2), nullptr, CLSCTX_INPROC_SERVER, __uuidof(INetFwPolicy2), reinterpret_cast<void**>(&policy))) ||
        FAILED(policy->get_Rules(&rules)) ||
        FAILED(rules->get__NewEnum(&unknown)) ||
        FAILED(unknown->QueryInterface(__uuidof(IEnumVARIANT), reinterpret_cast<void**>(&enumerator)))) {
        if (enumerator) {
            enumerator->Release();
        }
        if (unknown) {
            unknown->Release();
        }
        if (rules) {
            rules->Release();
        }
        if (policy) {
            policy->Release();
        }
        if (SUCCEEDED(init)) {
            CoUninitialize();
        }
        return false;
    }

    VARIANT item;
    VariantInit(&item);
    while (enumerator->Next(1, &item, nullptr) == S_OK) {
        if (item.vt == VT_DISPATCH && item.pdispVal) {
            INetFwRule* rule = nullptr;
            if (SUCCEEDED(item.pdispVal->QueryInterface(__uuidof(INetFwRule), reinterpret_cast<void**>(&rule)))) {
                BSTR application = nullptr;
                NET_FW_RULE_DIRECTION direction = NET_FW_RULE_DIR_IN;
                rule->get_ApplicationName(&application);
                rule->get_Direction(&direction);
                if (direction == NET_FW_RULE_DIR_IN && sameExePath(application, exePath)) {
                    rule->put_Enabled(VARIANT_FALSE);
                }
                if (application) {
                    SysFreeString(application);
                }
                rule->Release();
            }
        }
        VariantClear(&item);
    }

    ok = addFirewallAllowRule(rules, exePath, L"game1 inbound TCP", NET_FW_IP_PROTOCOL_TCP) &&
         addFirewallAllowRule(rules, exePath, L"game1 inbound UDP", NET_FW_IP_PROTOCOL_UDP);

    enumerator->Release();
    unknown->Release();
    rules->Release();
    policy->Release();
    if (SUCCEEDED(init)) {
        CoUninitialize();
    }
    return ok;
}

void ensureOutsideFirewallAccess() {
    if (gameFirewallAllowsOutside()) {
        return;
    }
    if (isProcessElevated()) {
        authorizeGameFirewall();
        return;
    }
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    SHELLEXECUTEINFOW info{};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS;
    info.lpVerb = L"runas";
    info.lpFile = exePath;
    info.lpParameters = L"--allow-firewall";
    info.nShow = SW_HIDE;
    if (ShellExecuteExW(&info) && info.hProcess) {
        WaitForSingleObject(info.hProcess, 60000);
        CloseHandle(info.hProcess);
    }
}

int rankForVendor(UINT vendor) {
    if (vendor == kAmdVendor) {
        return 0;
    }
    if (vendor == kIntelVendor) {
        return 1;
    }
    return 2;
}

const wchar_t* protectName(DWORD protect) {
    switch (protect & 0xFF) {
    case PAGE_NOACCESS: return L"No access";
    case PAGE_READONLY: return L"Read";
    case PAGE_READWRITE: return L"Read/write";
    case PAGE_WRITECOPY: return L"Write copy";
    case PAGE_EXECUTE: return L"Execute";
    case PAGE_EXECUTE_READ: return L"Execute/read";
    case PAGE_EXECUTE_READWRITE: return L"Execute/read/write";
    case PAGE_EXECUTE_WRITECOPY: return L"Execute/write copy";
    default: return L"Other";
    }
}

const wchar_t* typeName(DWORD type) {
    switch (type) {
    case MEM_IMAGE: return L"Image";
    case MEM_MAPPED: return L"Mapped";
    case MEM_PRIVATE: return L"Private";
    default: return L"";
    }
}

bool protectIsReadable(DWORD protect) {
    if (protect & PAGE_GUARD) {
        return false;
    }
    switch (protect & 0xFF) {
    case PAGE_READONLY:
    case PAGE_READWRITE:
    case PAGE_WRITECOPY:
    case PAGE_EXECUTE_READ:
    case PAGE_EXECUTE_READWRITE:
    case PAGE_EXECUTE_WRITECOPY:
        return true;
    default:
        return false;
    }
}

bool copyLocalBytes(const void* src, void* dst, std::size_t size) {
    __try {
        std::memcpy(dst, src, size);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void formatByteSize(std::size_t size, wchar_t* out, std::size_t outChars) {
    if (size >= 1024ull * 1024ull) {
        swprintf_s(out, outChars, L"%.1f MB", static_cast<double>(size) / (1024.0 * 1024.0));
    } else if (size >= 1024ull) {
        swprintf_s(out, outChars, L"%.1f KB", static_cast<double>(size) / 1024.0);
    } else {
        swprintf_s(out, outChars, L"%llu B", static_cast<unsigned long long>(size));
    }
}

HMENU makeMenu() {
    HMENU sizes = CreatePopupMenu();
    for (int i = 0; i < kStandardSizeCount; ++i) {
        AppendMenuW(sizes, MF_STRING, kSizeMenuBase + static_cast<UINT>(i), kStandardSizes[i].label);
    }

    HMENU settings = CreatePopupMenu();
    AppendMenuW(settings, MF_POPUP, reinterpret_cast<UINT_PTR>(sizes), L"Window Size");
    AppendMenuW(settings, MF_STRING, kFullscreenCommand, L"Fullscreen");
    AppendMenuW(settings, MF_STRING, kAudioCommand, L"Audio");
    AppendMenuW(settings, MF_STRING, kNetworkCommand, L"Network");
    AppendMenuW(settings, MF_STRING, kSaveSettingsCommand, L"Save Settings");
    AppendMenuW(settings, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(settings, MF_STRING, kMemoryViewCommand, L"Memory View");

    HMENU bar = CreateMenu();
    AppendMenuW(bar, MF_POPUP, reinterpret_cast<UINT_PTR>(settings), L"Settings");
    return bar;
}

}  // namespace

GameWindow::~GameWindow() {
    stopNetwork();
    releaseFirewallSocket();
    if (m_winsock) {
        WSACleanup();
        m_winsock = false;
    }
    releaseGpu();
    if (m_memoryFont) {
        DeleteObject(m_memoryFont);
        m_memoryFont = nullptr;
    }
}

bool GameWindow::collectLocalRegions(MemoryScope scope, std::vector<MemoryRegion>& out) {
    out.clear();
    if (scope != MemoryScope::Local) {
        return false;
    }

    std::uintptr_t address = 0;
    MEMORY_BASIC_INFORMATION info{};
    for (;;) {
        const SIZE_T queried = VirtualQuery(reinterpret_cast<void*>(address), &info, sizeof(info));
        if (queried == 0) {
            break;
        }

        if (info.State == MEM_COMMIT && info.BaseAddress != nullptr) {
            MemoryRegion region{};
            region.base = reinterpret_cast<std::uintptr_t>(info.BaseAddress);
            region.size = info.RegionSize;
            region.protect = info.Protect;
            region.type = info.Type;

            if (info.Type == MEM_IMAGE) {
                wchar_t path[MAX_PATH] = {};
                if (GetMappedFileNameW(GetCurrentProcess(), info.BaseAddress, path, MAX_PATH) > 0) {
                    const wchar_t* slash = wcsrchr(path, L'\\');
                    const wchar_t* file = slash ? slash + 1 : path;
                    wcsncpy_s(region.image, file, _TRUNCATE);
                }
            }
            out.push_back(region);
        }

        const std::uintptr_t next = reinterpret_cast<std::uintptr_t>(info.BaseAddress) + info.RegionSize;
        if (next <= address) {
            break;
        }
        address = next;
    }
    return true;
}

bool GameWindow::create(HINSTANCE instance) {
    m_instance = instance;
    loadSettings();
    assignPlayerId();
    LARGE_INTEGER frequency{};
    QueryPerformanceFrequency(&frequency);
    m_qpcFreq = frequency.QuadPart;
    m_qpcLast = 0;

    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
    InitCommonControlsEx(&controls);

    WNDCLASSEXW gameClass{};
    gameClass.cbSize = sizeof(gameClass);
    gameClass.style = CS_HREDRAW | CS_VREDRAW;
    gameClass.lpfnWndProc = &GameWindow::wndProc;
    gameClass.hInstance = instance;
    gameClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    gameClass.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    gameClass.lpszClassName = kGameClass;
    if (!RegisterClassExW(&gameClass)) {
        MessageBoxW(nullptr, L"Could not register the game window.", L"Game", MB_ICONERROR);
        return false;
    }
    m_classRegistered = true;

    WNDCLASSEXW memoryClass{};
    memoryClass.cbSize = sizeof(memoryClass);
    memoryClass.lpfnWndProc = &GameWindow::memoryProc;
    memoryClass.hInstance = instance;
    memoryClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    memoryClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    memoryClass.lpszClassName = kMemoryClass;
    if (!RegisterClassExW(&memoryClass)) {
        MessageBoxW(nullptr, L"Could not register the memory view.", L"Game", MB_ICONERROR);
        return false;
    }
    m_memoryClassRegistered = true;

    const DWORD style = WS_OVERLAPPEDWINDOW;
    RECT bounds{0, 0, m_clientW, m_clientH};
    AdjustWindowRectEx(&bounds, style, TRUE, 0);

    const int outerW = bounds.right - bounds.left;
    const int outerH = bounds.bottom - bounds.top;
    const int screenW = GetSystemMetrics(SM_CXSCREEN);
    const int screenH = GetSystemMetrics(SM_CYSCREEN);
    const int x = screenW > outerW ? (screenW - outerW) / 2 : 0;
    const int y = screenH > outerH ? (screenH - outerH) / 2 : 0;

    m_hwnd = CreateWindowExW(
        0,
        kGameClass,
        L"Game",
        style,
        x,
        y,
        outerW,
        outerH,
        nullptr,
        makeMenu(),
        instance,
        this);

    startNetwork();
    return m_hwnd != nullptr;
}

int GameWindow::run(int showCommand) {
    ShowWindow(m_hwnd, showCommand);
    UpdateWindow(m_hwnd);
    requestFirewallAccess();
    if (m_fullscreen) {
        m_fullscreen = false;
        setFullscreen(true);
    }

    MSG msg{};
    for (;;) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                return static_cast<int>(msg.wParam);
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        render();
    }
}

LRESULT CALLBACK GameWindow::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handle(hwnd, msg, wp, lp);
}

LRESULT CALLBACK GameWindow::memoryProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_memoryHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleMemory(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        if (!initDevice()) {
            return -1;
        }
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            resize(LOWORD(lp), HIWORD(lp));
        }
        return 0;
    case WM_COMMAND: {
        const UINT id = LOWORD(wp);
        if (id >= kSizeMenuBase && id < kSizeMenuBase + static_cast<UINT>(kStandardSizeCount)) {
            const WindowSize& size = kStandardSizes[id - kSizeMenuBase];
            applyClientSize(size.width, size.height);
            return 0;
        }
        if (id == kMemoryViewCommand) {
            openMemoryView();
            return 0;
        }
        if (id == kFullscreenCommand) {
            setFullscreen(!m_fullscreen);
            return 0;
        }
        if (id == kAudioCommand) {
            openAudioView();
            return 0;
        }
        if (id == kNetworkCommand) {
            openNetworkView();
            return 0;
        }
        if (id == kSaveSettingsCommand) {
            saveSettings();
            return 0;
        }
        break;
    }
    case WM_LBUTTONDOWN:
        m_useHeld = true;
        useSelected();
        return 0;
    case WM_LBUTTONUP:
        m_useHeld = false;
        return 0;
    case WM_RBUTTONDOWN:
        m_looking = true;
        m_aiming = m_hotbarId[m_hotbar] == 1;
        SetCapture(hwnd);
        GetCursorPos(&m_lookCursor);
        ShowCursor(FALSE);
        return 0;
    case WM_RBUTTONUP:
        if (m_looking) {
            m_looking = false;
            m_aiming = false;
            ReleaseCapture();
            if (!m_mouseLocked) {
                ShowCursor(TRUE);
            }
        }
        return 0;
    case WM_MOUSEMOVE:
        if (m_looking || m_mouseLocked) {
            POINT cursor{};
            GetCursorPos(&cursor);
            const float dx = static_cast<float>(cursor.x - m_lookCursor.x);
            const float dy = static_cast<float>(cursor.y - m_lookCursor.y);
            const float look = m_aiming ? 0.0016f : 0.0028f;
            m_yaw += dx * look;
            m_pitch -= dy * look;
            if (m_pitch > 1.15f) {
                m_pitch = 1.15f;
            }
            if (m_pitch < -0.85f) {
                m_pitch = -0.85f;
            }
            SetCursorPos(m_lookCursor.x, m_lookCursor.y);
        }
        return 0;
    case WM_SETFOCUS:
        if (m_mouseLocked) {
            setMouseLock(true);
        }
        return 0;
    case WM_KILLFOCUS:
        if (m_looking) {
            m_looking = false;
            ReleaseCapture();
        }
        ClipCursor(nullptr);
        if (m_looking || m_mouseLocked) {
            ShowCursor(TRUE);
        }
        m_looking = false;
        m_aiming = false;
        break;
    case WM_DESTROY:
        setMouseLock(false);
        releaseGpu();
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleMemory(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        m_memoryFont = CreateFontW(
            -16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
            CLEARTYPE_QUALITY, FIXED_PITCH | FF_MODERN, L"Consolas");

        m_memoryLabel = CreateWindowExW(
            0, L"STATIC", L"Scope: Local — this process only",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kScopeLabelId)),
            m_instance, nullptr);

        CreateWindowExW(
            0, L"BUTTON", L"Refresh",
            WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
            0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kRefreshButtonId)),
            m_instance, nullptr);

        m_memoryList = CreateWindowExW(
            WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kRegionListId)),
            m_instance, nullptr);
        ListView_SetExtendedListViewStyle(m_memoryList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

        const wchar_t* headers[] = {L"Address", L"Size", L"Protect", L"Type", L"Image"};
        const int widths[] = {150, 90, 150, 80, 220};
        for (int i = 0; i < 5; ++i) {
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t*>(headers[i]);
            column.cx = widths[i];
            column.iSubItem = i;
            ListView_InsertColumn(m_memoryList, i, &column);
        }

        m_memoryHex = CreateWindowExW(
            WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
            0, 0, 10, 10, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kHexPreviewId)),
            m_instance, nullptr);
        SendMessageW(m_memoryHex, WM_SETFONT, reinterpret_cast<WPARAM>(m_memoryFont), TRUE);
        refreshMemoryView();
        return 0;
    }
    case WM_SIZE: {
        RECT client{};
        GetClientRect(hwnd, &client);
        const int width = client.right;
        const int height = client.bottom;
        constexpr int pad = 8;
        constexpr int labelH = 22;
        constexpr int buttonW = 88;
        constexpr int hexH = 150;
        MoveWindow(m_memoryLabel, pad, pad, width - buttonW - pad * 3, labelH, TRUE);
        HWND refresh = GetDlgItem(hwnd, kRefreshButtonId);
        MoveWindow(refresh, width - buttonW - pad, pad - 2, buttonW, 24, TRUE);
        const int listTop = pad + labelH + 8;
        int listH = height - listTop - hexH - pad * 2;
        if (listH < 40) {
            listH = 40;
        }
        MoveWindow(m_memoryList, pad, listTop, width - pad * 2, listH, TRUE);
        MoveWindow(m_memoryHex, pad, listTop + listH + pad, width - pad * 2, hexH, TRUE);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == kRefreshButtonId) {
            refreshMemoryView();
            return 0;
        }
        break;
    case WM_NOTIFY: {
        auto* header = reinterpret_cast<NMHDR*>(lp);
        if (header->idFrom == kRegionListId && header->code == LVN_ITEMCHANGED) {
            auto* changed = reinterpret_cast<NMLISTVIEW*>(lp);
            if ((changed->uNewState & LVIS_SELECTED) && changed->iItem >= 0) {
                showRegionPreview(changed->iItem);
            }
        }
        break;
    }
    case WM_DESTROY:
        m_memoryHwnd = nullptr;
        m_memoryList = nullptr;
        m_memoryHex = nullptr;
        m_memoryLabel = nullptr;
        if (m_memoryFont) {
            DeleteObject(m_memoryFont);
            m_memoryFont = nullptr;
        }
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool GameWindow::initDevice() {
    HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&m_factory));
    if (FAILED(hr)) {
        MessageBoxW(m_hwnd, L"Could not create DXGI.", L"Game", MB_ICONERROR);
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIAdapter1> ranked[3][8];
    int counts[3] = {};

    for (UINT index = 0;; ++index) {
        Microsoft::WRL::ComPtr<IDXGIAdapter1> adapter;
        if (m_factory->EnumAdapters1(index, &adapter) == DXGI_ERROR_NOT_FOUND) {
            break;
        }
        DXGI_ADAPTER_DESC1 desc{};
        adapter->GetDesc1(&desc);
        if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
            continue;
        }
        const int rank = rankForVendor(desc.VendorId);
        if (counts[rank] < 8) {
            ranked[rank][counts[rank]++] = adapter;
        }
    }

    const D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
        D3D_FEATURE_LEVEL_10_1,
        D3D_FEATURE_LEVEL_10_0,
    };

    bool created = false;
    for (int rank = 0; rank < 3 && !created; ++rank) {
        for (int i = 0; i < counts[rank]; ++i) {
            D3D_FEATURE_LEVEL feature = D3D_FEATURE_LEVEL_11_0;
            hr = D3D11CreateDevice(
                ranked[rank][i].Get(),
                D3D_DRIVER_TYPE_UNKNOWN,
                nullptr,
                D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                levels,
                ARRAYSIZE(levels),
                D3D11_SDK_VERSION,
                &m_device,
                &feature,
                &m_context);
            if (FAILED(hr)) {
                continue;
            }

            DXGI_ADAPTER_DESC1 desc{};
            ranked[rank][i]->GetDesc1(&desc);
            wcsncpy_s(m_gpu.name, desc.Description, _TRUNCATE);
            m_gpu.vendorId = desc.VendorId;
            m_gpu.isAmd = desc.VendorId == kAmdVendor;
            m_gpu.isIntel = desc.VendorId == kIntelVendor;
            created = true;
            break;
        }
    }

    if (!created) {
        MessageBoxW(m_hwnd, L"No Direct3D 11 device could be created.", L"Game", MB_ICONERROR);
        return false;
    }

    RECT client{};
    GetClientRect(m_hwnd, &client);
    m_clientW = client.right - client.left;
    m_clientH = client.bottom - client.top;
    if (m_clientW <= 0 || m_clientH <= 0) {
        m_clientW = kStandardSizes[kDefaultSizeIndex].width;
        m_clientH = kStandardSizes[kDefaultSizeIndex].height;
    }

    if (!createSwapChain(m_clientW, m_clientH) || !createRenderTarget() || !createShaders() || !createScene()) {
        releaseGpu();
        return false;
    }

    wchar_t title[192];
    const wchar_t* vendor = m_gpu.isAmd ? L"AMD" : (m_gpu.isIntel ? L"Intel" : L"GPU");
    swprintf_s(title, L"Game — %s (%s)", vendor, m_gpu.name);
    SetWindowTextW(m_hwnd, title);
    m_factory->MakeWindowAssociation(m_hwnd, DXGI_MWA_NO_ALT_ENTER);
    return true;
}

bool GameWindow::createSwapChain(int width, int height) {
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = static_cast<UINT>(width);
    desc.Height = static_cast<UINT>(height);
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    desc.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

    Microsoft::WRL::ComPtr<IDXGISwapChain1> swap1;
    HRESULT hr = m_factory->CreateSwapChainForHwnd(
        m_device.Get(), m_hwnd, &desc, nullptr, nullptr, &swap1);
    m_swapFlags = desc.Flags;
    if (FAILED(hr)) {
        desc.Flags = 0;
        m_swapFlags = 0;
        desc.BufferCount = 1;
        desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        hr = m_factory->CreateSwapChainForHwnd(
            m_device.Get(), m_hwnd, &desc, nullptr, nullptr, &swap1);
    }
    if (FAILED(hr)) {
        MessageBoxW(m_hwnd, L"Could not create the swap chain.", L"Game", MB_ICONERROR);
        return false;
    }
    hr = swap1.As(&m_swap);
    if (FAILED(hr)) {
        return false;
    }
    if (m_swapFlags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) {
        m_swap->SetMaximumFrameLatency(1);
        m_frameWait = m_swap->GetFrameLatencyWaitableObject();
    }
    m_factory->MakeWindowAssociation(m_hwnd, DXGI_MWA_NO_ALT_ENTER);
    return true;
}

bool GameWindow::createRenderTarget() {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back;
    HRESULT hr = m_swap->GetBuffer(0, IID_PPV_ARGS(&back));
    if (FAILED(hr)) {
        return false;
    }
    hr = m_device->CreateRenderTargetView(back.Get(), nullptr, &m_target);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_TEXTURE2D_DESC depthDesc{};
    depthDesc.Width = static_cast<UINT>(m_clientW);
    depthDesc.Height = static_cast<UINT>(m_clientH);
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    hr = m_device->CreateTexture2D(&depthDesc, nullptr, &m_depth);
    if (FAILED(hr)) {
        return false;
    }
    hr = m_device->CreateDepthStencilView(m_depth.Get(), nullptr, &m_depthView);
    return SUCCEEDED(hr);
}

bool GameWindow::createShaders() {
    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> psBlob;
    Microsoft::WRL::ComPtr<ID3DBlob> errors;

    HRESULT hr = D3DCompile(
        kShaderSource, sizeof(kShaderSource) - 1, nullptr, nullptr, nullptr,
        "VSMain", "vs_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &vsBlob, &errors);
    if (FAILED(hr)) {
        MessageBoxW(m_hwnd, L"Vertex shader failed to compile.", L"Game", MB_ICONERROR);
        return false;
    }
    hr = D3DCompile(
        kShaderSource, sizeof(kShaderSource) - 1, nullptr, nullptr, nullptr,
        "PSMain", "ps_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &psBlob, &errors);
    if (FAILED(hr)) {
        MessageBoxW(m_hwnd, L"Pixel shader failed to compile.", L"Game", MB_ICONERROR);
        return false;
    }

    hr = m_device->CreateVertexShader(
        vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vertexShader);
    if (FAILED(hr)) {
        return false;
    }
    hr = m_device->CreatePixelShader(
        psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_pixelShader);
    if (FAILED(hr)) {
        return false;
    }

    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    hr = m_device->CreateInputLayout(
        layout, ARRAYSIZE(layout), vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_layout);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = TRUE;
    hr = m_device->CreateRasterizerState(&raster, &m_rasterizer);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_DEPTH_STENCIL_DESC depthOn{};
    depthOn.DepthEnable = TRUE;
    depthOn.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    depthOn.DepthFunc = D3D11_COMPARISON_LESS;
    hr = m_device->CreateDepthStencilState(&depthOn, &m_depthOn);
    if (FAILED(hr)) {
        return false;
    }
    D3D11_DEPTH_STENCIL_DESC depthOff{};
    depthOff.DepthEnable = FALSE;
    depthOff.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    hr = m_device->CreateDepthStencilState(&depthOff, &m_depthOff);
    if (FAILED(hr)) {
        return false;
    }

    D3D11_BUFFER_DESC constants{};
    constants.ByteWidth = sizeof(FrameCB);
    constants.Usage = D3D11_USAGE_DYNAMIC;
    constants.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    constants.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    return SUCCEEDED(m_device->CreateBuffer(&constants, nullptr, &m_frameCB));
}

bool GameWindow::createScene() {
    const Vertex sky[] = {
        {-1.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {-1.0f, 3.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {3.0f, -1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    };
    m_skyCount = ARRAYSIZE(sky);
    m_skyVB = makeStaticVB(m_device.Get(), sky, m_skyCount);

    terrainReset();
    D3D11_BUFFER_DESC terrainVB{};
    terrainVB.ByteWidth = sizeof(Vertex) * kTerrainVertexCapacity;
    terrainVB.Usage = D3D11_USAGE_DYNAMIC;
    terrainVB.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    terrainVB.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    D3D11_BUFFER_DESC terrainIB{};
    terrainIB.ByteWidth = sizeof(std::uint32_t) * kTerrainIndexCapacity;
    terrainIB.Usage = D3D11_USAGE_DYNAMIC;
    terrainIB.BindFlags = D3D11_BIND_INDEX_BUFFER;
    terrainIB.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&terrainVB, nullptr, &m_floorVB)) ||
        FAILED(m_device->CreateBuffer(&terrainIB, nullptr, &m_floorIB))) {
        MessageBoxW(m_hwnd, L"Could not create the terrain.", L"Game", MB_ICONERROR);
        return false;
    }
    uploadTerrain();

    float spawnHeight = 0.0f;
    m_playerY = groundAt(m_playerX, m_playerZ, spawnHeight) ? spawnHeight : 0.0f;

    m_hotbarId[0] = 1;
    m_hotbarCount[0] = 1;
    m_hotbarId[1] = 2;
    m_hotbarCount[1] = 3;
    m_hotbarId[2] = 3;
    m_hotbarCount[2] = 1;
    m_hotbarId[3] = 4;
    m_hotbarCount[3] = 0;
    m_bagId[0] = 0;
    m_bagCount[0] = 0;

    constexpr float axis = 20.0f;
    const TerrainSupport origin = terrainSupport(0.0f, 0.0f);
    const float originY = (origin.hit ? origin.height : 0.0f) + 0.05f;
    const TerrainSupport axisNX = terrainSupport(-axis, 0.0f);
    const TerrainSupport axisPX = terrainSupport(axis, 0.0f);
    const TerrainSupport axisNZ = terrainSupport(0.0f, -axis);
    const TerrainSupport axisPZ = terrainSupport(0.0f, axis);
    const Vertex axes[] = {
        {-axis, (axisNX.hit ? axisNX.height : 0.0f) + 0.05f, 0.0f, 0.90f, 0.16f, 0.14f},
        {axis, (axisPX.hit ? axisPX.height : 0.0f) + 0.05f, 0.0f, 0.90f, 0.16f, 0.14f},
        {0.0f, originY, 0.0f, 0.20f, 0.85f, 0.25f},
        {0.0f, originY + axis, 0.0f, 0.20f, 0.85f, 0.25f},
        {0.0f, (axisNZ.hit ? axisNZ.height : 0.0f) + 0.05f, -axis, 0.18f, 0.40f, 0.95f},
        {0.0f, (axisPZ.hit ? axisPZ.height : 0.0f) + 0.05f, axis, 0.18f, 0.40f, 0.95f},
    };
    m_axisCount = ARRAYSIZE(axes);
    m_axisVB = makeStaticVB(m_device.Get(), axes, m_axisCount);

    D3D11_BUFFER_DESC playerDesc{};
    playerDesc.ByteWidth = sizeof(Vertex) * kPlayerVertexCapacity;
    playerDesc.Usage = D3D11_USAGE_DYNAMIC;
    playerDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    playerDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    HRESULT hr = m_device->CreateBuffer(&playerDesc, nullptr, &m_playerVB);
    D3D11_BUFFER_DESC grenadeDesc = playerDesc;
    grenadeDesc.ByteWidth = sizeof(Vertex) * 1024;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&grenadeDesc, nullptr, &m_grenadeVB);
    D3D11_BUFFER_DESC blastDesc = playerDesc;
    blastDesc.ByteWidth = sizeof(Vertex) * 2048;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&blastDesc, nullptr, &m_blastVB);
    D3D11_BUFFER_DESC hudDesc = playerDesc;
    hudDesc.ByteWidth = sizeof(Vertex) * 4096;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&hudDesc, nullptr, &m_hudVB);
    D3D11_BUFFER_DESC blockDesc = playerDesc;
    blockDesc.ByteWidth = sizeof(Vertex) * kBlockVertexCapacity;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&blockDesc, nullptr, &m_blockVB);
    D3D11_BUFFER_DESC outlineDesc = playerDesc;
    outlineDesc.ByteWidth = sizeof(Vertex) * kOutlineVertexCapacity;
    hr = FAILED(hr) ? hr : m_device->CreateBuffer(&outlineDesc, nullptr, &m_outlineVB);
    if (FAILED(hr) || !m_skyVB || !m_floorVB || !m_floorIB || !m_axisVB || !m_hudVB || !m_blockVB || !m_outlineVB) {
        MessageBoxW(m_hwnd, L"Could not create the scene geometry.", L"Game", MB_ICONERROR);
        return false;
    }
    return true;
}

void GameWindow::releaseGpu() {
    if (m_context) {
        m_context->ClearState();
        m_context->Flush();
    }
    m_target.Reset();
    m_depthView.Reset();
    m_depth.Reset();
    m_depthOn.Reset();
    m_depthOff.Reset();
    m_layout.Reset();
    m_rasterizer.Reset();
    m_pixelShader.Reset();
    m_vertexShader.Reset();
    m_frameCB.Reset();
    m_skyVB.Reset();
    m_floorVB.Reset();
    m_floorIB.Reset();
    m_axisVB.Reset();
    m_playerVB.Reset();
    m_grenadeVB.Reset();
    m_blastVB.Reset();
    m_hudVB.Reset();
    m_blockVB.Reset();
    m_outlineVB.Reset();
    stopSound(L"walk");
    stopSound(L"land");
    stopSound(L"boom");
    m_swap.Reset();
    m_context.Reset();
    m_device.Reset();
    m_factory.Reset();
}

void GameWindow::resize(int width, int height) {
    if (!m_swap || width <= 0 || height <= 0) {
        return;
    }
    m_clientW = width;
    m_clientH = height;
    if (!m_fullscreen) {
        m_windowedW = width;
        m_windowedH = height;
    }

    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_target.Reset();
    m_depthView.Reset();
    m_depth.Reset();
    const HRESULT hr = m_swap->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height), DXGI_FORMAT_UNKNOWN, m_swapFlags);
    if (SUCCEEDED(hr)) {
        createRenderTarget();
    }
    syncSizeMenu();
    if (m_mouseLocked && GetForegroundWindow() == m_hwnd) {
        setMouseLock(true);
    }
}

float GameWindow::playerHeight() const {
    return m_crouching ? kCrouchHeight : kPlayerHeight;
}

void GameWindow::updatePlayer(float dt) {
    const bool focused = GetForegroundWindow() == m_hwnd;
    if (m_legSlow > 0.0f) {
        m_legSlow -= dt;
        if (m_legSlow < 0.0f) {
            m_legSlow = 0.0f;
        }
    }
    if (m_hitMarker > 0.0f) {
        m_hitMarker -= dt;
        if (m_hitMarker < 0.0f) {
            m_hitMarker = 0.0f;
        }
    }
    if (focused && m_fullscreen && keyDown(VK_ESCAPE) && !m_lockChordHeld) {
        setFullscreen(false);
    }

    const bool lockChord = focused && keyDown(VK_SHIFT) && keyDown('M');
    if (lockChord && !m_lockChordHeld) {
        setMouseLock(!m_mouseLocked);
    }
    m_lockChordHeld = lockChord;

    const bool w = focused && keyDown('W');
    const bool a = focused && keyDown('A');
    const bool s = focused && keyDown('S');
    const bool d = focused && keyDown('D');
    const bool jump = focused && keyDown(VK_SPACE);
    m_crouching = focused && keyDown(VK_CONTROL);

    const float forwardInput = (w ? 1.0f : 0.0f) - (s ? 1.0f : 0.0f);
    const float strafeInput = (d ? 1.0f : 0.0f) - (a ? 1.0f : 0.0f);

    const float yawSin = std::sin(m_yaw);
    const float yawCos = std::cos(m_yaw);
    const float flatX = yawSin;
    const float flatZ = yawCos;
    const float rightX = yawCos;
    const float rightZ = -yawSin;

    const bool moving = forwardInput != 0.0f || strafeInput != 0.0f;
    m_moveBlend = moving ? 1.0f : 0.0f;
    if (moving) {
        float speed = kWalkSpeed;
        if (w && (a || s || d)) {
            speed *= 0.75f;
        }
        if (!m_crouching && focused && keyDown(VK_SHIFT) && !keyDown('M')) {
            speed += kSprintBonus;
        }
        if (m_legSlow > 0.0f) {
            speed *= 0.42f;
        }
        float moveX = flatX * forwardInput + rightX * strafeInput;
        float moveZ = flatZ * forwardInput + rightZ * strafeInput;
        const float length = std::sqrt(moveX * moveX + moveZ * moveZ);
        if (length > 0.0f) {
            const float scale = speed * dt / length;
            const float nextX = m_playerX + moveX * scale;
            const float nextZ = m_playerZ + moveZ * scale;
            float nextHeight = 0.0f;
            const bool nextHit = groundAt(nextX, nextZ, nextHeight);
            const bool blocked = (m_grounded && nextHit && nextHeight > m_playerY + 0.55f) ||
                                 blockBlocksMove(nextX, m_playerY, nextZ);
            if (!blocked) {
                m_playerX = nextX;
                m_playerZ = nextZ;
                if (m_grounded) {
                    m_walkPhase += dt * speed * 2.4f;
                }
            }
        }
    }

    const bool tab = focused && keyDown(VK_TAB);
    if (tab && !m_tabHeld) {
        m_inventoryOpen = !m_inventoryOpen;
    }
    m_tabHeld = tab;
    for (int i = 0; i < 6; ++i) {
        const bool held = focused && keyDown('1' + i);
        if (held && !m_hotbarHeld[i]) {
            m_hotbar = i;
            m_aiming = m_looking && m_hotbarId[m_hotbar] == 1;
        }
        m_hotbarHeld[i] = held;
    }

    const bool walking = moving && m_grounded && focused;
    if (walking && !m_walkingSound) {
        playSoundFile(L"walking-sound.mp3", L"walk", true, 2, m_playerX, m_playerY, m_playerZ, false);
        m_walkingSound = true;
    } else if (!walking && m_walkingSound) {
        stopSound(L"walk");
        m_walkingSound = false;
    }

    if (jump && !m_jumpHeld && m_grounded) {
        m_velY = kJumpSpeed;
        m_grounded = false;
    }
    m_jumpHeld = jump;

    m_velY -= kGravity * dt;
    m_playerY += m_velY * dt;

    float groundHeight = 0.0f;
    const bool groundHit = groundAt(m_playerX, m_playerZ, groundHeight);
    if (groundHit && m_playerY <= groundHeight) {
        m_playerY = groundHeight;
        m_velY = 0.0f;
        m_grounded = true;
    } else if (m_grounded && groundHit && m_velY <= 0.0f && m_playerY - groundHeight < 0.35f) {
        m_playerY = groundHeight;
        m_velY = 0.0f;
    } else {
        m_grounded = false;
    }

    if (!m_grounded) {
        if (!m_falling) {
            m_falling = true;
            m_fallStart = m_playerY;
        } else if (m_playerY > m_fallStart) {
            m_fallStart = m_playerY;
        }
        if (m_playerY < -30.0f) {
            hurtPlayer(100.0f);
        }
    } else if (m_falling) {
        const float drop = m_fallStart - m_playerY;
        if (drop > 3.0f) {
            hurtPlayer((drop - 3.0f) * 14.0f);
        }
        m_falling = false;
    }
}

void GameWindow::setMouseLock(bool locked) {
    m_mouseLocked = locked;
    if (!m_hwnd) {
        return;
    }
    if (locked) {
        RECT client{};
        GetClientRect(m_hwnd, &client);
        POINT topLeft{client.left, client.top};
        POINT bottomRight{client.right, client.bottom};
        ClientToScreen(m_hwnd, &topLeft);
        ClientToScreen(m_hwnd, &bottomRight);
        RECT clip{topLeft.x, topLeft.y, bottomRight.x, bottomRight.y};
        ClipCursor(&clip);
        m_lookCursor.x = (topLeft.x + bottomRight.x) / 2;
        m_lookCursor.y = (topLeft.y + bottomRight.y) / 2;
        SetCursorPos(m_lookCursor.x, m_lookCursor.y);
        if (!m_looking) {
            ShowCursor(FALSE);
        }
    } else {
        ClipCursor(nullptr);
        if (!m_looking) {
            ShowCursor(TRUE);
        }
    }
}

void GameWindow::writePlayerModel() {
    PlayerPose pose{};
    pose.x = m_playerX;
    pose.y = m_playerY;
    pose.z = m_playerZ;
    pose.yaw = m_yaw;
    pose.heightScale = playerHeight() / kPlayerHeight;
    pose.walkPhase = m_walkPhase;
    pose.moveBlend = m_moveBlend;
    pose.crouching = m_crouching;
    pose.grounded = m_grounded;
    pose.digBlend = m_digTime > 0.0f ? 1.0f : 0.0f;
    pose.digPhase = m_digPhase;

    Vertex verts[kPlayerVertexCapacity];
    m_playerCount = buildPlayerMesh(pose, verts, kPlayerVertexCapacity);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts, sizeof(Vertex) * m_playerCount);
        m_context->Unmap(m_playerVB.Get(), 0);
    }
}

void GameWindow::uploadTerrain() {
    if (!m_floorVB || !m_floorIB) {
        return;
    }
    if (m_terrainVerts.size() < kTerrainVertexCapacity) {
        m_terrainVerts.resize(kTerrainVertexCapacity);
    }
    if (m_terrainIndices.size() < kTerrainIndexCapacity) {
        m_terrainIndices.resize(kTerrainIndexCapacity);
    }
    unsigned vertexCount = 0;
    unsigned indexCount = 0;
    terrainBuildMesh(m_terrainVerts.data(), m_terrainIndices.data(), vertexCount, indexCount);
    m_floorIndexCount = indexCount;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_context->Map(m_floorVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, m_terrainVerts.data(), sizeof(Vertex) * vertexCount);
        m_context->Unmap(m_floorVB.Get(), 0);
    }
    if (SUCCEEDED(m_context->Map(m_floorIB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, m_terrainIndices.data(), sizeof(std::uint32_t) * indexCount);
        m_context->Unmap(m_floorIB.Get(), 0);
    }
}

void GameWindow::useSelected() {
    if (m_inventoryOpen) {
        return;
    }
    if (m_hotbarId[m_hotbar] == 1) {
        fireRifle();
        return;
    }
    if (m_hotbarId[m_hotbar] == 2) {
        throwGrenade();
        return;
    }
    if (m_hotbarId[m_hotbar] == 3) {
        digShovel();
        return;
    }
    if (m_hotbarId[m_hotbar] == 4) {
        placeBlock();
    }
}

void blockAxes(float yaw, float& rightX, float& rightZ, float& forwardX, float& forwardZ) {
    rightX = std::cos(yaw);
    rightZ = -std::sin(yaw);
    forwardX = std::sin(yaw);
    forwardZ = std::cos(yaw);
}

void blockCorners(const PlaceBlock& block, float out[8][3]) {
    float rightX, rightZ, forwardX, forwardZ;
    blockAxes(block.yaw, rightX, rightZ, forwardX, forwardZ);
    const float hw = kBlockWidth * 0.5f;
    const float hd = kBlockDepth * 0.5f;
    const float y0 = block.y;
    const float y1 = block.y + kBlockHeight;
    int i = 0;
    for (int yi = 0; yi < 2; ++yi) {
        const float y = yi == 0 ? y0 : y1;
        for (int zi = -1; zi <= 1; zi += 2) {
            for (int xi = -1; xi <= 1; xi += 2) {
                out[i][0] = block.x + rightX * hw * static_cast<float>(xi) + forwardX * hd * static_cast<float>(zi);
                out[i][1] = y;
                out[i][2] = block.z + rightZ * hw * static_cast<float>(xi) + forwardZ * hd * static_cast<float>(zi);
                ++i;
            }
        }
    }
}

bool GameWindow::pointInBlock(const PlaceBlock& block, float x, float y, float z) const {
    if (y < block.y - 0.02f || y > block.y + kBlockHeight + 0.02f) {
        return false;
    }
    float rightX, rightZ, forwardX, forwardZ;
    blockAxes(block.yaw, rightX, rightZ, forwardX, forwardZ);
    const float dx = x - block.x;
    const float dz = z - block.z;
    const float localX = dx * rightX + dz * rightZ;
    const float localZ = dx * forwardX + dz * forwardZ;
    return std::fabs(localX) <= kBlockWidth * 0.5f && std::fabs(localZ) <= kBlockDepth * 0.5f;
}

bool GameWindow::groundAt(float x, float z, float& height) const {
    const TerrainSupport terrain = terrainSupport(x, z);
    bool hit = terrain.hit;
    height = terrain.hit ? terrain.height : -1000.0f;
    for (const PlaceBlock& block : m_blocks) {
        if (pointInBlock(block, x, block.y + kBlockHeight * 0.5f, z)) {
            const float top = block.y + kBlockHeight;
            if (!hit || top > height) {
                height = top;
                hit = true;
            }
        }
    }
    return hit;
}

bool GameWindow::blockBlocksMove(float x, float feetY, float z) const {
    const float head = feetY + playerHeight();
    for (const PlaceBlock& block : m_blocks) {
        if (feetY >= block.y + kBlockHeight - 0.04f) {
            continue;
        }
        if (head <= block.y + 0.02f) {
            continue;
        }
        if (feetY + 0.55f >= block.y + kBlockHeight) {
            continue;
        }
        float rightX, rightZ, forwardX, forwardZ;
        blockAxes(block.yaw, rightX, rightZ, forwardX, forwardZ);
        const float dx = x - block.x;
        const float dz = z - block.z;
        const float localX = dx * rightX + dz * rightZ;
        const float localZ = dx * forwardX + dz * forwardZ;
        if (std::fabs(localX) < kBlockWidth * 0.5f + kPlayerHalf &&
            std::fabs(localZ) < kBlockDepth * 0.5f + kPlayerHalf) {
            return true;
        }
    }
    return false;
}

void GameWindow::destroyBlocksNear(float x, float y, float z, float radius) {
    const float radiusSq = radius * radius;
    for (std::size_t i = 0; i < m_blocks.size();) {
        const float dx = m_blocks[i].x - x;
        const float dy = (m_blocks[i].y + kBlockHeight * 0.5f) - y;
        const float dz = m_blocks[i].z - z;
        if (dx * dx + dy * dy + dz * dz <= radiusSq) {
            m_blocks.erase(m_blocks.begin() + static_cast<long long>(i));
        } else {
            ++i;
        }
    }
}

void GameWindow::updateBlockPreview() {
    m_blockPreview = false;
    if (m_hotbarId[m_hotbar] != 4 || m_inventoryOpen) {
        return;
    }
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    float hitX = ox + dx * 2.4f;
    float hitY = oy + dy * 2.4f;
    float hitZ = oz + dz * 2.4f;
    bool hit = false;
    for (float t = 0.35f; t <= 6.0f; t += 0.08f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        float ground = 0.0f;
        const bool groundHit = groundAt(x, z, ground);
        bool inside = false;
        for (const PlaceBlock& block : m_blocks) {
            if (pointInBlock(block, x, y, z)) {
                inside = true;
                break;
            }
        }
        if (inside || (groundHit && y <= ground + 0.06f)) {
            hitX = x;
            hitY = groundHit ? ground : y;
            hitZ = z;
            hit = true;
            break;
        }
    }
    if (!hit) {
        float ground = 0.0f;
        if (groundAt(hitX, hitZ, ground)) {
            hitY = ground;
            hit = true;
        }
    }
    if (!hit) {
        return;
    }
    const float snap = 0.25f;
    m_previewX = std::floor(hitX / snap + 0.5f) * snap;
    m_previewZ = std::floor(hitZ / snap + 0.5f) * snap;
    float ground = 0.0f;
    m_previewY = groundAt(m_previewX, m_previewZ, ground) ? ground : hitY;
    m_previewYaw = m_yaw;
    m_blockPreview = true;
}

void GameWindow::placeBlock() {
    updateBlockPreview();
    if (!m_blockPreview || m_blocks.size() >= kMaxBlocks) {
        return;
    }
    for (const PlaceBlock& block : m_blocks) {
        const float dx = block.x - m_previewX;
        const float dy = block.y - m_previewY;
        const float dz = block.z - m_previewZ;
        if (dx * dx + dy * dy + dz * dz < 0.0025f) {
            return;
        }
    }
    PlaceBlock placed{m_previewX, m_previewY, m_previewZ, m_previewYaw};
    m_blocks.push_back(placed);
    sendBlock(placed.x, placed.y, placed.z, placed.yaw);
}

void GameWindow::writeBlocks() {
    std::vector<Vertex> verts(kBlockVertexCapacity);
    unsigned count = 0;
    auto tri = [&](const float a[3], const float b[3], const float c[3], float r, float g, float bcol) {
        if (count + 3 > kBlockVertexCapacity) {
            return;
        }
        verts[count++] = {a[0], a[1], a[2], r, g, bcol};
        verts[count++] = {b[0], b[1], b[2], r, g, bcol};
        verts[count++] = {c[0], c[1], c[2], r, g, bcol};
    };
    auto box = [&](const PlaceBlock& block) {
        float c[8][3];
        blockCorners(block, c);
        const int faces[6][4] = {
            {4, 5, 7, 6},
            {0, 2, 3, 1},
            {0, 1, 5, 4},
            {2, 6, 7, 3},
            {0, 4, 6, 2},
            {1, 3, 7, 5},
        };
        const float colors[6][3] = {
            {0.70f, 0.54f, 0.32f},
            {0.38f, 0.28f, 0.16f},
            {0.58f, 0.44f, 0.26f},
            {0.52f, 0.38f, 0.22f},
            {0.55f, 0.41f, 0.24f},
            {0.50f, 0.36f, 0.20f},
        };
        for (int f = 0; f < 6; ++f) {
            tri(c[faces[f][0]], c[faces[f][1]], c[faces[f][2]], colors[f][0], colors[f][1], colors[f][2]);
            tri(c[faces[f][0]], c[faces[f][2]], c[faces[f][3]], colors[f][0], colors[f][1], colors[f][2]);
        }
    };
    for (const PlaceBlock& block : m_blocks) {
        box(block);
    }
    m_blockCount = count;
    if (count > 0) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_blockVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, verts.data(), sizeof(Vertex) * count);
            m_context->Unmap(m_blockVB.Get(), 0);
        }
    }

    Vertex outline[kOutlineVertexCapacity];
    unsigned outlineCount = 0;
    if (m_blockPreview) {
        PlaceBlock preview{m_previewX, m_previewY, m_previewZ, m_previewYaw};
        float c[8][3];
        blockCorners(preview, c);
        const int edges[12][2] = {
            {0, 1}, {1, 3}, {3, 2}, {2, 0},
            {4, 5}, {5, 7}, {7, 6}, {6, 4},
            {0, 4}, {1, 5}, {2, 6}, {3, 7},
        };
        for (int e = 0; e < 12; ++e) {
            const float* a = c[edges[e][0]];
            const float* b = c[edges[e][1]];
            outline[outlineCount++] = {a[0], a[1] + 0.01f, a[2], 0.95f, 0.92f, 0.35f};
            outline[outlineCount++] = {b[0], b[1] + 0.01f, b[2], 0.95f, 0.92f, 0.35f};
        }
    }
    m_outlineCount = outlineCount;
    if (outlineCount > 0) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_outlineVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, outline, sizeof(Vertex) * outlineCount);
            m_context->Unmap(m_outlineVB.Get(), 0);
        }
    }
}

void GameWindow::fireRifle() {
    if (m_bolt > 0.0f) {
        return;
    }
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    const float sx = ox + dx * 1.4f;
    const float sy = oy + dy * 1.4f;
    const float sz = oz + dz * 1.4f;
    const float vx = dx * 82.0f;
    const float vy = dy * 82.0f;
    const float vz = dz * 82.0f;
    spawnShot(m_playerId, sx, sy, sz, vx, vy, vz);
    m_bolt = 1.15f;
    playSoundFile(L"pistol-shot.mp3", L"shot", false, 1, m_playerX, m_playerY, m_playerZ, false);
    sendShot(sx, sy, sz, vx, vy, vz);
}

void GameWindow::aimRay(float& ox, float& oy, float& oz, float& dx, float& dy, float& dz) const {
    const float pitchSin = std::sin(m_pitch);
    const float pitchCos = std::cos(m_pitch);
    const float yawSin = std::sin(m_yaw);
    const float yawCos = std::cos(m_yaw);
    const float lookX = yawSin * pitchCos;
    const float lookY = pitchSin;
    const float lookZ = yawCos * pitchCos;
    const float rightX = yawCos;
    const float rightZ = -yawSin;
    const float shoulderY = m_playerY + playerHeight() * 0.82f;
    const float shoulderBack = m_aiming ? 1.15f : kShoulderBack;
    const float shoulderRight = m_aiming ? 0.28f : kShoulderRight;
    ox = m_playerX - lookX * shoulderBack + rightX * shoulderRight;
    oy = shoulderY - lookY * shoulderBack + kShoulderLift;
    oz = m_playerZ - lookZ * shoulderBack + rightZ * shoulderRight;
    const TerrainSupport eyeGround = terrainSupport(ox, oz);
    const float eyeFloor = eyeGround.hit ? eyeGround.height + 0.12f : 0.12f;
    if (oy < eyeFloor) {
        oy = eyeFloor;
    }
    const float tx = m_playerX + lookX * 4.0f;
    const float ty = shoulderY + lookY * 4.0f;
    const float tz = m_playerZ + lookZ * 4.0f;
    dx = tx - ox;
    dy = ty - oy;
    dz = tz - oz;
    const float length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (length > 0.001f) {
        dx /= length;
        dy /= length;
        dz /= length;
    }
}

void GameWindow::digShovel() {
    if (m_bolt > 0.0f || m_digTime > 0.0f || m_health <= 0.0f) {
        return;
    }
    float ox, oy, oz, dx, dy, dz;
    aimRay(ox, oy, oz, dx, dy, dz);
    float hitX = ox + dx * 2.2f;
    float hitY = oy + dy * 2.2f;
    float hitZ = oz + dz * 2.2f;
    bool hit = false;
    for (float t = 0.4f; t <= 3.2f; t += 0.12f) {
        const float x = ox + dx * t;
        const float y = oy + dy * t;
        const float z = oz + dz * t;
        const TerrainSupport ground = terrainSupport(x, z);
        if (ground.hit && y <= ground.height + 0.08f) {
            hitX = x;
            hitY = ground.height;
            hitZ = z;
            hit = true;
            break;
        }
    }
    if (!hit) {
        const TerrainSupport ground = terrainSupport(hitX, hitZ);
        if (ground.hit) {
            hitY = ground.height;
        }
    }
    m_digX = hitX;
    m_digY = hitY;
    m_digZ = hitZ;
    m_digTime = 9.0f;
    m_digPhase = 0.0f;
    playSoundFile(L"dirt_digging.mp3", L"dig", true, 0, hitX, hitY, hitZ, false);
}

void GameWindow::updateDig(float dt) {
    if (m_digTime <= 0.0f) {
        return;
    }
    m_digTime -= dt;
    m_digPhase += dt * 7.0f;
    if (m_digTime <= 0.0f) {
        m_digTime = 0.0f;
        terrainExplode(m_digX, m_digY, m_digZ, 2.0f, 64.0f);
        destroyBlocksNear(m_digX, m_digY, m_digZ, 2.0f);
        spawnDigDirt(m_digX, m_digY + 0.08f, m_digZ);
        sendWorldEvent(1, m_digX, m_digY, m_digZ);
        stopSound(L"dig");
    }
}

void GameWindow::hurtPlayer(float amount) {
    if (m_health <= 0.0f || amount <= 0.0f) {
        return;
    }
    m_health -= amount;
    if (m_health <= 0.0f) {
        m_health = 0.0f;
        playSoundFile(L"death_sound.mp3", L"death", false, 0, m_playerX, m_playerY, m_playerZ, true);
        respawnPlayer();
    }
}

void GameWindow::respawnPlayer() {
    m_playerX = 0.0f;
    m_playerZ = 14.0f;
    float spawnHeight = 0.0f;
    m_playerY = groundAt(m_playerX, m_playerZ, spawnHeight) ? spawnHeight : 0.0f;
    m_velY = 0.0f;
    m_health = 100.0f;
    m_legSlow = 0.0f;
    m_falling = false;
    m_digTime = 0.0f;
    stopSound(L"dig");
}

void GameWindow::throwGrenade() {
    if (m_hotbarId[m_hotbar] != 2 || m_hotbarCount[m_hotbar] <= 0) {
        return;
    }

    int slot = -1;
    for (int i = 0; i < 8; ++i) {
        if (!m_nadeLive[i]) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return;
    }

    const float pitchSin = std::sin(m_pitch);
    const float pitchCos = std::cos(m_pitch);
    const float yawSin = std::sin(m_yaw);
    const float yawCos = std::cos(m_yaw);
    m_nadeLive[slot] = true;
    m_nadeX[slot] = m_playerX + yawSin * 0.6f;
    m_nadeY[slot] = m_playerY + playerHeight() * 0.7f;
    m_nadeZ[slot] = m_playerZ + yawCos * 0.6f;
    m_nadeVX[slot] = yawSin * pitchCos * 12.0f;
    m_nadeVY[slot] = pitchSin * 12.0f + 3.2f;
    m_nadeVZ[slot] = yawCos * pitchCos * 12.0f;
    m_nadeFuse[slot] = 5.0f;
    m_nadeArmed[slot] = false;
    m_nadeLanded[slot] = false;
    --m_hotbarCount[m_hotbar];
}

void GameWindow::updateGrenades(float dt) {
    for (int i = 0; i < 8; ++i) {
        if (!m_nadeLive[i]) {
            continue;
        }
        m_nadeVY[i] -= kGravity * dt;
        m_nadeX[i] += m_nadeVX[i] * dt;
        m_nadeY[i] += m_nadeVY[i] * dt;
        m_nadeZ[i] += m_nadeVZ[i] * dt;
        m_nadeFuse[i] -= dt;
        if (m_nadeFuse[i] < 4.85f) {
            m_nadeArmed[i] = true;
        }

        float groundHeight = 0.0f;
        const bool groundHit = groundAt(m_nadeX[i], m_nadeZ[i], groundHeight);
        const bool nearGround = groundHit && m_nadeY[i] <= groundHeight + 0.16f && m_nadeY[i] >= groundHeight - 0.05f;
        if (m_nadeArmed[i] && nearGround) {
            m_nadeY[i] = groundHeight + 0.12f;
            if (m_nadeVY[i] < -1.2f) {
                m_nadeVY[i] = -m_nadeVY[i] * 0.32f;
            } else {
                m_nadeVY[i] = 0.0f;
            }
            float leftH = 0.0f, rightH = 0.0f, backH = 0.0f, frontH = 0.0f;
            const bool leftHit = groundAt(m_nadeX[i] - 0.18f, m_nadeZ[i], leftH);
            const bool rightHit = groundAt(m_nadeX[i] + 0.18f, m_nadeZ[i], rightH);
            const bool backHit = groundAt(m_nadeX[i], m_nadeZ[i] - 0.18f, backH);
            const bool frontHit = groundAt(m_nadeX[i], m_nadeZ[i] + 0.18f, frontH);
            if (leftHit && rightHit) {
                m_nadeVX[i] += (leftH - rightH) * 8.0f * dt;
            }
            if (backHit && frontHit) {
                m_nadeVZ[i] += (backH - frontH) * 8.0f * dt;
            }
            m_nadeVX[i] *= 0.985f;
            m_nadeVZ[i] *= 0.985f;
            if (!m_nadeLanded[i]) {
                playSoundFile(L"grenade landing.mp3", L"land", false, 0, m_nadeX[i], m_nadeY[i], m_nadeZ[i], true);
                m_nadeLanded[i] = true;
            }
        }
        if (m_nadeFuse[i] <= 0.0f || m_nadeY[i] < -40.0f) {
            const float blastY = groundHit ? groundHeight : m_nadeY[i];
            terrainExplode(m_nadeX[i], blastY, m_nadeZ[i], 2.0f, 64.0f);
            destroyBlocksNear(m_nadeX[i], blastY, m_nadeZ[i], 2.0f);
            sendWorldEvent(1, m_nadeX[i], blastY, m_nadeZ[i]);
            const float blastDx = m_playerX - m_nadeX[i];
            const float blastDy = (m_playerY + 0.5f) - blastY;
            const float blastDz = m_playerZ - m_nadeZ[i];
            const float blastDist = std::sqrt(blastDx * blastDx + blastDy * blastDy + blastDz * blastDz);
            if (blastDist < 4.0f) {
                hurtPlayer(55.0f * (1.0f - blastDist / 4.0f));
            }
            spawnBlast(m_nadeX[i], blastY + 0.2f, m_nadeZ[i]);
            playSoundFile(L"granade_entity_explosion.mp3", L"boom", false, 0, m_nadeX[i], m_nadeY[i], m_nadeZ[i], true);
            m_nadeLive[i] = false;
        }
    }
}

int GameWindow::spawnShot(int owner, float x, float y, float z, float vx, float vy, float vz) {
    int slot = -1;
    for (int i = 0; i < 12; ++i) {
        if (!m_shotLive[i]) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        return -1;
    }
    m_shotLive[slot] = true;
    m_shotOwner[slot] = owner;
    m_shotX[slot] = x;
    m_shotY[slot] = y;
    m_shotZ[slot] = z;
    m_shotVX[slot] = vx;
    m_shotVY[slot] = vy;
    m_shotVZ[slot] = vz;
    m_shotLife[slot] = 2.5f;
    return slot;
}

bool GameWindow::segmentHitsPlayer(float x0, float y0, float z0, float x1, float y1, float z1, float px, float py, float pz, float yaw, float heightScale, int& part, float& hitX, float& hitY, float& hitZ) const {
    const float yawCos = std::cos(yaw);
    const float yawSin = std::sin(yaw);
    auto toLocal = [&](float wx, float wy, float wz, float& lx, float& ly, float& lz) {
        const float dx = wx - px;
        const float dz = wz - pz;
        lx = dx * yawCos - dz * yawSin;
        lz = dx * yawSin + dz * yawCos;
        ly = heightScale > 0.001f ? (wy - py) / heightScale : (wy - py);
    };
    float lx0, ly0, lz0, lx1, ly1, lz1;
    toLocal(x0, y0, z0, lx0, ly0, lz0);
    toLocal(x1, y1, z1, lx1, ly1, lz1);
    const float dx = lx1 - lx0;
    const float dy = ly1 - ly0;
    const float dz = lz1 - lz0;

    auto segmentAabbT = [&](float minX, float minY, float minZ, float maxX, float maxY, float maxZ) {
        float tmin = 0.0f;
        float tmax = 1.0f;
        auto clip = [&](float origin, float delta, float minBound, float maxBound) {
            if (std::fabs(delta) < 0.00001f) {
                return origin >= minBound && origin <= maxBound;
            }
            float t1 = (minBound - origin) / delta;
            float t2 = (maxBound - origin) / delta;
            if (t1 > t2) {
                const float swap = t1;
                t1 = t2;
                t2 = swap;
            }
            if (t1 > tmin) {
                tmin = t1;
            }
            if (t2 < tmax) {
                tmax = t2;
            }
            return tmin <= tmax;
        };
        if (!clip(lx0, dx, minX, maxX) || !clip(ly0, dy, minY, maxY) || !clip(lz0, dz, minZ, maxZ)) {
            return -1.0f;
        }
        return tmin;
    };
    auto segmentSphereT = [&](float cx, float cy, float cz, float radius) {
        const float ox = lx0 - cx;
        const float oy = ly0 - cy;
        const float oz = lz0 - cz;
        const float a = dx * dx + dy * dy + dz * dz;
        const float b = 2.0f * (ox * dx + oy * dy + oz * dz);
        const float c = ox * ox + oy * oy + oz * oz - radius * radius;
        if (a < 0.0000001f) {
            return c <= 0.0f ? 0.0f : -1.0f;
        }
        const float disc = b * b - 4.0f * a * c;
        if (disc < 0.0f) {
            return -1.0f;
        }
        const float root = std::sqrt(disc);
        float t = (-b - root) / (2.0f * a);
        if (t < 0.0f) {
            t = (-b + root) / (2.0f * a);
        }
        if (t < 0.0f || t > 1.0f) {
            return -1.0f;
        }
        return t;
    };

    float bestT = 2.0f;
    int bestPart = 0;
    auto consider = [&](float t, int hitPart) {
        if (t >= 0.0f && t < bestT) {
            bestT = t;
            bestPart = hitPart;
        }
    };
    consider(segmentSphereT(0.0f, 0.92f, 0.01f, 0.13f), 1);
    consider(segmentAabbT(-0.20f, 0.48f, -0.16f, 0.20f, 0.84f, 0.16f), 0);
    consider(segmentAabbT(-0.28f, 0.40f, -0.10f, -0.14f, 0.78f, 0.10f), 0);
    consider(segmentAabbT(0.14f, 0.40f, -0.10f, 0.28f, 0.78f, 0.10f), 0);
    consider(segmentAabbT(-0.18f, 0.00f, -0.12f, -0.02f, 0.50f, 0.14f), 2);
    consider(segmentAabbT(0.02f, 0.00f, -0.12f, 0.18f, 0.50f, 0.14f), 2);
    if (bestT > 1.0f) {
        return false;
    }
    const float localX = lx0 + dx * bestT;
    const float localY = ly0 + dy * bestT;
    const float localZ = lz0 + dz * bestT;
    hitX = px + localX * yawCos + localZ * yawSin;
    hitY = py + localY * heightScale;
    hitZ = pz - localX * yawSin + localZ * yawCos;
    part = bestPart;
    return true;
}

void GameWindow::updateShots(float dt) {
    if (m_bolt > 0.0f) {
        m_bolt -= dt;
    }
    for (int i = 0; i < 12; ++i) {
        if (!m_shotLive[i]) {
            continue;
        }
        const float oldX = m_shotX[i];
        const float oldY = m_shotY[i];
        const float oldZ = m_shotZ[i];
        m_shotVY[i] -= 1.5f * dt;
        m_shotX[i] += m_shotVX[i] * dt;
        m_shotY[i] += m_shotVY[i] * dt;
        m_shotZ[i] += m_shotVZ[i] * dt;
        m_shotLife[i] -= dt;
        float groundHeight = 0.0f;
        const bool groundHit = groundAt(m_shotX[i], m_shotZ[i], groundHeight);
        bool hitBlock = false;
        for (const PlaceBlock& block : m_blocks) {
            if (pointInBlock(block, m_shotX[i], m_shotY[i], m_shotZ[i])) {
                hitBlock = true;
                break;
            }
        }
        bool hitPlayer = false;
        if (m_shotOwner[i] == m_playerId) {
            for (int remote = 0; remote < 8; ++remote) {
                if (!m_remoteLive[remote] || m_remoteId[remote] == m_playerId || m_remoteHealth[remote] <= 0.0f) {
                    continue;
                }
                int part = 0;
                float hitX = m_shotX[i];
                float hitY = m_shotY[i];
                float hitZ = m_shotZ[i];
                if (segmentHitsPlayer(oldX, oldY, oldZ, m_shotX[i], m_shotY[i], m_shotZ[i], m_remoteX[remote], m_remoteY[remote], m_remoteZ[remote], m_remoteYaw[remote], 1.0f, part, hitX, hitY, hitZ)) {
                    const float damage = part == 1 ? 80.0f : 28.0f;
                    sendDamage(m_remoteId[remote], damage, part, hitX, hitY, hitZ);
                    m_remoteHealth[remote] -= damage;
                    if (m_remoteHealth[remote] < 0.0f) {
                        m_remoteHealth[remote] = 0.0f;
                    }
                    spawnBlood(hitX, hitY, hitZ);
                    playSoundFile(L"minecraft_hit_soundmp3converter_WmKv8sp.mp3", L"hit", false, 1, m_playerX, m_playerY, m_playerZ, true);
                    m_hitMarker = 0.18f;
                    hitPlayer = true;
                    break;
                }
            }
        }
        if (m_shotLife[i] <= 0.0f || m_shotY[i] < -40.0f || hitBlock || hitPlayer || (groundHit && m_shotY[i] <= groundHeight)) {
            m_shotLive[i] = false;
            m_shotOwner[i] = 0;
        }
    }
}

void GameWindow::writeGrenades() {
    Vertex verts[1024];
    unsigned count = 0;
    auto tri = [&](float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2, float r, float g, float b) {
        if (count + 3 > 1024) {
            return;
        }
        verts[count++] = {x0, y0, z0, r, g, b};
        verts[count++] = {x1, y1, z1, r, g, b};
        verts[count++] = {x2, y2, z2, r, g, b};
    };
    auto ball = [&](float x, float y, float z, float s, float r, float g, float b) {
        tri(x, y + s, z, x + s, y, z, x, y, z + s, r, g, b);
        tri(x, y + s, z, x, y, z + s, x - s, y, z, r, g, b);
        tri(x, y + s, z, x - s, y, z, x, y, z - s, r, g, b);
        tri(x, y + s, z, x, y, z - s, x + s, y, z, r, g, b);
        tri(x, y - s, z, x, y, z + s, x + s, y, z, r, g, b);
        tri(x, y - s, z, x - s, y, z, x, y, z + s, r, g, b);
        tri(x, y - s, z, x, y, z - s, x - s, y, z, r, g, b);
        tri(x, y - s, z, x + s, y, z, x, y, z - s, r, g, b);
    };
    for (int i = 0; i < 8; ++i) {
        if (!m_nadeLive[i]) {
            continue;
        }
        const float x = m_nadeX[i];
        const float y = m_nadeY[i];
        const float z = m_nadeZ[i];
        ball(x, y, z, 0.12f, 0.18f, 0.22f, 0.16f);
    }

    const float yawSin = std::sin(m_yaw);
    const float yawCos = std::cos(m_yaw);
    const float handX = m_playerX + yawCos * 0.28f + yawSin * 0.18f;
    const float handY = m_playerY + playerHeight() * 0.58f;
    const float handZ = m_playerZ - yawSin * 0.28f + yawCos * 0.18f;
    if (m_hotbarId[m_hotbar] == 2 && m_hotbarCount[m_hotbar] > 0) {
        ball(handX, handY, handZ, 0.10f, 0.18f, 0.28f, 0.16f);
    }
    if (m_hotbarId[m_hotbar] == 1) {
        const float tipX = handX + yawSin * 0.72f;
        const float tipZ = handZ + yawCos * 0.72f;
        const float backX = handX - yawSin * 0.28f;
        const float backZ = handZ - yawCos * 0.28f;
        tri(backX, handY, backZ, tipX, handY + 0.03f, tipZ, tipX, handY - 0.03f, tipZ, 0.28f, 0.18f, 0.10f);
        tri(backX, handY, backZ, tipX, handY - 0.03f, tipZ, backX, handY - 0.04f, backZ, 0.22f, 0.14f, 0.08f);
        ball(tipX, handY, tipZ, 0.025f, 0.35f, 0.35f, 0.36f);
    }
    if (m_hotbarId[m_hotbar] == 3) {
        const float tipX = handX + yawSin * 0.55f;
        const float tipZ = handZ + yawCos * 0.55f;
        tri(handX, handY, handZ, tipX, handY - 0.02f, tipZ, tipX + yawCos * 0.08f, handY - 0.08f, tipZ - yawSin * 0.08f, 0.45f, 0.32f, 0.16f);
        tri(tipX, handY - 0.02f, tipZ, tipX + yawSin * 0.12f, handY - 0.10f, tipZ + yawCos * 0.12f, tipX - yawCos * 0.08f, handY - 0.08f, tipZ + yawSin * 0.08f, 0.55f, 0.56f, 0.58f);
    }
    if (m_hotbarId[m_hotbar] == 4) {
        const float hx = kBlockWidth * 0.12f;
        const float hy = kBlockHeight * 0.45f;
        const float hz = kBlockDepth * 0.12f;
        tri(handX - hx, handY + hy, handZ - hz, handX + hx, handY + hy, handZ - hz, handX + hx, handY + hy, handZ + hz, 0.62f, 0.48f, 0.28f);
        tri(handX - hx, handY + hy, handZ - hz, handX + hx, handY + hy, handZ + hz, handX - hx, handY + hy, handZ + hz, 0.62f, 0.48f, 0.28f);
        tri(handX - hx, handY - hy, handZ + hz, handX + hx, handY - hy, handZ + hz, handX + hx, handY + hy, handZ + hz, 0.50f, 0.36f, 0.20f);
        tri(handX - hx, handY - hy, handZ + hz, handX + hx, handY + hy, handZ + hz, handX - hx, handY + hy, handZ + hz, 0.50f, 0.36f, 0.20f);
    }
    for (int i = 0; i < 12; ++i) {
        if (m_shotLive[i]) {
            ball(m_shotX[i], m_shotY[i], m_shotZ[i], 0.035f, 0.85f, 0.72f, 0.28f);
        }
    }
    m_grenadeCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (count > 0 && SUCCEEDED(m_context->Map(m_grenadeVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts, sizeof(Vertex) * count);
        m_context->Unmap(m_grenadeVB.Get(), 0);
    }
}

void GameWindow::setSoundVolume(const wchar_t* alias, int category, float x, float y, float z, bool keepAudible) {
    const float dx = x - m_playerX;
    const float dy = y - m_playerY;
    const float dz = z - m_playerZ;
    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
    float atten = 1.0f / (1.0f + dist * 0.14f);
    if (keepAudible && atten < 0.35f) {
        atten = 0.35f;
    }
    float categoryVol = static_cast<float>(m_volGeneral) / 100.0f;
    if (category == 1) {
        categoryVol *= static_cast<float>(m_volFirearms) / 100.0f;
    } else if (category == 2) {
        categoryVol *= static_cast<float>(m_volWalking) / 100.0f;
    }
    int volume = static_cast<int>(categoryVol * atten * 1000.0f);
    if (volume < 0) {
        volume = 0;
    }
    if (volume > 1000) {
        volume = 1000;
    }
    wchar_t command[96] = {};
    swprintf_s(command, L"setaudio %s volume to %d", alias, volume);
    mciSendStringW(command, nullptr, 0, nullptr);
}

void GameWindow::playSoundFile(const wchar_t* file, const wchar_t* alias, bool loop, int category, float x, float y, float z, bool keepAudible) {
    wchar_t exe[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    wchar_t* slash = wcsrchr(exe, L'\\');
    if (slash) {
        slash[1] = L'\0';
    }
    wchar_t path[MAX_PATH] = {};
    swprintf_s(path, L"%ssounds\\%s", exe, file);

    wchar_t command[512] = {};
    swprintf_s(command, L"close %s", alias);
    mciSendStringW(command, nullptr, 0, nullptr);
    swprintf_s(command, L"open \"%s\" type mpegvideo alias %s", path, alias);
    if (mciSendStringW(command, nullptr, 0, nullptr) != 0) {
        return;
    }
    setSoundVolume(alias, category, x, y, z, keepAudible);
    swprintf_s(command, loop ? L"play %s repeat" : L"play %s from 0", alias);
    mciSendStringW(command, nullptr, 0, nullptr);
}

void GameWindow::openAudioView() {
    if (m_audioHwnd) {
        ShowWindow(m_audioHwnd, SW_SHOW);
        SetForegroundWindow(m_audioHwnd);
        return;
    }

    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW audioClass{};
        audioClass.cbSize = sizeof(audioClass);
        audioClass.lpfnWndProc = &GameWindow::audioProc;
        audioClass.hInstance = m_instance;
        audioClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        audioClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        audioClass.lpszClassName = L"Project1AudioView";
        RegisterClassExW(&audioClass);
        registered = true;
    }

    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_APPWINDOW,
        L"Project1AudioView",
        L"Audio",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        game.left + 40,
        game.top + 60,
        380,
        240,
        m_hwnd,
        nullptr,
        m_instance,
        this);
    if (m_audioHwnd) {
        ShowWindow(m_audioHwnd, SW_SHOW);
    }
}

LRESULT CALLBACK GameWindow::audioProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_audioHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleAudio(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleAudio(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        const wchar_t* labels[] = {L"General", L"Firearms", L"Walking"};
        const int values[] = {m_volGeneral, m_volFirearms, m_volWalking};
        for (int i = 0; i < 3; ++i) {
            CreateWindowExW(0, L"STATIC", labels[i], WS_CHILD | WS_VISIBLE, 16, 18 + i * 60, 90, 20, hwnd, nullptr, m_instance, nullptr);
            HWND slider = CreateWindowExW(
                0, TRACKBAR_CLASSW, L"",
                WS_CHILD | WS_VISIBLE | TBS_AUTOTICKS,
                110, 14 + i * 60, 230, 32,
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(4001 + i)),
                m_instance, nullptr);
            SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
            SendMessageW(slider, TBM_SETPOS, TRUE, values[i]);
        }
        return 0;
    }
    case WM_HSCROLL: {
        HWND slider = reinterpret_cast<HWND>(lp);
        const int id = GetDlgCtrlID(slider);
        const int pos = static_cast<int>(SendMessageW(slider, TBM_GETPOS, 0, 0));
        if (id == 4001) {
            m_volGeneral = pos;
        } else if (id == 4002) {
            m_volFirearms = pos;
        } else if (id == 4003) {
            m_volWalking = pos;
        }
        if (m_walkingSound) {
            setSoundVolume(L"walk", 2, m_playerX, m_playerY, m_playerZ, false);
        }
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    case WM_DESTROY:
        m_audioHwnd = nullptr;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void GameWindow::stopSound(const wchar_t* alias) {
    wchar_t command[64] = {};
    swprintf_s(command, L"stop %s", alias);
    mciSendStringW(command, nullptr, 0, nullptr);
    swprintf_s(command, L"close %s", alias);
    mciSendStringW(command, nullptr, 0, nullptr);
}

void GameWindow::spawnDigDirt(float x, float y, float z) {
    for (int i = 0; i < 48; ++i) {
        m_blastLife[i] = 0.0f;
    }
    for (int i = 0; i < 8; ++i) {
        const float angle = static_cast<float>(i) * 0.8f;
        m_blastX[i] = x;
        m_blastY[i] = y;
        m_blastZ[i] = z;
        m_blastVX[i] = std::cos(angle) * 0.55f;
        m_blastVY[i] = 1.6f + static_cast<float>(i % 3) * 0.25f;
        m_blastVZ[i] = std::sin(angle) * 0.55f;
        m_blastLife[i] = 0.45f;
        m_blastSize[i] = 0.05f;
        m_blastKind[i] = 1;
    }
}

void GameWindow::spawnBlast(float x, float y, float z) {
    for (int i = 0; i < 48; ++i) {
        m_blastLife[i] = 0.0f;
    }
    m_blastX[0] = x;
    m_blastY[0] = y;
    m_blastZ[0] = z;
    m_blastVX[0] = 0.0f;
    m_blastVY[0] = 1.4f;
    m_blastVZ[0] = 0.0f;
    m_blastLife[0] = 0.45f;
    m_blastSize[0] = 0.35f;
    m_blastKind[0] = 0;

    for (int i = 1; i < 28; ++i) {
        const float angle = static_cast<float>(i) * 0.73f;
        const float lift = 3.2f + static_cast<float>(i % 5) * 0.55f;
        m_blastX[i] = x;
        m_blastY[i] = y;
        m_blastZ[i] = z;
        m_blastVX[i] = std::cos(angle) * (1.2f + static_cast<float>(i % 4) * 0.35f);
        m_blastVY[i] = lift;
        m_blastVZ[i] = std::sin(angle) * (1.2f + static_cast<float>(i % 3) * 0.4f);
        m_blastLife[i] = 0.7f + static_cast<float>(i % 4) * 0.08f;
        m_blastSize[i] = 0.08f + static_cast<float>(i % 3) * 0.03f;
        m_blastKind[i] = 1;
    }
}

void GameWindow::spawnBlood(float x, float y, float z) {
    int spawned = 0;
    for (int i = 0; i < 48 && spawned < 14; ++i) {
        if (m_blastLife[i] > 0.0f) {
            continue;
        }
        const float angle = static_cast<float>(spawned) * 0.91f + 0.4f;
        const float spray = 1.4f + static_cast<float>(spawned % 5) * 0.35f;
        m_blastX[i] = x;
        m_blastY[i] = y;
        m_blastZ[i] = z;
        m_blastVX[i] = std::cos(angle) * spray;
        m_blastVY[i] = 1.8f + static_cast<float>(spawned % 4) * 0.45f;
        m_blastVZ[i] = std::sin(angle) * spray;
        m_blastLife[i] = 0.38f + static_cast<float>(spawned % 3) * 0.08f;
        m_blastSize[i] = 0.035f + static_cast<float>(spawned % 3) * 0.012f;
        m_blastKind[i] = 2;
        ++spawned;
    }
}

void GameWindow::updateBlast(float dt) {
    for (int i = 0; i < 48; ++i) {
        if (m_blastLife[i] <= 0.0f) {
            continue;
        }
        m_blastLife[i] -= dt;
        m_blastVY[i] -= kGravity * dt;
        m_blastX[i] += m_blastVX[i] * dt;
        m_blastY[i] += m_blastVY[i] * dt;
        m_blastZ[i] += m_blastVZ[i] * dt;
        if (m_blastKind[i] == 0) {
            m_blastSize[i] += dt * 4.5f;
        } else {
            const TerrainSupport ground = terrainSupport(m_blastX[i], m_blastZ[i]);
            if (ground.hit && m_blastY[i] < ground.height) {
                m_blastY[i] = ground.height;
                m_blastVY[i] *= -0.25f;
                m_blastVX[i] *= 0.6f;
                m_blastVZ[i] *= 0.6f;
            }
        }
    }
}

void GameWindow::writeBlast() {
    Vertex verts[2048];
    unsigned count = 0;
    auto tri = [&](float x0, float y0, float z0, float x1, float y1, float z1, float x2, float y2, float z2, float r, float g, float b) {
        if (count + 3 > 2048) {
            return;
        }
        verts[count++] = {x0, y0, z0, r, g, b};
        verts[count++] = {x1, y1, z1, r, g, b};
        verts[count++] = {x2, y2, z2, r, g, b};
    };
    for (int i = 0; i < 48; ++i) {
        if (m_blastLife[i] <= 0.0f) {
            continue;
        }
        const float x = m_blastX[i];
        const float y = m_blastY[i];
        const float z = m_blastZ[i];
        const float s = m_blastSize[i];
        float r = 0.38f;
        float g = 0.26f;
        float b = 0.12f;
        if (m_blastKind[i] == 0) {
            r = 1.0f;
            g = 0.45f;
            b = 0.12f;
        } else if (m_blastKind[i] == 2) {
            r = 0.62f;
            g = 0.04f;
            b = 0.05f;
        }
        tri(x, y + s, z, x + s, y, z, x, y, z + s, r, g, b);
        tri(x, y + s, z, x, y, z + s, x - s, y, z, r, g, b);
        tri(x, y + s, z, x - s, y, z, x, y, z - s, r, g, b);
        tri(x, y + s, z, x, y, z - s, x + s, y, z, r, g, b);
        tri(x, y - s, z, x, y, z + s, x + s, y, z, r, g, b);
        tri(x, y - s, z, x - s, y, z, x, y, z + s, r, g, b);
        tri(x, y - s, z, x, y, z - s, x - s, y, z, r, g, b);
        tri(x, y - s, z, x + s, y, z, x, y, z - s, r, g, b);
    }
    m_blastCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (count > 0 && SUCCEEDED(m_context->Map(m_blastVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts, sizeof(Vertex) * count);
        m_context->Unmap(m_blastVB.Get(), 0);
    }
}

void GameWindow::writeHud() {
    Vertex verts[4096];
    unsigned count = 0;
    const float width = static_cast<float>(m_clientW);
    const float height = static_cast<float>(m_clientH);

    auto ndcX = [&](float px) { return px / width * 2.0f - 1.0f; };
    auto ndcY = [&](float py) { return 1.0f - py / height * 2.0f; };
    auto quad = [&](float x, float y, float w, float h, float r, float g, float b) {
        if (count + 6 > 4096) {
            return;
        }
        const float x0 = ndcX(x);
        const float y0 = ndcY(y);
        const float x1 = ndcX(x + w);
        const float y1 = ndcY(y + h);
        verts[count++] = {x0, y0, 0, r, g, b};
        verts[count++] = {x1, y0, 0, r, g, b};
        verts[count++] = {x1, y1, 0, r, g, b};
        verts[count++] = {x0, y0, 0, r, g, b};
        verts[count++] = {x1, y1, 0, r, g, b};
        verts[count++] = {x0, y1, 0, r, g, b};
    };

    const int digits[10][15] = {
        {1,1,1, 1,0,1, 1,0,1, 1,0,1, 1,1,1},
        {0,1,0, 1,1,0, 0,1,0, 0,1,0, 1,1,1},
        {1,1,1, 0,0,1, 1,1,1, 1,0,0, 1,1,1},
        {1,1,1, 0,0,1, 1,1,1, 0,0,1, 1,1,1},
        {1,0,1, 1,0,1, 1,1,1, 0,0,1, 0,0,1},
        {1,1,1, 1,0,0, 1,1,1, 0,0,1, 1,1,1},
        {1,1,1, 1,0,0, 1,1,1, 1,0,1, 1,1,1},
        {1,1,1, 0,0,1, 0,0,1, 0,0,1, 0,0,1},
        {1,1,1, 1,0,1, 1,1,1, 1,0,1, 1,1,1},
        {1,1,1, 1,0,1, 1,1,1, 0,0,1, 1,1,1},
    };
    auto drawDigit = [&](int digit, float x, float y, float scale, float r, float g, float b) {
        if (digit < 0 || digit > 9) {
            return;
        }
        for (int row = 0; row < 5; ++row) {
            for (int col = 0; col < 3; ++col) {
                if (digits[digit][row * 3 + col]) {
                    quad(x + col * scale, y + row * scale, scale - 1.0f, scale - 1.0f, r, g, b);
                }
            }
        }
    };
    auto drawNumber = [&](int value, float x, float y, float scale) {
        if (value < 0) {
            value = 0;
        }
        if (value > 99) {
            value = 99;
        }
        if (value >= 10) {
            drawDigit(value / 10, x, y, scale, 0.95f, 0.95f, 0.92f);
            drawDigit(value % 10, x + scale * 3.4f, y, scale, 0.95f, 0.95f, 0.92f);
        } else {
            drawDigit(value, x, y, scale, 0.95f, 0.95f, 0.92f);
        }
    };

    const float slot = 54.0f;
    const float gap = 8.0f;
    const float barW = slot * 6.0f + gap * 5.0f;
    const float barX = (width - barW) * 0.5f;
    quad(18.0f, 18.0f, 180.0f, 16.0f, 0.12f, 0.12f, 0.14f);
    quad(18.0f, 18.0f, 180.0f * (m_health / 100.0f), 16.0f, 0.72f, 0.16f, 0.16f);
    drawNumber(static_cast<int>(m_health + 0.5f), 206.0f, 16.0f, 3.0f);

    const float barY = height - slot - 10.0f;
    for (int i = 0; i < 6; ++i) {
        const float x = barX + static_cast<float>(i) * (slot + gap);
        const bool selected = i == m_hotbar;
        quad(x - 2.0f, barY - 2.0f, slot + 4.0f, slot + 4.0f, selected ? 0.95f : 0.18f, selected ? 0.82f : 0.18f, selected ? 0.28f : 0.20f);
        quad(x, barY, slot, slot, 0.08f, 0.09f, 0.11f);
        drawDigit(i + 1, x + 4.0f, barY + 4.0f, 3.0f, 0.75f, 0.78f, 0.82f);
        if (m_hotbarId[i] == 1) {
            quad(x + 12.0f, barY + 24.0f, 30.0f, 6.0f, 0.42f, 0.28f, 0.14f);
        }
        if (m_hotbarId[i] == 2) {
            quad(x + 16.0f, barY + 16.0f, 22.0f, 22.0f, 0.22f, 0.38f, 0.20f);
            drawNumber(m_hotbarCount[i], x + 28.0f, barY + 36.0f, 3.0f);
        }
        if (m_hotbarId[i] == 3) {
            quad(x + 24.0f, barY + 14.0f, 6.0f, 28.0f, 0.45f, 0.32f, 0.16f);
            quad(x + 16.0f, barY + 34.0f, 22.0f, 8.0f, 0.55f, 0.56f, 0.58f);
        }
        if (m_hotbarId[i] == 4) {
            quad(x + 10.0f, barY + 22.0f, 34.0f, 14.0f, 0.62f, 0.48f, 0.28f);
        }
    }

    if (m_hotbarId[m_hotbar] == 1) {
        const float cx = width * 0.5f;
        const float cy = height * 0.5f;
        const float gap = m_aiming ? 4.0f : 7.0f;
        const float arm = m_aiming ? 9.0f : 8.0f;
        const float thick = 2.0f;
        const float cr = 0.95f;
        const float cg = 0.95f;
        const float cb = 0.92f;
        quad(cx - gap - arm, cy - thick * 0.5f, arm, thick, cr, cg, cb);
        quad(cx + gap, cy - thick * 0.5f, arm, thick, cr, cg, cb);
        quad(cx - thick * 0.5f, cy - gap - arm, thick, arm, cr, cg, cb);
        quad(cx - thick * 0.5f, cy + gap, thick, arm, cr, cg, cb);
    }
    if (m_hitMarker > 0.0f) {
        const float cx = width * 0.5f;
        const float cy = height * 0.5f;
        const float mark = 7.0f;
        const float fade = m_hitMarker / 0.18f;
        const float hr = 0.95f;
        const float hg = 0.18f + 0.55f * fade;
        const float hb = 0.16f;
        quad(cx - mark - 3.0f, cy - mark - 3.0f, 5.0f, 2.0f, hr, hg, hb);
        quad(cx - mark - 3.0f, cy - mark - 3.0f, 2.0f, 5.0f, hr, hg, hb);
        quad(cx + mark - 2.0f, cy - mark - 3.0f, 5.0f, 2.0f, hr, hg, hb);
        quad(cx + mark + 1.0f, cy - mark - 3.0f, 2.0f, 5.0f, hr, hg, hb);
        quad(cx - mark - 3.0f, cy + mark + 1.0f, 5.0f, 2.0f, hr, hg, hb);
        quad(cx - mark - 3.0f, cy + mark - 2.0f, 2.0f, 5.0f, hr, hg, hb);
        quad(cx + mark - 2.0f, cy + mark + 1.0f, 5.0f, 2.0f, hr, hg, hb);
        quad(cx + mark + 1.0f, cy + mark - 2.0f, 2.0f, 5.0f, hr, hg, hb);
    }

    if (m_inventoryOpen) {
        const float panelW = 280.0f;
        const float panelH = 220.0f;
        const float panelX = (width - panelW) * 0.5f;
        const float panelY = (height - panelH) * 0.5f;
        quad(panelX, panelY, panelW, panelH, 0.07f, 0.08f, 0.10f);
        quad(panelX + 8.0f, panelY + 8.0f, panelW - 16.0f, 28.0f, 0.14f, 0.16f, 0.20f);
        for (int i = 0; i < 12; ++i) {
            const int col = i % 4;
            const int row = i / 4;
            const float x = panelX + 18.0f + static_cast<float>(col) * 64.0f;
            const float y = panelY + 52.0f + static_cast<float>(row) * 52.0f;
            quad(x, y, 48.0f, 44.0f, 0.12f, 0.13f, 0.16f);
            if (m_bagId[i] == 2) {
                quad(x + 12.0f, y + 8.0f, 22.0f, 18.0f, 0.22f, 0.38f, 0.20f);
                drawNumber(m_bagCount[i], x + 16.0f, y + 28.0f, 2.5f);
            }
        }
    }

    m_hudCount = count;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (count > 0 && SUCCEEDED(m_context->Map(m_hudVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, verts, sizeof(Vertex) * count);
        m_context->Unmap(m_hudVB.Get(), 0);
    }
}

void GameWindow::render() {
    if (!m_context || !m_target || !m_depthView) {
        return;
    }
    if (m_frameWait) {
        WaitForSingleObject(m_frameWait, 50);
    }

    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    float dt = 0.0f;
    if (m_qpcLast != 0 && m_qpcFreq != 0) {
        dt = static_cast<float>(now.QuadPart - m_qpcLast) / static_cast<float>(m_qpcFreq);
        if (dt > 0.05f) {
            dt = 0.05f;
        }
    }
    m_qpcLast = now.QuadPart;
    updatePlayer(dt);
    updateDig(dt);
    updateNetwork();
    updateGrenades(dt);
    updateShots(dt);
    updateBlast(dt);
    if (terrainMeshDirty()) {
        uploadTerrain();
    }

    const float pitchSin = std::sin(m_pitch);
    const float pitchCos = std::cos(m_pitch);
    const float yawSin = std::sin(m_yaw);
    const float yawCos = std::cos(m_yaw);
    const DirectX::XMVECTOR lookForward = DirectX::XMVectorSet(yawSin * pitchCos, pitchSin, yawCos * pitchCos, 0.0f);
    const DirectX::XMVECTOR lookRight = DirectX::XMVectorSet(yawCos, 0.0f, -yawSin, 0.0f);
    const float shoulderY = m_playerY + playerHeight() * 0.82f;
    DirectX::XMVECTOR eye = DirectX::XMVectorSet(m_playerX, shoulderY, m_playerZ, 1.0f);
    const float shoulderBack = m_aiming ? 1.15f : kShoulderBack;
    const float shoulderRight = m_aiming ? 0.28f : kShoulderRight;
    eye = DirectX::XMVectorSubtract(eye, DirectX::XMVectorScale(lookForward, shoulderBack));
    eye = DirectX::XMVectorAdd(eye, DirectX::XMVectorScale(lookRight, shoulderRight));
    eye = DirectX::XMVectorAdd(eye, DirectX::XMVectorSet(0.0f, kShoulderLift, 0.0f, 0.0f));
    const TerrainSupport eyeGround = terrainSupport(DirectX::XMVectorGetX(eye), DirectX::XMVectorGetZ(eye));
    const float eyeFloor = eyeGround.hit ? eyeGround.height + 0.12f : 0.12f;
    if (DirectX::XMVectorGetY(eye) < eyeFloor) {
        eye = DirectX::XMVectorSetY(eye, eyeFloor);
    }
    const DirectX::XMVECTOR target = DirectX::XMVectorAdd(
        DirectX::XMVectorSet(m_playerX, shoulderY, m_playerZ, 1.0f),
        DirectX::XMVectorScale(lookForward, 4.0f));
    const DirectX::XMVECTOR forward = DirectX::XMVector3Normalize(DirectX::XMVectorSubtract(target, eye));
    const DirectX::XMVECTOR right = lookRight;
    const DirectX::XMVECTOR up = DirectX::XMVector3Cross(forward, right);
    const float aspect = m_clientH > 0 ? static_cast<float>(m_clientW) / static_cast<float>(m_clientH) : 1.0f;
    const float fov = m_aiming ? 0.62f : kFovY;
    const DirectX::XMMATRIX view = DirectX::XMMatrixLookAtLH(eye, target, DirectX::XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
    const DirectX::XMMATRIX projection = DirectX::XMMatrixPerspectiveFovLH(fov, aspect, 0.05f, 2000.0f);
    const DirectX::XMMATRIX viewProj = DirectX::XMMatrixMultiply(view, projection);

    FrameCB frame{};
    DirectX::XMStoreFloat4x4(&frame.viewProj, viewProj);
    DirectX::XMStoreFloat3(&frame.camForward, forward);
    DirectX::XMStoreFloat3(&frame.camRight, right);
    DirectX::XMStoreFloat3(&frame.camUp, up);
    frame.aspectTan = aspect * std::tan(fov * 0.5f);
    frame.tanHalf = std::tan(fov * 0.5f);
    frame.sunDir = {kSunDirX, kSunDirY, kSunDirZ};
    frame.sunPad = 0.0f;

    auto upload = [&](float sky) {
        frame.sky = sky;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(m_context->Map(m_frameCB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            return;
        }
        std::memcpy(mapped.pData, &frame, sizeof(frame));
        m_context->Unmap(m_frameCB.Get(), 0);
    };

    const float clear[4] = {0.45f, 0.68f, 0.92f, 1.0f};
    m_context->ClearRenderTargetView(m_target.Get(), clear);
    m_context->ClearDepthStencilView(m_depthView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

    D3D11_VIEWPORT viewport{};
    viewport.Width = static_cast<float>(m_clientW);
    viewport.Height = static_cast<float>(m_clientH);
    viewport.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &viewport);
    m_context->RSSetState(m_rasterizer.Get());
    m_context->OMSetRenderTargets(1, m_target.GetAddressOf(), m_depthView.Get());
    m_context->IASetInputLayout(m_layout.Get());
    m_context->VSSetShader(m_vertexShader.Get(), nullptr, 0);
    m_context->PSSetShader(m_pixelShader.Get(), nullptr, 0);
    ID3D11Buffer* constants = m_frameCB.Get();
    m_context->VSSetConstantBuffers(0, 1, &constants);
    m_context->PSSetConstantBuffers(0, 1, &constants);

    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;

    upload(1.0f);
    m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->IASetVertexBuffers(0, 1, m_skyVB.GetAddressOf(), &stride, &offset);
    m_context->Draw(m_skyCount, 0);

    upload(0.0f);
    m_context->OMSetDepthStencilState(m_depthOn.Get(), 0);
    m_context->IASetVertexBuffers(0, 1, m_floorVB.GetAddressOf(), &stride, &offset);
    m_context->IASetIndexBuffer(m_floorIB.Get(), DXGI_FORMAT_R32_UINT, 0);
    m_context->DrawIndexed(m_floorIndexCount, 0, 0);

    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
    m_context->IASetVertexBuffers(0, 1, m_axisVB.GetAddressOf(), &stride, &offset);
    m_context->Draw(m_axisCount, 0);

    updateBlockPreview();
    writeBlocks();
    if (m_blockCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_context->IASetVertexBuffers(0, 1, m_blockVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_blockCount, 0);
    }
    if (m_outlineCount > 0) {
        m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
        m_context->IASetVertexBuffers(0, 1, m_outlineVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_outlineCount, 0);
    }

    writePlayerModel();
    m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_context->IASetVertexBuffers(0, 1, m_playerVB.GetAddressOf(), &stride, &offset);
    m_context->Draw(m_playerCount, 0);
    drawRemotePlayers();

    writeGrenades();
    if (m_grenadeCount > 0) {
        m_context->IASetVertexBuffers(0, 1, m_grenadeVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_grenadeCount, 0);
    }

    writeBlast();
    if (m_blastCount > 0) {
        m_context->IASetVertexBuffers(0, 1, m_blastVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(m_blastCount, 0);
    }

    writeHud();
    upload(2.0f);
    m_context->OMSetDepthStencilState(m_depthOff.Get(), 0);
    m_context->IASetVertexBuffers(0, 1, m_hudVB.GetAddressOf(), &stride, &offset);
    m_context->Draw(m_hudCount, 0);

    const HRESULT hr = m_swap->Present(1, 0);
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        PostQuitMessage(0);
    }
    static long long paceLast = 0;
    LARGE_INTEGER paceNow{};
    QueryPerformanceCounter(&paceNow);
    if (paceLast != 0 && m_qpcFreq != 0) {
        const float spent = static_cast<float>(paceNow.QuadPart - paceLast) / static_cast<float>(m_qpcFreq);
        if (spent < 0.016f) {
            Sleep(static_cast<DWORD>((0.016f - spent) * 1000.0f));
        }
    }
    QueryPerformanceCounter(&paceNow);
    paceLast = paceNow.QuadPart;
}

void GameWindow::setFullscreen(bool fullscreen) {
    if (!m_hwnd || fullscreen == m_fullscreen) {
        return;
    }
    if (fullscreen) {
        m_windowedW = m_clientW;
        m_windowedH = m_clientH;
        GetWindowRect(m_hwnd, &m_windowedRect);
        m_windowedStyle = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_STYLE));
        MONITORINFO monitor{sizeof(monitor)};
        GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &monitor);
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(
            m_hwnd,
            HWND_TOP,
            monitor.rcMonitor.left,
            monitor.rcMonitor.top,
            monitor.rcMonitor.right - monitor.rcMonitor.left,
            monitor.rcMonitor.bottom - monitor.rcMonitor.top,
            SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, m_windowedStyle);
        SetWindowPos(
            m_hwnd,
            nullptr,
            m_windowedRect.left,
            m_windowedRect.top,
            m_windowedRect.right - m_windowedRect.left,
            m_windowedRect.bottom - m_windowedRect.top,
            SWP_FRAMECHANGED | SWP_NOZORDER | SWP_SHOWWINDOW);
    }
    m_fullscreen = fullscreen;
    CheckMenuItem(GetMenu(m_hwnd), kFullscreenCommand, MF_BYCOMMAND | (m_fullscreen ? MF_CHECKED : MF_UNCHECKED));
    if (m_mouseLocked) {
        setMouseLock(true);
    }
}

void GameWindow::applyClientSize(int width, int height) {
    if (m_fullscreen) {
        setFullscreen(false);
    }
    RECT bounds{0, 0, width, height};
    const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_STYLE));
    const DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE));
    AdjustWindowRectEx(&bounds, style, TRUE, exStyle);

    RECT window{};
    GetWindowRect(m_hwnd, &window);
    SetWindowPos(
        m_hwnd,
        nullptr,
        window.left,
        window.top,
        bounds.right - bounds.left,
        bounds.bottom - bounds.top,
        SWP_NOZORDER | SWP_NOACTIVATE);
    if (m_mouseLocked) {
        setMouseLock(true);
    }
}

void GameWindow::syncSizeMenu() {
    HMENU bar = GetMenu(m_hwnd);
    if (!bar) {
        return;
    }
    HMENU settings = GetSubMenu(bar, 0);
    if (!settings) {
        return;
    }
    HMENU sizes = GetSubMenu(settings, 0);
    if (!sizes) {
        return;
    }

    m_sizeIndex = -1;
    for (int i = 0; i < kStandardSizeCount; ++i) {
        if (kStandardSizes[i].width == m_clientW && kStandardSizes[i].height == m_clientH) {
            m_sizeIndex = i;
        }
        CheckMenuItem(
            sizes,
            kSizeMenuBase + static_cast<UINT>(i),
            MF_BYCOMMAND | (m_sizeIndex == i ? MF_CHECKED : MF_UNCHECKED));
    }
}

void GameWindow::openMemoryView() {
    if (m_memoryHwnd) {
        ShowWindow(m_memoryHwnd, SW_SHOW);
        SetForegroundWindow(m_memoryHwnd);
        refreshMemoryView();
        return;
    }

    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_APPWINDOW,
        kMemoryClass,
        L"Memory View — Local",
        WS_OVERLAPPEDWINDOW,
        game.left + 24,
        game.top + 48,
        760,
        560,
        m_hwnd,
        nullptr,
        m_instance,
        this);
    if (m_memoryHwnd) {
        ShowWindow(m_memoryHwnd, SW_SHOW);
        UpdateWindow(m_memoryHwnd);
    }
}

void GameWindow::refreshMemoryView() {
    if (!m_memoryList) {
        return;
    }

    wchar_t status[128];
    if (!collectLocalRegions(MemoryScope::Local, m_regions)) {
        ListView_DeleteAllItems(m_memoryList);
        SetWindowTextW(m_memoryLabel, L"Scope: Local — this process only");
        SetWindowTextW(m_memoryHex, L"Only the local scope is allowed.");
        return;
    }

    swprintf_s(
        status,
        L"Scope: Local — this process only (%llu regions)",
        static_cast<unsigned long long>(m_regions.size()));
    SetWindowTextW(m_memoryLabel, status);
    SetWindowTextW(m_memoryHex, L"");

    SendMessageW(m_memoryList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(m_memoryList);
    for (int i = 0; i < static_cast<int>(m_regions.size()); ++i) {
        const MemoryRegion& region = m_regions[static_cast<std::size_t>(i)];
        wchar_t address[32];
        wchar_t size[32];
        swprintf_s(address, L"%016llX", static_cast<unsigned long long>(region.base));
        formatByteSize(region.size, size, 32);

        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = i;
        item.pszText = address;
        ListView_InsertItem(m_memoryList, &item);
        ListView_SetItemText(m_memoryList, i, 1, size);
        ListView_SetItemText(m_memoryList, i, 2, const_cast<wchar_t*>(protectName(region.protect)));
        ListView_SetItemText(m_memoryList, i, 3, const_cast<wchar_t*>(typeName(region.type)));
        ListView_SetItemText(m_memoryList, i, 4, const_cast<wchar_t*>(region.image));
    }
    SendMessageW(m_memoryList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(m_memoryList, nullptr, TRUE);

    if (!m_regions.empty()) {
        ListView_SetItemState(m_memoryList, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(m_memoryList, 0, FALSE);
        showRegionPreview(0);
    }
}

void GameWindow::showRegionPreview(int index) {
    if (!m_memoryHex || index < 0 || index >= static_cast<int>(m_regions.size())) {
        return;
    }

    const MemoryRegion& region = m_regions[static_cast<std::size_t>(index)];
    if (!protectIsReadable(region.protect) || region.size == 0) {
        SetWindowTextW(m_memoryHex, L"This local region is not readable.");
        return;
    }

    const std::size_t count = region.size < 256 ? region.size : 256;
    unsigned char bytes[256] = {};
    if (!copyLocalBytes(reinterpret_cast<const void*>(region.base), bytes, count)) {
        SetWindowTextW(m_memoryHex, L"The local region could not be read.");
        return;
    }

    std::wstring text;
    text.reserve(count * 5);
    for (std::size_t row = 0; row < count; row += 16) {
        wchar_t line[96];
        int used = swprintf_s(
            line,
            L"%016llX  ",
            static_cast<unsigned long long>(region.base + row));
        const std::size_t rowCount = (count - row) < 16 ? (count - row) : 16;
        for (std::size_t col = 0; col < 16; ++col) {
            if (col < rowCount) {
                used += swprintf_s(line + used, 96 - static_cast<std::size_t>(used), L"%02X ", bytes[row + col]);
            } else {
                used += swprintf_s(line + used, 96 - static_cast<std::size_t>(used), L"   ");
            }
        }
        used += swprintf_s(line + used, 96 - static_cast<std::size_t>(used), L" ");
        for (std::size_t col = 0; col < rowCount; ++col) {
            const unsigned char value = bytes[row + col];
            const wchar_t glyph = (value >= 32 && value < 127) ? static_cast<wchar_t>(value) : L'.';
            used += swprintf_s(line + used, 96 - static_cast<std::size_t>(used), L"%c", glyph);
        }
        text += line;
        text += L"\r\n";
    }
    SetWindowTextW(m_memoryHex, text.c_str());
}

void settingsPath(wchar_t* path, std::size_t chars) {
    GetModuleFileNameW(nullptr, path, static_cast<DWORD>(chars));
    wchar_t* slash = wcsrchr(path, L'\\');
    if (slash) {
        slash[1] = L'\0';
    }
    wcscat_s(path, chars, L"settings.ini");
}

void GameWindow::loadSettings() {
    wchar_t path[MAX_PATH] = {};
    settingsPath(path, MAX_PATH);
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"r") != 0 || !file) {
        return;
    }
    char line[128];
    int width = m_clientW;
    int height = m_clientH;
    while (fgets(line, sizeof(line), file)) {
        int value = 0;
        if (sscanf_s(line, "width=%d", &value) == 1) {
            width = value;
        } else if (sscanf_s(line, "height=%d", &value) == 1) {
            height = value;
        } else if (sscanf_s(line, "fullscreen=%d", &value) == 1) {
            m_fullscreen = value != 0;
        } else if (sscanf_s(line, "general=%d", &value) == 1) {
            m_volGeneral = value;
        } else if (sscanf_s(line, "firearms=%d", &value) == 1) {
            m_volFirearms = value;
        } else if (sscanf_s(line, "walking=%d", &value) == 1) {
            m_volWalking = value;
        } else if (sscanf_s(line, "port=%d", &value) == 1) {
            m_netPort = value;
        } else if (strncmp(line, "host=", 5) == 0) {
            strncpy_s(m_netHost, line + 5, _TRUNCATE);
            char* end = m_netHost + strlen(m_netHost);
            while (end > m_netHost && (end[-1] == '\n' || end[-1] == '\r')) {
                *--end = '\0';
            }
        }
    }
    fclose(file);
    if (width < 640) {
        width = 640;
    }
    if (height < 480) {
        height = 480;
    }
    if (width > 7680) {
        width = 7680;
    }
    if (height > 4320) {
        height = 4320;
    }
    if (m_volGeneral < 0) {
        m_volGeneral = 0;
    }
    if (m_volGeneral > 100) {
        m_volGeneral = 100;
    }
    if (m_volFirearms < 0) {
        m_volFirearms = 0;
    }
    if (m_volFirearms > 100) {
        m_volFirearms = 100;
    }
    if (m_volWalking < 0) {
        m_volWalking = 0;
    }
    if (m_volWalking > 100) {
        m_volWalking = 100;
    }
    if (m_netPort < 1 || m_netPort > 65535) {
        m_netPort = 27015;
    }
    if (m_netHost[0] == '\0') {
        strncpy_s(m_netHost, "127.0.0.1", _TRUNCATE);
    }
    m_clientW = width;
    m_clientH = height;
    m_windowedW = width;
    m_windowedH = height;
}

bool GameWindow::settingsDifferFromFile() const {
    wchar_t path[MAX_PATH] = {};
    settingsPath(path, MAX_PATH);
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"r") != 0 || !file) {
        return true;
    }
    int width = -1;
    int height = -1;
    int fullscreen = -1;
    int general = -1;
    int firearms = -1;
    int walking = -1;
    int port = -1;
    char host[64] = {};
    char line[128];
    while (fgets(line, sizeof(line), file)) {
        int value = 0;
        if (sscanf_s(line, "width=%d", &value) == 1) {
            width = value;
        } else if (sscanf_s(line, "height=%d", &value) == 1) {
            height = value;
        } else if (sscanf_s(line, "fullscreen=%d", &value) == 1) {
            fullscreen = value;
        } else if (sscanf_s(line, "general=%d", &value) == 1) {
            general = value;
        } else if (sscanf_s(line, "firearms=%d", &value) == 1) {
            firearms = value;
        } else if (sscanf_s(line, "walking=%d", &value) == 1) {
            walking = value;
        } else if (sscanf_s(line, "port=%d", &value) == 1) {
            port = value;
        } else if (strncmp(line, "host=", 5) == 0) {
            strncpy_s(host, line + 5, _TRUNCATE);
            char* end = host + strlen(host);
            while (end > host && (end[-1] == '\n' || end[-1] == '\r')) {
                *--end = '\0';
            }
        }
    }
    fclose(file);
    const int saveW = m_fullscreen ? m_windowedW : m_clientW;
    const int saveH = m_fullscreen ? m_windowedH : m_clientH;
    return width != saveW || height != saveH || fullscreen != (m_fullscreen ? 1 : 0) ||
           general != m_volGeneral || firearms != m_volFirearms || walking != m_volWalking ||
           port != m_netPort || strcmp(host, m_netHost) != 0;
}

void GameWindow::saveSettings() {
    wchar_t path[MAX_PATH] = {};
    settingsPath(path, MAX_PATH);
    if (!settingsDifferFromFile()) {
        MessageBoxW(m_hwnd, L"Settings are already saved.", L"Settings", MB_OK);
        return;
    }
    FILE* file = nullptr;
    if (_wfopen_s(&file, path, L"w") != 0 || !file) {
        MessageBoxW(m_hwnd, L"Could not write settings.ini.", L"Settings", MB_ICONERROR);
        return;
    }
    const int saveW = m_fullscreen ? m_windowedW : m_clientW;
    const int saveH = m_fullscreen ? m_windowedH : m_clientH;
    fprintf(
        file,
        "width=%d\nheight=%d\nfullscreen=%d\ngeneral=%d\nfirearms=%d\nwalking=%d\nport=%d\nhost=%s\n",
        saveW, saveH, m_fullscreen ? 1 : 0, m_volGeneral, m_volFirearms, m_volWalking,
        m_netPort, m_netHost);
    fclose(file);
    MessageBoxW(m_hwnd, L"Settings saved.", L"Settings", MB_OK);
}

void GameWindow::startNetwork() {
    if (m_winsock) {
        return;
    }
    WSADATA data{};
    m_winsock = WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

void GameWindow::assignPlayerId() {
    unsigned int value = 0;
    if (rand_s(&value) != 0) {
        LARGE_INTEGER counter{};
        QueryPerformanceCounter(&counter);
        value = GetTickCount() ^ GetCurrentProcessId() ^ counter.LowPart;
    }
    m_playerId = static_cast<int>((value % 2000000000u) + 1u);
}

void GameWindow::releaseFirewallSocket() {
    if (m_firewallSocket != INVALID_SOCKET) {
        closesocket(m_firewallSocket);
        m_firewallSocket = INVALID_SOCKET;
    }
}

void GameWindow::requestFirewallAccess() {
    startNetwork();
    if (!m_winsock || m_firewallSocket != INVALID_SOCKET) {
        return;
    }

    m_firewallSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_firewallSocket == INVALID_SOCKET) {
        return;
    }

    BOOL reuse = TRUE;
    setsockopt(m_firewallSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(m_netPort));
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(m_firewallSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        addr.sin_port = 0;
        if (bind(m_firewallSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            releaseFirewallSocket();
            return;
        }
    }
    if (listen(m_firewallSocket, 1) != 0) {
        releaseFirewallSocket();
    }
}

void GameWindow::dropRemotes() {
    for (int i = 0; i < 8; ++i) {
        m_remoteLive[i] = false;
        m_remoteId[i] = 0;
    }
}

int GameWindow::remoteSlot(int id) {
    int freeSlot = -1;
    for (int i = 0; i < 8; ++i) {
        if (m_remoteLive[i] && m_remoteId[i] == id) {
            return i;
        }
        if (!m_remoteLive[i] && freeSlot < 0) {
            freeSlot = i;
        }
    }
    return freeSlot;
}

void GameWindow::stopNetwork() {
    closePortForward();
    for (int i = 0; i < 4; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            closesocket(m_sockets[i]);
            m_sockets[i] = INVALID_SOCKET;
        }
        m_peerId[i] = 0;
        m_netLen[i] = 0;
    }
    if (m_listenSocket != INVALID_SOCKET) {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
    }
    dropRemotes();
    m_hosting = false;
}

void setNonBlocking(SOCKET socket) {
    u_long mode = 1;
    ioctlsocket(socket, FIONBIO, &mode);
}

bool connectWithTimeout(SOCKET sock, const sockaddr_in& addr, int timeoutMs) {
    setNonBlocking(sock);
    const int result = connect(sock, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr));
    if (result == 0) {
        return true;
    }
    if (WSAGetLastError() != WSAEWOULDBLOCK) {
        return false;
    }
    fd_set writeSet;
    FD_ZERO(&writeSet);
    FD_SET(sock, &writeSet);
    timeval wait{};
    wait.tv_sec = timeoutMs / 1000;
    wait.tv_usec = (timeoutMs % 1000) * 1000;
    if (select(0, nullptr, &writeSet, nullptr, &wait) <= 0) {
        return false;
    }
    int error = 0;
    int errorSize = sizeof(error);
    getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &errorSize);
    return error == 0;
}

bool lanAndGateway(char* lanIp, std::size_t lanChars, char* gateway, std::size_t gatewayChars) {
    lanIp[0] = '\0';
    gateway[0] = '\0';
    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size == 0) {
        return false;
    }
    std::vector<unsigned char> buffer(size);
    IP_ADAPTER_INFO* adapters = reinterpret_cast<IP_ADAPTER_INFO*>(buffer.data());
    if (GetAdaptersInfo(adapters, &size) != NO_ERROR) {
        return false;
    }
    DWORD bestIf = 0;
    IN_ADDR probe{};
    inet_pton(AF_INET, "1.1.1.1", &probe);
    GetBestInterface(probe.S_un.S_addr, &bestIf);
    IP_ADAPTER_INFO* chosen = nullptr;
    for (IP_ADAPTER_INFO* adapter = adapters; adapter; adapter = adapter->Next) {
        if (adapter->IpAddressList.IpAddress.String[0] == '0') {
            continue;
        }
        if (adapter->Index == bestIf) {
            chosen = adapter;
            break;
        }
        if (!chosen && adapter->GatewayList.IpAddress.String[0] != '0') {
            chosen = adapter;
        }
    }
    if (!chosen) {
        return false;
    }
    strncpy_s(lanIp, lanChars, chosen->IpAddressList.IpAddress.String, _TRUNCATE);
    strncpy_s(gateway, gatewayChars, chosen->GatewayList.IpAddress.String, _TRUNCATE);
    return lanIp[0] != '\0';
}

bool anyLanAddress(char* lanIp, std::size_t lanChars) {
    lanIp[0] = '\0';
    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size == 0) {
        return false;
    }
    std::vector<unsigned char> buffer(size);
    IP_ADAPTER_INFO* adapters = reinterpret_cast<IP_ADAPTER_INFO*>(buffer.data());
    if (GetAdaptersInfo(adapters, &size) != NO_ERROR) {
        return false;
    }
    for (IP_ADAPTER_INFO* adapter = adapters; adapter; adapter = adapter->Next) {
        const char* ip = adapter->IpAddressList.IpAddress.String;
        if (!ip || ip[0] == '0' || strcmp(ip, "127.0.0.1") == 0 || strncmp(ip, "169.254.", 8) == 0) {
            continue;
        }
        strncpy_s(lanIp, lanChars, ip, _TRUNCATE);
        return true;
    }
    return false;
}

bool httpExchange(const wchar_t* host, INTERNET_PORT port, const wchar_t* path, const wchar_t* method, const wchar_t* headers, const char* body, std::string& response) {
    response.clear();
    HINTERNET session = WinHttpOpen(L"Project1/1.0", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        return false;
    }
    WinHttpSetTimeouts(session, 2000, 2000, 2000, 2000);
    HINTERNET connect = WinHttpConnect(session, host, port, 0);
    if (!connect) {
        WinHttpCloseHandle(session);
        return false;
    }
    HINTERNET request = WinHttpOpenRequest(connect, method, path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (!request) {
        WinHttpCloseHandle(connect);
        WinHttpCloseHandle(session);
        return false;
    }
    const DWORD bodySize = body ? static_cast<DWORD>(strlen(body)) : 0;
    BOOL ok = WinHttpSendRequest(
        request,
        headers ? headers : WINHTTP_NO_ADDITIONAL_HEADERS,
        headers ? static_cast<DWORD>(-1) : 0,
        body ? const_cast<char*>(body) : WINHTTP_NO_REQUEST_DATA,
        bodySize,
        bodySize,
        0);
    if (ok) {
        ok = WinHttpReceiveResponse(request, nullptr);
    }
    if (ok) {
        DWORD available = 0;
        while (WinHttpQueryDataAvailable(request, &available) && available > 0) {
            std::string chunk(available, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(request, chunk.data(), available, &read) || read == 0) {
                break;
            }
            chunk.resize(read);
            response += chunk;
        }
    }
    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connect);
    WinHttpCloseHandle(session);
    return ok == TRUE && !response.empty();
}

bool xmlValue(const std::string& xml, const char* tag, std::string& value) {
    const std::string open = std::string("<") + tag + ">";
    const std::string close = std::string("</") + tag + ">";
    const std::size_t start = xml.find(open);
    if (start == std::string::npos) {
        return false;
    }
    const std::size_t from = start + open.size();
    const std::size_t end = xml.find(close, from);
    if (end == std::string::npos) {
        return false;
    }
    value = xml.substr(from, end - from);
    return true;
}

bool findWanControl(const std::string& xml, std::string& controlPath, std::string& serviceUrn) {
    const char* types[] = {
        "urn:schemas-upnp-org:service:WANIPConnection:1",
        "urn:schemas-upnp-org:service:WANIPConnection:2",
        "urn:schemas-upnp-org:service:WANPPPConnection:1",
        "urn:schemas-upnp-org:service:WANPPPConnection:2",
    };
    for (const char* type : types) {
        const std::size_t service = xml.find(type);
        if (service == std::string::npos) {
            continue;
        }
        const std::size_t tag = xml.find("<controlURL>", service);
        if (tag == std::string::npos) {
            continue;
        }
        if (xmlValue(xml.substr(tag), "controlURL", controlPath)) {
            serviceUrn = type;
            return true;
        }
    }
    return false;
}

bool parseHttpUrl(const char* url, wchar_t* host, INTERNET_PORT& port, wchar_t* path, std::size_t pathChars) {
    if (!url || _strnicmp(url, "http://", 7) != 0) {
        return false;
    }
    const char* rest = url + 7;
    const char* slash = strchr(rest, '/');
    char hostPort[128] = {};
    if (slash) {
        const std::size_t hostLen = static_cast<std::size_t>(slash - rest);
        if (hostLen >= sizeof(hostPort)) {
            return false;
        }
        memcpy(hostPort, rest, hostLen);
        MultiByteToWideChar(CP_UTF8, 0, slash, -1, path, static_cast<int>(pathChars));
    } else {
        strncpy_s(hostPort, rest, _TRUNCATE);
        wcsncpy_s(path, pathChars, L"/", _TRUNCATE);
    }
    port = 80;
    char* colon = strrchr(hostPort, ':');
    if (colon && colon != hostPort) {
        *colon = '\0';
        port = static_cast<INTERNET_PORT>(atoi(colon + 1));
    }
    MultiByteToWideChar(CP_UTF8, 0, hostPort, -1, host, 64);
    return host[0] != L'\0' && port != 0;
}

bool ssdpLocation(const char* lanIp, char* location, std::size_t chars) {
    location[0] = '\0';
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock == INVALID_SOCKET) {
        return false;
    }
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = 0;
    if (lanIp && lanIp[0] != '\0') {
        inet_pton(AF_INET, lanIp, &local.sin_addr);
    }
    if (bind(sock, reinterpret_cast<sockaddr*>(&local), sizeof(local)) != 0) {
        closesocket(sock);
        return false;
    }
    DWORD timeout = 2500;
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
    if (lanIp && lanIp[0] != '\0') {
        IN_ADDR iface{};
        inet_pton(AF_INET, lanIp, &iface);
        setsockopt(sock, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char*>(&iface), sizeof(iface));
    }
    const char* searches[] = {
        "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n",
        "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: upnp:rootdevice\r\n\r\n",
    };
    sockaddr_in dest{};
    dest.sin_family = AF_INET;
    dest.sin_port = htons(1900);
    inet_pton(AF_INET, "239.255.255.250", &dest.sin_addr);
    for (const char* search : searches) {
        sendto(sock, search, static_cast<int>(strlen(search)), 0, reinterpret_cast<sockaddr*>(&dest), sizeof(dest));
        for (int i = 0; i < 8; ++i) {
            char buffer[1024] = {};
            sockaddr_in from{};
            int fromLen = sizeof(from);
            const int got = recvfrom(sock, buffer, sizeof(buffer) - 1, 0, reinterpret_cast<sockaddr*>(&from), &fromLen);
            if (got <= 0) {
                break;
            }
            buffer[got] = '\0';
            const char* key = nullptr;
            for (char* cursor = buffer; *cursor; ++cursor) {
                if (_strnicmp(cursor, "LOCATION:", 9) == 0) {
                    key = cursor + 9;
                    break;
                }
            }
            if (!key) {
                continue;
            }
            while (*key == ' ' || *key == '\t') {
                ++key;
            }
            std::size_t n = 0;
            while (key[n] && key[n] != '\r' && key[n] != '\n' && n + 1 < chars) {
                location[n] = key[n];
                ++n;
            }
            location[n] = '\0';
            if (location[0] != '\0') {
                closesocket(sock);
                return true;
            }
        }
    }
    closesocket(sock);
    return false;
}

bool discoverGatewayControl(const char* gateway, wchar_t* host, INTERNET_PORT& port, std::string& controlPath, std::string& serviceUrn) {
    wchar_t gatewayWide[64] = {};
    MultiByteToWideChar(CP_UTF8, 0, gateway, -1, gatewayWide, 64);
    const wchar_t* paths[] = {L"/igd.xml", L"/rootDesc.xml", L"/description.xml", L"/gatedesc.xml"};
    const INTERNET_PORT ports[] = {1900, 80, 49152, 5000};
    for (INTERNET_PORT tryPort : ports) {
        for (const wchar_t* path : paths) {
            std::string xml;
            if (!httpExchange(gatewayWide, tryPort, path, L"GET", nullptr, nullptr, xml)) {
                continue;
            }
            if (!findWanControl(xml, controlPath, serviceUrn)) {
                continue;
            }
            wcsncpy_s(host, 64, gatewayWide, _TRUNCATE);
            port = tryPort;
            std::string urlBase;
            if (xmlValue(xml, "URLBase", urlBase)) {
                const std::size_t scheme = urlBase.find("://");
                if (scheme != std::string::npos) {
                    const std::size_t hostStart = scheme + 3;
                    const std::size_t slash = urlBase.find('/', hostStart);
                    std::string hostPort = slash == std::string::npos ? urlBase.substr(hostStart) : urlBase.substr(hostStart, slash - hostStart);
                    const std::size_t colon = hostPort.find(':');
                    if (colon != std::string::npos) {
                        port = static_cast<INTERNET_PORT>(atoi(hostPort.c_str() + colon + 1));
                        hostPort.resize(colon);
                    }
                    MultiByteToWideChar(CP_UTF8, 0, hostPort.c_str(), -1, host, 64);
                }
            }
            return true;
        }
    }
    return false;
}

bool soapWan(const wchar_t* host, INTERNET_PORT port, const std::string& controlPath, const std::string& serviceUrn, const char* action, const char* inner, std::string& response) {
    std::string path = controlPath;
    if (path.empty() || path[0] != '/') {
        path.insert(path.begin(), '/');
    }
    const char* service = serviceUrn.empty() ? "urn:schemas-upnp-org:service:WANIPConnection:1" : serviceUrn.c_str();
    wchar_t pathWide[128] = {};
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, pathWide, 128);
    char body[1024];
    sprintf_s(
        body,
        "<?xml version=\"1.0\"?>"
        "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>",
        action,
        service,
        inner,
        action);
    wchar_t headers[256];
    swprintf_s(
        headers,
        L"Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \"%hs#%hs\"\r\n",
        service,
        action);
    return httpExchange(host, port, pathWide, L"POST", headers, body, response);
}

bool GameWindowApplyUrlBase(const std::string& xml, wchar_t* host, INTERNET_PORT& port) {
    std::string urlBase;
    if (!xmlValue(xml, "URLBase", urlBase)) {
        return false;
    }
    const std::size_t scheme = urlBase.find("://");
    if (scheme == std::string::npos) {
        return false;
    }
    const std::size_t hostStart = scheme + 3;
    const std::size_t slash = urlBase.find('/', hostStart);
    std::string hostPort = slash == std::string::npos ? urlBase.substr(hostStart) : urlBase.substr(hostStart, slash - hostStart);
    const std::size_t colon = hostPort.find(':');
    if (colon != std::string::npos) {
        port = static_cast<INTERNET_PORT>(atoi(hostPort.c_str() + colon + 1));
        hostPort.resize(colon);
    }
    MultiByteToWideChar(CP_UTF8, 0, hostPort.c_str(), -1, host, 64);
    return host[0] != L'\0';
}

void GameWindow::openPortForward() {
    m_portMapped = false;
    m_shareAddress[0] = '\0';
    m_upnpHost[0] = L'\0';
    m_upnpPort = 0;
    m_upnpPath.clear();
    m_upnpService.clear();

    char gateway[64] = {};
    if (!lanAndGateway(m_localIp, sizeof(m_localIp), gateway, sizeof(gateway)) &&
        !anyLanAddress(m_localIp, sizeof(m_localIp))) {
        strncpy_s(m_localIp, "127.0.0.1", _TRUNCATE);
        sprintf_s(m_shareAddress, "%s:%d", m_localIp, m_netPort);
        return;
    }

    auto tryMap = [&](const char* lanIp, const char* gatewayIp) {
        if (!lanIp || lanIp[0] == '\0') {
            return false;
        }
        wchar_t host[64] = {};
        INTERNET_PORT port = 1900;
        std::string controlPath;
        std::string serviceUrn;
        wchar_t path[128] = {};
        char location[256] = {};
        bool discovered = false;
        if (ssdpLocation(lanIp, location, sizeof(location)) && parseHttpUrl(location, host, port, path, 128)) {
            std::string xml;
            if (httpExchange(host, port, path, L"GET", nullptr, nullptr, xml) && findWanControl(xml, controlPath, serviceUrn)) {
                discovered = true;
                GameWindowApplyUrlBase(xml, host, port);
            }
        }
        if (!discovered && gatewayIp && gatewayIp[0] != '\0' && strcmp(gatewayIp, "0.0.0.0") != 0) {
            discovered = discoverGatewayControl(gatewayIp, host, port, controlPath, serviceUrn);
        }
        if (!discovered) {
            return false;
        }
        char inner[384];
        sprintf_s(
            inner,
            "<NewRemoteHost></NewRemoteHost>"
            "<NewExternalPort>%d</NewExternalPort>"
            "<NewProtocol>TCP</NewProtocol>"
            "<NewInternalPort>%d</NewInternalPort>"
            "<NewInternalClient>%s</NewInternalClient>"
            "<NewEnabled>1</NewEnabled>"
            "<NewPortMappingDescription>Project1 Game</NewPortMappingDescription>"
            "<NewLeaseDuration>0</NewLeaseDuration>",
            m_netPort,
            m_netPort,
            lanIp);
        std::string response;
        bool mapped = soapWan(host, port, controlPath, serviceUrn, "AddPortMapping", inner, response) &&
                      response.find("UPnPError") == std::string::npos;
        if (!mapped) {
            sprintf_s(
                inner,
                "<NewRemoteHost></NewRemoteHost>"
                "<NewExternalPort>%d</NewExternalPort>"
                "<NewProtocol>TCP</NewProtocol>"
                "<NewInternalPort>%d</NewInternalPort>"
                "<NewInternalClient>%s</NewInternalClient>"
                "<NewEnabled>1</NewEnabled>"
                "<NewPortMappingDescription>Project1 Game</NewPortMappingDescription>"
                "<NewLeaseDuration>3600</NewLeaseDuration>",
                m_netPort,
                m_netPort,
                lanIp);
            mapped = soapWan(host, port, controlPath, serviceUrn, "AddPortMapping", inner, response) &&
                     response.find("UPnPError") == std::string::npos;
        }
        if (!mapped) {
            return false;
        }
        strncpy_s(m_localIp, lanIp, _TRUNCATE);
        wcsncpy_s(m_upnpHost, host, _TRUNCATE);
        m_upnpPort = port;
        m_upnpPath = controlPath;
        m_upnpService = serviceUrn;
        m_portMapped = true;
        std::string publicIp;
        std::string ipResponse;
        if (soapWan(host, port, controlPath, serviceUrn, "GetExternalIPAddress", "", ipResponse)) {
            xmlValue(ipResponse, "NewExternalIPAddress", publicIp);
        }
        if (!publicIp.empty() && publicIp != "0.0.0.0") {
            sprintf_s(m_shareAddress, "%s:%d", publicIp.c_str(), m_netPort);
        } else {
            sprintf_s(m_shareAddress, "%s:%d", m_localIp, m_netPort);
        }
        return true;
    };

    if (tryMap(m_localIp, gateway)) {
        return;
    }

    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size > 0) {
        std::vector<unsigned char> buffer(size);
        IP_ADAPTER_INFO* adapters = reinterpret_cast<IP_ADAPTER_INFO*>(buffer.data());
        if (GetAdaptersInfo(adapters, &size) == NO_ERROR) {
            for (IP_ADAPTER_INFO* adapter = adapters; adapter; adapter = adapter->Next) {
                const char* ip = adapter->IpAddressList.IpAddress.String;
                const char* gw = adapter->GatewayList.IpAddress.String;
                if (!ip || ip[0] == '0' || strcmp(ip, m_localIp) == 0) {
                    continue;
                }
                if (tryMap(ip, gw)) {
                    return;
                }
            }
        }
    }
    sprintf_s(m_shareAddress, "%s:%d", m_localIp, m_netPort);
}

void GameWindow::closePortForward() {
    if (!m_portMapped) {
        return;
    }
    if (m_upnpHost[0] != L'\0' && !m_upnpPath.empty()) {
        char inner[160];
        sprintf_s(
            inner,
            "<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>TCP</NewProtocol>",
            m_netPort);
        std::string response;
        soapWan(m_upnpHost, m_upnpPort, m_upnpPath, m_upnpService, "DeletePortMapping", inner, response);
    }
    m_portMapped = false;
}

void GameWindow::copyShareAddress() {
    if (m_shareAddress[0] == '\0' || !OpenClipboard(m_hwnd)) {
        return;
    }
    EmptyClipboard();
    const std::size_t bytes = strlen(m_shareAddress) + 1;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (memory) {
        char* text = static_cast<char*>(GlobalLock(memory));
        if (text) {
            memcpy(text, m_shareAddress, bytes);
            GlobalUnlock(memory);
            SetClipboardData(CF_TEXT, memory);
        }
    }
    CloseClipboard();
}

void GameWindow::hostGame() {
    startNetwork();
    releaseFirewallSocket();
    stopNetwork();
    m_listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (m_listenSocket == INVALID_SOCKET) {
        return;
    }
    BOOL reuse = TRUE;
    setsockopt(m_listenSocket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<u_short>(m_netPort));
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(m_listenSocket, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0 || listen(m_listenSocket, 8) != 0) {
        closesocket(m_listenSocket);
        m_listenSocket = INVALID_SOCKET;
        return;
    }
    setNonBlocking(m_listenSocket);
    m_hosting = true;
    openPortForward();
}

void GameWindow::joinGame() {
    startNetwork();
    stopNetwork();
    SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == INVALID_SOCKET) {
        return;
    }
    char hostName[64] = {};
    strncpy_s(hostName, m_netHost, _TRUNCATE);
    int port = m_netPort;
    char* colon = strrchr(hostName, ':');
    if (colon && colon != hostName) {
        *colon = '\0';
        const int parsed = atoi(colon + 1);
        if (parsed > 0 && parsed <= 65535) {
            port = parsed;
            m_netPort = parsed;
        }
    }
    char portText[16];
    sprintf_s(portText, "%d", port);
    addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* resolved = nullptr;
    if (getaddrinfo(hostName, portText, &hints, &resolved) != 0 || !resolved) {
        closesocket(sock);
        return;
    }
    const sockaddr_in* resolvedAddr = reinterpret_cast<const sockaddr_in*>(resolved->ai_addr);
    const bool connected = connectWithTimeout(sock, *resolvedAddr, 5000);
    freeaddrinfo(resolved);
    if (!connected) {
        closesocket(sock);
        return;
    }
    BOOL nodelay = TRUE;
    setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
    BOOL keepalive = TRUE;
    setsockopt(sock, SOL_SOCKET, SO_KEEPALIVE, reinterpret_cast<const char*>(&keepalive), sizeof(keepalive));
    setNonBlocking(sock);
    m_sockets[0] = sock;
    m_hosting = false;
    char hello[64];
    sprintf_s(hello, "H %d\n", m_playerId);
    send(sock, hello, static_cast<int>(strlen(hello)), 0);
}

void GameWindow::sendNetLine(const char* line) {
    if (!line) {
        return;
    }
    const int length = static_cast<int>(strlen(line));
    for (int i = 0; i < 4; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            send(m_sockets[i], line, length, 0);
        }
    }
}

void GameWindow::sendShot(float x, float y, float z, float vx, float vy, float vz) {
    char line[128];
    sprintf_s(line, "F %d %.3f %.3f %.3f %.3f %.3f %.3f\n", m_playerId, x, y, z, vx, vy, vz);
    sendNetLine(line);
}

void GameWindow::sendDamage(int victimId, float amount, int part, float x, float y, float z) {
    char line[96];
    sprintf_s(line, "D %d %.1f %d %.3f %.3f %.3f\n", victimId, amount, part, x, y, z);
    sendNetLine(line);
}

void GameWindow::sendLocalState() {
    char line[128];
    sprintf_s(line, "P %d %.3f %.3f %.3f %.3f %.1f\n", m_playerId, m_playerX, m_playerY, m_playerZ, m_yaw, m_health);
    sendNetLine(line);
}

void GameWindow::sendWorldEvent(int type, float x, float y, float z) {
    char line[128];
    sprintf_s(line, "E %d %d %.3f %.3f %.3f\n", m_playerId, type, x, y, z);
    for (int i = 0; i < 4; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            send(m_sockets[i], line, static_cast<int>(strlen(line)), 0);
        }
    }
}

void GameWindow::sendBlock(float x, float y, float z, float yaw) {
    char line[128];
    sprintf_s(line, "B %d %.3f %.3f %.3f %.3f\n", m_playerId, x, y, z, yaw);
    for (int i = 0; i < 4; ++i) {
        if (m_sockets[i] != INVALID_SOCKET) {
            send(m_sockets[i], line, static_cast<int>(strlen(line)), 0);
        }
    }
}

void GameWindow::sendPlacedBlocks(SOCKET socket) {
    if (socket == INVALID_SOCKET) {
        return;
    }
    for (const PlaceBlock& block : m_blocks) {
        char line[128];
        sprintf_s(line, "B 0 %.3f %.3f %.3f %.3f\n", block.x, block.y, block.z, block.yaw);
        send(socket, line, static_cast<int>(strlen(line)), 0);
    }
}

void GameWindow::localListenText(wchar_t* out, std::size_t chars) const {
    wchar_t addresses[192] = L"";
    ULONG size = 0;
    GetAdaptersInfo(nullptr, &size);
    if (size > 0) {
        std::vector<unsigned char> buffer(size);
        IP_ADAPTER_INFO* adapters = reinterpret_cast<IP_ADAPTER_INFO*>(buffer.data());
        if (GetAdaptersInfo(adapters, &size) == NO_ERROR) {
            for (IP_ADAPTER_INFO* adapter = adapters; adapter; adapter = adapter->Next) {
                const char* ip = adapter->IpAddressList.IpAddress.String;
                if (!ip || ip[0] == '0' || strcmp(ip, "127.0.0.1") == 0 || strncmp(ip, "169.254.", 8) == 0) {
                    continue;
                }
                wchar_t wide[64] = {};
                MultiByteToWideChar(CP_UTF8, 0, ip, -1, wide, 64);
                if (addresses[0] != L'\0') {
                    wcscat_s(addresses, L", ");
                }
                wcscat_s(addresses, wide);
            }
        }
    }
    if (addresses[0] == L'\0') {
        wcscpy_s(addresses, L"this PC");
    }
    wchar_t share[80] = {};
    MultiByteToWideChar(CP_UTF8, 0, m_shareAddress, -1, share, 80);
    if (m_portMapped) {
        swprintf_s(out, chars, L"Hosting. Outside players join %s. Local addresses: %s", share, addresses);
    } else {
        swprintf_s(out, chars, L"Hosting. Router port open failed. Try %s", addresses);
    }
}

void GameWindow::handleNetLine(int slot, const char* line) {
    int id = 0;
    int type = 0;
    float x = 0, y = 0, z = 0, yaw = 0, health = 0;
    if (sscanf_s(line, "H %d", &id) == 1) {
        m_peerId[slot] = id;
        const int remote = remoteSlot(id);
        if (remote >= 0 && id != m_playerId) {
            m_remoteId[remote] = id;
            m_remoteLive[remote] = true;
        }
        return;
    }
    if (sscanf_s(line, "P %d %f %f %f %f %f", &id, &x, &y, &z, &yaw, &health) == 6) {
        if (id == m_playerId) {
            return;
        }
        const int remote = remoteSlot(id);
        if (remote >= 0) {
            m_remoteId[remote] = id;
            m_remoteX[remote] = x;
            m_remoteY[remote] = y;
            m_remoteZ[remote] = z;
            m_remoteYaw[remote] = yaw;
            m_remoteHealth[remote] = health;
            m_remoteLive[remote] = true;
        }
        m_peerId[slot] = id;
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < 4; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "L %d", &id) == 1 && id != m_playerId) {
        const int remote = remoteSlot(id);
        if (remote >= 0 && m_remoteLive[remote] && m_remoteId[remote] == id) {
            m_remoteLive[remote] = false;
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < 4; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "B %d %f %f %f %f", &id, &x, &y, &z, &yaw) == 5 && id != m_playerId) {
        bool exists = false;
        for (const PlaceBlock& block : m_blocks) {
            const float dx = block.x - x;
            const float dy = block.y - y;
            const float dz = block.z - z;
            if (dx * dx + dy * dy + dz * dz < 0.0025f) {
                exists = true;
                break;
            }
        }
        if (!exists && m_blocks.size() < kMaxBlocks) {
            m_blocks.push_back(PlaceBlock{x, y, z, yaw});
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < 4; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    if (sscanf_s(line, "E %d %d %f %f %f", &id, &type, &x, &y, &z) == 5 && id != m_playerId) {
        if (type == 1) {
            terrainExplode(x, y, z, 2.0f, 64.0f);
            destroyBlocksNear(x, y, z, 2.0f);
            spawnBlast(x, y, z);
            const float dx = m_playerX - x;
            const float dy = (m_playerY + 0.5f) - y;
            const float dz = m_playerZ - z;
            const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (dist < 4.0f) {
                hurtPlayer(55.0f * (1.0f - dist / 4.0f));
            }
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < 4; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    float vx = 0, vy = 0, vz = 0;
    if (sscanf_s(line, "F %d %f %f %f %f %f %f", &id, &x, &y, &z, &vx, &vy, &vz) == 7 && id != m_playerId) {
        spawnShot(id, x, y, z, vx, vy, vz);
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < 4; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
        return;
    }
    float amount = 0.0f;
    int part = 0;
    if (sscanf_s(line, "D %d %f %d %f %f %f", &id, &amount, &part, &x, &y, &z) == 6) {
        spawnBlood(x, y, z);
        if (id == m_playerId) {
            hurtPlayer(amount);
            if (part == 2) {
                m_legSlow = 5.0f;
            }
        }
        if (m_hosting) {
            char relay[128];
            sprintf_s(relay, "%s\n", line);
            for (int i = 0; i < 4; ++i) {
                if (i != slot && m_sockets[i] != INVALID_SOCKET) {
                    send(m_sockets[i], relay, static_cast<int>(strlen(relay)), 0);
                }
            }
        }
    }
}

void GameWindow::updateNetwork() {
    if (m_hosting && m_listenSocket != INVALID_SOCKET) {
        SOCKET incoming = accept(m_listenSocket, nullptr, nullptr);
        if (incoming != INVALID_SOCKET) {
            int slot = -1;
            for (int i = 0; i < 4; ++i) {
                if (m_sockets[i] == INVALID_SOCKET) {
                    slot = i;
                    break;
                }
            }
            if (slot >= 0) {
                BOOL nodelay = TRUE;
                setsockopt(incoming, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
                BOOL keepalive = TRUE;
                setsockopt(incoming, SOL_SOCKET, SO_KEEPALIVE, reinterpret_cast<const char*>(&keepalive), sizeof(keepalive));
                setNonBlocking(incoming);
                m_sockets[slot] = incoming;
                char hello[64];
                sprintf_s(hello, "H %d\n", m_playerId);
                send(incoming, hello, static_cast<int>(strlen(hello)), 0);
                sendPlacedBlocks(incoming);
            } else {
                closesocket(incoming);
            }
        }
    }

    for (int i = 0; i < 4; ++i) {
        if (m_sockets[i] == INVALID_SOCKET) {
            continue;
        }
        char chunk[128];
        const int got = recv(m_sockets[i], chunk, sizeof(chunk), 0);
        if (got == 0 || (got < 0 && WSAGetLastError() != WSAEWOULDBLOCK)) {
            closesocket(m_sockets[i]);
            m_sockets[i] = INVALID_SOCKET;
            if (m_hosting) {
                const int remote = remoteSlot(m_peerId[i]);
                if (m_peerId[i] != 0 && remote >= 0 && m_remoteLive[remote] && m_remoteId[remote] == m_peerId[i]) {
                    m_remoteLive[remote] = false;
                    char leave[32];
                    sprintf_s(leave, "L %d\n", m_peerId[i]);
                    for (int peer = 0; peer < 4; ++peer) {
                        if (peer != i && m_sockets[peer] != INVALID_SOCKET) {
                            send(m_sockets[peer], leave, static_cast<int>(strlen(leave)), 0);
                        }
                    }
                }
            } else {
                dropRemotes();
            }
            m_peerId[i] = 0;
            m_netLen[i] = 0;
            continue;
        }
        if (got < 0) {
            continue;
        }
        for (int n = 0; n < got; ++n) {
            if (chunk[n] == '\n') {
                m_netBuf[i][m_netLen[i]] = '\0';
                handleNetLine(i, m_netBuf[i]);
                m_netLen[i] = 0;
            } else if (m_netLen[i] < 255) {
                m_netBuf[i][m_netLen[i]++] = chunk[n];
            }
        }
    }

    m_netSendTimer += 0.016f;
    if (m_netSendTimer >= 0.05f) {
        m_netSendTimer = 0.0f;
        sendLocalState();
    }
}

void GameWindow::drawRemotePlayers() {
    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    for (int i = 0; i < 8; ++i) {
        if (!m_remoteLive[i]) {
            continue;
        }
        PlayerPose pose{};
        pose.x = m_remoteX[i];
        pose.y = m_remoteY[i];
        pose.z = m_remoteZ[i];
        pose.yaw = m_remoteYaw[i];
        pose.heightScale = 1.0f;
        pose.grounded = true;
        Vertex verts[kPlayerVertexCapacity];
        const UINT count = buildPlayerMesh(pose, verts, kPlayerVertexCapacity);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_context->Map(m_playerVB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            std::memcpy(mapped.pData, verts, sizeof(Vertex) * count);
            m_context->Unmap(m_playerVB.Get(), 0);
        }
        m_context->IASetVertexBuffers(0, 1, m_playerVB.GetAddressOf(), &stride, &offset);
        m_context->Draw(count, 0);
    }
}

void GameWindow::openNetworkView() {
    if (m_netHwnd) {
        ShowWindow(m_netHwnd, SW_SHOW);
        SetForegroundWindow(m_netHwnd);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW netClass{};
        netClass.cbSize = sizeof(netClass);
        netClass.lpfnWndProc = &GameWindow::netProc;
        netClass.hInstance = m_instance;
        netClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        netClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        netClass.lpszClassName = L"Project1NetworkView";
        RegisterClassExW(&netClass);
        registered = true;
    }
    RECT game{};
    GetWindowRect(m_hwnd, &game);
    CreateWindowExW(
        WS_EX_APPWINDOW, L"Project1NetworkView", L"Network",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        game.left + 48, game.top + 72, 460, 400,
        m_hwnd, nullptr, m_instance, this);
    if (m_netHwnd) {
        ShowWindow(m_netHwnd, SW_SHOW);
    }
}

LRESULT CALLBACK GameWindow::netProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    GameWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = static_cast<GameWindow*>(created->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_netHwnd = hwnd;
    } else {
        self = reinterpret_cast<GameWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (!self) {
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
    return self->handleNet(hwnd, msg, wp, lp);
}

LRESULT GameWindow::handleNet(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        wchar_t idText[16];
        wchar_t portText[16];
        wchar_t hostText[64];
        swprintf_s(idText, L"%d", m_playerId);
        swprintf_s(portText, L"%d", m_netPort);
        MultiByteToWideChar(CP_UTF8, 0, m_netHost, -1, hostText, 64);
        CreateWindowExW(0, L"STATIC", L"Player ID", WS_CHILD | WS_VISIBLE, 16, 16, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", idText, WS_CHILD | WS_VISIBLE, 110, 16, 200, 20, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5001)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Port", WS_CHILD | WS_VISIBLE, 16, 50, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", portText, WS_CHILD | WS_VISIBLE | ES_NUMBER, 110, 48, 200, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5002)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Join", WS_CHILD | WS_VISIBLE, 16, 84, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", hostText, WS_CHILD | WS_VISIBLE, 110, 82, 310, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5003)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Share", WS_CHILD | WS_VISIBLE, 16, 118, 80, 20, hwnd, nullptr, m_instance, nullptr);
        CreateWindowExW(WS_EX_CLIENTEDGE, L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_LEFT, 110, 116, 310, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5009)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Host", WS_CHILD | WS_VISIBLE, 16, 156, 80, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5004)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Connect", WS_CHILD | WS_VISIBLE, 104, 156, 80, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5005)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Copy", WS_CHILD | WS_VISIBLE, 192, 156, 80, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5008)), m_instance, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Disconnect", WS_CHILD | WS_VISIBLE, 280, 156, 100, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5006)), m_instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"Anyone can host. Press Host, then share the address.", WS_CHILD | WS_VISIBLE, 16, 200, 420, 120, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(5007)), m_instance, nullptr);
        return 0;
    }
    case WM_COMMAND: {
        wchar_t text[64] = {};
        GetWindowTextW(GetDlgItem(hwnd, 5002), text, 16);
        m_netPort = _wtoi(text);
        if (m_netPort < 1 || m_netPort > 65535) {
            m_netPort = 27015;
        }
        GetWindowTextW(GetDlgItem(hwnd, 5003), text, 64);
        WideCharToMultiByte(CP_UTF8, 0, text, -1, m_netHost, 64, nullptr, nullptr);
        if (LOWORD(wp) == 5004) {
            hostGame();
            if (m_hosting) {
                wchar_t status[256] = {};
                wchar_t share[80] = {};
                localListenText(status, 256);
                MultiByteToWideChar(CP_UTF8, 0, m_shareAddress, -1, share, 80);
                SetWindowTextW(GetDlgItem(hwnd, 5009), share);
                SetWindowTextW(GetDlgItem(hwnd, 5007), status);
            } else {
                SetWindowTextW(GetDlgItem(hwnd, 5007), L"Could not host on that port.");
            }
        } else if (LOWORD(wp) == 5005) {
            joinGame();
            SetWindowTextW(GetDlgItem(hwnd, 5007), m_sockets[0] != INVALID_SOCKET ? L"Connected." : L"Could not connect. Paste the host Share address.");
        } else if (LOWORD(wp) == 5008) {
            copyShareAddress();
            SetWindowTextW(GetDlgItem(hwnd, 5007), m_shareAddress[0] ? L"Share address copied." : L"Host first to get a share address.");
        } else if (LOWORD(wp) == 5006) {
            stopNetwork();
            SetWindowTextW(GetDlgItem(hwnd, 5009), L"");
            SetWindowTextW(GetDlgItem(hwnd, 5007), L"Disconnected");
        }
        return 0;
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_HIDE);
        return 0;
    case WM_DESTROY:
        m_netHwnd = nullptr;
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR cmd, int showCommand) {
    enableDpiAwareness();
    if (cmd && wcsstr(cmd, L"--allow-firewall")) {
        return authorizeGameFirewall() ? 0 : 1;
    }
    ensureOutsideFirewallAccess();

    GameWindow window;
    if (!window.create(instance)) {
        return 1;
    }
    return window.run(showCommand);
}
