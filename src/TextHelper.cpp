#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <pthread.h>
#include <string>
#include <thread>
#include <vector>
#include "TextHelper.hpp"

#include <SDL2/SDL_surface.h>
#include <SDL2/SDL_ttf.h>

#include "GameErrorContext.hpp"
#include "Supervisor.hpp"
#include "graphics/ZunGraphics.hpp"
#include "inttypes.hpp"

static TTF_Font *g_Font = nullptr;
static void StopAheadThread();
static i32 g_FontSize = 0; // the size g_Font is set to (0: not set since it was opened)

// mister: the font. MS Gothic (msgothic.ttc, nonfree, from a Windows install) as upstream, then Noto Sans Mono CJK JP
//   (face 5 of Noto Sans CJK's collection NotoSansCJK-Regular.ttc, as its own file: mister/ttcface.py; monospaced with
//   half-width Latin, as MS Gothic is; OFL, redistributable)
#define TH07_CJK_FONT_FILENAME "NotoSansMonoCJKjp-Regular.otf"
#define TH07_CJK_FONT_FACE 0
// mister: FreeType's library (one, SDL_ttf's) may open and close faces on one thread at a time (FT_New_Face /
//   FT_Done_Face; drawing with a face is safe on its own thread): every TTF_Init, TTF_OpenFont*, TTF_CloseFont and
//   TTF_Quit in the program, ours and the translations' (Lang), is made under this lock
std::mutex &TextHelper::FontMutex()
{
    static std::mutex m;
    return m;
}

static TTF_Font *OpenGameFont()
{
    std::lock_guard<std::mutex> lock(TextHelper::FontMutex());
    TTF_Font *font = TTF_OpenFont("msgothic.ttc", 10);
    if (font == nullptr)
    {
        font = TTF_OpenFontIndex(TH07_CJK_FONT_FILENAME, 10, TH07_CJK_FONT_FACE);
    }
    return font;
}

// stolen from
// https://stackoverflow.com/questions/3404199/how-to-find-out-the-encoding-of-a-file-c-sharp/3404317#3404317
bool IsUtf8(const char *string)
{
    i32 charByteCounter = 1;
    unsigned char curByte;

    size_t len = strlen(string);
    for (size_t i = 0; i < len; i++)
    {
        curByte = string[i];
        if (charByteCounter == 1)
        {
            if (curByte >= 0x80)
            {
                while (((curByte <<= 1) & 0x80) != 0)
                {
                    charByteCounter++;
                }
                if (charByteCounter == 1 || charByteCounter > 6)
                {
                    return false;
                }
            }
        }
        else
        {
            if ((curByte & 0xC0) != 0x80)
            {
                return false;
            }
            charByteCounter--;
        }
    }
    if (charByteCounter > 1)
    {
        return false;
    }

    return true;
}

TextHelper::TextHelper()
{
    this->buffer = NULL;
    this->width = 0;
    this->height = 0;
}

TextHelper::~TextHelper()
{
    ReleaseBuffer();
}

bool TextHelper::ReleaseBuffer()
{
    if (this->buffer)
    {
        SDL_FreeSurface(this->buffer);
        this->buffer = NULL;
        this->width = 0;
        this->height = 0;
        return true;
    }
    return false;
}

bool TextHelper::AllocateBuffer(i32 width, i32 height)
{
    ReleaseBuffer();
    this->buffer = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_RGBA32);
    if (!this->buffer)
    {
        return false;
    }
    SDL_FillRect(this->buffer, NULL, 0);
    this->width = width;
    this->height = height;
    return true;
}

bool TextHelper::InvertAlpha(i32 x, i32 y, i32 spriteWidth, i32 fontHeight, i32 param5)
{
    if (spriteWidth * fontHeight * 2 == 0 || !this->buffer)
    {
        return false;
    }
    InvertAlphaPixels(x, y, spriteWidth, fontHeight, param5, 0, 0, spriteWidth, fontHeight);
    return true;
}

// mister: InvertAlpha over the pixels [px0, px1) x [py0, py1) of its spriteWidth x fontHeight area only (the same
//   arithmetic per pixel; ComposeFast passes the box the text was drawn in: the pixels outside it have alpha 0, which
//   InvertAlpha leaves at 0)
bool TextHelper::InvertAlphaBox(i32 spriteWidth, i32 fontHeight, i32 param5, i32 px0, i32 py0, i32 px1, i32 py1)
{
    if (spriteWidth * fontHeight * 2 == 0 || !this->buffer)
    {
        return false;
    }
    InvertAlphaPixels(0, 0, spriteWidth, fontHeight, param5, px0, py0, px1, py1);
    return true;
}

void TextHelper::InvertAlphaPixels(i32 x, i32 y, i32 spriteWidth, i32 fontHeight, i32 param5, i32 px0, i32 py0,
                                   i32 px1, i32 py1)
{
    i32 doubleArea = spriteWidth * fontHeight * 2;
    SDL_LockSurface(this->buffer);
    u8 *pixels = (u8 *)this->buffer->pixels;
    i32 pitch = this->buffer->pitch;
    // mister: n / doubleArea by a reciprocal (the MiSTer's Cortex-A9 has no divide instruction; two divisions a pixel
    //   were a call each): the estimate is the quotient or one under it, and the step after makes it exact
    //   (checked against the CPU's division over 10 million cases: scratch/lane-th07Play/divtest)
    const u32 divisor = (u32)doubleArea;
    const u64 reciprocal = ((u64)1 << 32) / divisor;
    auto byArea = [divisor, reciprocal](u32 n) -> i32 {
        u32 q = (u32)((n * reciprocal) >> 32);
        if ((u64)(q + 1) * divisor <= n)
        {
            q++;
        }
        return (i32)q;
    };

    for (i32 py = py0; py < py1; py++)
    {
        for (i32 px = px0; px < px1; px++)
        {
            u8 *p = &pixels[(py + y) * pitch + (px + x) * 4];
            u8 r = p[0];
            u8 g = p[1];
            u8 b = p[2];
            u8 a = p[3];

            if (a > 0)
            {
                i32 i = (py * spriteWidth + px) * 2;

                if (!param5)
                {
                    if (r >= b)
                    {
                        r = r - byArea(r * i * 2) / 3;
                        g = g - byArea(g * i * 2) / 3;
                    }
                    else
                    {
                        b = b - byArea(b * i) / 2;
                        g = g - byArea(g * i) / 2;
                    }
                }
                else
                {
                    if (r >= b)
                    {
                        r = r - byArea(r * i) / 4;
                        g = g - byArea(g * i) / 4;
                    }
                    else
                    {
                        b = b - byArea(b * i) / 4;
                        g = g - byArea(g * i) / 4;
                    }
                }

                p[0] = r;
                p[1] = g;
                p[2] = b;
                p[3] = a;
            }
            else
            {
                p[0] = 0;
                p[1] = 0;
                p[2] = 0;
                p[3] = 0;
            }
        }
    }

    SDL_UnlockSurface(this->buffer);
}

bool TextHelper::CopyTextToTexture(i32 yPos, i32 spriteWidth, i32 spriteHeight, i32 fontHeight,
                                   i32 fontWidth, GfxTextureHandle outTexture)
{
    SDL_Surface *outSurface =
        SDL_CreateRGBSurfaceWithFormat(0, spriteWidth, spriteHeight, 32, SDL_PIXELFORMAT_RGBA32);
    if (!outSurface)
    {
        return false;
    }
    SDL_FillRect(outSurface, NULL, 0);

    SDL_Rect srcRect;
    srcRect.x = 0;
    srcRect.y = 0;
    srcRect.w = spriteWidth * 2;
    srcRect.h = fontHeight * 2;
    if (srcRect.w > this->width)
    {
        srcRect.w = this->width;
    }
    if (srcRect.h > this->height)
    {
        srcRect.h = this->height;
    }

    SDL_Rect dstRect;
    dstRect.x = 0;
    dstRect.y = 0;
    dstRect.w = spriteWidth;
    dstRect.h = fontWidth;

    SDL_SoftStretchLinear(this->buffer, &srcRect, outSurface, &dstRect);

    g_Supervisor.gfxDevice->BindTexture(outTexture);
    g_Supervisor.gfxDevice->SetTextureSubImage(0, yPos, outSurface->w, fontWidth,
                                               outSurface->pixels);
    SDL_FreeSurface(outSurface);
    return true;
}

ZunResult TextHelper::CreateTextBuffer()
{
    {
        std::lock_guard<std::mutex> lock(FontMutex());
        if (TTF_Init() < 0)
        {
            g_GameErrorContext.Log("TTF_Init fail : %s\n", TTF_GetError());
            return ZUN_ERROR;
        }
    }

    g_Font = OpenGameFont();
    g_FontSize = 0;
    if (!g_Font)
    {
        g_GameErrorContext.Log("TTF_OpenFont fail : %s\n", TTF_GetError());
        return ZUN_ERROR;
    }
    TTF_SetFontStyle(g_Font, TTF_STYLE_BOLD);
    return ZUN_SUCCESS;
}

void TextHelper::ReleaseTextBuffer()
{
    StopAheadThread();
    std::lock_guard<std::mutex> lock(FontMutex());
    TTF_CloseFont(g_Font);
    g_Font = nullptr;
    TTF_Quit();
}

// mister: SDL_BlitSurface of the text (ARGB8888) onto the buffer (RGBA32) with a colour modulation and blending has no
//   fast blitter in SDL 2.30 and takes SDL_Blit_Slow, which decodes every pixel through the formats. This is
//   SDL_Blit_Slow's arithmetic for that case (SDL_COPY_MODULATE_COLOR | SDL_COPY_BLEND, 1:1), the clipping SDL_UpperBlit
//   does, and pixels whose alpha is 0 skipped (they leave the destination as it was). Other cases go to SDL_BlitSurface.
// TH07_TEXTCHECK=1 (a test hook): every string is also made the way upstream made it (FreeType on this thread,
//   SDL_BlitSurface, the whole buffer through InvertAlpha, SDL_SoftStretchLinear) and the bytes uploaded are compared
//   (stderr, "th07 textcheck"); =2 does the same with the halving's rounding broken on purpose (the other variant),
//   to see the check fail.
static i32 TextCheckMode()
{
    static i32 mode = -1;
    if (mode < 0)
    {
        const char *e = std::getenv("TH07_TEXTCHECK");
        mode = e != NULL ? std::atoi(e) : 0;
    }
    return mode;
}

static void BlitModulatedBlend(SDL_Surface *src, SDL_Surface *dst, SDL_Rect at, u8 modR, u8 modG, u8 modB)
{
    i32 sx = 0, sy = 0, w = src->w, h = src->h, x = at.x, y = at.y;
    if (x < 0)
    {
        sx = -x;
        w += x;
        x = 0;
    }
    if (y < 0)
    {
        sy = -y;
        h += y;
        y = 0;
    }
    w = std::min(w, dst->w - x);
    h = std::min(h, dst->h - y);
    if (w <= 0 || h <= 0)
    {
        return;
    }
    for (i32 row = 0; row < h; row++)
    {
        const u32 *s = (const u32 *)((const u8 *)src->pixels + (sy + row) * src->pitch) + sx;
        u8 *d = (u8 *)dst->pixels + (y + row) * dst->pitch + x * 4;
        for (i32 col = 0; col < w; col++, d += 4)
        {
            const u32 p = s[col];
            u32 srcA = p >> 24;
            if (srcA == 0)
            {
                continue;
            }
            if ((modR | modG | modB) == 0)
            {
                // the shadow passes: black, so the colour terms are 0
                d[0] = (u8)(((255 - srcA) * d[0]) / 255);
                d[1] = (u8)(((255 - srcA) * d[1]) / 255);
                d[2] = (u8)(((255 - srcA) * d[2]) / 255);
                d[3] = (u8)(srcA + ((255 - srcA) * d[3]) / 255);
                continue;
            }
            u32 srcR = ((p >> 16) & 0xFF) * modR / 255;
            u32 srcG = ((p >> 8) & 0xFF) * modG / 255;
            u32 srcB = (p & 0xFF) * modB / 255;
            if (srcA < 255)
            {
                srcR = srcR * srcA / 255;
                srcG = srcG * srcA / 255;
                srcB = srcB * srcA / 255;
            }
            d[0] = (u8)(srcR + ((255 - srcA) * d[0]) / 255);
            d[1] = (u8)(srcG + ((255 - srcA) * d[1]) / 255);
            d[2] = (u8)(srcB + ((255 - srcA) * d[2]) / 255);
            d[3] = (u8)(srcA + ((255 - srcA) * d[3]) / 255);
        }
    }
}

static void BlitText(SDL_Surface *textSurf, SDL_Surface *buffer, SDL_Rect at, u8 r, u8 g, u8 b, bool sdlOnly)
{
    if (sdlOnly || (r == 255 && g == 255 && b == 255) || textSurf->format->format != SDL_PIXELFORMAT_ARGB8888 ||
        buffer->format->format != SDL_PIXELFORMAT_RGBA32)
    {
        SDL_SetSurfaceColorMod(textSurf, r, g, b);
        SDL_BlitSurface(textSurf, NULL, buffer, &at);
        return;
    }
    BlitModulatedBlend(textSurf, buffer, at, r, g, b);
}

// mister: TH07_TEXTPROF=1 (a test hook): one line on stderr per string drawn: "th07 text T text compose upload total
//   WxH ahead" (T the end, ms on the frame log's clock; the parts in ms: the white text (FreeType, or taking what was
//   drawn ahead), the shadow, colour, inversion and halving, the texture upload; the check's time is in the total
//   only; ahead 2 when the pixels were made ahead on the second core, 1 the text only, 0 all made here)
static bool TextProf()
{
    static const bool on = std::getenv("TH07_TEXTPROF") != NULL;
    return on;
}
static u64 s_ProfMark[8];
static void ProfMark(i32 i)
{
    if (TextProf())
    {
        s_ProfMark[i] = SDL_GetPerformanceCounter();
    }
}

// The string as white text (TTF_RenderUTF8_Blended; Shift-JIS converted to UTF-8 first), drawn with the given font
static SDL_Surface *RenderTextSurface(TTF_Font *font, const char *string)
{
    char *convStr = (char *)string;
    bool needsFree = false;
    if (!IsUtf8(string))
    {
        char *tmp = SDL_iconv_string("UTF-8", "SHIFT_JIS", string, SDL_strlen(string) + 1);
        if (tmp)
        {
            convStr = tmp;
            needsFree = true;
        }
    }
    SDL_Color white = {255, 255, 255, 255};
    SDL_Surface *textSurf = TTF_RenderUTF8_Blended(font, convStr, white);
    if (needsFree)
    {
        SDL_free(convStr);
    }
    return textSurf;
}

// mister: text drawn ahead on the second core. FreeType's drawing of a line (RenderTextSurface) was most of a dialogue
//   line's cost on the MiSTer and ran when the line appeared. Gui hands the lines of a dialogue file over when it loads,
//   EclManager a stage's spell card names, MainMenu and MusicRoom their description lines (TextHelper::Prerender);
//   TH07_NOAHEAD=1 turns it off. A thread with a font of its own draws them, and RenderTextToTextureBold takes the result
//   when the line comes, by its string and size (the same function of the same font: the same pixels). A line not
//   drawn yet is drawn here as before (or waited for when the thread is on it).
//   Where the caller also says where and how the line will be drawn (TextComposeAsk: the dialogue lines' place and
//   colours), the thread makes the uploaded pixels too (ComposeFast), and a draw with exactly those values only
//   uploads them.
struct ComposeBuffers
{
    i32 stride = 1024; // the buffer's width (the translations' own: wider)
    std::vector<u32> buffer = std::vector<u32>((size_t)stride * 64); // all 0 between strings
    std::vector<u32> out;
};
static const u32 *ComposeFast(ComposeBuffers &cb, SDL_Surface *textSurf, i32 xPos, i32 baselineShift, i32 spriteWidth,
                              i32 spriteHeight, i32 fontHeight, i32 fontWidth, u32 textColor, u32 outlineType);
struct ComposedText
{
    TextComposeAsk ask;
    std::vector<u32> pixels; // spriteWidth x fontWidth
};
struct PrerenderedText
{
    std::string text;
    i32 fontSize;
    i32 fontHeight;
    std::vector<TextComposeAsk> asks;
    std::vector<ComposedText> composed;
    i32 state; // 0 waiting, 1 being drawn, 2 drawn, 3 failed
    i32 w, h;
    std::vector<u8> alpha;  // the alpha of each pixel when every pixel's colour is white (as TTF_RenderUTF8_Blended
                            // makes it), else empty and argb holds the pixels
    std::vector<u32> argb;
};
static std::mutex s_AheadMutex;
static std::condition_variable s_AheadWork, s_AheadDone;
static std::deque<PrerenderedText *> s_Ahead;
static std::thread s_AheadThread;
static bool s_AheadQuit;
static TTF_Font *s_AheadFont;

static void AheadThread()
{
    pthread_setname_np(pthread_self(), "th07-text"); // its name in /proc (board probes)
    i32 fontSize = 0;
    std::unique_lock<std::mutex> lock(s_AheadMutex);
    for (;;)
    {
        PrerenderedText *job = NULL;
        for (PrerenderedText *t : s_Ahead)
        {
            if (t->state == 0)
            {
                job = t;
                break;
            }
        }
        if (job == NULL)
        {
            if (s_AheadQuit)
            {
                return;
            }
            s_AheadWork.wait(lock);
            continue;
        }
        job->state = 1;
        const std::string text = job->text;
        const i32 size = job->fontSize;
        const i32 fontHeight = job->fontHeight;
        const std::vector<TextComposeAsk> asks = job->asks;
        lock.unlock();
        std::vector<ComposedText> composed;
        if (size != fontSize)
        {
            TTF_SetFontSize(s_AheadFont, size);
            fontSize = size;
        }
        SDL_Surface *surf = RenderTextSurface(s_AheadFont, text.c_str());
        i32 w = 0, h = 0;
        std::vector<u8> alpha;
        std::vector<u32> argb;
        if (surf != NULL)
        {
            static ComposeBuffers s_AheadBuffers;
            const i32 baselineShift = std::max(0, TTF_FontAscent(s_AheadFont) - (i32)(size * 0.86f + 0.5f));
            for (const TextComposeAsk &a : asks)
            {
                const u32 *px = ComposeFast(s_AheadBuffers, surf, a.xPos, baselineShift, a.spriteWidth, a.spriteHeight,
                                            fontHeight, a.fontWidth, a.textColor, a.outlineType);
                if (px != NULL)
                {
                    composed.push_back({a, std::vector<u32>(px, px + (size_t)a.spriteWidth * a.fontWidth)});
                }
            }
            w = surf->w;
            h = surf->h;
            bool white = surf->format->format == SDL_PIXELFORMAT_ARGB8888;
            for (i32 y = 0; white && y < h; y++)
            {
                const u32 *row = (const u32 *)((const u8 *)surf->pixels + y * surf->pitch);
                for (i32 x = 0; x < w; x++)
                {
                    if ((row[x] & 0xFFFFFF) != 0xFFFFFF)
                    {
                        white = false;
                        break;
                    }
                }
            }
            if (white)
            {
                alpha.resize((size_t)w * h);
                for (i32 y = 0; y < h; y++)
                {
                    const u32 *row = (const u32 *)((const u8 *)surf->pixels + y * surf->pitch);
                    for (i32 x = 0; x < w; x++)
                    {
                        alpha[(size_t)y * w + x] = (u8)(row[x] >> 24);
                    }
                }
            }
            else
            {
                SDL_Surface *conv = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_ARGB8888, 0);
                if (conv != NULL)
                {
                    argb.resize((size_t)w * h);
                    for (i32 y = 0; y < h; y++)
                    {
                        std::memcpy(&argb[(size_t)y * w], (const u8 *)conv->pixels + y * conv->pitch, (size_t)w * 4);
                    }
                    SDL_FreeSurface(conv);
                }
            }
            SDL_FreeSurface(surf);
        }
        lock.lock();
        job->w = w;
        job->h = h;
        job->alpha.swap(alpha);
        job->argb.swap(argb);
        job->composed.swap(composed);
        job->state = (surf != NULL && (!job->alpha.empty() || !job->argb.empty())) ? 2 : 3;
        s_AheadDone.notify_all();
    }
}

static void StopAheadThread()
{
    {
        std::lock_guard<std::mutex> lock(s_AheadMutex);
        s_AheadQuit = true;
        for (PrerenderedText *t : s_Ahead)
        {
            if (t->state == 0)
            {
                t->state = 3;
            }
        }
    }
    s_AheadWork.notify_all();
    if (s_AheadThread.joinable())
    {
        s_AheadThread.join();
    }
    for (PrerenderedText *t : s_Ahead)
    {
        delete t;
    }
    s_Ahead.clear();
    if (s_AheadFont != NULL)
    {
        std::lock_guard<std::mutex> lock(TextHelper::FontMutex());
        TTF_CloseFont(s_AheadFont);
        s_AheadFont = NULL;
    }
    s_AheadQuit = false;
}

void TextHelper::Prerender(const char *string, i32 fontHeight, const TextComposeAsk *asks, i32 numAsks)
{
    const i32 fontSize = fontHeight * 2 - 2;
    if (fontSize <= 0 || string == NULL)
    {
        return;
    }
    if (std::getenv("TH07_NOAHEAD") != NULL)
    {
        return;
    }
    std::lock_guard<std::mutex> lock(s_AheadMutex);
    if (!s_AheadThread.joinable())
    {
        s_AheadFont = OpenGameFont();
        if (s_AheadFont == NULL)
        {
            return;
        }
        TTF_SetFontStyle(s_AheadFont, TTF_STYLE_BOLD);
        s_AheadThread = std::thread(AheadThread);
    }
    for (PrerenderedText *t : s_Ahead)
    {
        if (t->fontSize == fontSize && t->text == string)
        {
            // asks it does not have yet: added, and the line made again if it was made already (or is being made)
            bool added = false;
            for (i32 i = 0; i < numAsks; i++)
            {
                bool have = false;
                for (const TextComposeAsk &a : t->asks)
                {
                    have = have || std::memcmp(&a, &asks[i], sizeof(a)) == 0;
                }
                if (!have)
                {
                    t->asks.push_back(asks[i]);
                    added = true;
                }
            }
            if (added && t->state != 0)
            {
                PrerenderedText *again = new PrerenderedText();
                again->text = t->text;
                again->fontSize = t->fontSize;
                again->fontHeight = t->fontHeight;
                again->asks = t->asks;
                again->state = 0;
                t->asks.clear(); // the old entry answers for the text only from now on
                s_Ahead.push_back(again);
                s_AheadWork.notify_one();
            }
            return;
        }
    }
    // at most kAheadMax kept (about 50 KB each): the oldest done ones go first
    const size_t kAheadMax = 512;
    for (auto it = s_Ahead.begin(); s_Ahead.size() >= kAheadMax && it != s_Ahead.end();)
    {
        if ((*it)->state >= 2)
        {
            delete *it;
            it = s_Ahead.erase(it);
        }
        else
        {
            ++it;
        }
    }
    PrerenderedText *t = new PrerenderedText();
    t->text = string;
    t->fontSize = fontSize;
    t->fontHeight = fontHeight;
    t->asks.assign(asks, asks + numAsks);
    t->state = 0;
    t->w = t->h = 0;
    s_Ahead.push_back(t);
    s_AheadWork.notify_one();
}

// The pixels made ahead for exactly this draw (NULL if none): valid until the next Prerender
static const u32 *TakeComposed(const char *string, i32 fontSize, const TextComposeAsk &want)
{
    std::unique_lock<std::mutex> lock(s_AheadMutex);
    for (PrerenderedText *t : s_Ahead)
    {
        if (t->fontSize != fontSize || t->text != string)
        {
            continue;
        }
        bool asked = false;
        for (const TextComposeAsk &a : t->asks)
        {
            asked = asked || std::memcmp(&a, &want, sizeof(a)) == 0;
        }
        if (!asked) // an entry with the text only (one made again with more asks comes after it)
        {
            continue;
        }
        if (t->state == 0 || t->state == 3)
        {
            return NULL;
        }
        while (t->state == 1)
        {
            s_AheadDone.wait(lock);
        }
        for (const ComposedText &c : t->composed)
        {
            if (std::memcmp(&c.ask, &want, sizeof(want)) == 0)
            {
                return c.pixels.data();
            }
        }
        return NULL;
    }
    return NULL;
}

// The text drawn ahead for this string and size, as a surface over memory of TextHelper's (valid until the next call;
//   NULL if there is none or it is still waiting)
static SDL_Surface *TakePrerendered(const char *string, i32 fontSize)
{
    std::unique_lock<std::mutex> lock(s_AheadMutex);
    PrerenderedText *found = NULL;
    for (PrerenderedText *t : s_Ahead)
    {
        if (t->fontSize == fontSize && t->text == string)
        {
            found = t;
            break;
        }
    }
    if (found == NULL || found->state == 0 || found->state == 3)
    {
        return NULL;
    }
    while (found->state == 1)
    {
        s_AheadDone.wait(lock);
    }
    if (found->state != 2)
    {
        return NULL;
    }
    // into memory kept from string to string (a fresh surface of this size was a page-faulting allocation each time)
    static std::vector<u32> s_TextPixels;
    s_TextPixels.resize((size_t)found->w * found->h);
    for (i32 y = 0; y < found->h; y++)
    {
        u32 *row = &s_TextPixels[(size_t)y * found->w];
        if (!found->alpha.empty())
        {
            const u8 *a = &found->alpha[(size_t)y * found->w];
            for (i32 x = 0; x < found->w; x++)
            {
                row[x] = ((u32)a[x] << 24) | 0xFFFFFF;
            }
        }
        else
        {
            std::memcpy(row, &found->argb[(size_t)y * found->w], (size_t)found->w * 4);
        }
    }
    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormatFrom(s_TextPixels.data(), found->w, found->h, 32, found->w * 4,
                                                           SDL_PIXELFORMAT_ARGB8888);
    return surf;
}

// The pixels upstream's RenderTextToTextureBold uploads, made its way (SDL_BlitSurface or the same arithmetic, the
//   whole buffer through InvertAlpha, SDL_SoftStretchLinear) into out (spriteWidth x spriteHeight, cleared)
static void ComposeUpstream(SDL_Surface *textSurf, SDL_Surface *out, i32 xPos, i32 baselineShift, i32 spriteWidth,
                            i32 fontHeight, i32 fontWidth, u32 textColor, u32 outlineType, bool sdlOnly)
{
    i32 dWidth = std::min(spriteWidth * 2, 1024);
    i32 dHeight = std::min(fontHeight * 2 + 6, 64);
    TextHelper textHelper;
    textHelper.AllocateBuffer(dWidth, dHeight);
    SDL_SetSurfaceBlendMode(textSurf, SDL_BLENDMODE_BLEND);
    const bool outlined = outlineType != 0xffffffff;
    const i32 dxo[4] = {4, 0, 2, 2}, dyo[4] = {2, 2, 0, 4};
    const i32 dxn[4] = {3, 1, 2, 2}, dyn[4] = {2, 2, 1, 3};
    for (i32 i = 0; i < 4; i++)
    {
        SDL_Rect dstRect = {xPos * 2 + (outlined ? dxo[i] : dxn[i]), (outlined ? dyo[i] : dyn[i]) - baselineShift,
                            textSurf->w, textSurf->h};
        BlitText(textSurf, textHelper.buffer, dstRect, 0, 0, 0, sdlOnly);
    }
    SDL_Rect dstRect = {xPos * 2 + 2, 2 - baselineShift, textSurf->w, textSurf->h};
    BlitText(textSurf, textHelper.buffer, dstRect, (textColor >> 16) & 0xFF, (textColor >> 8) & 0xFF,
             textColor & 0xFF, sdlOnly);
    textHelper.InvertAlpha(0, 0, spriteWidth << 1, fontHeight * 2 + 6, (u32)(outlineType == 0xffffffff));
    SDL_Rect srcRect = {0, 0, std::min(spriteWidth * 2, textHelper.width), std::min(fontHeight * 2, textHelper.height)};
    SDL_Rect outRect = {0, 0, spriteWidth, fontWidth};
    SDL_SoftStretchLinear(textHelper.buffer, &srcRect, out, &outRect);
}

// SDL_SoftStretchLinear at exactly 2:1 (srcW = 2 dstW, srcH = 2 dstH): every output pixel samples its 2x2 source block
//   at both fractions 64 of 128 (get_scaler_datas: start 0.5 source pixel in, step 2; no padding). SDL's SIMD versions
//   (scale_mat_SSE, scale_mat_NEON) keep the vertical sums and round once: (a + b + c + d) >> 2 (variant 1); its C
//   version (scale_mat) rounds after each of the three steps: (((a + c) >> 1) + ((b + d) >> 1)) >> 1 (variant 2).
static void Halve(const u8 *src, i32 srcPitch, u8 *dst, i32 dstPitch, i32 w, i32 h, i32 variant)
{
    for (i32 y = 0; y < h; y++)
    {
        const u8 *r0 = src + (2 * y) * srcPitch;
        const u8 *r1 = r0 + srcPitch;
        u8 *d = dst + y * dstPitch;
        if (variant == 1)
        {
            for (i32 x = 0; x < w; x++, r0 += 8, r1 += 8, d += 4)
            {
                if ((*(const u32 *)r0 | *(const u32 *)(r0 + 4) | *(const u32 *)r1 | *(const u32 *)(r1 + 4)) == 0)
                {
                    *(u32 *)d = 0;
                    continue;
                }
                for (i32 c = 0; c < 4; c++)
                {
                    d[c] = (u8)(((u32)r0[c] + r1[c] + r0[4 + c] + r1[4 + c]) >> 2);
                }
            }
        }
        else
        {
            for (i32 x = 0; x < w; x++, r0 += 8, r1 += 8, d += 4)
            {
                for (i32 c = 0; c < 4; c++)
                {
                    d[c] = (u8)(((((u32)r0[c] + r1[c]) >> 1) + (((u32)r0[4 + c] + r1[4 + c]) >> 1)) >> 1);
                }
            }
        }
    }
}

// Which halving this SDL's SDL_SoftStretchLinear does at this size: both tried against it once on made-up pixels
//   (every value, so a difference in rounding shows); 0 if neither matches (SDL_SoftStretchLinear is used then)
static i32 HalvingVariant(i32 w, i32 h)
{
    static std::mutex s_KnownMutex; // the main thread's and the drawing-ahead thread's
    std::lock_guard<std::mutex> lock(s_KnownMutex);
    static std::vector<std::pair<u32, i32>> s_Known;
    const u32 key = ((u32)w << 16) | (u32)h;
    for (auto &k : s_Known)
    {
        if (k.first == key)
        {
            return k.second;
        }
    }
    i32 variant = 0;
    SDL_Surface *src = SDL_CreateRGBSurfaceWithFormat(0, w * 2, h * 2, 32, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *ref = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    std::vector<u8> mine((size_t)w * h * 4);
    if (src != NULL && ref != NULL)
    {
        u32 seed = 12345;
        for (i32 y = 0; y < h * 2; y++)
        {
            u8 *row = (u8 *)src->pixels + y * src->pitch;
            for (i32 i = 0; i < w * 8; i++)
            {
                seed = seed * 1103515245 + 12345;
                row[i] = (u8)(seed >> 23);
            }
        }
        SDL_Rect srcRect = {0, 0, w * 2, h * 2};
        SDL_Rect refRect = {0, 0, w, h};
        SDL_SoftStretchLinear(src, &srcRect, ref, &refRect);
        for (i32 v = 1; v <= 2 && variant == 0; v++)
        {
            Halve((const u8 *)src->pixels, src->pitch, mine.data(), w * 4, w, h, v);
            bool same = true;
            for (i32 y = 0; y < h && same; y++)
            {
                same = std::memcmp((const u8 *)ref->pixels + y * ref->pitch, &mine[(size_t)y * w * 4], (size_t)w * 4) == 0;
            }
            variant = same ? v : 0;
        }
    }
    SDL_FreeSurface(src);
    SDL_FreeSurface(ref);
    s_Known.push_back({key, variant});
    if (TextProf() || TextCheckMode() != 0)
    {
        std::fprintf(stderr, "th07 halving %dx%d: variant %d\n", w, h, variant);
    }
    return variant;
}

// The same pixels, faster, when the sizes allow (the buffer not clamped, the stretch exactly halving both ways):
//   InvertAlpha only over the box the five blits drew in (every other pixel has alpha 0 and stays 0), and the halving
//   as this SDL's SDL_SoftStretchLinear computes it (Halve). False when the sizes do not allow it.
static const u32 *ComposeFast(ComposeBuffers &cb, SDL_Surface *textSurf, i32 xPos, i32 baselineShift, i32 spriteWidth,
                              i32 spriteHeight, i32 fontHeight, i32 fontWidth, u32 textColor, u32 outlineType)
{
    const i32 dWidth = spriteWidth * 2, dHeight = fontHeight * 2 + 6;
    if (dWidth > cb.stride || dHeight > 64 || fontWidth != fontHeight || fontWidth > spriteHeight)
    {
        return NULL;
    }
    // the buffer and the result in memory kept from string to string: fresh surfaces of these sizes (the result was
    //   spriteWidth x spriteHeight, 512 KB for a dialogue line, of which fontWidth rows are uploaded) were page-faulting
    //   allocations, cleared twice, each time. The buffer is all 0 between strings (the box drawn in is cleared after).
//   One ComposeBuffers per thread.
    std::vector<u32> &s_Buffer = cb.buffer;
    std::vector<u32> &s_Out = cb.out;
    s_Out.resize((size_t)spriteWidth * fontWidth);
    SDL_Surface *view =
        SDL_CreateRGBSurfaceWithFormatFrom(s_Buffer.data(), dWidth, dHeight, 32, cb.stride * 4, SDL_PIXELFORMAT_RGBA32);
    if (view == NULL)
    {
        return NULL;
    }
    SDL_SetSurfaceBlendMode(textSurf, SDL_BLENDMODE_BLEND);
    const bool outlined = outlineType != 0xffffffff;
    const i32 dxo[4] = {4, 0, 2, 2}, dyo[4] = {2, 2, 0, 4};
    const i32 dxn[4] = {3, 1, 2, 2}, dyn[4] = {2, 2, 1, 3};
    i32 x0 = dWidth, y0 = dHeight, x1 = 0, y1 = 0;
    auto blit = [&](i32 x, i32 y, u8 r, u8 g, u8 b) {
        SDL_Rect dstRect = {x, y, textSurf->w, textSurf->h};
        BlitText(textSurf, view, dstRect, r, g, b, false);
        x0 = std::min(x0, std::max(x, 0));
        y0 = std::min(y0, std::max(y, 0));
        x1 = std::max(x1, std::min(x + textSurf->w, dWidth));
        y1 = std::max(y1, std::min(y + textSurf->h, dHeight));
    };
    for (i32 i = 0; i < 4; i++)
    {
        blit(xPos * 2 + (outlined ? dxo[i] : dxn[i]), (outlined ? dyo[i] : dyn[i]) - baselineShift, 0, 0, 0);
    }
    blit(xPos * 2 + 2, 2 - baselineShift, (textColor >> 16) & 0xFF, (textColor >> 8) & 0xFF, textColor & 0xFF);

    if (x0 < x1 && y0 < y1)
    {
        TextHelper textHelper;
        textHelper.buffer = view;
        textHelper.width = dWidth;
        textHelper.height = dHeight;
        textHelper.InvertAlphaBox(dWidth, dHeight, (u32)(outlineType == 0xffffffff), x0, y0, x1, y1);
        textHelper.buffer = NULL; // not its own
    }

    i32 variant = HalvingVariant(spriteWidth, fontWidth);
    if (TextCheckMode() == 2 && variant != 0)
    {
        variant = 3 - variant; // the check's deliberate break: the other rounding
    }
    if (variant == 0)
    {
        SDL_Surface *out = SDL_CreateRGBSurfaceWithFormatFrom(s_Out.data(), spriteWidth, fontWidth, 32,
                                                              spriteWidth * 4, SDL_PIXELFORMAT_RGBA32);
        if (out != NULL)
        {
            SDL_Rect srcRect = {0, 0, dWidth, fontHeight * 2};
            SDL_Rect outRect = {0, 0, spriteWidth, fontWidth};
            SDL_SoftStretchLinear(view, &srcRect, out, &outRect);
            SDL_FreeSurface(out);
        }
    }
    else
    {
        Halve((const u8 *)s_Buffer.data(), cb.stride * 4, (u8 *)s_Out.data(), spriteWidth * 4, spriteWidth, fontWidth,
              variant);
    }
    for (i32 y = y0; y < y1; y++)
    {
        std::memset(&s_Buffer[(size_t)y * cb.stride + x0], 0, (size_t)(x1 - x0) * 4);
    }
    SDL_FreeSurface(view);
    return s_Out.data();
}

void TextHelper::RenderTextToTextureBold(i32 xPos, i32 yPos, i32 spriteWidth, i32 spriteHeight,
                                         i32 fontHeight, i32 fontWidth, u32 textColor,
                                         u32 outlineType, char *string, GfxTextureHandle outTexture)
{
    ProfMark(0);
    i32 fontSize = fontHeight * 2 - 2;
    if (fontSize <= 0)
    {
        return;
    }

    if (!g_Font)
    {
        g_Font = OpenGameFont();
        g_FontSize = 0;
        if (!g_Font)
        {
            g_GameErrorContext.Fatal("TTF_OpenFont fail : %s\n", TTF_GetError());
            return;
        }
        TTF_SetFontStyle(g_Font, TTF_STYLE_BOLD);
    }

    // mister: the size set only when it changes: SDL_ttf drops its glyph cache at every TTF_SetFontSize, so every
    //   string had all its glyphs drawn again
    if (fontSize != g_FontSize)
    {
        TTF_SetFontSize(g_Font, fontSize);
        g_FontSize = fontSize;
    }
    // mister: the text's baseline where MS Gothic's is (its ascent is 0.86 of its size): a font with a taller ascent
    //   (Noto Sans CJK's is 1.16) is drawn that much higher, else the buffer below cuts off the bottom of its glyphs
    const i32 baselineShift = std::max(0, TTF_FontAscent(g_Font) - (i32)(fontSize * 0.86f + 0.5f));

    const TextComposeAsk want = {xPos, spriteWidth, spriteHeight, fontWidth, textColor, outlineType};
    const u8 *pixels = (const u8 *)TakeComposed(string, fontSize, want);
    SDL_Surface *textSurf = NULL;
    i32 ahead = pixels != NULL ? 2 : 0;
    if (pixels == NULL)
    {
        textSurf = TakePrerendered(string, fontSize);
        ahead = textSurf != NULL ? 1 : 0;
        if (textSurf == NULL)
        {
            textSurf = RenderTextSurface(g_Font, string);
        }
        if (!textSurf)
        {
            return;
        }
    }
    ProfMark(1);

    if (spriteWidth * 2 <= 0 || std::min(fontHeight * 2 + 6, 64) <= 0)
    {
        SDL_FreeSurface(textSurf);
        return;
    }

    // the pixels to upload: spriteWidth wide, fontWidth rows, made ahead, from ComposeFast's memory or a surface
    //   made here
    static ComposeBuffers s_MainBuffers;
    SDL_Surface *out = NULL;
    if (pixels == NULL)
    {
        pixels = (const u8 *)ComposeFast(s_MainBuffers, textSurf, xPos, baselineShift, spriteWidth, spriteHeight,
                                         fontHeight, fontWidth, textColor, outlineType);
    }
    if (pixels == NULL)
    {
        out = SDL_CreateRGBSurfaceWithFormat(0, spriteWidth, spriteHeight, 32, SDL_PIXELFORMAT_RGBA32);
        if (!out)
        {
            SDL_FreeSurface(textSurf);
            return;
        }
        SDL_FillRect(out, NULL, 0);
        ComposeUpstream(textSurf, out, xPos, baselineShift, spriteWidth, fontHeight, fontWidth, textColor, outlineType,
                        false);
        pixels = (const u8 *)out->pixels;
    }
    const i32 pitch = out != NULL ? out->pitch : spriteWidth * 4;
    SDL_FreeSurface(textSurf);
    ProfMark(2);

    if (TextCheckMode() != 0)
    {
        static u64 s_Strings, s_Differ, s_Ahead;
        SDL_Surface *refText = RenderTextSurface(g_Font, string);
        SDL_Surface *ref = SDL_CreateRGBSurfaceWithFormat(0, spriteWidth, spriteHeight, 32, SDL_PIXELFORMAT_RGBA32);
        u64 differ = 0;
        if (refText != NULL && ref != NULL)
        {
            SDL_FillRect(ref, NULL, 0);
            ComposeUpstream(refText, ref, xPos, baselineShift, spriteWidth, fontHeight, fontWidth, textColor,
                            outlineType, true);
            const i32 rows = std::min(fontWidth, spriteHeight);
            for (i32 row = 0; row < rows; row++)
            {
                const u8 *a = pixels + row * pitch;
                const u8 *c = (const u8 *)ref->pixels + row * ref->pitch;
                for (i32 i = 0; i < spriteWidth * 4; i++)
                {
                    differ += a[i] != c[i];
                }
            }
        }
        else
        {
            differ = 1;
        }
        SDL_FreeSurface(refText);
        SDL_FreeSurface(ref);
        s_Strings++;
        s_Ahead += ahead != 0;
        s_Differ += differ;
        std::fprintf(stderr, "th07 textcheck %llu strings (%llu drawn ahead), %llu bytes differ (this one %llu)\n",
                     (unsigned long long)s_Strings, (unsigned long long)s_Ahead, (unsigned long long)s_Differ,
                     (unsigned long long)differ);
    }

    ProfMark(3);
    g_Supervisor.gfxDevice->BindTexture(outTexture);
    g_Supervisor.gfxDevice->SetTextureSubImage(0, yPos, spriteWidth, fontWidth, pixels);
    SDL_FreeSurface(out);
    if (TextProf())
    {
        ProfMark(4);
        const double f = 1000.0 / (double)SDL_GetPerformanceFrequency();
        std::fprintf(stderr, "th07 text %.3f %.3f %.3f %.3f %.3f %dx%d %d x=%d y=%d sh=%d fw=%d c=%06x o=%08x\n",
                     s_ProfMark[4] * f, (s_ProfMark[1] - s_ProfMark[0]) * f, (s_ProfMark[2] - s_ProfMark[1]) * f,
                     (s_ProfMark[4] - s_ProfMark[3]) * f, (s_ProfMark[4] - s_ProfMark[0]) * f, spriteWidth * 2,
                     fontHeight * 2 + 6, ahead, xPos, yPos, spriteHeight, fontWidth, textColor, outlineType);
    }
}

bool TextHelper::ComposeWhite(SDL_Surface *white, i32 xPos, i32 baselineShift, i32 spriteWidth, i32 fontHeight,
                              i32 fontWidth, u32 textColor, u32 outlineType, std::vector<u32> &out)
{
    // a buffer of its own, wide enough for a 640 px sprite (the screen's width)
    static thread_local ComposeBuffers s_Buffers = [] {
        ComposeBuffers b;
        b.stride = 1280;
        b.buffer.assign((size_t)b.stride * 64, 0);
        return b;
    }();
    const u32 *px = ComposeFast(s_Buffers, white, xPos, baselineShift, spriteWidth, 256, fontHeight, fontWidth, textColor,
                                outlineType);
    if (px == NULL)
    {
        return false;
    }
    out.assign(px, px + (size_t)spriteWidth * fontWidth);
    return true;
}

i32 TextHelper::GetLogicalStringWidth(const char *str)
{
    if (!IsUtf8(str))
    {
        return strlen(str);
    }

    i32 width = 0;
    while (*str)
    {
        if ((*str & 0x80) == 0)
        {
            width += 1;
            str += 1;
        }
        else if ((*str & 0xE0) == 0xC0)
        {
            width += 2;
            str += 2;
        }
        else if ((*str & 0xF0) == 0xE0)
        {
            width += 2;
            str += 3;
        }
        else if ((*str & 0xF8) == 0xF0)
        {
            width += 2;
            str += 4;
        }
        else
        {
            str++;
        }
    }
    return width;
}
