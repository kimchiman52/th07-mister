#pragma once

#include <mutex>
#include <vector>

#include <SDL2/SDL_pixels.h>
#include <SDL2/SDL_surface.h>

#include "ZunResult.hpp"
#include "graphics/ZunGraphics.hpp"
#include "inttypes.hpp"

// mister: where and how a string drawn ahead will be drawn (RenderTextToTextureBold's values but the string, the
//   height and the texture): TextHelper::Prerender makes its pixels too
struct TextComposeAsk
{
    i32 xPos, spriteWidth, spriteHeight, fontWidth;
    u32 textColor, outlineType;
};

struct TextHelper
{
    TextHelper();
    ~TextHelper();

    bool AllocateBuffer(i32 width, i32 height);
    bool ReleaseBuffer();
    bool InvertAlpha(i32 x, i32 y, i32 spriteWidth, i32 fontHeight, i32 param5);
    bool InvertAlphaBox(i32 spriteWidth, i32 fontHeight, i32 param5, i32 px0, i32 py0, i32 px1, i32 py1);
    void InvertAlphaPixels(i32 x, i32 y, i32 spriteWidth, i32 fontHeight, i32 param5, i32 px0, i32 py0, i32 px1,
                           i32 py1);
    bool CopyTextToTexture(i32 yPos, i32 spriteWidth, i32 spriteHeight, i32 fontHeight,
                           i32 fontWidth, GfxTextureHandle outTexture);

    static ZunResult CreateTextBuffer();
    static void ReleaseTextBuffer();
    static void RenderTextToTextureBold(i32 xPos, i32 yPos, i32 spriteWidth, i32 spriteHeight,
                                        i32 fontHeight, i32 fontWidth, u32 textColor,
                                        u32 outlineType, char *string, GfxTextureHandle outTexture);
    static i32 GetLogicalStringWidth(const char *str);
    // mister: the string drawn ahead on the second core for a later RenderTextToTextureBold with this fontHeight (and
    //   its pixels for each of the asks; the 512 newest kept)
    static void Prerender(const char *string, i32 fontHeight, const TextComposeAsk *asks = NULL, i32 numAsks = 0);

    // mister (Lang): [white] (ARGB8888, white text with its alpha) made into the pixels RenderTextToTextureBold uploads
    //   for a string (shadow or outline, colour, gradient, halving) into [out] (spriteWidth x fontWidth); false when the
    //   sizes are outside that path (fontWidth != fontHeight, a sprite over 512 px). Safe on any thread.
    // mister: held around every font open / close and TTF_Init / TTF_Quit (FreeType's rule for one library shared by
    //   threads)
    static std::mutex &FontMutex();

    static bool ComposeWhite(SDL_Surface *white, i32 xPos, i32 baselineShift, i32 spriteWidth, i32 fontHeight,
                             i32 fontWidth, u32 textColor, u32 outlineType, std::vector<u32> &out);

    SDL_Surface *buffer;
    i32 width;
    i32 height;
};
