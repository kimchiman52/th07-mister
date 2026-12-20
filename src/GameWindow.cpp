#include "GameWindow.hpp"
#include "Tate.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_video.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <vector>
#include <algorithm>

#include "AnmManager.hpp"
#include "Chain.hpp"
#include "Controller.hpp"
#include "FileSystem.hpp"
#include "GameErrorContext.hpp"
#include "ScreenEffect.hpp"
#include "SoundPlayer.hpp"
#include "Stage.hpp"
#include "Supervisor.hpp"
#include "Player.hpp"
#ifdef TH07_GLES
#include "graphics/Gles.hpp"
#endif
#include "graphics/Gl1.hpp"
#include "graphics/ZunGraphics.hpp"
#include "FieldLock.hpp"

GameWindow g_GameWindow;
static f64 s_FramePeriod = 1.0 / 60.0; // mister: the time of the frame after the last present (FieldLock)
i32 g_FrameCount;
f64 g_LastFrameTime;
u64 g_LastPerfCounter;

// mister: Gl1Graphics (fixed-function GL, for Pinedra on the MiSTer) beside upstream's GlesGraphics (built only with
//   TH07_GLES: the MiSTer build has no GLES). TH07_RENDERER=gles|gl1 starts with that one only; default: the first
//   that starts (GLES on the PC)
static const struct
{
    const char *name;
    GfxInit init;
} g_RenderingBackends[] = {
#ifdef TH07_GLES
    {"gles", GlesGraphics::Init},
#endif
    {"gl1", Gl1Graphics::Init},
};

static bool RendererWanted(const char *name)
{
    const char *only = std::getenv("TH07_RENDERER");
    return only == nullptr || std::strcmp(only, name) == 0;
}

// mister: TH07_FRAMESTATS=N (a test hook): every N presented frames, one line on stderr with the frame rate and where
//   the game thread's time went, in ms per frame: calc (the calc chain and sounds), draw (the draw chain and its
//   vertex flush: the GL calls), present (the swap: waits when the driver is behind or vsync is on), and the frames
//   whose work (calc + draw + present) took longer than a 60 Hz frame. Wall: the time between presents.
//   TH07_FRAMELOG=1 adds one line per frame: "th07 frame N work-ms bomb present-time-ms" (for percentiles and the
//   worst stretch).
static u32 s_StatsEvery = 0xFFFFFFFF;
static bool s_FrameLog;
static u64 s_StatsCalc, s_StatsDraw, s_StatsPresent, s_StatsWorkMax, s_StatsFrameWork, s_StatsWallStart;
static u32 s_StatsFrames, s_StatsSlow, s_FrameNumber;
static u64 s_BombWork, s_BombMax, s_BombCalc, s_BombDraw;
static u32 s_BombFrames, s_BombSlow;
static u64 s_FrameCalc, s_FrameDraw;
static u64 StatsNow()
{
    return SDL_GetPerformanceCounter();
}
static double StatsMs(u64 t)
{
    return t * 1000.0 / (double)SDL_GetPerformanceFrequency();
}
static void StatsPresented(u64 presentTime)
{
    s_StatsPresent += presentTime;
    s_StatsFrameWork += presentTime;
    s_FrameNumber++;
    const bool bombing = g_Player.bombInfo.isInUse;
    if (s_FrameLog)
    {
        std::fprintf(stderr, "th07 frame %u %.3f %d %.3f\n", s_FrameNumber, StatsMs(s_StatsFrameWork), bombing ? 1 : 0,
                     StatsMs(StatsNow()));
    }
    if (bombing)
    {
        // frames with a bomb going, apart as well (also counted in the totals)
        s_BombFrames++;
        s_BombWork += s_StatsFrameWork;
        s_BombCalc += s_FrameCalc;
        s_BombDraw += s_FrameDraw;
        s_BombMax = std::max(s_BombMax, s_StatsFrameWork);
        s_BombSlow += StatsMs(s_StatsFrameWork) > 1000.0 / 60.0;
    }
    s_FrameCalc = s_FrameDraw = 0;
    if (s_StatsFrameWork > s_StatsWorkMax)
    {
        s_StatsWorkMax = s_StatsFrameWork;
    }
    if (StatsMs(s_StatsFrameWork) > 1000.0 / 60.0)
    {
        s_StatsSlow++;
    }
    s_StatsFrameWork = 0;
    if (++s_StatsFrames < s_StatsEvery)
    {
        return;
    }
    const u64 now = StatsNow();
    const double n = s_StatsFrames, wall = StatsMs(now - s_StatsWallStart);
    std::fprintf(stderr,
                 "th07 stats %u frames: %.2f fps, wall %.2f ms/frame, work %.2f ms/frame (calc %.2f, draw %.2f, "
                 "present %.2f), max %.2f, %u over 16.7, sound gaps %u\n",
                 s_StatsFrames, n * 1000.0 / wall, wall / n, StatsMs(s_StatsCalc + s_StatsDraw + s_StatsPresent) / n,
                 StatsMs(s_StatsCalc) / n, StatsMs(s_StatsDraw) / n, StatsMs(s_StatsPresent) / n,
                 StatsMs(s_StatsWorkMax), s_StatsSlow, g_AudioUnderruns.exchange(0));
    std::fprintf(stderr, "th07 stats gl per frame: %.1f draws, %.0f vertices, %.1f binds, %.2f uploads (%.0f pixels)\n",
                 g_GlCounts.draws / n, g_GlCounts.vertices / n, g_GlCounts.binds / n, g_GlCounts.uploads / n,
                 g_GlCounts.uploadPixels / n);
    g_GlCounts = GlCounts();
    if (s_BombFrames)
    {
        std::fprintf(stderr,
                     "th07 stats bomb frames %u of them: work %.2f ms/frame (calc %.2f, draw %.2f), max %.2f, %u over "
                     "16.7\n",
                     s_BombFrames, StatsMs(s_BombWork) / s_BombFrames, StatsMs(s_BombCalc) / s_BombFrames,
                     StatsMs(s_BombDraw) / s_BombFrames, StatsMs(s_BombMax), s_BombSlow);
    }
    s_BombWork = s_BombMax = s_BombCalc = s_BombDraw = 0;
    s_BombFrames = s_BombSlow = 0;
    s_StatsCalc = s_StatsDraw = s_StatsPresent = s_StatsWorkMax = 0;
    s_StatsFrames = s_StatsSlow = 0;
    s_StatsWallStart = now;
}

// mister: TH07_SHOT=N[,N...] (a test hook): after frame N (counted at each present) the back buffer is saved as
//   TH07_SHOT_DIR/shot-N.bmp (TH07_SHOT_DIR default: the game folder), before the swap
static u32 s_PresentCount;

static void ShotIfAsked()
{
    static const char *list = std::getenv("TH07_SHOT");
    if (list == NULL)
    {
        return;
    }
    s_PresentCount++;
    for (const char *p = list; *p != '\0';)
    {
        char *end;
        unsigned long n = std::strtoul(p, &end, 10);
        if (end == p)
        {
            break;
        }
        if (n == s_PresentCount)
        {
            const i32 w = GAME_WINDOW_WIDTH, h = GAME_WINDOW_HEIGHT;
            std::vector<u8> rows(w * h * 4);
            g_Supervisor.gfxDevice->ReadPixels(0, 0, w, h, rows.data());
            SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(rows.data(), w, h, 32, w * 4, SDL_PIXELFORMAT_ABGR8888);
            const char *dir = std::getenv("TH07_SHOT_DIR");
            char path[512];
            std::snprintf(path, sizeof(path), "%s/shot-%lu.bmp", dir ? dir : ".", n);
            if (s != NULL)
            {
                std::printf("TH07_SHOT %s: %s\n", path, SDL_SaveBMP(s, path) == 0 ? "saved" : SDL_GetError());
                SDL_FreeSurface(s);
            }
        }
        p = *end == ',' ? end + 1 : end;
    }
}

void GameWindow::Present()
{
    char snapshotPath[252];
    i32 i;

    ShotIfAsked();
    u64 statsT0 = StatsNow(); // a test picture's read-back and save are not the game's time
    // mister: the game's own screen capture (pause and replay pictures) reads the back buffer before the swap, not
    //   after (the buffer's content after a swap is not defined; Pinedra's has the next frame's start)
    g_AnmManager->TakeScreenshotIfRequested();
    g_Supervisor.gfxDevice->SwapBuffers();
    StatsPresented(StatsNow() - statsT0);

    if (WAS_PRESSED_RAW(TH_BUTTON_HOME))
    {
        std::filesystem::create_directory("snapshot");
        for (i = 0; i < 1000; i++)
        {
            sprintf(snapshotPath, "snapshot/th%.3d.bmp", i);
            if (FileSystem::CheckFileExists(snapshotPath) == 0)
            {
                break;
            }
        }
        if (i < 1000)
        {
            g_Supervisor.TakeSnapshot(snapshotPath);
        }
    }
    if (g_Supervisor.renderSkipFrames != 0)
    {
        g_Supervisor.renderSkipFrames--;
    }
}

RenderResult GameWindow::Render()
{
    f64 perfDiff;
    u64 perfCounter;
    i32 chainRes;

    if (!this->isAppActive)
    {
        return RENDER_RESULT_KEEP_RUNNING;
    }

    if (this->curFrame == 0)
    {
    begin_loop:
        u64 statsT0 = StatsNow();
        if ((i32)g_Supervisor.cfg.frameskipConfig <= (i32)this->curFrame)
        {
            Tate::BeginFrame();
            g_AnmManager->ResetVertexBuffer();
            g_Supervisor.fogEnabled = 255;
            g_Supervisor.DisableFog();
            g_Chain.RunDrawChain();
            g_AnmManager->Flush();
            g_Supervisor.gfxDevice->BindTexture({0});
        }

        g_AnmManager->Flush();
        g_Supervisor.viewport.x = 0;
        g_Supervisor.viewport.y = 0;
        g_Supervisor.viewport.width = GAME_WINDOW_WIDTH;
        g_Supervisor.viewport.height = GAME_WINDOW_HEIGHT;
        g_Supervisor.gfxDevice->SetViewport(g_Supervisor.viewport);
        u64 statsT1 = StatsNow();
        s_StatsDraw += statsT1 - statsT0;
        s_FrameDraw += statsT1 - statsT0;

        chainRes = g_Chain.RunCalcChain();
        g_SoundPlayer.ProcessQueues();
        s_StatsCalc += StatsNow() - statsT1;
        s_FrameCalc += StatsNow() - statsT1;
        s_StatsFrameWork += StatsNow() - statsT0;

        if (!chainRes)
        {
            return RENDER_RESULT_EXIT_SUCCESS;
        }
        if (chainRes == -1)
        {
            return RENDER_RESULT_EXIT_ERROR;
        }

        this->curFrame++;
    }

    // mister: test hook TH07_FAST=1: no wait between frames (a PC test runs as fast as it can; the game is the same)
    static const bool fastHook = std::getenv("TH07_FAST") != NULL;
    if (fastHook)
    {
        goto LAB_00434a18;
    }
    // mister: a frame's time with vsync off: 1/60 s, or the field lock's (FieldLock.cpp: the frames held at their
    //   place in the CRT's field, at its rate)
    if (g_Supervisor.VsyncDisabled())
    {
        FieldLock::Start();
        const f64 period = s_FramePeriod;
        if (this->curFrame != 0)
        {
            perfCounter = SDL_GetPerformanceCounter();
            perfDiff = (f64)(perfCounter - g_LastPerfCounter) / (f64)g_GameWindow.frequency;

            if (perfDiff < 0.0)
            {
                g_LastPerfCounter = perfCounter;
            }

            if (perfDiff >= period || g_GameWindow.usesRelativePath)
            {
                u64 frameTicks = g_GameWindow.frequency * period;

                while (perfDiff >= period)
                {
                    g_LastPerfCounter += frameTicks;
                    perfDiff -= period;
                }

                if ((i32)g_Supervisor.cfg.frameskipConfig < (i32)this->curFrame)
                {
                    goto LAB_00434a18;
                }

                goto begin_loop;
            }
            // mister: the wait for the next frame's time sleeps instead of spinning through the main loop (that spin
            //   took a whole CPU from the sound and the GPU driver's threads); woken a millisecond early
            if (period - perfDiff > 0.002)
            {
                SDL_Delay((u32)((period - perfDiff) * 1000.0) - 1);
            }
        }
    }

    if (!g_Supervisor.VsyncDisabled())
    {
        if ((i32)g_Supervisor.cfg.frameskipConfig >= (i32)this->curFrame)
        {
            Present();
            goto begin_loop;
        }

    LAB_00434a18:
        Present();
        this->curFrame = 0;
        g_FrameCount++;
        if (g_Supervisor.VsyncDisabled())
        {
            s_FramePeriod = FieldLock::NextFrameSeconds();
        }
    }

    return RENDER_RESULT_KEEP_RUNNING;
}

ZunResult GameWindow::InitInterface()
{
    for (auto &backend : g_RenderingBackends)
    {
        if (!RendererWanted(backend.name))
        {
            continue;
        }
        g_Supervisor.gfxDevice = backend.init();
        if (g_Supervisor.gfxDevice)
        {
            g_Supervisor.hasLockableBackbuffer = 1;
            g_Supervisor.lockableBackBuffer = 1;
            return ZUN_SUCCESS;
        }
    }

    g_GameErrorContext.Fatal("Direct3D オブジェクトは何故か作成出来なかった\n");
    return ZUN_ERROR;
}

ZunResult GameWindow::CreateGameWindow()
{
    const char *statsEvery = std::getenv("TH07_FRAMESTATS");
    if (statsEvery != NULL && std::atoi(statsEvery) > 0)
    {
        s_StatsEvery = std::atoi(statsEvery);
    }
    s_FrameLog = std::getenv("TH07_FRAMELOG") != NULL;
    s_StatsWallStart = StatsNow();

    if (SDL_Init(SDL_INIT_VIDEO) < 0)
    {
        g_GameErrorContext.Fatal("Direct3D オブジェクトは何故か作成出来なかった\n");
        return ZUN_ERROR;
    }

    u32 flags = SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL;
    if (!g_Supervisor.cfg.windowed)
    {
        flags |= SDL_WINDOW_FULLSCREEN;
    }

    g_GameWindow.isAppActive = 1;
    g_GameWindow.isAppInactive = 0;
    g_LastPerfCounter = SDL_GetPerformanceCounter();

    // mister: the context the first wanted renderer needs (set before the window: SDL picks its GL library by it)
#ifdef TH07_GLES
    if (RendererWanted("gles"))
    {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    }
    else
#endif
    {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 1);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 4);
    }

    g_GameWindow.window = SDL_CreateWindow("東方妖々夢　〜 Perfect Cherry Blossom. ver 1.00b",
                                           SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                           GAME_WINDOW_WIDTH, GAME_WINDOW_HEIGHT, flags);
    if (!g_GameWindow.window)
    {
        Supervisor::DebugPrint("sdl window create failed: %s\n", SDL_GetError());
        return ZUN_ERROR;
    }

    SDL_RaiseWindow(g_GameWindow.window);
    return ZUN_SUCCESS;
}

ZunResult GameWindow::InitRendering()
{
    ZunVec3 pEye;
    ZunVec3 pAt;
    ZunVec3 pUp;
    f32 fov;
    f32 aspectRatio;
    f32 halfWidth;
    f32 halfHeight;
    f32 halfCameraDistance;

    halfWidth = 320.0f;
    halfHeight = 240.0f;
    aspectRatio = 4.0f / 3.0f;
    fov = ZUN_PI / 6.0f;
    halfCameraDistance = halfHeight / tanf(fov / 2.0f);
    pUp.x = 0.0f;
    pUp.y = 1.0f;
    pUp.z = 0.0f;
    pAt.x = halfWidth;
    pAt.y = -halfHeight;
    pAt.z = 0.0f;
    pEye.x = halfWidth;
    pEye.y = -halfHeight;
    pEye.z = -halfCameraDistance;
    g_Supervisor.viewMatrix.LookAtLH(&pEye, &pAt, &pUp);
    g_Supervisor.projectionMatrix.PerspectiveFovLH(fov, aspectRatio, 100.0f, 10000.0f);

    g_Supervisor.gfxDevice->SetTransformMatrix(MATRIX_VIEW, g_Supervisor.viewMatrix);
    g_Supervisor.gfxDevice->SetTransformMatrix(MATRIX_PROJECTION, g_Supervisor.projectionMatrix);

    g_Supervisor.viewport.x = 0;
    g_Supervisor.viewport.y = 0;
    g_Supervisor.viewport.width = GAME_WINDOW_WIDTH;
    g_Supervisor.viewport.height = GAME_WINDOW_HEIGHT;
    g_Supervisor.viewport.minZ = 0.0f;
    g_Supervisor.viewport.maxZ = 1.0f;
    g_Supervisor.gfxDevice->SetViewport(g_Supervisor.viewport);

    ResetRenderState();
    ScreenEffect::SetViewport(0xff000000);
    g_GameWindow.isAppClosing = 0;
    g_Supervisor.lastFrameTime = 0;
    g_Supervisor.cfg.colorMode16bit = 0;

    return ZUN_SUCCESS;
}

void GameWindow::ResetRenderState()
{
    ZunColor fogColor;

    if (!g_Supervisor.cfg.disableZBuffer)
    {
        g_Supervisor.gfxDevice->Enable(CAPS_DEPTH_TEST);
    }
    else
    {
        g_Supervisor.gfxDevice->Disable(CAPS_DEPTH_TEST);
    }

    g_Supervisor.gfxDevice->Enable(CAPS_BLEND);
    g_Supervisor.gfxDevice->SetBlendMode(BLEND_ALPHA, BLEND_ALPHA);
    g_Supervisor.gfxDevice->SetDepthFunc(DEPTH_FUNC_ALWAYS);
    g_Supervisor.gfxDevice->Enable(CAPS_ALPHA_TEST);
    g_Supervisor.gfxDevice->SetAlphaTestRef(4);

    if (!g_Supervisor.cfg.disableFog)
    {
        g_Supervisor.gfxDevice->Enable(CAPS_FOG);
    }
    else
    {
        g_Supervisor.gfxDevice->Disable(CAPS_FOG);
    }

    fogColor.color = 0xffa0a0a0;
    g_Supervisor.gfxDevice->SetFogColor(fogColor);
    g_Supervisor.gfxDevice->SetFogRange(1000.0f, 5000.0f);

    g_Supervisor.gfxDevice->SetTextureFilter();
    if (g_AnmManager)
    {
        g_AnmManager->SetBlendMode(255);
        g_AnmManager->SetColorOp(255);
        g_AnmManager->SetVertexShader(255);
        g_AnmManager->SetTexture(0);
        g_AnmManager->SetCameraMode(255);
    }
    g_Stage.renderStateWasReset = 1;
}

i32 GameWindow::ChecksumExecutable()
{
    // the game uses exechecksum and exesize to write to replay and score files about the program
    // that produced that file, and in the original executable those are compared to values in the
    // verfile to check if they're "good" untampered files. obviously it's not gonna match, so we
    // just return these hardcoded values.
    g_Supervisor.exeSize = 650752;
    return g_Supervisor.exeChecksum = 0xaec5445c;
}
