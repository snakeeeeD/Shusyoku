// アプリの入口：SDL3 の「4つの関数」の形（SDL_MAIN_USE_CALLBACKS）
//   SDL_AppInit（最初に1回）→ SDL_AppEvent（知らせが来るたび）／SDL_AppIterate（1コマに1回）→ SDL_AppQuit（最後に1回）
//   while でぐるぐる回すのは SDL の役目。Windows では SDL が回し、ブラウザでは「画面を描きかえる時」にブラウザが呼ぶ
//   （ブラウザは、ゲームが while で回り続けると画面を描けず固まる。だから「1コマ分だけ動いて、すぐ返す」形にしておく）
#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>   // WinMain（Windows）や main（ブラウザ）は SDL が用意して、上の4つを呼ぶ
#include <string>
#include <algorithm>
#include <cmath>
#include <clocale>
#include <filesystem>
#include "Game.h"
#include "DebugLog.h"
#include "input.h"
#include "Settings.h"
#include "RenderConfig.h"
#include "Cursor.h"
#include "FramePacer.h"
#include "PerfStats.h"
#include "ScreenCapture.h"
#include "Gfx.h"
#ifndef GFX_GL
#include "Gfx_D3D11.h"   // ImGui（D3D11 版）と録画に、デバイスを渡す（Debug）
#endif
#include "App.h"
#include "TextConv.h"   // ToWString（exe の場所は UTF-8 で来る）
#ifdef _WIN32
#include <windows.h>
#include "Resource.h"   // 窓のアイコンの番号（GameEngine.rc）
#pragma comment(lib, "ole32.lib")
#endif
#ifdef _DEBUG
#include "External/imgui/imgui.h"
#include "External/imgui/backends/imgui_impl_sdl3.h"
#ifdef GFX_GL
#include "External/imgui/backends/imgui_impl_opengl3.h"   // GL 版（中身は ImGuiGL.cpp。自前のローダーで動かす）
#else
#include "External/imgui/backends/imgui_impl_dx11.h"
#include "ClipRecorder.h"   // 録画（D3D11 版だけ）
#endif
#endif
#ifdef __EMSCRIPTEN__
#include <emscripten.h>   // EM_ASM_INT（ページの URL を読む）
#endif

#ifdef _WIN32
// ノートPCで、内蔵GPU（Intel）ではなく高性能なGPU（NVIDIA / AMD）を使うようにドライバに頼む印
// （exe の外から見える変数を置くだけ。ゲームの中では使わない）
extern "C"
{
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

// グローバル変数
SDL_Window* g_window = nullptr;   // 窓（SDL3 が作る。ブラウザでは画面の canvas）
#ifdef _WIN32
static HWND g_hWnd = nullptr;     // 同じ窓の Windows の番号（録画が使う。D3D11 は Gfx が自分で受け取る）
#endif

int g_renderWidth = LOGICAL_WIDTH;
int g_renderHeight = LOGICAL_HEIGHT;

Game* g_game = nullptr;

const int SCREEN_WIDTH = 1280;
const int SCREEN_HEIGHT = 720;

namespace
{
    constexpr int WHEEL_STEP = 120;   // ホイール1目盛り（今までの Windows の値にそろえる）
    double s_freq = 1.0;              // 細かい時計の、1秒あたりの目盛り
    Uint64 s_prev = 0;                // 前のコマの時刻（細かい時計）
    bool s_shown = false;             // 窓を見せたか
}

// 前方宣言
bool InitWindow();
bool InitGraphics();
void CleanupDevice();
void Render();

// 配るときは「exe ＋ GameData フォルダ」の形にする。exe の隣に GameData/Assets があれば、
// そこを作業フォルダにして、Assets/... や Shaders/... をそこから読む（ログ・設定の保存先もそこになる）。
// 無ければ（Visual Studio から起動したときなど）作業フォルダはそのまま
static void UseGameDataFolder()
{
    const char* base = SDL_GetBasePath();   // exe の場所（UTF-8。最後に区切りが付いている。SDL3 が持っているので解放しない）
    if (!base) return;
    // 日本語の入った場所でも開けるように、ワイド文字にしてから path にする（UTF-8 のまま渡すと、Windows では Shift_JIS として読まれる）
    const std::filesystem::path dir = std::filesystem::path(ToWString(base)) / L"GameData";
    std::error_code ec;   // 失敗しても止めない（例外を出さない形）
    if (std::filesystem::is_directory(dir / L"Assets", ec))
        std::filesystem::current_path(dir, ec);
}

// 最初に1回：窓・描画・ゲームを用意する（失敗したら SDL が SDL_AppQuit を呼んで終わる）
SDL_AppResult SDL_AppInit(void** appstate, int argc, char* argv[])
{
    (void)appstate; (void)argc; (void)argv;
#ifdef _WIN32
    SetProcessDPIAware();   // 今まで通り（SDL3 より先に決めておく＝窓の大きさの数え方を変えない）
#else
    // ワイド文字の書式（swprintf）で、日本語や「×」を使えるように、文字の決まりを UTF-8 にする
    //   （何もしないと C の決まり＝英数字だけ。日本語の入った書式は失敗して空になる。Windows は元から使える）
    std::setlocale(LC_CTYPE, "C.UTF-8");
#endif
    UseGameDataFolder();   // 設定やアセットを読む前に

    Settings::Load();
#ifdef __EMSCRIPTEN__
    // ブラウザ：URL に ?perf が付いていたら、最初から重さの計測を出す（スマホには F3 が無い）
    if (EM_ASM_INT({ return new URLSearchParams(location.search).has('perf') ? 1 : 0; }))
        PerfStats::Toggle();
#endif

    if (!InitWindow())
        return SDL_APP_FAILURE;
    Cursor::Load();

    if (!InitGraphics())
        return SDL_APP_FAILURE;

    s_freq = (double)SDL_GetPerformanceFrequency();
    s_prev = SDL_GetPerformanceCounter();
    return SDL_APP_CONTINUE;
}

// 窓への知らせ（閉じる・ホイールなど）が来るたびに1回。SDL が1コマの前に、たまっている分を全部渡してくる
SDL_AppResult SDL_AppEvent(void* appstate, SDL_Event* e)
{
    (void)appstate;
#ifdef _DEBUG
    ImGui_ImplSDL3_ProcessEvent(e);
#endif
    if (e->type == SDL_EVENT_QUIT) return SDL_APP_SUCCESS;   // 閉じるボタン・Alt+F4・App::RequestQuit → SDL_AppQuit へ
    if (e->type == SDL_EVENT_MOUSE_WHEEL)
    {
        const float y = (e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) ? -e->wheel.y : e->wheel.y;
        Input::SetWheelDelta((int)std::lround(y * WHEEL_STEP));
    }
    // 指（タッチ）。指で触ると SDL3 はマウスの知らせも作る（which が SDL_TOUCH_MOUSEID）→ それは本物のマウスとして数えない
    if (e->type == SDL_EVENT_FINGER_DOWN || e->type == SDL_EVENT_FINGER_MOTION)
        Input::OnFingerDown(e->tfinger.fingerID, e->tfinger.x, e->tfinger.y);
    if (e->type == SDL_EVENT_FINGER_UP || e->type == SDL_EVENT_FINGER_CANCELED)
        Input::OnFingerUp(e->tfinger.fingerID);
    if ((e->type == SDL_EVENT_MOUSE_MOTION && e->motion.which != SDL_TOUCH_MOUSEID)
        || (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.which != SDL_TOUCH_MOUSEID))
        Input::OnRealMouse();
    return SDL_APP_CONTINUE;
}

#ifdef __EMSCRIPTEN__
// ブラウザ：窓（canvas）のピクセル数が変わったら、描く解像度も合わせる（1対1で出す。引き伸ばすと、にじむ）
//   Renderer3D の描き先などは、次に描く時に新しい大きさで作り直される
static void FollowCanvasSize()
{
    int w = 0, h = 0;
    SDL_GetWindowSizeInPixels(g_window, &w, &h);
    if (w <= 0 || h <= 0 || (w == g_renderWidth && h == g_renderHeight)) return;
    if (!Gfx::ResizeScreen(w, h)) return;
    g_renderWidth = w;
    g_renderHeight = h;
}
#endif

// 1コマ分：動かす → 描く → 見せる（前の while の中身そのまま）
SDL_AppResult SDL_AppIterate(void* appstate)
{
    (void)appstate;
    if (FramePacer::Skip(FrameLimitFps(Settings::Get().frameLimit)))   // ブラウザ：設定の上限より速く来たコマは飛ばす
        return SDL_APP_CONTINUE;
#ifdef __EMSCRIPTEN__
    FollowCanvasSize();
#endif
    PerfStats::BeginFrame();        // 重さの計測：1コマの始まり
    const Uint64 now = SDL_GetPerformanceCounter();
    float deltaTime = (float)((now - s_prev) / s_freq);
    s_prev = now;
    if (deltaTime > 0.1f) deltaTime = 0.1f;   // ブレークポイントで飛ばないよう上限

    Cursor::Begin();                // このフレームのカーソルは「通常」から
    if (g_game)
    {
        g_game->HandleInput();
        g_game->Update(deltaTime);
    }
    PerfStats::EndPhase(PerfStats::Phase::Update);
    Render();                       // 描画中に決まるホバーもあるので、反映は描画の後
    if (!s_shown) { SDL_ShowWindow(g_window); s_shown = true; }   // 最初の1コマ（起動ロゴ）を描いてから見せる＝黒い窓を出さない
    {
        bool imguiMouse = false;
#ifdef _DEBUG
        imguiMouse = ImGui::GetIO().WantCaptureMouse;
#endif
        if (imguiMouse) Cursor::Reset();   // ImGui の窓の上は ImGui に任せる
        else Cursor::Apply();
    }
    return SDL_APP_CONTINUE;
}

// 最後に1回：後片付け（SDL_Quit は、この後に SDL が呼ぶ）
void SDL_AppQuit(void* appstate, SDL_AppResult result)
{
    (void)appstate; (void)result;
    CleanupDevice();
    Cursor::Unload();
    if (g_window) SDL_DestroyWindow(g_window);
#ifdef _WIN32
    CoUninitialize();
#endif
}

// ゲームを終える：SDL3 に「閉じる」の知らせを送る（SDL_AppEvent が受け取って止まる）
void App::RequestQuit()
{
    SDL_Event e{};
    e.type = SDL_EVENT_QUIT;
    SDL_PushEvent(&e);
}

static void ApplyDisplayMode(DisplayMode mode)
{
#ifdef __EMSCRIPTEN__
    (void)mode;
    return;   // ブラウザでは、窓（canvas）の大きさはページ（shell.html の CSS）が決める
#endif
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
#ifdef _WIN32
    // タスクバー・Alt+Tab とタイトルバーのアイコン（GameEngine.rc の GameEngine.ico / small.ico）
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON, std::to_string(IDI_GAMEENGINE).c_str());
    SDL_SetHint(SDL_HINT_WINDOWS_INTRESOURCE_ICON_SMALL, std::to_string(IDI_SMALL).c_str());
#endif
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");   // 窓を前に出すクリックも、そのままゲームのクリックにする（今まで通り）
    if (!SDL_Init(SDL_INIT_VIDEO))
        return false;

    // 隠したまま作って、窓 or ボーダーレスに整える。見せるのは最初の1コマを描いてから（SDL_AppIterate）
    SDL_WindowFlags flags = SDL_WINDOW_HIDDEN | Gfx::PrepareWindow();   // GL 版は GL の印も
#ifdef __EMSCRIPTEN__
    // ブラウザ：ページの大きさが変わったら付いていく（RESIZABLE）、画面の細かさ（devicePixelRatio）の分だけ細かく描く（HIGH_PIXEL_DENSITY）
    flags |= SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#endif
    g_window = SDL_CreateWindow("Think or Sink", SCREEN_WIDTH, SCREEN_HEIGHT, flags);
    if (!g_window)
        return false;

#ifdef _WIN32
    // Windows の窓の番号（HWND）。録画（Debug）が使う
    g_hWnd = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(g_window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    if (!g_hWnd)
        return false;
#endif

    ApplyDisplayMode(Settings::Get().displayMode);   // 窓 or ボーダーレス
    return true;
}

bool InitGraphics()
{
    // 描く解像度＝画面の解像度（論理座標 1280x720 は変えず、GPU が引き伸ばす）
    //   pixel_density：画面の拡大率で、大きさが「点」で来る時の、点→ピクセルの倍率（Windows で SetProcessDPIAware 済みなら 1）
    const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    if (mode)
    {
#ifdef __EMSCRIPTEN__
        // ブラウザ：窓（canvas）の今のピクセル数（1対1で出す。大きさが変わったら FollowCanvasSize で作り直す）
        SDL_GetWindowSizeInPixels(g_window, &g_renderWidth, &g_renderHeight);
#else
        g_renderWidth = (int)(mode->w * mode->pixel_density + 0.5f);
        g_renderHeight = (int)(mode->h * mode->pixel_density + 0.5f);
#endif
    }

    if (!Gfx::Init(g_window, g_renderWidth, g_renderHeight))   // GPU と画面（描画の共通の窓口。ゲームより先に）
        return false;

    // ゲーム初期化
    g_game = new Game();
    if (!g_game->Init(Gpu{}, SCREEN_WIDTH, SCREEN_HEIGHT))
    {
        DebugLog(L"Game の初期化に失敗\n");
        return false;
    }

#ifdef _DEBUG
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
#ifdef GFX_GL
    ImGui_ImplSDL3_InitForOpenGL(g_window, SDL_GL_GetCurrentContext());
    ImGui_ImplOpenGL3_Init("#version 300 es");   // GLES 3.0（WebGL2 と同じ）
#else
    ImGui_ImplSDL3_InitForD3D(g_window);
    ImGui_ImplDX11_Init(Gfx::NativeDevice(), Gfx::NativeContext());
#endif
    ImGui::StyleColorsDark();
    // エディタで日本語（敵の説明文など）を表示するためのフォント（無い所＝ブラウザなどでは英数字だけ）
    std::error_code ec;
    if (std::filesystem::exists("C:\\Windows\\Fonts\\meiryo.ttc", ec))
        ImGui::GetIO().Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\meiryo.ttc", 16.0f);
#endif

    return true;
}

void Render()
{
    Gfx::SetRenderTarget(nullptr);   // 画面へ
    Gfx::ClearColor(0.1f, 0.4f, 0.2f, 1.0f);

    // ゲーム描画
    if (g_game)
    {
        g_game->Draw();
    }
#ifdef _DEBUG
    ScreenCapture::SaveIfRequested();   // F7：画面の絵を書き出す（ImGui が乗る前。D3D11 版と GL 版の見比べ）
#endif
#if defined(_DEBUG) && !defined(GFX_GL)
    ClipRecorder::Frame(Gfx::NativeDevice(), Gfx::NativeContext(), Gfx::NativeSwapChain(), g_hWnd);   // F9 で録画（用語集の動画の素材）
#endif

#ifdef _DEBUG
#ifdef GFX_GL
    ImGui_ImplOpenGL3_NewFrame();
#else
    ImGui_ImplDX11_NewFrame();
#endif
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();

    if (g_game)
        g_game->DrawImGui();

    ImGui::Render();
    Gfx::BeginOverlay();   // GL 版：画面を窓に写して、窓に直接描く（D3D11 版は何もしない）
#ifdef GFX_GL
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
#else
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
#endif
#endif

    PerfStats::EndPhase(PerfStats::Phase::Draw);
    Gfx::Present();
    PerfStats::EndPhase(PerfStats::Phase::Present);   // GPU が追いついていないと、ここで待たされる
    FramePacer::Wait(FrameLimitFps(Settings::Get().frameLimit));   // 設定の上限まで待つ（コマの間隔をそろえる。ブラウザでは待たず、上の Skip で飛ばす）
    PerfStats::EndPhase(PerfStats::Phase::Wait);
}

void CleanupDevice()
{
#ifdef _DEBUG
    if (ImGui::GetCurrentContext())   // 用意する前に失敗した時は、ImGui は作っていない
    {
#ifdef GFX_GL
        ImGui_ImplOpenGL3_Shutdown();
#else
        ImGui_ImplDX11_Shutdown();
#endif
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }
#endif

    if (g_game)
    {
        delete g_game;
        g_game = nullptr;
    }
    Gfx::Shutdown();   // シェーダー・描き方の設定・画面・GPU を手放す（ゲームを消した後）
}
