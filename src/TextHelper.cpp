#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "TextHelper.hpp"

#include <SDL2/SDL_surface.h>
#include <SDL2/SDL_ttf.h>

#include "GameErrorContext.hpp"
#include "Supervisor.hpp"
#include "graphics/ZunGraphics.hpp"
#include "inttypes.hpp"

static TTF_Font *g_Font = nullptr;
static i32 g_FontSize = 0; // the size g_Font is set to (0: not set since it was opened)

// mister: the font. MS Gothic (msgothic.ttc, nonfree, from a Windows install) as upstream, then Noto Sans Mono CJK JP
//   (face 5 of Noto Sans CJK's collection, NotoSansCJK-Regular.ttc; monospaced with half-width Latin, as MS Gothic
//   is; OFL, redistributable)
#define TH07_CJK_FONT_FILENAME "NotoSansCJK-Regular.ttc"
#define TH07_CJK_FONT_FACE 5
static TTF_Font *OpenGameFont()
{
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
    i32 doubleArea = spriteWidth * fontHeight * 2;
    if (doubleArea == 0 || !this->buffer)
    {
        return false;
    }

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

    for (i32 py = 0; py < fontHeight; py++)
    {
        for (i32 px = 0; px < spriteWidth; px++)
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
    return true;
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
    if (TTF_Init() < 0)
    {
        g_GameErrorContext.Log("TTF_Init fail : %s\n", TTF_GetError());
        return ZUN_ERROR;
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
    TTF_CloseFont(g_Font);
    g_Font = nullptr;
    TTF_Quit();
}

// mister: SDL_BlitSurface of the text (ARGB8888) onto the buffer (RGBA32) with a colour modulation and blending has no
//   fast blitter in SDL 2.30 and takes SDL_Blit_Slow, which decodes every pixel through the formats: most of a dialogue
//   line's cost on the MiSTer (25-60 ms a frame while the lines are made). This is SDL_Blit_Slow's arithmetic for
//   that case (SDL_COPY_MODULATE_COLOR | SDL_COPY_BLEND, 1:1), the clipping SDL_UpperBlit does, and pixels whose
//   alpha is 0 skipped (they leave the destination as it was). Other cases go to SDL_BlitSurface.
//   TH07_TEXTCHECK=1 blits with SDL too and counts the bytes that differ (stderr, "th07 textcheck"); =2 does the same
//   with one rounding broken on purpose, to see the check fail.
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

static void BlitModulatedBlend(SDL_Surface *src, SDL_Surface *dst, SDL_Rect at, u8 modR, u8 modG, u8 modB,
                               bool broken)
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
                d[0] = (u8)(((255 - srcA) * d[0]) / 255 + (broken && srcA < 255 ? 1 : 0));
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
            d[0] = (u8)(srcR + ((255 - srcA) * d[0]) / 255 + (broken && srcA < 255 ? 1 : 0));
            d[1] = (u8)(srcG + ((255 - srcA) * d[1]) / 255);
            d[2] = (u8)(srcB + ((255 - srcA) * d[2]) / 255);
            d[3] = (u8)(srcA + ((255 - srcA) * d[3]) / 255);
        }
    }
}

static void BlitText(SDL_Surface *textSurf, SDL_Surface *buffer, SDL_Rect at, u8 r, u8 g, u8 b)
{
    if ((r == 255 && g == 255 && b == 255) || textSurf->format->format != SDL_PIXELFORMAT_ARGB8888 ||
        buffer->format->format != SDL_PIXELFORMAT_RGBA32)
    {
        SDL_SetSurfaceColorMod(textSurf, r, g, b);
        SDL_BlitSurface(textSurf, NULL, buffer, &at);
        return;
    }
    if (TextCheckMode() == 0)
    {
        BlitModulatedBlend(textSurf, buffer, at, r, g, b, false);
        return;
    }
    static u64 s_Blits, s_Differ;
    SDL_Surface *ref = SDL_DuplicateSurface(buffer);
    SDL_SetSurfaceColorMod(textSurf, r, g, b);
    SDL_Rect refAt = at;
    SDL_BlitSurface(textSurf, NULL, ref, &refAt);
    BlitModulatedBlend(textSurf, buffer, at, r, g, b, TextCheckMode() == 2);
    u64 differ = 0;
    for (i32 row = 0; row < buffer->h; row++)
    {
        const u8 *a = (const u8 *)buffer->pixels + row * buffer->pitch;
        const u8 *c = (const u8 *)ref->pixels + row * ref->pitch;
        for (i32 i = 0; i < buffer->w * 4; i++)
        {
            differ += a[i] != c[i];
        }
    }
    SDL_FreeSurface(ref);
    s_Blits++;
    s_Differ += differ;
    std::fprintf(stderr, "th07 textcheck %llu blits, %llu bytes differ (this one %llu)\n", (unsigned long long)s_Blits,
                 (unsigned long long)s_Differ, (unsigned long long)differ);
}

void TextHelper::RenderTextToTextureBold(i32 xPos, i32 yPos, i32 spriteWidth, i32 spriteHeight,
                                         i32 fontHeight, i32 fontWidth, u32 textColor,
                                         u32 outlineType, char *string, GfxTextureHandle outTexture)
{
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

    char *convStr = string;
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
    SDL_Surface *textSurf = TTF_RenderUTF8_Blended(g_Font, convStr, white);
    if (needsFree)
    {
        SDL_free(convStr);
    }
    if (!textSurf)
    {
        return;
    }

    i32 dWidth = spriteWidth * 2;
    i32 dHeight = fontHeight * 2 + 6;
    if (dWidth > 1024)
    {
        dWidth = 1024;
    }
    if (dHeight > 64)
    {
        dHeight = 64;
    }
    if (dWidth <= 0 || dHeight <= 0)
    {
        SDL_FreeSurface(textSurf);
        return;
    }

    TextHelper textHelper;
    textHelper.AllocateBuffer(dWidth, dHeight);

    SDL_SetSurfaceBlendMode(textSurf, SDL_BLENDMODE_BLEND);

    SDL_Rect dstRect;
    if (outlineType != 0xffffffff)
    {
        i32 dx[4] = {4, 0, 2, 2};
        i32 dy[4] = {2, 2, 0, 4};
        for (i32 i = 0; i < 4; i++)
        {
            dstRect = {xPos * 2 + dx[i], dy[i] - baselineShift, textSurf->w, textSurf->h};
            BlitText(textSurf, textHelper.buffer, dstRect, 0, 0, 0);
        }
    }
    else
    {
        i32 dx[4] = {3, 1, 2, 2};
        i32 dy[4] = {2, 2, 1, 3};
        for (i32 i = 0; i < 4; i++)
        {
            dstRect = {xPos * 2 + dx[i], dy[i] - baselineShift, textSurf->w, textSurf->h};
            BlitText(textSurf, textHelper.buffer, dstRect, 0, 0, 0);
        }
    }

    u8 r = (textColor >> 16) & 0xFF;
    u8 g = (textColor >> 8) & 0xFF;
    u8 b_col = textColor & 0xFF;
    dstRect = {xPos * 2 + 2, 2 - baselineShift, textSurf->w, textSurf->h};
    BlitText(textSurf, textHelper.buffer, dstRect, r, g, b_col);

    SDL_FreeSurface(textSurf);

    textHelper.InvertAlpha(0, 0, spriteWidth << 1, fontHeight * 2 + 6,
                           (u32)(outlineType == 0xffffffff));
    textHelper.CopyTextToTexture(yPos, spriteWidth, spriteHeight, fontHeight, fontWidth,
                                 outTexture);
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
