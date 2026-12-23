#pragma once

#define _WIN32_WINNT 0x0A00
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <d3d11.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <dxgi1_3.h>
#include <DirectXMath.h>
#include <wrl/client.h>

#include "models/vertex.hpp"
#include "models/weapon.hpp"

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
inline constexpr int kMaxPeers = 9;
inline constexpr int kMaxRemotes = 9;
inline constexpr int kTeamBlue = 0;
inline constexpr int kTeamRed = 1;
inline constexpr int kTeamMax = 5;
inline constexpr int kKillPoints = 10;
inline constexpr int kWinScore = 300;
inline constexpr float kMatchSeconds = 600.0f;
inline constexpr float kReviveSeconds = 4.0f;
inline constexpr float kCountdownSeconds = 5.0f;
inline constexpr float kWinScreenSeconds = 5.0f;

static_assert(kStandardSizes[kDefaultSizeIndex].width == 1920, "default width");
static_assert(kStandardSizes[kDefaultSizeIndex].height == 1080, "default height");

constexpr UINT kSizeMenuBase = 1000;
constexpr UINT kMemoryViewCommand = 2000;
constexpr UINT kFullscreenCommand = 2001;
constexpr UINT kAudioCommand = 2002;
constexpr UINT kSaveSettingsCommand = 2003;
constexpr UINT kNetworkCommand = 2004;
constexpr UINT kNameCommand = 2005;
constexpr UINT kAimCommand = 2006;
constexpr UINT kDevMortarCommand = 2007;
constexpr UINT kUnstuckCommand = 2008;
constexpr UINT kDevThirdPersonCommand = 2009;
constexpr UINT kDevGasCommand = 2010;
constexpr UINT kDevUnlockCommand = 2011;
constexpr UINT kDevSpawnCommand = 2012;
constexpr UINT kDevTeamBlueCommand = 2013;
constexpr UINT kDevTeamRedCommand = 2014;
constexpr UINT kDevFireCommand = 2015;
constexpr UINT kDevMenuCommand = 2016;
constexpr UINT kDevWallhackCommand = 2017;
constexpr UINT kDevKickCommand = 2018;
constexpr UINT kDevDownedCommand = 2019;
constexpr UINT kDevWinCommand = 2020;
constexpr UINT kDevRestartCommand = 2021;
constexpr UINT kDevWeatherClearCommand = 2022;
constexpr UINT kDevWeatherFogCommand = 2023;
constexpr UINT kDevWeatherRainCommand = 2024;
inline constexpr int kWeatherClear = 0;
inline constexpr int kWeatherFog = 1;
inline constexpr int kWeatherRain = 2;
inline constexpr int kRainCount = 420;
constexpr int kDevPlayerListId = 7101;
constexpr int kDevReasonEditId = 7102;

enum class GameScreen {
    Menu = 0,
    Playing = 1,
    Pause = 2,
    Settings = 3,
};
inline constexpr int kDummyMax = 8;
inline constexpr int kDummyIdBase = 900;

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
    static LRESULT CALLBACK aimProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK netProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK nameProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK devPassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK devMenuProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK updateLockProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    LRESULT handle(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleMemory(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleAudio(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleAim(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleNet(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleName(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleDevPass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleDevMenu(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT handleUpdateLock(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);

    bool initDevice();
    bool createSwapChain(int width, int height);
    bool createRenderTarget();
    bool createUiText();
    void releaseUiText();
    void drawUiText();
    void enterMatch();
    void leaveToMenu();
    void clickFrontEnd(int x, int y);
    void updateFrontEnd(float dt);
    void openDevMenu();
    void checkRepoFiles();
    void openUpdateLock();
    void applyRepoUpdate();
    void restartAfterUpdate();
    bool frontEndOpen() const;
    bool createShaders();
    bool createScene();
    void releaseGpu();
    void resize(int width, int height);
    void updatePlayer(float dt);
    void writePlayerModel();
    void setMouseLock(bool locked);
    void uploadTerrain();
    void uploadScenery();
    void rollWeather();
    void applyWeather(int weather);
    void updateWeather(float dt);
    void writeRain();
    void uploadShadows();
    bool createShadowResources();
    void placeAtTeamSpawn();
    void beginRound(unsigned seed);
    void finishMatch();
    void tryRevive();
    void updateRevive(float dt, bool holding);
    void finishRevive();
    void reviveLocal();
    void sendReviveState();
    void startCountdown();
    void restartMatch();
    bool matchFrozen() const;
    void awardTeamKill();
    void noteKill(int victimId, int weapon);
    void pushKillFeed(int killerId, int victimId, int weapon);
    void updateKillFeed(float dt);
    const char* nameForId(int id) const;
    int teamForId(int id) const;
    void spawnSmoke(float x, float y, float z);
    void sendTeamState();
    void sendScores();
    int teamCount(int team) const;
    int chooseTeam() const;
    bool remoteIsTeammate(int remote) const;
    bool idIsTeammate(int id) const;
    bool menuCursorWanted() const;
    void setCursorHidden(bool hidden);
    void syncMenuCursor();
    void useSelected();
    void throwGrenade();
    void fireRifle();
    void fireHitscan(float ox, float oy, float oz, float dx, float dy, float dz);
    void applyShotHit(int remote, int part, float hitX, float hitY, float hitZ, bool headshotKill);
    void applyDummyHit(int dummy, int part, float hitX, float hitY, float hitZ, bool headshotKill);
    int magSizeFor(int weapon) const;
    void startReload();
    void updateReload(float dt);
    void refillMagazines();
    void noteCombat();
    void updateBirds(float dt);
    bool requireDev(UINT command);
    void runDevCommand(UINT command);
    void openDevPass();
    int spawnDummyAtAim();
    void spawnDownedTeammate();
    void syncDevMenu();
    void refreshDevPlayers();
    void sendKills();
    void kickPlayer(int id, const char* reason);
    void applyKick(int id, const char* reason);
    bool dummyIsTeammate(int dummy) const;
    void hurtDummy(int dummy, float amount, int weapon);
    void useBandage();
    void loadWeapons();
    void writeWeapons();
    void setLoadoutOpen(bool open);
    void clickLoadout(int x, int y);
    float currentShotVolume() const;
    void refillExpendables();
    void digShovel();
    void placeBlock();
    void updateBlockPreview();
    void writeBlocks();
    void destroyBlocksNear(float x, float y, float z, float radius);
    bool groundAt(float x, float z, float& height) const;
    bool standAt(float x, float z, float feetY, float& height) const;
    bool moveBlocked(float x, float z) const;
    void applyRecoil();
    void updateRecoil(float dt);
    bool blockBlocksMove(float x, float feetY, float z) const;
    bool pointInBlock(const PlaceBlock& block, float x, float y, float z) const;
    void sendBlock(float x, float y, float z, float yaw);
    void sendPlacedBlocks(SOCKET socket);
    void sendNetLine(const char* line);
    void sendShot(float x, float y, float z, float vx, float vy, float vz, float volume, bool automatic);
    void applyGunSpread(float& dx, float& dy, float& dz) const;
    bool rifleAiming() const;
    void stopAutoFire();
    void viewPose(float& eyeX, float& eyeY, float& eyeZ, float& fwdX, float& fwdY, float& fwdZ, float& rightX, float& rightZ, float& fov) const;
    void sendName();
    void sendDamage(int victimId, float amount, int part, float x, float y, float z);
    bool segmentHitsPlayer(float x0, float y0, float z0, float x1, float y1, float z1, float px, float py, float pz, float yaw, float heightScale, int& part, float& hitX, float& hitY, float& hitZ) const;
    int spawnShot(int owner, float x, float y, float z, float vx, float vy, float vz);
    void localListenText(wchar_t* out, std::size_t chars) const;
    void updateDig(float dt);
    void hurtPlayer(float amount);
    void enterDeath();
    void respawnPlayer();
    void updateDeath(float dt, bool focused);
    void clickDeathScreen(int x, int y);
    void aimRay(float& ox, float& oy, float& oz, float& dx, float& dy, float& dz) const;
    void updateGrenades(float dt);
    void updateShots(float dt);
    void writeGrenades();
    void spawnBlast(float x, float y, float z);
    void grantMortar();
    void grantGas();
    void grantFire();
    void noteKillstreak();
    void updateMortarAim();
    void fireMortar();
    void startMortarStrike(float x, float y, float z, bool fromLocal);
    void updateGasAim();
    void fireGas();
    void startGasStrike(float x, float y, float z, bool fromLocal, int callerId);
    void updateGas(float dt);
    void releaseGasCloud(float x, float y, float z, int callerId);
    bool insideGas(float x, float y, float z) const;
    void writeGas();
    void updateFireAim();
    void fireFireBomb();
    void startFireStrike(float x, float y, float z, bool fromLocal, int callerId);
    void updateFire(float dt);
    void releaseNapalm(float x, float y, float z, int callerId);
    bool insideFire(float x, float y, float z) const;
    void placeMortarTargets();
    void updateMortar(float dt);
    void detonateMortar(float x, float y, float z, bool fromLocal, int callerId);
    void addScorch(float x, float y, float z);
    void tryUnstuck();
    bool playerWithin(float range) const;
    void spawnDigDirt(float x, float y, float z);
    void spawnBlood(float x, float y, float z);
    void setFullscreen(bool fullscreen);
    void updateBlast(float dt);
    void writeBlast();
    void playSoundFile(const wchar_t* file, const wchar_t* alias, bool loop, int category, float x, float y, float z, bool keepAudible, float gain = 1.0f);
    void setSoundVolume(const wchar_t* alias, int category, float x, float y, float z, bool keepAudible, float gain = 1.0f);
    void openAudioView();
    void openAimView();
    void openNetworkView();
    void openNameView();
    void applyPlayerName(const wchar_t* text);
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
    void updateRemotePlayers(float dt);
    void sendLocalState();
    void sendWorldEvent(int type, float x, float y, float z);
    void sendWorldSound(int kind, float x, float y, float z, float gain = 1.0f);
    void playWorldSound(int id, int kind, float x, float y, float z, float gain);
    void updateRemoteSounds();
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
    HWND m_aimHwnd = nullptr;
    HWND m_netHwnd = nullptr;
    HWND m_nameHwnd = nullptr;
    HWND m_devPassHwnd = nullptr;
    HWND m_devMenuHwnd = nullptr;
    HWND m_updateHwnd = nullptr;
    GameScreen m_screen = GameScreen::Menu;
    bool m_settingsFromPause = false;
    bool m_quitConfirm = false;
    bool m_escHeld = false;
    bool m_zeroHeld = false;
    float m_menuTime = 0.0f;
    float m_crossR = 0.95f;
    float m_crossG = 0.95f;
    float m_crossB = 0.92f;
    int m_playerId = 1;
    char m_playerName[24] = "Player";
    char m_remoteName[9][24]{};
    int m_kills = 0;
    int m_streakKills = 0;
    int m_fps = 0;
    int m_fpsFrames = 0;
    float m_fpsTime = 0.0f;
    bool m_mortarReady = false;
    bool m_mortarAiming = false;
    bool m_uHeld = false;
    float m_mortarX = 0.0f;
    float m_mortarY = 0.0f;
    float m_mortarZ = 0.0f;
    float m_mortarShotX[6]{};
    float m_mortarShotY[6]{};
    float m_mortarShotZ[6]{};
    float m_mortarShotDelay[6]{};
    bool m_mortarShotLive[6]{};
    bool m_mortarInbound = false;
    bool m_mortarFromLocal = false;
    float m_mortarWait = 0.0f;
    float m_mortarDropGap = 0.0f;
    int m_mortarDropped = 0;
    float m_mortarShellX[6]{};
    float m_mortarShellY[6]{};
    float m_mortarShellZ[6]{};
    float m_mortarShellVY[6]{};
    bool m_mortarShellLive[6]{};
    bool m_jetLive = false;
    float m_jetTime = 0.0f;
    float m_jetX = 0.0f;
    float m_jetY = 0.0f;
    float m_jetZ = 0.0f;
    bool m_gasReady = false;
    bool m_gasAiming = false;
    bool m_yHeld = false;
    bool m_gHeld = false;
    bool m_gasMask = false;
    float m_gasAimX = 0.0f;
    float m_gasAimY = 0.0f;
    float m_gasAimZ = 0.0f;
    bool m_gasInbound = false;
    bool m_gasFromLocal = false;
    int m_gasCaller = 0;
    float m_gasWait = 0.0f;
    float m_gasDropX = 0.0f;
    float m_gasDropY = 0.0f;
    float m_gasDropZ = 0.0f;
    bool m_gasShellLive = false;
    float m_gasShellY = 0.0f;
    float m_gasShellVY = 0.0f;
    bool m_gasJetLive = false;
    float m_gasJetTime = 0.0f;
    float m_gasJetX = 0.0f;
    float m_gasJetY = 0.0f;
    float m_gasJetZ = 0.0f;
    float m_gasHurtTime = 0.0f;
    int m_gasHurtBy = 0;
    float m_gasPromptTime = 0.0f;
    bool m_canLive[8]{};
    float m_canX[8]{};
    float m_canY[8]{};
    float m_canZ[8]{};
    int m_canCount = 0;
    bool m_cloudLive[4]{};
    float m_cloudX[4]{};
    float m_cloudY[4]{};
    float m_cloudZ[4]{};
    float m_cloudAge[4]{};
    int m_cloudCaller[4]{};
    float m_cloudOffX[4][48]{};
    float m_cloudOffY[4][48]{};
    float m_cloudOffZ[4][48]{};
    float m_cloudSize[4][48]{};
    bool m_remoteGasAlive[9]{};
    UINT m_gasCanCount = 0;
    UINT m_gasCloudCount = 0;
    UINT m_fireSolidCount = 0;
    UINT m_fireGlowCount = 0;
    bool m_fireReady = false;
    bool m_fireAiming = false;
    bool m_hHeld = false;
    float m_fireAimX = 0.0f;
    float m_fireAimY = 0.0f;
    float m_fireAimZ = 0.0f;
    bool m_fireInbound = false;
    bool m_fireFromLocal = false;
    int m_fireCaller = 0;
    float m_fireWait = 0.0f;
    float m_fireDropX = 0.0f;
    float m_fireDropY = 0.0f;
    float m_fireDropZ = 0.0f;
    bool m_fireShellLive = false;
    float m_fireShellY = 0.0f;
    float m_fireShellVY = 0.0f;
    bool m_fireJetLive = false;
    float m_fireJetTime = 0.0f;
    float m_fireJetX = 0.0f;
    float m_fireJetY = 0.0f;
    float m_fireJetZ = 0.0f;
    float m_fireHurtTime = 0.0f;
    bool m_fireLive[4]{};
    float m_fireX[4]{};
    float m_fireY[4]{};
    float m_fireZ[4]{};
    float m_fireAge[4]{};
    int m_fireZoneCaller[4]{};
    float m_fireOffX[4][32]{};
    float m_fireOffY[4][32]{};
    float m_fireOffZ[4][32]{};
    float m_fireSize[4][32]{};
    bool m_remoteFireAlive[9]{};
    float m_dummyFireTime[8]{};
    float m_stillTime = 0.0f;
    float m_stillX = 0.0f;
    float m_stillY = 0.0f;
    float m_stillZ = 0.0f;
    float m_unstuckWarn = 0.0f;
    int m_feedKiller[6]{};
    int m_feedVictim[6]{};
    int m_feedWeapon[6]{};
    float m_feedLife[6]{};
    int m_feedCount = 0;
    float m_scorchX[48]{};
    float m_scorchY[48]{};
    float m_scorchZ[48]{};
    int m_scorchCount = 0;
    int m_team = 0;
    int m_blueScore = 0;
    int m_redScore = 0;
    int m_winTeam = -1;
    float m_winTimer = 0.0f;
    unsigned m_worldSeed = 1;
    bool m_roundLocked = false;
    int m_remoteShotSound = 0;
    DirectX::XMFLOAT4X4 m_hudViewProj{};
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
    SOCKET m_sockets[9] = {INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET};
    char m_netBuf[9][256]{};
    int m_netLen[9]{};
    int m_peerId[9]{};
    int m_remoteId[9]{};
    float m_remoteX[9]{};
    float m_remoteY[9]{};
    float m_remoteZ[9]{};
    float m_remoteYaw[9]{};
    float m_remoteTargetX[9]{};
    float m_remoteTargetY[9]{};
    float m_remoteTargetZ[9]{};
    float m_remoteTargetYaw[9]{};
    float m_remoteHealth[9]{};
    int m_remoteTeam[9]{-1, -1, -1, -1, -1, -1, -1, -1, -1};
    bool m_remoteLive[9]{};
    bool m_remotePose[9]{};
    bool m_remoteAutoLive[9]{};
    float m_remoteAutoTime[9]{};
    bool m_remoteWalkLive[9]{};
    bool m_remoteDigLive[9]{};
    float m_netSendTimer = 0.0f;
    int m_windowedW = kStandardSizes[kDefaultSizeIndex].width;
    int m_windowedH = kStandardSizes[kDefaultSizeIndex].height;
    int m_volGeneral = 80;
    int m_volFirearms = 85;
    int m_volWalking = 70;
    int m_aimScoped = 50;
    int m_aimRegular = 50;
    float m_recoilPitch = 0.0f;
    float m_recoilYaw = 0.0f;
    float m_recoilFrom = 0.0f;
    float m_recoilYawFrom = 0.0f;
    float m_recoilRecover = 0.0f;
    int m_recoilShots = 0;
    HWND m_memoryList = nullptr;
    HWND m_memoryHex = nullptr;
    HWND m_memoryLabel = nullptr;
    HFONT m_memoryFont = nullptr;

    int m_clientW = kStandardSizes[kDefaultSizeIndex].width;
    int m_clientH = kStandardSizes[kDefaultSizeIndex].height;
    int m_sizeIndex = kDefaultSizeIndex;
    bool m_classRegistered = false;
    bool m_memoryClassRegistered = false;
    bool m_fullscreen = true;
    RECT m_windowedRect{};
    DWORD m_windowedStyle = WS_OVERLAPPEDWINDOW;

    // Feet position. Standing body is 1x1x1. The floor is 80x80 on the XZ plane.
    float m_playerX = -35.0f;
    float m_playerY = 0.0f;
    float m_playerZ = -35.0f;
    float m_velY = 0.0f;
    float m_yaw = 3.14159265f;
    float m_pitch = -0.18f;
    bool m_grounded = true;
    bool m_crouching = false;
    bool m_jumpHeld = false;
    float m_walkPhase = 0.0f;
    float m_moveBlend = 0.0f;
    float m_animTime = 0.0f;
    float m_shootAnim = 0.0f;
    float m_remoteAnimTime[9]{};
    float m_remoteShootAnim[9]{};
    float m_remotePrevX[9]{};
    float m_remotePrevZ[9]{};
    float m_dummyAnimTime[8]{};
    long long m_qpcFreq = 0;
    long long m_qpcLast = 0;
    bool m_looking = false;
    bool m_aiming = false;
    bool m_firstPerson = true;
    bool m_iHeld = false;
    bool m_autoSound = false;
    bool m_mouseLocked = false;
    bool m_lockChordHeld = false;
    bool m_cursorHidden = false;
    bool m_menuLoop = false;
    POINT m_lookCursor{};
    UINT m_skyCount = 0;
    UINT m_floorIndexCount = 0;
    UINT m_axisCount = 0;
    UINT m_playerCount = 0;
    UINT m_grenadeCount = 0;
    UINT m_hudCount = 0;
    UINT m_weaponCount = 0;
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
    bool m_leaderboardOpen = false;
    bool m_eHeld = false;
    float m_matchLeft = 600.0f;
    int m_deaths = 0;
    bool m_lastHitHead = false;
    bool m_canRevive = false;
    bool m_remoteRevivable[9]{};
    bool m_dummyRevivable[8]{};
    float m_reviveTime = 0.0f;
    int m_reviveRemote = -1;
    int m_reviveDummy = -1;
    float m_countdown = 0.0f;
    float m_goTime = 0.0f;
    char m_killNotice[32]{};
    float m_killNoticeTime = 0.0f;
    bool m_loadoutOpen = false;
    bool m_bHeld = false;
    int m_weaponIndex = 0;
    int m_optic = -1;
    int m_silencer = -1;
    int m_loadoutMouseX = 0;
    int m_loadoutMouseY = 0;
    float m_loadoutSpin = 0.0f;
    WeaponMesh m_weaponMesh[kWeaponCount]{};
    WeaponMesh m_attachMesh[kAttachCount]{};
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
    int m_mag[kWeaponCount]{};
    float m_reloadLeft = 0.0f;
    bool m_rHeld = false;
    float m_quietTime = 0.0f;
    bool m_birdsLive = false;
    float m_birdsGain = 0.0f;
    bool m_devUnlocked = false;
    bool m_updateLocked = false;
    bool m_updateChecking = false;
    bool m_updateBusy = false;
    bool m_wallhack = false;
    wchar_t m_updateStatus[192] = L"Checking GitHub for file updates...";
    char m_kickReason[96]{};
    int m_remoteKills[9]{};
    UINT m_devPending = 0;
    int m_dummyTeam = 1;
    bool m_dummyLive[8]{};
    float m_dummyX[8]{};
    float m_dummyY[8]{};
    float m_dummyZ[8]{};
    float m_dummyYaw[8]{};
    float m_dummyHealth[8]{};
    int m_dummyTeamOf[8]{};
    float m_dummyGasTime[8]{};
    float m_digTime = 0.0f;
    float m_digPhase = 0.0f;
    float m_digX = 0.0f;
    float m_digY = 0.0f;
    float m_digZ = 0.0f;
    float m_health = 100.0f;
    bool m_dead = false;
    float m_deathTime = 0.0f;
    bool m_autoRespawn = false;
    bool m_spaceHeld = false;
    float m_remoteRagdollTime[9]{};
    float m_dummyDeathTime[8]{};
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
    float m_blastX[256]{};
    float m_blastY[256]{};
    float m_blastZ[256]{};
    float m_blastVX[256]{};
    float m_blastVY[256]{};
    float m_blastVZ[256]{};
    float m_blastLife[256]{};
    float m_blastSize[256]{};
    int m_blastKind[256]{};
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
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthRead;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthOccluded;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blend;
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
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_weaponVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_blockVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_outlineVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_sceneryVB;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_gasVB;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_heightTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_heightSRV;
    Microsoft::WRL::ComPtr<ID3D11Texture3D> m_buildTex[2];
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_buildSRV[2];
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_shadowBoxVB;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_shadowBoxSRV;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_shadowSamp;
    int m_shadowBoxCount = 0;
    int m_weather = 0;
    float m_crowWait = 70.0f;
    float m_rainX[420]{};
    float m_rainY[420]{};
    float m_rainZ[420]{};
    UINT m_rainCount = 0;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_rainVB;
    Microsoft::WRL::ComPtr<ID2D1Factory1> m_d2dFactory;
    Microsoft::WRL::ComPtr<ID2D1Device> m_d2dDevice;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> m_d2dTarget;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> m_d2dBitmap;
    Microsoft::WRL::ComPtr<IDWriteFactory> m_writeFactory;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_titleFormat;
    Microsoft::WRL::ComPtr<IDWriteTextFormat> m_menuFormat;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> m_uiBrush;
    UINT m_sceneryCount = 0;
};
