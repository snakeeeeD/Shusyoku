#include <windows.h>
#include <string>
#include <d3d11.h>
#include <dxgi.h>
#include "Game.h"
#include "input.h"
#include "Settings.h"
#include "RenderConfig.h"
#include "ClipRecorder.h"
#include "Cursor.h"
#include "FramePacer.h"
#include "PerfStats.h"
#include "ShaderCache.h"
#include "Resource.h"
#include "App.h"
#include <SDL3/SDL.h>
#include <cmath>
#ifdef _DEBUG
#include "External/imgui/imgui.h"
#include "External/imgui/backends/imgui_impl_sdl3.h"
#include "External/imgui/backends/imgui_impl_dx11.h"
#endif

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "ole32.lib")

// ノートPCで、内蔵GPU（Intel）ではなく高性能なGPU（NVIDIA / AMD）を使うようにドライバに頼む印
// （exe の外から見える変数を置くだけ。ゲームの中では使わない）
extern "C"
{
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

// グローバル変数
SDL_Window* g_window = nullptr;   // 窓（SDL3 が作る）
HWND g_hWnd = nullptr;            // 同じ窓の Windows の番号（D3D11 と録画が使う。段階4で要らなくなる）
ID3D11Device* g_pd3dDevice = nullptr;
ID3D11DeviceContext* g_pImmediateContext = nullptr;
IDXGISwapChain* g_pSwapChain = nullptr;
ID3D11RenderTargetView* g_pRenderTargetView = nullptr;

int g_renderWidth = LOGICAL_WIDTH;
int g_renderHeight = LOGICAL_HEIGHT;

Game* g_game = nullptr;

const int SCREEN_WIDTH = 1280;
const int SCREEN_HEIGHT = 720;

// 前方宣言
bool InitWindow();
bool InitD3D();
void CleanupDevice();
void Render();

// 配るときは「exe ＋ GameData フォルダ」の形にする。exe の隣に GameData/Assets があれば、
// そこを作業フォルダにして、Assets/... や Shaders/... をそこから読む（ログ・設定の保存先もそこになる）。
// 無ければ（Visual Studio から起動したときなど）作業フォルダはそのまま
static void UseGameDataFolder()
{
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);   // exe の場所
    if (n == 0 || n >= MAX_PATH) return;
    std::wstring dir(path, n);
    dir = dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"GameData";
    DWORD attr = GetFileAttributesW((dir + L"\\Assets").c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY))
        SetCurrentDirectoryW(dir.c_str());
}

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPSTR lpCmdLine, _In_ int nCmdShow)
{
    UNREFERENCED_PARAMETER(hInstance);
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);
    UNREFERENCED_PARAMETER(nCmdShow);

    SetProcessDPIAware();   // 今まで通り（SDL3 より先に決めておく＝窓の大きさの数え方を変えない）
    UseGameDataFolder();   // 設定やアセットを読む前に

    Settings::Load();

    if (!InitWindow())
        return 0;
    Cursor::Load();

    if (!InitD3D())
    {
        CleanupDevice();
        CoUninitialize();
        return 0;
    }

    // メインループ
    LARGE_INTEGER freq, prev, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);

    bool running = true;
    bool shown = false;
    while (running)
    {
        // 窓への知らせ（閉じる・ホイールなど）を、たまっている分だけ全部受け取る
        SDL_Event e;
        while (SDL_PollEvent(&e))
        {
#ifdef _DEBUG
            ImGui_ImplSDL3_ProcessEvent(&e);
#endif
            if (e.type == SDL_EVENT_QUIT) running = false;   // 閉じるボタン・Alt+F4・App::RequestQuit
            else if (e.type == SDL_EVENT_MOUSE_WHEEL)
            {
                const float y = (e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? -e.wheel.y : e.wheel.y;
                Input::SetWheelDelta((int)std::lround(y * WHEEL_DELTA));   // 1目盛り＝120（今までの Windows の値にそろえる）
            }
        }
        if (!running) break;

        PerfStats::BeginFrame();        // 重さの計測：1コマの始まり
        QueryPerformanceCounter(&now);
        float deltaTime = (float)(now.QuadPart - prev.QuadPart) / freq.QuadPart;
        prev = now;
        if (deltaTime > 0.1f) deltaTime = 0.1f;   // ブレークポイントで飛ばないよう上限

        Cursor::Begin();                // このフレームのカーソルは「通常」から
        if (g_game)
        {
            g_game->HandleInput();
            g_game->Update(deltaTime);
        }
        PerfStats::EndPhase(PerfStats::Phase::Update);
        Render();                       // 描画中に決まるホバーもあるので、反映は描画の後
        if (!shown) { SDL_ShowWindow(g_window); shown = true; }   // 最初の1コマ（起動ロゴ）を描いてから見せる＝黒い窓を出さない
        {
            bool imguiMouse = false;
#ifdef _DEBUG
            imguiMouse = ImGui::GetIO().WantCaptureMouse;
#endif
            if (imguiMouse) Cursor::Reset();   // ImGui の窓の上は ImGui に任せる
            else Cursor::Apply();
        }
    }

    CleanupDevice();
    Cursor::Unload();
    SDL_DestroyWindow(g_window);
    SDL_Quit();
    CoUninitialize();
    return 0;
}

// ゲームを終える：SDL3 に「閉じる」の知らせを送る（メインループが受け取って止まる）
void App::RequestQuit()
{
    SDL_Event e{};
    e.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&e);
}

static void ApplyDisplayMode(DisplayMode mode)
{
    if (mode == DisplayMode::Borderless)
        SDL_SetWindowFullscreen(g_window, true);   // 画面いっぱいの枠なし窓（画面の解像度は変えない）
    else // Windowed（1280x720固定・中央）
    {
        SDL_SetWindowFullscreen(g_window, false);
        SDL_SetWindowSize(g_window, SCREEN_WIDTH, SCREEN_HEIGHT);
        SDL_SetWindowPosition(g_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
    }
    SDL_SyncWindow(g_window);   // 切り替えが終わるまで待つ
}

// シーンから呼ぶ実行時切替（swapchainはそのまま＝再起動不要で切り替わる）
void SetDisplayMode(DisplayMode mode)
{
    Settings::Get().displayMode = mode;
    Settings::Save();
    ApplyDisplayMode(mode);
}

bool InitWindow()
{
    // タスクバー・Alt+Tab とタイトルバーのアイコン（GameEngine.rc の GameEngine.ico / small.ico）
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, std::to_string(IDI_GAMEENGINE).c_str());
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, std::to_string(IDI_SMALL).c_str());
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");   // 窓を前に出すクリックも、そのままゲームのクリックにする（今まで通り）
    if (!SDL_Init(SDL_INIT_VIDEO))
        return false;

    // 隠したまま作って、窓 or ボーダーレスに整える。見せるのは最初の1コマを描いてから（メインループ）
    g_window = SDL_CreateWindow("Think or Sink", SCREEN_WIDTH, SCREEN_HEIGHT, SDL_WINDOW_HIDDEN);
    if (!g_window)
        return false;

    // D3D11 は Windows の窓の番号（HWND）に描く（段階4で GL に替えるまでは、ここから受け取る）
    g_hWnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(g_window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    if (!g_hWnd)
        return false;

    ApplyDisplayMode(Settings::Get().displayMode);   // 窓 or ボーダーレス
    return true;
}

bool InitD3D()
{
    HRESULT hr = S_OK;

    g_renderWidth = GetSystemMetrics(SM_CXSCREEN);
    g_renderHeight = GetSystemMetrics(SM_CYSCREEN);

    DXGI_SWAP_CHAIN_DESC sd = { 0 };
    sd.BufferCount = 1;
    sd.BufferDesc.Width = g_renderWidth;
    sd.BufferDesc.Height = g_renderHeight;
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = g_hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;

    D3D_FEATURE_LEVEL featureLevels[] = { D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL featureLevel;

    hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
        D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        featureLevels, 1, D3D11_SDK_VERSION, &sd,
        &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pImmediateContext
    );

    if (FAILED(hr))
        return false;

    ID3D11Texture2D* pBackBuffer = nullptr;
    hr = g_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBackBuffer);
    if (FAILED(hr))
        return false;

    hr = g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_pRenderTargetView);
    pBackBuffer->Release();
    if (FAILED(hr))
        return false;

    g_pImmediateContext->OMSetRenderTargets(1, &g_pRenderTargetView, nullptr);

    D3D11_VIEWPORT vp;  
    vp.Width = (FLOAT)g_renderWidth;
    vp.Height = (FLOAT)g_renderHeight;
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    vp.TopLeftX = 0;
    vp.TopLeftY = 0;
    g_pImmediateContext->RSSetViewports(1, &vp);

    // 自前モード管理と競合するDXGIのAlt+Enterフルスクリーンを無効化
    IDXGIDevice* dxgiDev = nullptr;
    if (SUCCEEDED(g_pd3dDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDev)))
    {
        IDXGIAdapter* ad = nullptr;
        if (SUCCEEDED(dxgiDev->GetAdapter(&ad)))
        {
            IDXGIFactory* fac = nullptr;
            if (SUCCEEDED(ad->GetParent(__uuidof(IDXGIFactory), (void**)&fac)))
            {
                fac->MakeWindowAssociation(g_hWnd, DXGI_MWA_NO_ALT_ENTER);
                fac->Release();
            }
            ad->Release();
        }
        dxgiDev->Release();
    }

    // ゲーム初期化
    g_game = new Game();
    if (!g_game->Init(Gpu{ g_pd3dDevice, g_pImmediateContext, g_pSwapChain }, SCREEN_WIDTH, SCREEN_HEIGHT))
    {
        OutputDebugStringW(L"Game の初期化に失敗\n");
        return false;
    }

#ifdef _DEBUG
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui_ImplSDL3_InitForD3D(g_window);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pImmediateContext);
    ImGui::StyleColorsDark();
    // エディタで日本語（敵の説明文など）を表示するためのフォント
    if (GetFileAttributesA("C:\\Windows\\Fonts\\meiryo.ttc") != INVALID_FILE_ATTRIBUTES)
        ImGui::GetIO().Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\meiryo.ttc", 16.0f);
#endif

    return true;
}

void Render()
{
    float ClearColor[4] = { 0.1f, 0.4f, 0.2f, 1.0f };
    g_pImmediateContext->ClearRenderTargetView(g_pRenderTargetView, ClearColor);

    // ゲーム描画
    if (g_game)
    {
        g_game->Draw();
    }
#ifdef _DEBUG
    ClipRecorder::Frame(g_pd3dDevice, g_pImmediateContext, g_pSwapChain, g_hWnd);   // F9 で録画（用語集の動画の素材）
#endif

#ifdef _DEBUG
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    if (g_game)
        g_game->DrawImGui();

    ImGui::Render();
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
#endif

    PerfStats::EndPhase(PerfStats::Phase::Draw);
    g_pSwapChain->Present(0, 0);
    PerfStats::EndPhase(PerfStats::Phase::Present);   // GPU が追いついていないと、ここで待たされる
    FramePacer::Wait(FrameLimitFps(Settings::Get().frameLimit));   // 設定の上限まで待つ（コマの間隔をそろえる）
    PerfStats::EndPhase(PerfStats::Phase::Wait);
}

void CleanupDevice()
{
#ifdef _DEBUG
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
#endif

    if (g_pImmediateContext) g_pImmediateContext->ClearState();

    if (g_game)
    {
        delete g_game;
        g_game = nullptr;
    }
    ShaderCache::Clear();   // 使い回していたシェーダーを手放す（デバイスより先に）

    if (g_pRenderTargetView) g_pRenderTargetView->Release();
    if (g_pSwapChain) g_pSwapChain->Release();
    if (g_pImmediateContext) g_pImmediateContext->Release();
    if (g_pd3dDevice) g_pd3dDevice->Release();
}