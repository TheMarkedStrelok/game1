#pragma once

#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <wrl/client.h>

#include "models/vertex.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct PlaceBlock {
    float x;
    float y;
    float z;
    float yaw;
};

// Window sizes offered by the Settings menu. The client area opens at 1920x1080.
struct WindowSize {
    int width;
    int height;
    const wchar_t* label;
};

inline constexpr WindowSize kStandardSizes[] = {
    {640, 480, L"640 x 480"},
    {800, 600, L"800 x 600"},
    {1024, 768, L"1024 x 768"},
    {1280, 720, L"1280 x 720"},
    {1280, 800, L"1280 x 800"},
    {1366, 768, L"1366 x 768"},
    {1600, 900, L"1600 x 900"},
    {1680, 1050, L"1680 x 1050"},
    {1920, 1080, L"1920 x 1080"},
    {1920, 1200, L"1920 x 1200"},
    {2560, 1440, L"2560 x 1440"},
    {3840, 2160, L"3840 x 2160"},
};

inline constexpr int kStandardSizeCount =
    static_cast<int>(sizeof(kStandardSizes) / sizeof(kStandardSizes[0]));
inline constexpr int kDefaultSizeIndex = 8;

static_assert(kStandardSizes[kDefaultSizeIndex].width == 1920, "default width");
static_assert(kStandardSizes[kDefaultSizeIndex].height == 1080, "default height");

constexpr UINT kSizeMenuBase = 1000;
constexpr UINT kMemoryViewCommand = 2000;
constexpr UINT kFullscreenCommand = 2001;
constexpr UINT kAudioCommand = 2002;
constexpr UINT kSaveSettingsCommand = 2003;
constexpr UINT kNetworkCommand = 2004;

// Remote and System exist so a caller can ask — both are refused.
// The memory view only reads this process.
enum class MemoryScope {
    Local = 0,
    Remote = 1,
    System = 2,
};

struct MemoryRegion {
    std::uintptr_t base;
    std::size_t size;
    DWORD protect;
    DWORD type;
    wchar_t image[64];
};

struct GpuInfo {
    wchar_t name[128];
    UINT vendorId;
    bool isAmd;
    bool isIntel;
};

class GameWindow {
public:
    GameWindow() = default;
    ~GameWindow();

    GameWindow(const GameWindow&) = delete;
    GameWindow& operator=(const GameWindow&) = delete;

    bool create(HINSTANCE instance);
    int run(int showCommand);

    // Fills `out` only when scope is MemoryScope::Local.
    static bool collectLocalRegions(MemoryScope scope, std::vector<MemoryRegion>& out);

private:
    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK memoryProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK audioProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK netProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    LRESULT handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleMemory(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleAudio(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleNet(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    bool initDevice();
    bool createSwapChain(int width, int height);
    bool createRenderTarget();
    bool createShaders();
    bool createScene();
    void releaseGpu();
    void resize(int width, int height);
    void updatePlayer(float dt);
    void writePlayerModel();
    void setMouseLock(bool locked);
    void uploadTerrain();
    void useSelected();
    void throwGrenade();
    void fireRifle();
    void digShovel();
    void placeBlock();
    void updateBlockPreview();
    void writeBlocks();
    void destroyBlocksNear(float x, float y, float z, float radius);
    bool groundAt(float x, float z, float& height) const;
    bool blockBlocksMove(float x, float feetY, float z) const;
    bool pointInBlock(const PlaceBlock& block, float x, float y, float z) const;
    void sendBlock(float x, float y, float z, float yaw);
    void sendPlacedBlocks(SOCKET socket);
    void sendNetLine(const char* line);
    void sendShot(float x, float y, float z, float vx, float vy, float vz);
    void sendDamage(int victimId, float amount, int part, float x, float y, float z);
    bool segmentHitsPlayer(float x0, float y0, float z0, float x1, float y1, float z1, float px, float py, float pz, float yaw, float heightScale, int& part, float& hitX, float& hitY, float& hitZ) const;
    int spawnShot(int owner, float x, float y, float z, float vx, float vy, float vz);
    void localListenText(wchar_t* out, std::size_t chars) const;
    void updateDig(float dt);
    void hurtPlayer(float amount);
    void respawnPlayer();
    void aimRay(float& ox, float& oy, float& oz, float& dx, float& dy, float& dz) const;
    void updateGrenades(float dt);
    void updateShots(float dt);
    void writeGrenades();
    void spawnBlast(float x, float y, float z);
    void spawnDigDirt(float x, float y, float z);
    void spawnBlood(float x, float y, float z);
    void setFullscreen(bool fullscreen);
    void updateBlast(float dt);
    void writeBlast();
    void playSoundFile(const wchar_t* file, const wchar_t* alias, bool loop, int category, float x, float y, float z, bool keepAudible);
    void setSoundVolume(const wchar_t* alias, int category, float x, float y, float z, bool keepAudible);
    void openAudioView();
    void openNetworkView();
    void loadSettings();
    void saveSettings();
    bool settingsDifferFromFile() const;
    void startNetwork();
    void stopNetwork();
    void assignPlayerId();
    void requestFirewallAccess();
    void releaseFirewallSocket();
    void hostGame();
    void joinGame();
    void openPortForward();
    void closePortForward();
    void copyShareAddress();
    void updateNetwork();
    void sendLocalState();
    void sendWorldEvent(int type, float x, float y, float z);
    void handleNetLine(int slot, const char* line);
    int remoteSlot(int id);
    void dropRemotes();
    void drawRemotePlayers();
    void stopSound(const wchar_t* alias);
    void writeHud();
    float playerHeight() const;
    void render();
    void applyClientSize(int width, int height);
    void syncSizeMenu();
    void openMemoryView();
    void refreshMemoryView();
    void showRegionPreview(int index);

    HINSTANCE m_instance = nullptr;
    HWND m_hwnd = nullptr;
    HWND m_memoryHwnd = nullptr;
    HWND m_audioHwnd = nullptr;
    HWND m_netHwnd = nullptr;
    int m_playerId = 1;
    int m_netPort = 27015;
    char m_netHost[64] = "127.0.0.1";
    bool m_winsock = false;
    bool m_hosting = false;
    bool m_portMapped = false;
    char m_localIp[64]{};
    char m_shareAddress[80]{};
    wchar_t m_upnpHost[64]{};
    unsigned short m_upnpPort = 0;
    std::string m_upnpPath;
    std::string m_upnpService;
    HANDLE m_frameWait = nullptr;
    UINT m_swapFlags = 0;
    std::vector<Vertex> m_terrainVerts;
    std::vector<std::uint32_t> m_terrainIndices;
    SOCKET m_listenSocket = INVALID_SOCKET;
    SOCKET m_firewallSocket = INVALID_SOCKET;
    SOCKET m_sockets[4] = {INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET};
    char m_netBuf[4][256]{};
    int m_netLen[4]{};
    int m_peerId[4]{};
    int m_remoteId[8]{};
    float m_remoteX[8]{};
    float m_remoteY[8]{};
    float m_remoteZ[8]{};
    float m_remoteYaw[8]{};
    float m_remoteHealth[8]{};
    bool m_remoteLive[8]{};
    float m_netSendTimer = 0.0f;
    int m_windowedW = kStandardSizes[kDefaultSizeIndex].width;
    int m_windowedH = kStandardSizes[kDefaultSizeIndex].height;
    int m_volGeneral = 80;
    int m_volFirearms = 85;
    int m_volWalking = 70;
    HWND m_memoryList = nullptr;
    HWND m_memoryHex = nullptr;
    HWND m_memoryLabel = nullptr;
    HFONT m_memoryFont = nullptr;

    int m_clientW = kStandardSizes[kDefaultSizeIndex].width;
    int m_clientH = kStandardSizes[kDefaultSizeIndex].height;
    int m_sizeIndex = kDefaultSizeIndex;
    bool m_classRegistered = false;
    bool m_memoryClassRegistered = false;
    bool m_fullscreen = false;
    RECT m_windowedRect{};
    DWORD m_windowedStyle = WS_OVERLAPPEDWINDOW;

    // Feet position. Standing body is 1x1x1. The floor is 250x250 on the XZ plane.
    float m_playerX = 0.0f;
    float m_playerY = 0.0f;
    float m_playerZ = 14.0f;
    float m_velY = 0.0f;
    float m_yaw = 3.14159265f;
    float m_pitch = -0.18f;
    bool m_grounded = true;
    bool m_crouching = false;
    bool m_jumpHeld = false;
    float m_walkPhase = 0.0f;
    float m_moveBlend = 0.0f;
    long long m_qpcFreq = 0;
    long long m_qpcLast = 0;
    bool m_looking = false;
    bool m_aiming = false;
    bool m_mouseLocked = false;
    bool m_lockChordHeld = false;
    POINT m_lookCursor{};
    UINT m_skyCount = 0;
    UINT m_floorIndexCount = 0;
    UINT m_axisCount = 0;
    UINT m_playerCount = 0;
    UINT m_grenadeCount = 0;
    UINT m_hudCount = 0;
    UINT m_blockCount = 0;
    UINT m_outlineCount = 0;
    bool m_blockPreview = false;
    float m_previewX = 0.0f;
    float m_previewY = 0.0f;
    float m_previewZ = 0.0f;
    float m_previewYaw = 0.0f;
    std::vector<PlaceBlock> m_blocks;
    int m_hotbar = 0;
    bool m_inventoryOpen = false;
    bool m_useHeld = false;
    bool m_tabHeld = false;
    bool m_hotbarHeld[6]{};
    int m_hotbarId[6]{};
    int m_hotbarCount[6]{};
    int m_bagId[12]{};
    int m_bagCount[12]{};
    float m_nadeX[8]{};
    float m_nadeY[8]{};
    float m_nadeZ[8]{};
    float m_nadeVX[8]{};
    float m_nadeVY[8]{};
    float m_nadeVZ[8]{};
    float m_nadeFuse[8]{};
    bool m_nadeLive[8]{};
    bool m_nadeArmed[8]{};
    bool m_nadeLanded[8]{};
    float m_bolt = 0.0f;
    float m_digTime = 0.0f;
    float m_digPhase = 0.0f;
    float m_digX = 0.0f;
    float m_digY = 0.0f;
    float m_digZ = 0.0f;
    float m_health = 100.0f;
    float m_legSlow = 0.0f;
    float m_hitMarker = 0.0f;
    float m_fallStart = 0.0f;
    bool m_falling = false;
    float m_shotX[12]{};
    float m_shotY[12]{};
    float m_shotZ[12]{};
    float m_shotVX[12]{};
    float m_shotVY[12]{};
    float m_shotVZ[12]{};
    float m_shotLife[12]{};
    bool m_shotLive[12]{};
    int m_shotOwner[12]{};
    bool m_walkingSound = false;
    float m_blastX[48]{};
    float m_blastY[48]{};
    float m_blastZ[48]{};
    float m_blastVX[48]{};
    float m_blastVY[48]{};
    float m_blastVZ[48]{};
    float m_blastLife[48]{};
    float m_blastSize[48]{};
    int m_blastKind[48]{};
    UINT m_blastCount = 0;

    GpuInfo m_gpu{};
    std::vector<MemoryRegion> m_regions;

    Microsoft::WRL::ComPtr<IDXGIFactory2> m_factory;
    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<IDXGISwapChain2> m_swap;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_target;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_depth;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_depthView;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthOn;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthOff;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vertexShader;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_pixelShader;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterizer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_frameCB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_skyVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_floorVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_floorIB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_axisVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_playerVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_grenadeVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_blastVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_hudVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_blockVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_outlineVB;
};
