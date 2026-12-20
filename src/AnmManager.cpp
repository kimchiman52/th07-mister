#include "Lang.hpp"
#include "AnmManager.hpp"

#include <SDL2/SDL_image.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "AnmVm.hpp"
#include "FileSystem.hpp"
#include "GameErrorContext.hpp"
#include "Rng.hpp"
#include "Stage.hpp"
#include "Supervisor.hpp"
#include "TextHelper.hpp"
#include "ZunMath.hpp"
#include "graphics/Gl1.hpp"
#include "graphics/ZunGraphics.hpp"
#include "utils.hpp"

AnmManager *g_AnmManager;

VertexTex1DiffuseXyzrhw g_QuadVertices[4];

VertexTex1Xyzrhw g_QuadTemplate[4];

VertexTex1DiffuseXyz g_Quad3DFallback[4];

AnmManager::AnmManager()
{
    memset((void *)this, 0, sizeof(AnmManager));

    for (i32 i = 0; i < ARRAY_SIZE_SIGNED(this->sprites); i++)
    {
        this->sprites[i].sourceFileIndex = -1;
    }
    g_QuadTemplate[0].w = g_QuadTemplate[1].w = g_QuadTemplate[2].w = g_QuadTemplate[3].w = 1.0f;
    g_QuadTemplate[0].textureUV.x = 0.0f;
    g_QuadTemplate[0].textureUV.y = 0.0f;
    g_QuadTemplate[1].textureUV.x = 1.0f;
    g_QuadTemplate[1].textureUV.y = 0.0f;
    g_QuadTemplate[2].textureUV.x = 0.0f;
    g_QuadTemplate[2].textureUV.y = 1.0f;
    g_QuadTemplate[3].textureUV.x = 1.0f;
    g_QuadTemplate[3].textureUV.y = 1.0f;
    g_QuadVertices[0].w = g_QuadVertices[1].w = g_QuadVertices[2].w = g_QuadVertices[3].w = 1.0f;
    g_QuadVertices[0].textureUV.x = 0.0f;
    g_QuadVertices[0].textureUV.y = 0.0f;
    g_QuadVertices[1].textureUV.x = 1.0f;
    g_QuadVertices[1].textureUV.y = 0.0f;
    g_QuadVertices[2].textureUV.x = 0.0f;
    g_QuadVertices[2].textureUV.y = 1.0f;
    g_QuadVertices[3].textureUV.x = 1.0f;
    g_QuadVertices[3].textureUV.y = 1.0f;

    this->currentTexture = 0;
    this->currentBlendMode = 0;
    this->currentColorOp = 0;
    this->currentTextureFactor.color = 1;
    this->currentVertexShader = 0;
    this->currentCameraMode = 255;
    this->currentZWriteDisable = 0;
    this->screenshotTextureId = -1;
}

AnmManager::~AnmManager()
{
}

void AnmManager::SetupVertexBuffer()
{
    this->vertexBufferContents[2].pos.x = -128.0f;
    this->vertexBufferContents[0].pos.x = -128.0f;
    this->vertexBufferContents[3].pos.x = 128.0f;
    this->vertexBufferContents[1].pos.x = 128.0f;
    this->vertexBufferContents[1].pos.y = -128.0f;
    this->vertexBufferContents[0].pos.y = -128.0f;
    this->vertexBufferContents[3].pos.y = 128.0f;
    this->vertexBufferContents[2].pos.y = 128.0f;
    this->vertexBufferContents[3].pos.z = 0.0f;
    this->vertexBufferContents[2].pos.z = 0.0f;
    this->vertexBufferContents[1].pos.z = 0.0f;
    this->vertexBufferContents[0].pos.z = 0.0f;
    this->vertexBufferContents[2].textureUV.x = 0.0f;
    this->vertexBufferContents[0].textureUV.x = 0.0f;
    this->vertexBufferContents[3].textureUV.x = 1.0f;
    this->vertexBufferContents[1].textureUV.x = 1.0f;
    this->vertexBufferContents[1].textureUV.y = 0.0f;
    this->vertexBufferContents[0].textureUV.y = 0.0f;
    this->vertexBufferContents[3].textureUV.y = 1.0f;
    this->vertexBufferContents[2].textureUV.y = 1.0f;

    g_Quad3DFallback[0].pos = this->vertexBufferContents[0].pos;
    g_Quad3DFallback[1].pos = this->vertexBufferContents[1].pos;
    g_Quad3DFallback[2].pos = this->vertexBufferContents[2].pos;
    g_Quad3DFallback[3].pos = this->vertexBufferContents[3].pos;
    g_Quad3DFallback[0].textureUV.x = this->vertexBufferContents[0].textureUV.x;
    g_Quad3DFallback[0].textureUV.y = this->vertexBufferContents[0].textureUV.y;
    g_Quad3DFallback[1].textureUV.x = this->vertexBufferContents[1].textureUV.x;
    g_Quad3DFallback[1].textureUV.y = this->vertexBufferContents[1].textureUV.y;
    g_Quad3DFallback[2].textureUV.x = this->vertexBufferContents[2].textureUV.x;
    g_Quad3DFallback[2].textureUV.y = this->vertexBufferContents[2].textureUV.y;
    g_Quad3DFallback[3].textureUV.x = this->vertexBufferContents[3].textureUV.x;
    g_Quad3DFallback[3].textureUV.y = this->vertexBufferContents[3].textureUV.y;
}

ZunResult AnmManager::LoadTexture(i32 textureIdx, const char *texturePath, u32 colorKey)
{
    u8 *srcData;

    ReleaseTexture(textureIdx);

    srcData = FileSystem::OpenFile(texturePath, 1);
    if (!srcData)
    {
        return ZUN_ERROR;
    }

    SDL_RWops *rw = SDL_RWFromMem(srcData, g_LastFileSize);
    SDL_Surface *surface = IMG_Load_RW(rw, 1);
    free(srcData);

    if (!surface)
    {
        return ZUN_ERROR;
    }

    if (colorKey != 0)
    {
        SDL_SetColorKey(surface, SDL_TRUE,
                        SDL_MapRGB(surface->format, (colorKey >> 16) & 0xFF, (colorKey >> 8) & 0xFF,
                                   colorKey & 0xFF));
    }

    SDL_Surface *converted = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(surface);

    this->textures[textureIdx] = g_Supervisor.gfxDevice->CreateTexture();
    g_Supervisor.gfxDevice->BindTexture(this->textures[textureIdx]);
    g_Supervisor.gfxDevice->SetTextureImage(converted->w, converted->h, PIXEL_RGBA,
                                            PIXEL_UNSIGNED_BYTE, converted->pixels);

    this->imageDataArray[textureIdx] = malloc(converted->pitch * converted->h);
    memcpy(this->imageDataArray[textureIdx], converted->pixels, converted->pitch * converted->h);

    textureWidths[textureIdx] = converted->w;
    textureHeights[textureIdx] = converted->h;
    texturePitches[textureIdx] = converted->pitch;

    SDL_FreeSurface(converted);
    return ZUN_SUCCESS;
}

// mister: LoadTextureEmbedded's conversion of an embedded picture to RGBA32 (NULL when it cannot be made), apart so
//   that PreloadAnm's thread makes the same
static SDL_Surface *ConvertEmbeddedImage(ZunImageInfoEmbedded *imageInfo)
{
    SDL_Surface *surface;

    u32 bpp = g_TextureBytesPerPixel[imageInfo->format];
    u32 depth = bpp * 8;
    u32 pitch = imageInfo->width * bpp;

    u32 sdlFormat = SDL_PIXELFORMAT_UNKNOWN;
    switch (imageInfo->format)
    {
    case 1:
        sdlFormat = SDL_PIXELFORMAT_ARGB8888;
        break;
    case 2:
        sdlFormat = SDL_PIXELFORMAT_ARGB1555;
        break;
    case 3:
        sdlFormat = SDL_PIXELFORMAT_RGB565;
        break;
    case 4:
        sdlFormat = SDL_PIXELFORMAT_BGR24;
        break;
    case 5:
        sdlFormat = SDL_PIXELFORMAT_ARGB4444;
        break;
    default:
        return NULL;
    }

    surface = SDL_CreateRGBSurfaceWithFormatFrom(imageInfo->data, imageInfo->width,
                                                 imageInfo->height, depth, pitch, sdlFormat);
    if (!surface)
    {
        return NULL;
    }

    SDL_Surface *converted = SDL_ConvertSurfaceFormat(surface, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(surface);
    return converted;
}

// mister: a read-ahead thread, joined when the program ends if nothing took its work (a joinable std::thread destroyed
//   ends the program)
struct AheadThread
{
    std::thread thread;
    ~AheadThread()
    {
        if (thread.joinable())
        {
            thread.join();
        }
    }
};

// mister: an anm file read ahead (PreloadAnm): its bytes read on the calling thread (the archive is not read from two
//   threads), its embedded pictures converted (ConvertEmbeddedImage) on another; LoadAnms takes the bytes when asked
//   for the same path, and LoadTextureEmbedded the picture made for its image (one file at a time)
static std::string s_AnmAheadPath;
static u8 *s_AnmAheadData;
static std::vector<std::pair<ZunImageInfoEmbedded *, SDL_Surface *>> s_AnmAheadImages;
static bool s_AnmAheadTaken; // LoadAnms is loading the file read ahead (its thread joined)
static AheadThread s_AnmAheadThread; // after what it fills: destroyed (joined) first

static void FreeAnmAheadImages()
{
    for (auto &image : s_AnmAheadImages)
    {
        if (image.second != NULL)
        {
            SDL_FreeSurface(image.second);
        }
    }
    s_AnmAheadImages.clear();
}

void AnmManager::PreloadAnm(const char *path)
{
    if (s_AnmAheadPath == path)
    {
        return;
    }
    if (s_AnmAheadThread.thread.joinable())
    {
        s_AnmAheadThread.thread.join();
    }
    FreeAnmAheadImages();
    free(s_AnmAheadData);
    s_AnmAheadData = NULL;
    s_AnmAheadPath.clear();
    u8 *data = FileSystem::OpenFile(path, 0);
    if (data == NULL)
    {
        return;
    }
    s_AnmAheadData = data;
    s_AnmAheadPath = path;
    s_AnmAheadThread.thread = std::thread([data]() {
        for (AnmRawEntry *entry = (AnmRawEntry *)data;; entry = (AnmRawEntry *)((u8 *)entry + entry->nextOffset))
        {
            if (entry->hasData)
            {
                ZunImageInfoEmbedded *image = (ZunImageInfoEmbedded *)((u8 *)entry + entry->textureOffset);
                s_AnmAheadImages.push_back({image, ConvertEmbeddedImage(image)});
            }
            if (entry->nextOffset == 0)
            {
                break;
            }
        }
    });
}

// mister: the Language setting's pictures (Lang::PictureFor), put over the game's embedded texture the way thcrap does
//   (thcrap_tsa anm.cpp: patch_png_apply, sprite_patch_set, sprite_patch, transform_and_add_sprite): only the parts of
//   the picture inside the entry's sprites are taken (a file with one sprite or none: the whole texture), each sprite's
//   rectangle copied from the same place of the picture, cut at the picture's edge (a smaller picture leaves the rest
//   of the texture as it was); a sprite whose part of the picture is fully transparent is left as it was; over an
//   opaque part of the texture the picture is blended (thcrap's blit_blend), else it replaces it (blit_overwrite).
//   Alpha is judged at the texture format's own depth, as thcrap judges it in that format.
struct LangSpriteRect
{
    u32 x, y, w, h;
};

static void AddLangSpriteRect(std::vector<LangSpriteRect> &out, u32 w, u32 h, const AnmRawSprite *s)
{
    if (w == 0 || h == 0 || s->size.x == 0.0f || s->size.y == 0.0f)
    {
        return;
    }
    LangSpriteRect lr = {(u32)s->offset.x % w, (u32)s->offset.y % h, std::min((u32)s->size.x, w),
                         std::min((u32)s->size.y, h)};
    const i32 splitW = (i32)(lr.x + lr.w) - (i32)w;
    const i32 splitH = (i32)(lr.y + lr.h) - (i32)h;
    if (splitW > 0)
    {
        lr.w = w - lr.x;
    }
    if (splitH > 0)
    {
        lr.h = h - lr.y;
    }
    if (splitW > 0 && splitH > 0)
    {
        out.push_back({0, 0, (u32)splitW, (u32)splitH});
    }
    if (splitW > 0)
    {
        out.push_back({0, lr.y, (u32)splitW, lr.h});
    }
    if (splitH > 0)
    {
        out.push_back({lr.x, 0, lr.w, (u32)splitH});
    }
    out.push_back(lr);
}

enum LangAlpha
{
    LANG_ALPHA_FULL,
    LANG_ALPHA_EMPTY,
    LANG_ALPHA_OPAQUE
};

// thcrap's sprite_alpha_analyze on RGBA texels, alpha taken at [shift] fewer bits ([max]: the format's opaque value; 0
//   = a format without alpha, all opaque)
static LangAlpha AnalyzeLangAlpha(const u8 *p, u32 stride, u32 w, u32 h, u32 shift, u32 max)
{
    if (max == 0)
    {
        return LANG_ALPHA_OPAQUE;
    }
    const u32 opaqueSum = max * w;
    LangAlpha ret = LANG_ALPHA_FULL;
    for (u32 row = 0; row < h; row++, p += stride)
    {
        u32 sum = 0;
        for (u32 x = 0; x < w; x++)
        {
            sum += p[x * 4 + 3] >> shift;
        }
        if (sum == 0 && ret != LANG_ALPHA_OPAQUE)
        {
            ret = LANG_ALPHA_EMPTY;
        }
        else if (sum == opaqueSum && ret != LANG_ALPHA_EMPTY)
        {
            ret = LANG_ALPHA_OPAQUE;
        }
        else
        {
            return LANG_ALPHA_FULL;
        }
    }
    return ret;
}

// [tex]: the texture's RGBA texels (w x h, pitch), [format]: the embedded format; false when the picture cannot be read
static bool ApplyLangPicture(u8 *tex, u32 w, u32 h, u32 pitch, i32 format, const AnmRawEntry *entry,
                             const char *picture)
{
    u8 *file = FileSystem::OpenFile(picture, 1);
    if (file == NULL)
    {
        return false;
    }
    SDL_Surface *loaded = IMG_Load_RW(SDL_RWFromMem(file, g_LastFileSize), 1);
    free(file);
    SDL_Surface *rep = loaded != NULL ? SDL_ConvertSurfaceFormat(loaded, SDL_PIXELFORMAT_RGBA32, 0) : NULL;
    if (loaded != NULL)
    {
        SDL_FreeSurface(loaded);
    }
    if (rep == NULL)
    {
        return false;
    }
    std::vector<LangSpriteRect> rects;
    if (entry->numSprites <= 1)
    {
        rects.push_back({0, 0, w, h});
    }
    else
    {
        for (i32 i = 0; i < entry->numSprites; i++)
        {
            AddLangSpriteRect(rects, w, h, (const AnmRawSprite *)((const u8 *)entry + entry->dataOffsets[i]));
        }
    }
    // the format's alpha depth: 1 A8R8G8B8, 2 A1R5G5B5, 5 A4R4G4B4; 3 R5G6B5 and 4 R8G8B8 have none
    const u32 shift = format == 5 ? 4 : format == 2 ? 7 : 0;
    const u32 max = format == 1 ? 255 : format == 5 ? 15 : format == 2 ? 1 : 0;
    const u32 rw = (u32)rep->w;
    const u32 rh = (u32)rep->h;
    for (const LangSpriteRect &r : rects)
    {
        if (r.x >= rw || r.y >= rh)
        {
            continue;
        }
        const u32 cw = std::min(r.w, rw - r.x);
        const u32 ch = std::min(r.h, rh - r.y);
        u8 *dst = tex + (size_t)r.y * pitch + (size_t)r.x * 4;
        const u8 *src = (const u8 *)rep->pixels + (size_t)r.y * rep->pitch + (size_t)r.x * 4;
        if (AnalyzeLangAlpha(src, rep->pitch, cw, ch, shift, max) == LANG_ALPHA_EMPTY)
        {
            continue;
        }
        const bool blend = AnalyzeLangAlpha(dst, pitch, cw, ch, shift, max) == LANG_ALPHA_OPAQUE;
        for (u32 row = 0; row < ch; row++)
        {
            u8 *d = dst + (size_t)row * pitch;
            const u8 *sp = src + (size_t)row * rep->pitch;
            if (!blend)
            {
                memcpy(d, sp, (size_t)cw * 4);
                continue;
            }
            for (u32 x = 0; x < cw; x++, d += 4, sp += 4)
            {
                const i32 newAlpha = d[3] + sp[3];
                const i32 dstAlpha = 0xff - sp[3];
                d[0] = (u8)((d[0] * dstAlpha + sp[0] * sp[3]) >> 8);
                d[1] = (u8)((d[1] * dstAlpha + sp[1] * sp[3]) >> 8);
                d[2] = (u8)((d[2] * dstAlpha + sp[2] * sp[3]) >> 8);
                d[3] = (u8)std::min(newAlpha, 0xff);
            }
        }
    }
    SDL_FreeSurface(rep);
    return true;
}

// mister: the language each texture's pictures were made in (Lang::JA: the game's own)
static u8 s_TextureLang[MAX_TEXTURES];

ZunResult AnmManager::LoadTextureEmbedded(u32 textureIdx, ZunImageInfoEmbedded *imageInfo, const AnmRawEntry *entry)
{
    ReleaseTexture(textureIdx);

    SDL_Surface *converted = NULL;
    if (s_AnmAheadTaken)
    {
        for (auto &image : s_AnmAheadImages)
        {
            if (image.first == imageInfo)
            {
                converted = image.second;
                image.second = NULL;
            }
        }
    }
    if (converted == NULL)
    {
        converted = ConvertEmbeddedImage(imageInfo);
    }

    if (!converted)
    {
        return ZUN_ERROR;
    }

    // mister: the language's picture over it (ApplyLangPicture); Japanese: nothing
    if (textureIdx < MAX_TEXTURES)
    {
        s_TextureLang[textureIdx] = Lang::JA;
        const Lang::Id lang = entry != NULL ? Lang::PictureLang() : Lang::JA;
        const char *picture = lang != Lang::JA ? Lang::PictureFor((const char *)entry + entry->nameOffset, lang) : NULL;
        if (picture != NULL && converted->pitch == converted->w * 4)
        {
            if (ApplyLangPicture((u8 *)converted->pixels, converted->w, converted->h, converted->pitch,
                                 imageInfo->format, entry, picture))
            {
                s_TextureLang[textureIdx] = lang;
            }
            else
            {
                std::fprintf(stderr, "th07 lang: %s could not be read, the game's own picture kept\n", picture);
            }
        }
    }

    this->textures[textureIdx] = g_Supervisor.gfxDevice->CreateTexture();
    g_Supervisor.gfxDevice->BindTexture(this->textures[textureIdx]);
    g_Supervisor.gfxDevice->SetTextureImage(converted->w, converted->h, PIXEL_RGBA,
                                            PIXEL_UNSIGNED_BYTE, converted->pixels);

    this->imageDataArray[textureIdx] = malloc(converted->pitch * converted->h);
    memcpy(this->imageDataArray[textureIdx], converted->pixels, converted->pitch * converted->h);

    textureWidths[textureIdx] = converted->w;
    textureHeights[textureIdx] = converted->h;
    texturePitches[textureIdx] = converted->pitch;

    SDL_FreeSurface(converted);
    return ZUN_SUCCESS;
}

ZunResult AnmManager::LoadTextureAlphaChannel(i32 textureIdx, const char *texturePath)
{
    u8 *data;

    u8 *basePixels = (u8 *)this->imageDataArray[textureIdx];
    if (!basePixels)
    {
        return ZUN_ERROR;
    }

    data = FileSystem::OpenFile(texturePath, 0);
    if (!data)
    {
        return ZUN_ERROR;
    }
    SDL_RWops *rw = SDL_RWFromMem(data, g_LastFileSize);
    SDL_Surface *alphaSurface = IMG_Load_RW(rw, 1);
    free(data);

    if (!alphaSurface)
    {
        return ZUN_ERROR;
    }

    if (alphaSurface->w != (i32)this->textureWidths[textureIdx] ||
        alphaSurface->h != (i32)this->textureHeights[textureIdx])
    {
        SDL_FreeSurface(alphaSurface);
        return ZUN_ERROR;
    }

    SDL_Surface *converted = SDL_ConvertSurfaceFormat(alphaSurface, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(alphaSurface);

    if (!converted)
    {
        return ZUN_ERROR;
    }

    u8 *alphaPixels = (u8 *)converted->pixels;

    for (u32 y = 0; y < this->textureHeights[textureIdx]; y++)
    {
        for (u32 x = 0; x < this->textureWidths[textureIdx]; x++)
        {
            u32 baseOffset = (y * this->texturePitches[textureIdx]) + (x * 4);
            u32 alphaOffset = (y * converted->pitch) + (x * 4);

            basePixels[baseOffset + 3] = alphaPixels[alphaOffset + 2];
        }
    }

    g_Supervisor.gfxDevice->BindTexture(this->textures[textureIdx]);
    g_Supervisor.gfxDevice->SetTextureImage(this->textureWidths[textureIdx],
                                            this->textureHeights[textureIdx], PIXEL_RGBA,
                                            PIXEL_UNSIGNED_BYTE, basePixels);

    SDL_FreeSurface(converted);
    return ZUN_SUCCESS;
}

ZunResult AnmManager::CreateEmptyTexture(i32 textureIdx, u32 width, u32 height)
{
    ReleaseTexture(textureIdx);
    this->textures[textureIdx] = g_Supervisor.gfxDevice->CreateTexture();

    void *emptyData = calloc(width * height, 4);
    g_Supervisor.gfxDevice->BindTexture(this->textures[textureIdx]);
    g_Supervisor.gfxDevice->SetTextureImage(width, height, PIXEL_RGBA, PIXEL_UNSIGNED_BYTE,
                                            emptyData);

    this->imageDataArray[textureIdx] = emptyData;

    textureWidths[textureIdx] = width;
    textureHeights[textureIdx] = height;
    texturePitches[textureIdx] = width * 4;

    return ZUN_SUCCESS;
}

i32 AnmManager::LoadAnms(i32 anmIdx, const char *path, i32 spriteIdxOffset)
{
    i32 res;
    u32 ownsMemory;
    AnmRawEntry *entry;

    if (s_AnmAheadPath == path)
    {
        // mister: the file read ahead (PreloadAnm), its pictures taken by LoadTextureEmbedded; what it did not take is
        //   freed when this returns
        s_AnmAheadThread.thread.join();
        s_AnmAheadPath.clear();
        entry = (AnmRawEntry *)s_AnmAheadData;
        s_AnmAheadData = NULL;
        s_AnmAheadTaken = true;
    }
    else
    {
        entry = (AnmRawEntry *)FileSystem::OpenFile(path, 0);
    }
    struct AheadImagesFreed
    {
        ~AheadImagesFreed()
        {
            if (s_AnmAheadTaken)
            {
                FreeAnmAheadImages();
                s_AnmAheadTaken = false;
            }
        }
    } aheadImagesFreed;
    ownsMemory = 1;
    i32 startIdx = anmIdx;
    if (!entry)
    {
        g_GameErrorContext.Fatal("アニメが読み込めません。データが失われてるか壊れています\n");
        return ZUN_ERROR;
    }
    while (true)
    {
        res = LoadAnm(anmIdx, entry, spriteIdxOffset, ownsMemory);
        if (res < 0)
        {
            this->anmFiles[startIdx].childCount = anmIdx - startIdx;
            return res;
        }
        anmIdx++;
        if (entry->nextOffset == 0)
        {
            this->anmFiles[startIdx].childCount = anmIdx - startIdx;
            return ZUN_SUCCESS;
        }
        entry = (AnmRawEntry *)((u8 *)entry + entry->nextOffset);
        ownsMemory = 0;
        spriteIdxOffset = spriteIdxOffset + res;
    }
}

i32 AnmManager::LoadAnm(i32 textureIdx, AnmRawEntry *rawEntry, i32 spriteIdxOffset, u32 ownsMemory)
{
    char *name;
    AnmRawSprite *rawSprite;
    AnmLoadedSprite loadedSprite;
    i32 *curSprite;
    i32 i;
    AnmRawEntry *data;
    i32 id;

    id = 0;
    if (!rawEntry)
    {
        g_GameErrorContext.Fatal("アニメが読み込めません。データが失われてるか壊れています\n");
        return ZUN_ERROR;
    }
    if (textureIdx >= ARRAY_SIZE_SIGNED(this->anmFiles))
    {
        g_GameErrorContext.Fatal("テクスチャ格納先が足りません\n");
        return ZUN_ERROR;
    }
    ReleaseAnm(textureIdx);
    data = rawEntry;
    if (data->version != 2)
    {
        g_GameErrorContext.Fatal("アニメのバージョンが違います\n");
        return ZUN_ERROR;
    }
    data->textureIdx = textureIdx;
    data->ownsMemory = ownsMemory;
    if (!data->hasData)
    {
        name = (char *)((u8 *)data + data->nameOffset);
        if (*name == '@')
        {
            CreateEmptyTexture(data->textureIdx, data->width, data->height);
        }
        else
        {
            if (LoadTexture(data->textureIdx, name, data->format) != ZUN_SUCCESS)
            {
                g_GameErrorContext.Fatal(
                    "テクスチャ %s が読み込めません。データが失われてるか壊れています\n", name);
                return ZUN_ERROR;
            }
        }
        if (data->mipmapNameOffset != 0)
        {
            name = (char *)((u8 *)data + data->mipmapNameOffset);
            if (LoadTextureAlphaChannel(data->textureIdx, name) != ZUN_SUCCESS)
            {
                g_GameErrorContext.Fatal(
                    "テクスチャ %s が読み込めません。データが失われてるか壊れています\n", name);
                return ZUN_ERROR;
            }
        }
    }
    else
    {
        if (LoadTextureEmbedded(data->textureIdx,
                                (ZunImageInfoEmbedded *)((u8 *)data + data->textureOffset), data) !=
            ZUN_SUCCESS)
        {
            g_GameErrorContext.Fatal(
                "テクスチャが読み込めません。データが失われてるか壊れています\n");
            return ZUN_ERROR;
        }
    }
    this->textureNames[textureIdx] = (char *)((u8 *)data + data->nameOffset);

    u32 texWidth = this->textureWidths[textureIdx] ? this->textureWidths[textureIdx] : data->width;
    u32 texHeight =
        this->textureHeights[textureIdx] ? this->textureHeights[textureIdx] : data->height;

    data->spriteIdxOffset = spriteIdxOffset;
    curSprite = data->dataOffsets;
    for (i = 0; i < data->numSprites; i++, curSprite++)
    {
        rawSprite = (AnmRawSprite *)((u8 *)data + *curSprite);
        loadedSprite.sourceFileIndex = data->textureIdx;
        loadedSprite.cols = (f32)texWidth / (f32)data->width;
        loadedSprite.rows = (f32)texHeight / (f32)data->height;
        loadedSprite.startPixelInclusive.x = loadedSprite.cols * rawSprite->offset.x;
        loadedSprite.startPixelInclusive.y = loadedSprite.rows * rawSprite->offset.y;
        loadedSprite.endPixelInclusive.x =
            (rawSprite->offset.x + rawSprite->size.x) * loadedSprite.cols;
        loadedSprite.endPixelInclusive.y =
            (rawSprite->offset.y + rawSprite->size.y) * loadedSprite.rows;
        loadedSprite.textureWidth = (f32)texWidth;
        loadedSprite.textureHeight = (f32)texHeight;
        if (id < rawSprite->id)
        {
            id = rawSprite->id;
        }
        if (rawSprite->id + spriteIdxOffset >= ARRAY_SIZE_SIGNED(this->sprites))
        {
            g_GameErrorContext.Fatal("スプライトが格納できません。テーブルが不足しています\n");
            return ZUN_ERROR;
        }
        LoadSprite(rawSprite->id + spriteIdxOffset, &loadedSprite);
    }
    for (i = 0; i < data->numScripts; i++, curSprite += 2)
    {
        if (*curSprite + spriteIdxOffset >= ARRAY_SIZE_SIGNED(this->sprites))
        {
            g_GameErrorContext.Fatal("アニメが格納できません。テーブルが不足しています\n");
            return ZUN_ERROR;
        }
        if (id < *curSprite)
        {
            id = *curSprite;
        }
        this->scripts[*curSprite + spriteIdxOffset] = (AnmRawInstr *)((u8 *)data + curSprite[1]);
        this->spriteIndices[*curSprite + spriteIdxOffset] = spriteIdxOffset;
    }
    this->anmFiles[textureIdx].raw = data;
    this->anmFiles[textureIdx].spriteIndexOffset = spriteIdxOffset;
    return id + 1;
}

void AnmManager::RefreshLangPictures(i32 anmIdx)
{
    if (anmIdx < 0 || anmIdx >= ARRAY_SIZE_SIGNED(this->anmFiles))
    {
        return;
    }
    const Lang::Id lang = Lang::PictureLang();
    for (i32 i = anmIdx; i < anmIdx + std::max(this->anmFiles[anmIdx].childCount, 1) &&
                         i < ARRAY_SIZE_SIGNED(this->anmFiles) && i < MAX_TEXTURES;
         i++)
    {
        AnmRawEntry *raw = this->anmFiles[i].raw;
        if (raw == NULL || !raw->hasData || raw->textureIdx != i)
        {
            continue;
        }
        const Lang::Id want = Lang::PictureFor((const char *)raw + raw->nameOffset, lang) != NULL ? lang : Lang::JA;
        if (want != s_TextureLang[i])
        {
            LoadTextureEmbedded(i, (ZunImageInfoEmbedded *)((u8 *)raw + raw->textureOffset), raw);
        }
    }
}

void AnmManager::ReleaseAnm(i32 anmIdx)
{
    AnmRawEntry *rawEntry;
    i32 *afterHdr;
    i32 uvX;
    i32 i;
    i32 spriteIdxOffset;
    i32 *spriteIdx;

    if (anmIdx < 0 || (u32)anmIdx >= ARRAY_SIZE_SIGNED(this->anmFiles))
    {
        return;
    }

    if (this->anmFiles[anmIdx].raw)
    {
        afterHdr = this->anmFiles[anmIdx].raw->dataOffsets;
        spriteIdxOffset = this->anmFiles[anmIdx].spriteIndexOffset;
        rawEntry = this->anmFiles[anmIdx].raw;
        uvX = anmIdx + 1;
        for (i = 1; i < this->anmFiles[anmIdx].childCount; i++, uvX++)
        {
            ReleaseAnm(uvX);
        }
        for (i = 0; i < rawEntry->numSprites; i++, afterHdr++)
        {
            spriteIdx = (i32 *)((u8 *)rawEntry + *afterHdr);
            memset(&this->sprites[*spriteIdx + spriteIdxOffset], 0, sizeof(AnmLoadedSprite));
            this->sprites[*spriteIdx + spriteIdxOffset].sourceFileIndex = -1;
        }
        for (i = 0; i < rawEntry->numScripts; i++, afterHdr += 2)
        {
            this->scripts[*afterHdr + spriteIdxOffset] = NULL;
            this->spriteIndices[*afterHdr + spriteIdxOffset] = 0;
        }
        this->anmFiles[anmIdx].spriteIndexOffset = 0;
        ReleaseTexture(rawEntry->textureIdx);
        if (rawEntry->ownsMemory)
        {
            free(rawEntry);
        }
        this->anmFiles[anmIdx].raw = NULL;
        this->currentBlendMode = 255;
        this->currentColorOp = 255;
        this->currentVertexShader = 0;
        this->currentTexture = 0;
        this->anmFiles[anmIdx].childCount = 0;
    }
}

void AnmManager::ReleaseTexture(i32 textureIdx)
{
    if (textureIdx < 0 || textureIdx >= ARRAY_SIZE(this->textures))
    {
        return;
    }

    g_Supervisor.gfxDevice->DeleteTexture(this->textures[textureIdx]);
    this->textures[textureIdx].id = 0;
    this->textureWidths[textureIdx] = 0;
    this->textureHeights[textureIdx] = 0;
    this->texturePitches[textureIdx] = 0;

    free(this->imageDataArray[textureIdx]);
    this->imageDataArray[textureIdx] = NULL;
}

void AnmManager::LoadSprite(u32 spriteIdx, AnmLoadedSprite *sprite)
{
    this->sprites[spriteIdx] = *sprite;
    this->sprites[spriteIdx].spriteId = this->loadedSpriteCount++;

    this->sprites[spriteIdx].uvStart.x =
        this->sprites[spriteIdx].startPixelInclusive.x / (this->sprites[spriteIdx].textureWidth);
    this->sprites[spriteIdx].uvEnd.x =
        this->sprites[spriteIdx].endPixelInclusive.x / (this->sprites[spriteIdx].textureWidth);
    this->sprites[spriteIdx].uvStart.y =
        this->sprites[spriteIdx].startPixelInclusive.y / (this->sprites[spriteIdx].textureHeight);
    this->sprites[spriteIdx].uvEnd.y =
        this->sprites[spriteIdx].endPixelInclusive.y / (this->sprites[spriteIdx].textureHeight);
    this->sprites[spriteIdx].widthPx = (this->sprites[spriteIdx].endPixelInclusive.x -
                                        this->sprites[spriteIdx].startPixelInclusive.x) /
                                       sprite->cols;
    this->sprites[spriteIdx].heightPx = (this->sprites[spriteIdx].endPixelInclusive.y -
                                         this->sprites[spriteIdx].startPixelInclusive.y) /
                                        sprite->rows;
}

ZunResult AnmManager::SetActiveSprite(AnmVm *vm, i32 spriteIdx)
{
    if (this->sprites[spriteIdx].sourceFileIndex < 0)
    {
        return ZUN_ERROR;
    }

    vm->activeSpriteIdx = (i16)spriteIdx;
    vm->sprite = &this->sprites[spriteIdx];
    vm->matrix.Identity();
    vm->uvMatrix.Identity();
    vm->matrix.m[0][0] = vm->sprite->widthPx / 256.0f;
    vm->matrix.m[1][1] = vm->sprite->heightPx / 256.0f;
    vm->uvMatrix.m[0][0] = vm->sprite->widthPx / vm->sprite->textureWidth * vm->sprite->cols;
    vm->uvMatrix.m[1][1] = vm->sprite->heightPx / vm->sprite->textureHeight * vm->sprite->rows;
    vm->worldTransformMatrix = vm->matrix;
    return ZUN_SUCCESS;
}

void AnmManager::SetAndExecuteScript(AnmVm *vm, AnmRawInstr *beginningOfScript)
{
    if (!beginningOfScript)
    {
        memset(vm, 0, sizeof(AnmVm));
    }
    else
    {
        vm->flip = 0;
        vm->Initialize();
        vm->beginningOfScript = beginningOfScript;
        vm->currentInstruction = vm->beginningOfScript;
        vm->currentTimeInScript = 0;
        vm->visible = 0;
        ExecuteScript(vm);
        this->scriptsExecutedThisFrame++;
    }
}

void AnmManager::SetRenderStateForVm(AnmVm *vm)
{
    ZunColor color;

    if ((u32)this->currentBlendMode != vm->blendMode)
    {
        this->currentBlendMode = vm->blendMode;
        if (!this->currentBlendMode)
        {
            g_Supervisor.gfxDevice->SetBlendMode(BLEND_ALPHA, BLEND_ALPHA);
        }
        else
        {
            g_Supervisor.gfxDevice->SetBlendMode(BLEND_ALPHA, BLEND_ONE);
        }
    }
    color.color = vm->useColor2 ? vm->color2.color : vm->color.color;
    if (!g_Supervisor.cfg.noVertexBuffers)
    {
        if (this->colorMulEnabled)
        {
            color.bytes.r = ZunColor::Multiply(color.bytes.r, this->color.bytes.r);
            color.bytes.g = ZunColor::Multiply(color.bytes.g, this->color.bytes.g);
            color.bytes.b = ZunColor::Multiply(color.bytes.b, this->color.bytes.b);
            color.bytes.a = ZunColor::Multiply(color.bytes.a, this->color.bytes.a);
        }
        if (this->currentTextureFactor.color != color.color)
        {
            this->currentTextureFactor.color = color.color;
            g_Supervisor.gfxDevice->SetTextureFactor(this->currentTextureFactor);
        }
    }
    else
    {
        if (this->colorMulEnabled)
        {
            color.bytes.r = ZunColor::Multiply(color.bytes.r, this->color.bytes.r);
            color.bytes.g = ZunColor::Multiply(color.bytes.g, this->color.bytes.g);
            color.bytes.b = ZunColor::Multiply(color.bytes.b, this->color.bytes.b);
            color.bytes.a = ZunColor::Multiply(color.bytes.a, this->color.bytes.a);
        }
        g_QuadVertices[0].diffuse = color;
        g_QuadVertices[1].diffuse = color;
        g_QuadVertices[2].diffuse = color;
        g_QuadVertices[3].diffuse = color;
        g_Quad3DFallback[0].diffuse = color;
        g_Quad3DFallback[1].diffuse = color;
        g_Quad3DFallback[2].diffuse = color;
        g_Quad3DFallback[3].diffuse = color;
    }
    if (!g_Supervisor.cfg.disableZBuffer && (u32)this->currentZWriteDisable != vm->zWriteDisable)
    {
        this->currentZWriteDisable = vm->zWriteDisable;
        g_Supervisor.gfxDevice->SetDepthMask(this->currentZWriteDisable == 0);
    }
    if ((u32)this->currentCameraMode != vm->cameraMode)
    {
        g_AnmManager->Flush();
        this->currentCameraMode = vm->cameraMode;
        if (!this->currentCameraMode)
        {
            g_Stage.SetupCameraStageBackground();
            g_Supervisor.gfxDevice->SetViewport(g_Supervisor.viewport);
        }
        else
        {
            g_Stage.UpdateCamera();
            g_Supervisor.gfxDevice->SetViewport(g_Supervisor.viewport);
        }
    }
    this->renderStateChangesThisFrame++;
}

void AnmManager::SyncRenderState(AnmVm *vm)
{
    if ((u32)this->currentBlendMode != vm->blendMode)
    {
        this->currentBlendMode = vm->blendMode;
        if (!this->currentBlendMode)
        {
            g_Supervisor.gfxDevice->SetBlendMode(BLEND_ALPHA, BLEND_ALPHA);
        }
        else
        {
            g_Supervisor.gfxDevice->SetBlendMode(BLEND_ALPHA, BLEND_ONE);
        }
    }
    if (!g_Supervisor.cfg.disableZBuffer && (u32)this->currentZWriteDisable != vm->zWriteDisable)
    {
        this->currentZWriteDisable = vm->zWriteDisable;
        g_Supervisor.gfxDevice->SetDepthMask(this->currentZWriteDisable == 0);
    }
    this->renderStateChangesThisFrame++;
}

ZunResult AnmManager::DrawInner(AnmVm *vm, u32 drawFlags)
{
    ZunColor color;
    f32 triangleX1, triangleX2, triangleY1, triangleY2;

    g_QuadVertices[0].pos.x += this->offset.x;
    g_QuadVertices[0].pos.y += this->offset.y;
    g_QuadVertices[1].pos.x += this->offset.x;
    g_QuadVertices[1].pos.y += this->offset.y;
    g_QuadVertices[2].pos.x += this->offset.x;
    g_QuadVertices[2].pos.y += this->offset.y;
    g_QuadVertices[3].pos.x += this->offset.x;
    g_QuadVertices[3].pos.y += this->offset.y;

    if ((drawFlags & 1) != 0)
    {
        g_QuadVertices[0].pos.x = floorf(g_QuadVertices[0].pos.x + 0.5f);
        g_QuadVertices[1].pos.x = floorf(g_QuadVertices[1].pos.x + 0.5f);
        g_QuadVertices[0].pos.y = floorf(g_QuadVertices[0].pos.y + 0.5f);
        g_QuadVertices[2].pos.y = floorf(g_QuadVertices[2].pos.y + 0.5f);
        g_QuadVertices[1].pos.y = g_QuadVertices[0].pos.y;
        g_QuadVertices[2].pos.x = g_QuadVertices[0].pos.x;
        g_QuadVertices[3].pos.x = g_QuadVertices[1].pos.x;
        g_QuadVertices[3].pos.y = g_QuadVertices[2].pos.y;
    }

    g_QuadVertices[0].textureUV.x = g_QuadVertices[2].textureUV.x =
        vm->sprite->uvStart.x + vm->uvScrollPos.x;
    g_QuadVertices[1].textureUV.x = g_QuadVertices[3].textureUV.x =
        vm->sprite->uvEnd.x + vm->uvScrollPos.x;
    g_QuadVertices[0].textureUV.y = g_QuadVertices[1].textureUV.y =
        vm->sprite->uvStart.y + vm->uvScrollPos.y;
    g_QuadVertices[2].textureUV.y = g_QuadVertices[3].textureUV.y =
        vm->sprite->uvEnd.y + vm->uvScrollPos.y;

    triangleX1 = std::max(g_QuadVertices[0].pos.x, g_QuadVertices[1].pos.x);
    triangleX1 = std::max(g_QuadVertices[2].pos.x, triangleX1);
    triangleX1 = std::max(g_QuadVertices[3].pos.x, triangleX1);

    triangleY1 = std::max(g_QuadVertices[0].pos.y, g_QuadVertices[1].pos.y);
    triangleY1 = std::max(g_QuadVertices[2].pos.y, triangleY1);
    triangleY1 = std::max(g_QuadVertices[3].pos.y, triangleY1);

    triangleX2 = std::min(g_QuadVertices[0].pos.x, g_QuadVertices[1].pos.x);
    triangleX2 = std::min(g_QuadVertices[2].pos.x, triangleX2);
    triangleX2 = std::min(g_QuadVertices[3].pos.x, triangleX2);

    triangleY2 = std::min(g_QuadVertices[0].pos.y, g_QuadVertices[1].pos.y);
    triangleY2 = std::min(g_QuadVertices[2].pos.y, triangleY2);
    triangleY2 = std::min(g_QuadVertices[3].pos.y, triangleY2);

    if (triangleX1 < g_Supervisor.viewport.x || triangleY1 < g_Supervisor.viewport.y ||
        triangleX2 > g_Supervisor.viewport.x + g_Supervisor.viewport.width ||
        triangleY2 > g_Supervisor.viewport.y + g_Supervisor.viewport.height)
    {
        return ZUN_SUCCESS;
    }

    if (this->currentTexture != this->textures[vm->sprite->sourceFileIndex])
    {
        this->currentTexture = this->textures[vm->sprite->sourceFileIndex];
        this->Flush();
        g_Supervisor.gfxDevice->BindTexture(this->currentTexture);
    }
    if (this->currentVertexShader != 1)
    {
        this->Flush();
        this->currentVertexShader = 1;
    }
    if ((drawFlags & 2) == 0)
    {
        color.color = vm->useColor2 ? vm->color2.color : vm->color.color;
        if (this->colorMulEnabled)
        {
            color.bytes.r = ZunColor::Multiply(color.bytes.r, this->color.bytes.r);
            color.bytes.g = ZunColor::Multiply(color.bytes.g, this->color.bytes.g);
            color.bytes.b = ZunColor::Multiply(color.bytes.b, this->color.bytes.b);
            color.bytes.a = ZunColor::Multiply(color.bytes.a, this->color.bytes.a);
        }
        g_QuadVertices[0].diffuse = color;
        g_QuadVertices[1].diffuse = color;
        g_QuadVertices[2].diffuse = color;
        g_QuadVertices[3].diffuse = color;
    }
    SyncRenderState(vm);
    PushSprite(g_QuadVertices);
    return ZUN_SUCCESS;
}

void AnmManager::ResetVertexBuffer()
{
    this->spritesToDraw = 0;
    this->vertexBufferCurPtr = this->spriteVertexBuffer;
    this->vertexBufferStartPtr = this->vertexBufferCurPtr;
}

void AnmManager::Flush()
{
    if (!this->spritesToDraw)
    {
        return;
    }

    g_Supervisor.gfxDevice->SetTextureArg(TEX_ARG_DIFFUSE);
    g_Supervisor.gfxDevice->SetColorOp(COMPONENT_ALPHA, COLOR_OP_MODULATE);
    g_Supervisor.gfxDevice->SetColorOp(COMPONENT_RGB, COLOR_OP_MODULATE);

    g_Supervisor.gfxDevice->DrawPrimitiveUP(PRIM_TRIANGLES, this->spritesToDraw << 1,
                                            this->vertexBufferStartPtr,
                                            sizeof(VertexTex1DiffuseXyzrhw));
    this->vertexBufferStartPtr = this->vertexBufferCurPtr;
    this->spritesToDraw = 0;
    this->flushesThisFrame++;
}

ZunResult AnmManager::PushSprite(VertexTex1DiffuseXyzrhw *spriteVertex)
{
    this->vertexBufferCurPtr[0] = spriteVertex[0];
    this->vertexBufferCurPtr[1] = spriteVertex[1];
    this->vertexBufferCurPtr[2] = spriteVertex[2];
    this->vertexBufferCurPtr[3] = spriteVertex[1];
    this->vertexBufferCurPtr[4] = spriteVertex[2];
    this->vertexBufferCurPtr[5] = spriteVertex[3];

    this->vertexBufferCurPtr = this->vertexBufferCurPtr + 6;
    this->spritesToDraw++;
    return ZUN_SUCCESS;
}

ZunResult AnmManager::DrawNoRotation(AnmVm *vm)
{
    f32 centerY;
    f32 centerX;

    if (!vm->visible)
    {
        return ZUN_ERROR;
    }

    if (!vm->active)
    {
        return ZUN_ERROR;
    }

    if (!vm->color.bytes.a)
    {
        return ZUN_ERROR;
    }

    centerX = vm->sprite->widthPx * vm->scale.x / 2.0f;
    centerY = vm->sprite->heightPx * vm->scale.y / 2.0f;

    if ((vm->anchor & 1) == 0)
    {
        g_QuadVertices[0].pos.x = g_QuadVertices[2].pos.x = vm->pos.x - centerX;
        g_QuadVertices[1].pos.x = g_QuadVertices[3].pos.x = centerX + vm->pos.x;
    }
    else
    {
        g_QuadVertices[0].pos.x = g_QuadVertices[2].pos.x = vm->pos.x;
        g_QuadVertices[1].pos.x = g_QuadVertices[3].pos.x = centerX + vm->pos.x + centerX;
    }

    if ((vm->anchor & 2) == 0)
    {
        g_QuadVertices[0].pos.y = g_QuadVertices[1].pos.y = vm->pos.y - centerY;
        g_QuadVertices[2].pos.y = g_QuadVertices[3].pos.y = centerY + vm->pos.y;
    }
    else
    {
        g_QuadVertices[0].pos.y = g_QuadVertices[1].pos.y = vm->pos.y;
        g_QuadVertices[2].pos.y = g_QuadVertices[3].pos.y = centerY + vm->pos.y + centerY;
    }

    g_QuadVertices[0].pos.z = g_QuadVertices[1].pos.z = g_QuadVertices[2].pos.z =
        g_QuadVertices[3].pos.z = vm->pos.z;

    return DrawInner(vm, 1);
}

void AnmManager::TranslateRotation(VertexTex1DiffuseXyzrhw *vertex, f32 width, f32 height, f32 sine,
                                   f32 cosine, f32 xOffset, f32 yOffset)
{
    vertex->pos.x = width * cosine - height * sine + xOffset;
    vertex->pos.y = width * sine + height * cosine + yOffset;
}

ZunResult AnmManager::Draw(AnmVm *vm)
{
    f32 cosZ;
    f32 sinZ;
    f32 xOffset;
    f32 yOffset;
    f32 z;
    f32 width;
    f32 height;

    if (vm->rotation.z == 0.0f)
    {
        return DrawNoRotation(vm);
    }
    if (!vm->visible)
    {
        return ZUN_ERROR;
    }
    if (!vm->active)
    {
        return ZUN_ERROR;
    }
    if (!vm->color.bytes.a)
    {
        return ZUN_ERROR;
    }

    z = vm->rotation.z;
    sincosf(&sinZ, &cosZ, z);
    xOffset = vm->pos.x;
    yOffset = vm->pos.y;
    width = vm->sprite->widthPx * vm->scale.x / 2.0f;
    height = vm->sprite->heightPx * vm->scale.y / 2.0f;

    TranslateRotation(&g_QuadVertices[0], -width, -height, sinZ, cosZ, xOffset, yOffset);
    TranslateRotation(&g_QuadVertices[1], width, -height, sinZ, cosZ, xOffset, yOffset);
    TranslateRotation(&g_QuadVertices[2], -width, height, sinZ, cosZ, xOffset, yOffset);
    TranslateRotation(&g_QuadVertices[3], width, height, sinZ, cosZ, xOffset, yOffset);

    g_QuadVertices[0].pos.z = g_QuadVertices[1].pos.z = g_QuadVertices[2].pos.z =
        g_QuadVertices[3].pos.z = vm->pos.z;
    if ((vm->anchor & 1) != 0)
    {
        g_QuadVertices[0].pos.x += width;
        g_QuadVertices[1].pos.x += width;
        g_QuadVertices[2].pos.x += width;
        g_QuadVertices[3].pos.x += width;
    }
    if ((vm->anchor & 2) != 0)
    {
        g_QuadVertices[0].pos.y += height;
        g_QuadVertices[1].pos.y += height;
        g_QuadVertices[2].pos.y += height;
        g_QuadVertices[3].pos.y += height;
    }

    return DrawInner(vm, 0);
}

ZunResult AnmManager::DrawFacingCamera(AnmVm *vm)
{
    f32 centerY;
    f32 centerX;

    if (!vm->visible)
    {
        return ZUN_ERROR;
    }
    if (!vm->active)
    {
        return ZUN_ERROR;
    }
    if (!vm->color.bytes.a)
    {
        return ZUN_ERROR;
    }

    centerX = vm->sprite->widthPx * vm->scale.x / 2.0f;
    centerY = vm->sprite->heightPx * vm->scale.y / 2.0f;

    if ((vm->anchor & 1) == 0)
    {
        g_QuadVertices[0].pos.x = g_QuadVertices[2].pos.x = vm->pos.x - centerX;
        g_QuadVertices[1].pos.x = g_QuadVertices[3].pos.x = centerX + vm->pos.x;
    }
    else
    {
        g_QuadVertices[0].pos.x = g_QuadVertices[2].pos.x = vm->pos.x;
        g_QuadVertices[1].pos.x = g_QuadVertices[3].pos.x = centerX + vm->pos.x + centerX;
    }

    if ((vm->anchor & 2) == 0)
    {
        g_QuadVertices[0].pos.y = g_QuadVertices[1].pos.y = vm->pos.y - centerY;
        g_QuadVertices[2].pos.y = g_QuadVertices[3].pos.y = centerY + vm->pos.y;
    }
    else
    {
        g_QuadVertices[0].pos.y = g_QuadVertices[1].pos.y = vm->pos.y;
        g_QuadVertices[2].pos.y = g_QuadVertices[3].pos.y = centerY + vm->pos.y + centerY;
    }

    g_QuadVertices[0].pos.z = g_QuadVertices[1].pos.z = g_QuadVertices[2].pos.z =
        g_QuadVertices[3].pos.z = vm->pos.z;

    return DrawInner(vm, 0);
}

ZunResult AnmManager::CalcBillboardTransform(AnmVm *vm)
{
    f32 halfWidth;
    f32 halfHeight;
    f32 screenCenterY;
    f32 halfLength; // also used as screen center x
    f32 sinZ;
    ZunMatrix matrix;
    f32 z = vm->rotation.z;
    ZunVec3 projectRight;
    ZunVec3 projectCenter;
    ZunVec3 projectRightOffset;
    f32 cosZ;

    sincosf(&sinZ, &cosZ, z);

    ZunVec3 origin(0.0f, 0.0f, 0.0f);

    matrix.Identity();
    matrix.m[3][0] = vm->pos.x;
    matrix.m[3][1] = vm->pos.y;
    matrix.m[3][2] = vm->pos.z;

    projectCenter.Project(&origin, &g_Supervisor.viewport, &g_Supervisor.projectionMatrix,
                          &g_Supervisor.viewMatrix, &matrix);

    if (projectCenter.z < 0.0f || projectCenter.z > 1.0f)
    {
        return ZUN_ERROR;
    }

    projectRight.Project(&g_Stage.cam.right, &g_Supervisor.viewport, &g_Supervisor.projectionMatrix,
                         &g_Supervisor.viewMatrix, &matrix);

    projectRightOffset = projectRight - projectCenter;

    halfLength = projectRightOffset.Length() * 0.5f;
    halfWidth = halfLength * vm->sprite->widthPx * vm->scale.x;
    halfHeight = halfLength * vm->sprite->heightPx * vm->scale.y;

    halfLength = projectCenter.x; // used as screen center x here
    screenCenterY = projectCenter.y;

    TranslateRotation(&g_QuadVertices[0], -halfWidth, -halfHeight, sinZ, cosZ, halfLength,
                      screenCenterY);
    TranslateRotation(&g_QuadVertices[1], halfWidth, -halfHeight, sinZ, cosZ, halfLength,
                      screenCenterY);
    TranslateRotation(&g_QuadVertices[2], -halfWidth, halfHeight, sinZ, cosZ, halfLength,
                      screenCenterY);
    TranslateRotation(&g_QuadVertices[3], halfWidth, halfHeight, sinZ, cosZ, halfLength,
                      screenCenterY);

    g_QuadVertices[0].pos.z = g_QuadVertices[1].pos.z = g_QuadVertices[2].pos.z =
        g_QuadVertices[3].pos.z = projectCenter.z;

    if ((vm->anchor & 1) != 0)
    {
        g_QuadVertices[0].pos.x += halfWidth;
        g_QuadVertices[1].pos.x += halfWidth;
        g_QuadVertices[2].pos.x += halfWidth;
        g_QuadVertices[3].pos.x += halfWidth;
    }
    if ((vm->anchor & 2) != 0)
    {
        g_QuadVertices[0].pos.y += halfHeight;
        g_QuadVertices[1].pos.y += halfHeight;
        g_QuadVertices[2].pos.y += halfHeight;
        g_QuadVertices[3].pos.y += halfHeight;
    }
    return ZUN_SUCCESS;
}

ZunResult AnmManager::DrawBillboard(AnmVm *vm)
{
    if (!vm->visible)
    {
        return ZUN_ERROR;
    }

    if (!vm->active)
    {
        return ZUN_ERROR;
    }

    if (!vm->color.bytes.a)
    {
        return ZUN_ERROR;
    }

    if (CalcBillboardTransform(vm) != ZUN_SUCCESS)
    {
        return ZUN_ERROR;
    }

    return DrawInner(vm, 0);
}

void AnmManager::CalcProjectedTransform(AnmVm *vm)
{
    ZunMatrix world;
    ZunMatrix rot;

    if (vm->skipTransform == 0 && (vm->updateScale || vm->updateRotation))
    {
        vm->worldTransformMatrix = vm->matrix;
        vm->worldTransformMatrix.m[0][0] *= vm->scale.x;
        vm->worldTransformMatrix.m[1][1] *= vm->scale.y;
        vm->updateScale = 0;
        if (vm->rotation.x != 0.0)
        {
            rot.RotateX(vm->rotation.x);
            vm->worldTransformMatrix *= rot;
        }
        if (vm->rotation.y != 0.0)
        {
            rot.RotateY(vm->rotation.y);
            vm->worldTransformMatrix *= rot;
        }
        if (vm->rotation.z != 0.0)
        {
            rot.RotateZ(vm->rotation.z);
            vm->worldTransformMatrix *= rot;
        }
        vm->updateRotation = 0;
    }

    world = vm->worldTransformMatrix;
    if ((vm->anchor & 1) == 0)
    {
        world.m[3][0] = vm->pos.x;
    }
    else
    {
        world.m[3][0] = fabsf(vm->sprite->widthPx * vm->scale.x / 2.0f) + vm->pos.x;
    }

    if ((vm->anchor & 2) == 0)
    {
        world.m[3][1] = vm->pos.y;
    }
    else
    {
        world.m[3][1] = fabsf(vm->sprite->heightPx * vm->scale.y / 2.0f) + vm->pos.y;
    }
    world.m[3][2] = vm->pos.z;

    g_QuadVertices[0].pos.Project(&this->vertexBufferContents[0].pos, &g_Supervisor.viewport,
                                  &g_Supervisor.projectionMatrix, &g_Supervisor.viewMatrix, &world);
    g_QuadVertices[1].pos.Project(&this->vertexBufferContents[1].pos, &g_Supervisor.viewport,
                                  &g_Supervisor.projectionMatrix, &g_Supervisor.viewMatrix, &world);
    g_QuadVertices[2].pos.Project(&this->vertexBufferContents[2].pos, &g_Supervisor.viewport,
                                  &g_Supervisor.projectionMatrix, &g_Supervisor.viewMatrix, &world);
    g_QuadVertices[3].pos.Project(&this->vertexBufferContents[3].pos, &g_Supervisor.viewport,
                                  &g_Supervisor.projectionMatrix, &g_Supervisor.viewMatrix, &world);

    this->matrix = world;
}

ZunResult AnmManager::DrawProjected(AnmVm *vm)
{
    if (!vm->visible)
    {
        return ZUN_ERROR;
    }

    if (!vm->active)
    {
        return ZUN_ERROR;
    }

    if (!vm->color.bytes.a)
    {
        return ZUN_ERROR;
    }

    CalcProjectedTransform(vm);
    return DrawInner(vm, 0);
}

ZunResult AnmManager::Draw3(AnmVm *vm)
{
    ZunMatrix world;
    ZunMatrix rot;
    ZunMatrix uv;

    if (!vm->visible)
    {
        return ZUN_ERROR;
    }

    if (!vm->active)
    {
        return ZUN_ERROR;
    }

    if (!vm->color.bytes.a)
    {
        return ZUN_ERROR;
    }

    if (this->spritesToDraw != 0)
    {
        this->Flush();
    }

    if (vm->skipTransform == 0 && (vm->updateScale || vm->updateRotation))
    {
        vm->worldTransformMatrix = vm->matrix;
        vm->worldTransformMatrix.m[0][0] *= vm->scale.x;
        vm->worldTransformMatrix.m[1][1] *= vm->scale.y;
        vm->updateScale = 0;

        // double intentionally used here
        if (vm->rotation.x != 0.0)
        {
            rot.RotateX(vm->rotation.x);
            vm->worldTransformMatrix *= rot;
        }
        if (vm->rotation.y != 0.0)
        {
            rot.RotateY(vm->rotation.y);
            vm->worldTransformMatrix *= rot;
        }
        if (vm->rotation.z != 0.0)
        {
            rot.RotateZ(vm->rotation.z);
            vm->worldTransformMatrix *= rot;
        }
        vm->updateRotation = 0;
    }

    world = vm->worldTransformMatrix;
    if ((vm->anchor & 1) == 0)
    {
        world.m[3][0] = vm->pos.x;
    }
    else
    {
        world.m[3][0] = fabsf(vm->sprite->widthPx * vm->scale.x / 2.0f) + vm->pos.x;
    }

    if ((vm->anchor & 2) == 0)
    {
        world.m[3][1] = vm->pos.y;
    }
    else
    {
        world.m[3][1] = fabsf(vm->sprite->heightPx * vm->scale.y / 2.0f) + vm->pos.y;
    }

    world.m[3][0] += this->offset.x;
    world.m[3][1] += this->offset.y;

    SetRenderStateForVm(vm);
    world.m[3][2] = vm->pos.z;

    g_Supervisor.gfxDevice->SetTransformMatrix(MATRIX_MODEL, world);

    if (this->currentSprite != vm->sprite)
    {
        this->currentSprite = vm->sprite;
        uv = vm->uvMatrix;
        uv.m[2][0] = vm->sprite->uvStart.x + vm->uvScrollPos.x;
        uv.m[2][1] = vm->sprite->uvStart.y + vm->uvScrollPos.y;
        g_Supervisor.gfxDevice->SetTransformMatrix(MATRIX_TEXTURE, uv);

        if (this->currentTexture != this->textures[vm->sprite->sourceFileIndex])
        {
            this->currentTexture = this->textures[vm->sprite->sourceFileIndex];
            g_Supervisor.gfxDevice->BindTexture(this->currentTexture);
        }
    }

    if (this->currentVertexShader != 2)
    {
        g_Supervisor.gfxDevice->SetColorOp(COMPONENT_ALPHA, COLOR_OP_MODULATE);
        g_Supervisor.gfxDevice->SetColorOp(COMPONENT_RGB, COLOR_OP_MODULATE);
        g_Supervisor.gfxDevice->SetTextureArg(TEX_ARG_TFACTOR);
        this->currentVertexShader = 2;
    }

    if (!g_Supervisor.cfg.noVertexBuffers)
    {
        g_Supervisor.gfxDevice->DrawPrimitive(PRIM_TRIANGLE_STRIP, 0, 2);
    }
    else
    {
        g_Supervisor.gfxDevice->DrawPrimitiveUP(PRIM_TRIANGLE_STRIP, 2, g_Quad3DFallback,
                                                sizeof(VertexTex1DiffuseXyz));
    }
    return ZUN_SUCCESS;
}

f32 AnmVm::GetFloatVarValue(f32 arg)
{
    switch ((i32)arg)
    {
    case ANM_VAR_INT1_1:
        return (f32)this->intVars1[0];
    case ANM_VAR_INT1_2:
        return (f32)this->intVars1[1];
    case ANM_VAR_INT1_3:
        return (f32)this->intVars1[2];
    case ANM_VAR_INT1_4:
        return (f32)this->intVars1[3];
    case ANM_VAR_FLOAT_1:
        return this->floatVars[0];
    case ANM_VAR_FLOAT_2:
        return this->floatVars[1];
    case ANM_VAR_FLOAT_3:
        return this->floatVars[2];
    case ANM_VAR_FLOAT_4:
        return this->floatVars[3];
    case ANM_VAR_INT2_1:
        return (f32)this->intVars2[0];
    case ANM_VAR_INT2_2:
        return (f32)this->intVars2[1];
    default:
        return arg;
    }
}

i32 AnmVm::GetVarValue(i32 arg)
{
    switch (arg)
    {
    case ANM_VAR_INT1_1:
        return this->intVars1[0];
    case ANM_VAR_INT1_2:
        return this->intVars1[1];
    case ANM_VAR_INT1_3:
        return this->intVars1[2];
    case ANM_VAR_INT1_4:
        return this->intVars1[3];
    case ANM_VAR_FLOAT_1:
        return this->floatVars[0];
    case ANM_VAR_FLOAT_2:
        return this->floatVars[1];
    case ANM_VAR_FLOAT_3:
        return this->floatVars[2];
    case ANM_VAR_FLOAT_4:
        return this->floatVars[3];
    case ANM_VAR_INT2_1:
        return this->intVars2[0];
    case ANM_VAR_INT2_2:
        return this->intVars2[1];
    default:
        return arg;
    }
}

f32 *AnmVm::GetFloatVar(f32 *paramId, u16 mask, u32 idx)
{
    if (((u32)mask & 1 << idx) == 0)
    {
        return paramId;
    }

    switch ((u32)*paramId)
    {
    case ANM_VAR_FLOAT_1:
        return &this->floatVars[0];
    case ANM_VAR_FLOAT_2:
        return &this->floatVars[1];
    case ANM_VAR_FLOAT_3:
        return &this->floatVars[2];
    case ANM_VAR_FLOAT_4:
        return &this->floatVars[3];
    default:
        return paramId;
    }
}

i32 *AnmVm::GetVar(i32 *paramId, u16 mask, u32 idx)
{
    if (((u32)mask & 1 << idx) == 0)
    {
        return paramId;
    }

    switch (*paramId)
    {
    case ANM_VAR_INT1_1:
        return &this->intVars1[0];
    case ANM_VAR_INT1_2:
        return &this->intVars1[1];
    case ANM_VAR_INT1_3:
        return &this->intVars1[2];
    case ANM_VAR_INT1_4:
        return &this->intVars1[3];
    case ANM_VAR_INT2_1:
        return &this->intVars2[0];
    case ANM_VAR_INT2_2:
        return &this->intVars2[1];
    default:
        return paramId;
    }
}

i32 AnmManager::ExecuteScript(AnmVm *vm)
{
    AnmRawInstr *instr;
    AnmRawInstr *nextInstr;
    i32 i;
    f32 t;

#define GET_INT_PTR(argIdx) vm->GetVar(&instr->args[argIdx].i, instr->flags, argIdx)

#define GET_FLOAT_PTR(argIdx) vm->GetFloatVar(&instr->args[argIdx].f, instr->flags, argIdx)

#define GET_INT_VALUE(argIdx)                                                                      \
    (((instr->flags & (1 << argIdx)) != 0) ? vm->GetVarValue(instr->args[argIdx].i)                \
                                           : instr->args[argIdx].i)

#define GET_FLOAT_VALUE(argIdx)                                                                    \
    (((instr->flags & (1 << argIdx)) != 0) ? vm->GetFloatVarValue(instr->args[argIdx].f)           \
                                           : instr->args[argIdx].f)

    if (!vm->currentInstruction)
    {
        return 1;
    }

    if (vm->pendingInterrupt != 0)
    {
        goto handle_interrupt;
    }

WHY_NOT_JUST_CONTINUE:
    instr = vm->currentInstruction;
    while (instr->time <= vm->currentTimeInScript.GetCurrent())
    {
        switch (instr->opcode)
        {
        case ANM_EXIT_HIDE:
        case ANM_EXIT_HIDE2:
            vm->visible = 0;
        case ANM_EXIT:
            vm->currentInstruction = NULL;
            return 1;
        case ANM_SET_ACTIVE_SPRITE:
            vm->visible = 1;
            SetActiveSprite(vm, GET_INT_VALUE(0) + this->spriteIndices[vm->anmFileIdx]);
            vm->timeOfLastSpriteSet = vm->currentTimeInScript.GetCurrent();
            break;
        case ANM_SET_SCALE:
            vm->scale.x = GET_FLOAT_VALUE(0);
            vm->scale.y = GET_FLOAT_VALUE(1);
            vm->updateScale = 1;
            break;
        case ANM_SET_ALPHA:
            vm->color.bytes.a = instr->args[0].i & 255;
            break;
        case ANM_SET_COLOR:
            vm->color.color = (vm->color.color & 0xff000000) | (instr->args[0].i & 0xffffff);
            break;
        case ANM_JUMP:
            vm->currentTimeInScript = instr->args[1].i;
            vm->currentInstruction =
                (AnmRawInstr *)((u8 *)vm->beginningOfScript + instr->args[0].i);
            goto WHY_NOT_JUST_CONTINUE;
        case ANM_DEC_JUMP:
            (*GET_INT_PTR(0))--;
            if (GET_INT_VALUE(0) > 0)
            {
                vm->currentTimeInScript = instr->args[2].i;
                vm->currentInstruction =
                    (AnmRawInstr *)((u8 *)vm->beginningOfScript + instr->args[1].i);
                goto WHY_NOT_JUST_CONTINUE;
            }
            break;
        case ANM_FLIP_X:
            vm->flip ^= 1;
            vm->scale.x *= -1.0f;
            vm->updateScale = 1;
            break;
        case ANM_SET_USE_OFFSET:
            vm->useOffset = instr->args[0].i;
            break;
        case ANM_FLIP_Y:
            vm->flip ^= 2;
            vm->scale.y *= -1.0f;
            vm->updateScale = 1;
            break;
        case ANM_SET_ROTATION:
            vm->rotation.x = GET_FLOAT_VALUE(0);
            vm->rotation.y = GET_FLOAT_VALUE(1);
            vm->rotation.z = GET_FLOAT_VALUE(2);
            vm->updateRotation = 1;
            break;
        case ANM_SET_ANGLE_VEL:
            vm->angleVel.x = GET_FLOAT_VALUE(0);
            vm->angleVel.y = GET_FLOAT_VALUE(1);
            vm->angleVel.z = GET_FLOAT_VALUE(2);
            vm->updateRotation = 1;
            break;
        case ANM_SET_SCALE_SPEED:
            vm->scaleGrowth.x = GET_FLOAT_VALUE(0);
            vm->scaleGrowth.y = GET_FLOAT_VALUE(1);
            break;
        case ANM_INTERP_SCALE:
            vm->interpStartTimes[4] = 0;
            vm->interpEndTimes[4] = GET_INT_VALUE(2);
            vm->easeModes[4] = 0;
            vm->scaleInterpInitial = vm->scale;
            vm->scaleInterpFinal.x = GET_FLOAT_VALUE(0);
            vm->scaleInterpFinal.y = GET_FLOAT_VALUE(1);
            break;
        case ANM_FADE:
            vm->colorInterpInitialColor.bytes.a = vm->color.bytes.a;
            vm->colorInterpFinalColor.bytes.a = instr->args[0].b[0];
            vm->interpStartTimes[2] = 0;
            vm->interpEndTimes[2] = GET_INT_VALUE(1);
            vm->easeModes[2] = 0;
            break;
        case ANM_SET_BLEND:
            vm->blendMode = instr->args[0].i;
            break;
        case ANM_SET_TRANSLATION:
            if (!vm->useOffset)
            {
                vm->pos = ZunVec3(GET_FLOAT_VALUE(0), GET_FLOAT_VALUE(1), GET_FLOAT_VALUE(2));
            }
            else
            {
                vm->offset = ZunVec3(GET_FLOAT_VALUE(0), GET_FLOAT_VALUE(1), GET_FLOAT_VALUE(2));
            }
            break;
        case ANM_POS_TIME_ACCEL:
            vm->easeModes[0] = 6;
            goto interp_pos;
        case ANM_POS_TIME_DECEL:
            vm->easeModes[0] = 4;
            goto interp_pos;
        case ANM_POS_TIME_LINEAR:
            vm->easeModes[0] = 0;
        interp_pos:
            if (!vm->useOffset)
            {
                vm->posInterpInitial = vm->pos;
            }
            else
            {
                vm->posInterpInitial = vm->offset;
            }
            vm->posInterpFinal =
                ZunVec3(GET_FLOAT_VALUE(0), GET_FLOAT_VALUE(1), GET_FLOAT_VALUE(2));
            vm->interpEndTimes[0] = GET_INT_VALUE(3);
            vm->interpStartTimes[0] = 0;
            break;
        case ANM_WAIT:
            if (vm->waitTimer == 0)
            {
                vm->waitTimer = GET_INT_VALUE(0);
            }
            else
            {
                vm->waitTimer--;
            }
            if (vm->waitTimer <= 0)
            {
                vm->waitTimer = 0;
                break;
            }
            vm->currentTimeInScript--;
            goto stop;
        case ANM_STOP_HIDE:
            vm->visible = 0;
        case ANM_STOP:
            if (!vm->pendingInterrupt)
            {
                vm->isStopped = 1;
                vm->currentTimeInScript--;
                goto stop;
            }
        handle_interrupt:
            nextInstr = NULL;
            instr = vm->beginningOfScript;
            while ((instr->opcode != ANM_INTERRUPT_LABEL ||
                    (i32)vm->pendingInterrupt != instr->args[0].i) &&
                   instr->opcode != ANM_EXIT_HIDE)
            {
                if (instr->opcode == ANM_INTERRUPT_LABEL && instr->args[0].i == -1)
                {
                    nextInstr = instr;
                }
                instr = (AnmRawInstr *)((u8 *)instr + instr->size);
            }
            vm->pendingInterrupt = 0;
            vm->isStopped = 0;
            if (instr->opcode != ANM_INTERRUPT_LABEL)
            {
                if (!nextInstr)
                {
                    vm->currentTimeInScript--;
                    goto stop;
                }
                instr = nextInstr;
            }

            instr = (AnmRawInstr *)((u8 *)instr + instr->size);
            vm->currentInstruction = instr;
            vm->currentTimeInScript = vm->currentInstruction->time;
            vm->visible = 1;
            goto WHY_NOT_JUST_CONTINUE;
        case ANM_SET_VISIBILITY:
            vm->visible = instr->args[0].i;
            break;
        case ANM_22:
            vm->anchor = 3;
            break;
        case ANM_SET_AUTO_ROTATE:
            vm->autoRotate = instr->args[0].us[0];
            break;
        case ANM_SET_SCROLL_POS_X:
            vm->uvScrollPos.x += GET_FLOAT_VALUE(0);
            if (vm->uvScrollPos.x >= 1.0f)
            {
                vm->uvScrollPos.x -= 1.0f;
            }
            else
            {
                if (vm->uvScrollPos.x < 0.0f)
                {
                    vm->uvScrollPos.x += 1.0f;
                }
            }
            break;
        case ANM_SET_SCROLL_POS_Y:
            vm->uvScrollPos.y += GET_FLOAT_VALUE(0);
            if (vm->uvScrollPos.y >= 1.0f)
            {
                vm->uvScrollPos.y -= 1.0f;
            }
            else
            {
                if (vm->uvScrollPos.y < 0.0f)
                {
                    vm->uvScrollPos.y += 1.0f;
                }
            }
            break;
        case ANM_SET_SCROLLVEL_X:
            vm->uvScrollVel.x = GET_FLOAT_VALUE(0);
            break;
        case ANM_SET_SCROLLVEL_Y:
            vm->uvScrollVel.y = GET_FLOAT_VALUE(0);
            break;
        case ANM_SET_ZWRITE_DISABLE:
            vm->zWriteDisable = instr->args[0].i;
            break;
        case ANM_SET_CAMERA_MODE:
            vm->cameraMode = instr->args[0].i;
            break;
        case ANM_INTERP_POS:
            vm->interpStartTimes[0] = 0;
            vm->interpEndTimes[0] = GET_INT_VALUE(0);
            vm->easeModes[0] = instr->args[1].b[0];
            if (!vm->useOffset)
            {
                vm->posInterpInitial = vm->pos;
            }
            else
            {
                vm->posInterpInitial = vm->offset;
            }
            vm->posInterpFinal.x = GET_FLOAT_VALUE(2);
            vm->posInterpFinal.y = GET_FLOAT_VALUE(3);
            vm->posInterpFinal.z = GET_FLOAT_VALUE(4);
            break;
        case ANM_INTERP_COLOR:
            vm->interpStartTimes[1] = 0;
            vm->interpEndTimes[1] = GET_INT_VALUE(0);
            vm->easeModes[1] = instr->args[1].b[0];
            vm->colorInterpInitialColor.bytes.r = vm->color.bytes.r;
            vm->colorInterpInitialColor.bytes.g = vm->color.bytes.g;
            vm->colorInterpInitialColor.bytes.b = vm->color.bytes.b;
            vm->colorInterpFinalColor.bytes.r = instr->args[2].b[0];
            vm->colorInterpFinalColor.bytes.g = instr->args[2].b[1];
            vm->colorInterpFinalColor.bytes.b = instr->args[2].b[2];
            break;
        case ANM_INTERP_ALPHA:
            vm->interpStartTimes[2] = 0;
            vm->interpEndTimes[2] = GET_INT_VALUE(0);
            vm->easeModes[2] = instr->args[1].b[0];
            vm->colorInterpInitialColor.bytes.a = vm->color.bytes.a;
            vm->colorInterpFinalColor.bytes.a = instr->args[2].b[0];
            break;
        case ANM_INTERP_ROTATE:
            vm->interpStartTimes[3] = 0;
            vm->interpEndTimes[3] = GET_INT_VALUE(0);
            vm->easeModes[3] = instr->args[1].b[0];
            vm->rotateInterpInitial = vm->rotation;
            vm->rotateInterpFinal.x = GET_FLOAT_VALUE(2);
            vm->rotateInterpFinal.y = GET_FLOAT_VALUE(3);
            vm->rotateInterpFinal.z = GET_FLOAT_VALUE(4);
            vm->updateRotation = 1;
            break;
        case ANM_INTERP_SCALE_2:
            vm->interpStartTimes[4] = 0;
            vm->interpEndTimes[4] = GET_INT_VALUE(0);
            vm->easeModes[4] = instr->args[1].b[0];
            vm->scaleInterpInitial = vm->scale;
            vm->scaleInterpFinal.x = GET_FLOAT_VALUE(2);
            vm->scaleInterpFinal.y = GET_FLOAT_VALUE(3);
            vm->updateScale = 1;
            break;
        case ANM_MOV:
            *GET_INT_PTR(0) = GET_INT_VALUE(1);
            break;
        case ANM_MOV_FLOAT:
            *GET_FLOAT_PTR(0) = GET_FLOAT_VALUE(1);
            break;
        case ANM_ADD_2:
            *GET_INT_PTR(0) = GET_INT_VALUE(1) + GET_INT_VALUE(2);
            break;
        case ANM_ADD_FLOAT_2:
            *GET_FLOAT_PTR(0) = GET_FLOAT_VALUE(1) + GET_FLOAT_VALUE(2);
            break;
        case ANM_SUB_2:
            *GET_INT_PTR(0) = GET_INT_VALUE(1) - GET_INT_VALUE(2);
            break;
        case ANM_SUB_FLOAT_2:
            *GET_FLOAT_PTR(0) = GET_FLOAT_VALUE(1) - GET_FLOAT_VALUE(2);
            break;
        case ANM_MUL_2:
            *GET_INT_PTR(0) = GET_INT_VALUE(1) * GET_INT_VALUE(2);
            break;
        case ANM_MUL_FLOAT_2:
            *GET_FLOAT_PTR(0) = GET_FLOAT_VALUE(1) * GET_FLOAT_VALUE(2);
            break;
        case ANM_DIV_2:
            *GET_INT_PTR(0) = GET_INT_VALUE(1) / GET_INT_VALUE(2);
            break;
        case ANM_DIV_FLOAT_2:
            *GET_FLOAT_PTR(0) = GET_FLOAT_VALUE(1) / GET_FLOAT_VALUE(2);
            break;
        case ANM_MOD_2:
            *GET_INT_PTR(0) = GET_INT_VALUE(1) % GET_INT_VALUE(2);
            break;
        case ANM_MOD_FLOAT_2:
            *GET_FLOAT_PTR(0) = fmodf(GET_FLOAT_VALUE(1), GET_FLOAT_VALUE(2));
            break;
        case ANM_ADD:
            *GET_INT_PTR(0) += GET_INT_VALUE(1);
            break;
        case ANM_ADD_FLOAT:
            *GET_FLOAT_PTR(0) += GET_FLOAT_VALUE(1);
            break;
        case ANM_SUB:
            *GET_INT_PTR(0) -= GET_INT_VALUE(1);
            break;
        case ANM_SUB_FLOAT:
            *GET_FLOAT_PTR(0) -= GET_FLOAT_VALUE(1);
            break;
        case ANM_MUL:
            *GET_INT_PTR(0) *= GET_INT_VALUE(1);
            break;
        case ANM_MUL_FLOAT:
            *GET_FLOAT_PTR(0) *= GET_FLOAT_VALUE(1);
            break;
        case ANM_DIV:
            *GET_INT_PTR(0) /= GET_INT_VALUE(1);
            break;
        case ANM_DIV_FLOAT:
            *GET_FLOAT_PTR(0) /= GET_FLOAT_VALUE(1);
            break;
        case ANM_MOD:
            *GET_INT_PTR(0) %= GET_INT_VALUE(1);
            break;
        case ANM_MOD_FLOAT:
            *GET_FLOAT_PTR(0) = fmodf(GET_FLOAT_VALUE(0), GET_FLOAT_VALUE(1));
            break;
        case ANM_RAND:
            *GET_INT_PTR(0) = g_Rng.GetRandomU32InRange(GET_INT_VALUE(1));
            break;
        case ANM_RAND_FLOAT:
            *GET_FLOAT_PTR(0) = g_Rng.GetRandomFloatInRange(GET_FLOAT_VALUE(1));
            break;
        case ANM_SIN:
            *GET_FLOAT_PTR(0) = sinf(GET_FLOAT_VALUE(1));
            break;
        case ANM_COS:
            *GET_FLOAT_PTR(0) = cosf(GET_FLOAT_VALUE(1));
            break;
        case ANM_TAN:
            *GET_FLOAT_PTR(0) = tanf(GET_FLOAT_VALUE(1));
            break;
        case ANM_ACOS:
            *GET_FLOAT_PTR(0) = acosf(GET_FLOAT_VALUE(1));
            break;
        case ANM_ATAN:
            *GET_FLOAT_PTR(0) = atanf(GET_FLOAT_VALUE(1));
            break;
        case ANM_NORMALIZE_ANGLE:
            *GET_FLOAT_PTR(0) = utils::AddNormalizeAngle(GET_FLOAT_VALUE(0), 0.0f);
            break;
        case ANM_JUMP_IF_EQ:
            if (GET_INT_VALUE(0) == GET_INT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_EQ_FLOAT:
            if (GET_FLOAT_VALUE(0) == GET_FLOAT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_NEQ:
            if (GET_INT_VALUE(0) != GET_INT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_NEQ_FLOAT:
            if (GET_FLOAT_VALUE(0) != GET_FLOAT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_LT:
            if (GET_INT_VALUE(0) < GET_INT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_LT_FLOAT:
            if (GET_FLOAT_VALUE(0) < GET_FLOAT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_LEQ:
            if (GET_INT_VALUE(0) <= GET_INT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_LEQ_FLOAT:
            if (GET_FLOAT_VALUE(0) <= GET_FLOAT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_GT:
            if (GET_INT_VALUE(0) > GET_INT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_GT_FLOAT:
            if (GET_FLOAT_VALUE(0) > GET_FLOAT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_GEQ:
            if (GET_INT_VALUE(0) >= GET_INT_VALUE(1))
            {
                goto jump;
            }
            break;
        case ANM_JUMP_IF_GEQ_FLOAT:
            if (GET_FLOAT_VALUE(0) >= GET_FLOAT_VALUE(1))
            {
                goto jump;
            }
            break;
        jump:
            vm->currentTimeInScript = instr->args[3].i;
            vm->currentInstruction =
                (AnmRawInstr *)((u8 *)vm->beginningOfScript + instr->args[2].i);
            goto WHY_NOT_JUST_CONTINUE;
        default:
            break;
        }
        vm->currentInstruction = (AnmRawInstr *)((u8 *)instr + instr->size);
        goto WHY_NOT_JUST_CONTINUE;
    }

stop:
    if (vm->angleVel.x != 0.0f)
    {
        vm->rotation.x = utils::AddNormalizeAngle(
            vm->rotation.x, g_Supervisor.effectiveFramerateMultiplier * vm->angleVel.x);
        vm->updateRotation = 1;
    }
    if (vm->angleVel.y != 0.0f)
    {
        vm->rotation.y = utils::AddNormalizeAngle(
            vm->rotation.y, g_Supervisor.effectiveFramerateMultiplier * vm->angleVel.y);
        vm->updateRotation = 1;
    }
    if (vm->angleVel.z != 0.0f)
    {
        vm->rotation.z = utils::AddNormalizeAngle(
            vm->rotation.z, g_Supervisor.effectiveFramerateMultiplier * vm->angleVel.z);
        vm->updateRotation = 1;
    }
    for (i = 0; i < ARRAY_SIZE_SIGNED(vm->interpStartTimes); i++)
    {
        if (vm->interpEndTimes[i] > 0)
        {
            vm->interpStartTimes[i]++;
            if (vm->interpStartTimes[i] >= vm->interpEndTimes[i].GetCurrent())
            {
                t = 1.0f;
                vm->interpEndTimes[i] = 0;
            }
            else
            {
                t = vm->interpStartTimes[i].AsFloat() / vm->interpEndTimes[i].AsFloat();
            }
            switch (vm->easeModes[i])
            {
            case ANM_EASE_IN_QUAD:
                t = t * t;
                break;
            case ANM_EASE_IN_CUBIC:
                t = t * t * t;
                break;
            case ANM_EASE_IN_QUART:
                t = t * t;
                t = t * t;
                break;
            case ANM_EASE_OUT_QUAD:
                t = 1.0f - t;
                t = t * t;
                t = 1.0f - t;
                break;
            case ANM_EASE_OUT_CUBIC:
                t = 1.0f - t;
                t = t * t * t;
                t = 1.0f - t;
                break;
            case ANM_EASE_OUT_QUART:
                t = 1.0f - t;
                t = t * t;
                t = t * t;
                t = 1.0f - t;
                break;
            }
            switch (i)
            {
            case 0:
                if (!vm->useOffset)
                {
                    vm->pos.x = (vm->posInterpFinal.x - vm->posInterpInitial.x) * t +
                                vm->posInterpInitial.x;
                    vm->pos.y = (vm->posInterpFinal.y - vm->posInterpInitial.y) * t +
                                vm->posInterpInitial.y;
                    vm->pos.z = (vm->posInterpFinal.z - vm->posInterpInitial.z) * t +
                                vm->posInterpInitial.z;
                }
                else
                {
                    vm->offset.x = (vm->posInterpFinal.x - vm->posInterpInitial.x) * t +
                                   vm->posInterpInitial.x;
                    vm->offset.y = (vm->posInterpFinal.y - vm->posInterpInitial.y) * t +
                                   vm->posInterpInitial.y;
                    vm->offset.z = (vm->posInterpFinal.z - vm->posInterpInitial.z) * t +
                                   vm->posInterpInitial.z;
                }
                break;
            case 1:
                vm->color.bytes.r = (u8)((f32)((i32)vm->colorInterpFinalColor.bytes.r -
                                               (i32)vm->colorInterpInitialColor.bytes.r) *
                                             t +
                                         (f32)vm->colorInterpInitialColor.bytes.r);
                vm->color.bytes.g = (u8)((f32)((i32)vm->colorInterpFinalColor.bytes.g -
                                               (i32)vm->colorInterpInitialColor.bytes.g) *
                                             t +
                                         (f32)vm->colorInterpInitialColor.bytes.g);
                vm->color.bytes.b = (u8)((f32)((i32)vm->colorInterpFinalColor.bytes.b -
                                               (i32)vm->colorInterpInitialColor.bytes.b) *
                                             t +
                                         (f32)vm->colorInterpInitialColor.bytes.b);
                break;
            case 2:
                vm->color.bytes.a = (u8)((f32)((i32)vm->colorInterpFinalColor.bytes.a -
                                               (i32)vm->colorInterpInitialColor.bytes.a) *
                                             t +
                                         (f32)vm->colorInterpInitialColor.bytes.a);
                break;
            case 3:
                vm->rotation.x = utils::AddNormalizeAngle(
                    (vm->rotateInterpFinal.x - vm->rotateInterpInitial.x) * t,
                    vm->rotateInterpInitial.x);
                vm->rotation.y = utils::AddNormalizeAngle(
                    (vm->rotateInterpFinal.y - vm->rotateInterpInitial.y) * t,
                    vm->rotateInterpInitial.y);
                vm->rotation.z = utils::AddNormalizeAngle(
                    (vm->rotateInterpFinal.z - vm->rotateInterpInitial.z) * t,
                    vm->rotateInterpInitial.z);
                vm->updateRotation = 1;
                break;
            case 4:
                vm->scale.x = (vm->scaleInterpFinal.x - vm->scaleInterpInitial.x) * t +
                              vm->scaleInterpInitial.x;
                vm->scale.y = (vm->scaleInterpFinal.y - vm->scaleInterpInitial.y) * t +
                              vm->scaleInterpInitial.y;
                vm->updateScale = 1;
                break;
            }
        }
    }
    if (vm->scaleGrowth.y != 0.0f)
    {
        vm->scale.y += g_Supervisor.effectiveFramerateMultiplier * vm->scaleGrowth.y;
        vm->updateScale = 1;
    }
    if (vm->scaleGrowth.x != 0.0f)
    {
        vm->scale.x += g_Supervisor.effectiveFramerateMultiplier * vm->scaleGrowth.x;
        vm->updateScale = 1;
        vm->updateRotation = 1;
    }
    vm->uvScrollPos.x += vm->uvScrollVel.x;
    if (vm->uvScrollPos.x >= 1.0f)
    {
        vm->uvScrollPos.x -= 1.0f;
    }
    else if (vm->uvScrollPos.x < 0.0f)
    {
        vm->uvScrollPos.x += 1.0f;
    }
    vm->uvScrollPos.y += vm->uvScrollVel.y;
    if (vm->uvScrollPos.y >= 1.0f)
    {
        vm->uvScrollPos.y -= 1.0f;
    }
    else if (vm->uvScrollPos.y < 0.0f)
    {
        vm->uvScrollPos.y += 1.0f;
    }
    vm->currentTimeInScript++;
    this->scriptTicksThisFrame++;
    return 0;
}

void AnmManager::DrawTextToSprite(u32 spriteDstIdx, i32 x, i32 y, i32 width, i32 height,
                                  i32 fontWidth, i32 fontHeight, u32 textColor, u32 outlineType,
                                  char *strToPrint, f32 scaleY, f32 scaleX)
{
    if (fontWidth <= 0)
    {
        fontWidth = 15;
    }
    if (fontHeight <= 0)
    {
        fontHeight = 15;
    }
    TextHelper::RenderTextToTextureBold(x, y, width, height, (f32)fontWidth * scaleY,
                                        (f32)fontHeight * scaleX, textColor, outlineType,
                                        strToPrint, this->textures[spriteDstIdx]);
}

void AnmManager::DrawVmTextFmt(AnmManager *manager, AnmVm *vm, u32 textColor, u32 outlineType,
                               const char *str, ...)
{
    Lang::RestoreSprite(vm); // mister: a VM that showed a translation gets its own sprite back
    u32 fontWidth;
    char text[256];
    va_list args;

    fontWidth = vm->fontWidth;

    va_start(args, str);
    vsprintf(text, str, args);
    va_end(args);

    manager->DrawTextToSprite(vm->sprite->sourceFileIndex, vm->sprite->startPixelInclusive.x,
                              vm->sprite->startPixelInclusive.y, vm->sprite->textureWidth,
                              vm->sprite->textureHeight, fontWidth, vm->fontHeight, textColor,
                              outlineType, text, vm->sprite->cols, vm->sprite->rows);

    vm->visible = 1;
}

void AnmManager::DrawStringFormat(AnmVm *vm, u32 textColor, u32 outlineType, const char *text, ...)
{
    Lang::RestoreSprite(vm); // mister: a VM that showed a translation gets its own sprite back
    i32 fontWidth;
    char buf[256];
    i32 x;
    va_list args;

    fontWidth = vm->fontWidth <= 0 ? 15 : (u32)vm->fontWidth;
    va_start(args, text);
    vsprintf(buf, text, args);
    va_end(args);

    this->DrawTextToSprite(vm->sprite->sourceFileIndex, vm->sprite->startPixelInclusive.x,
                           vm->sprite->startPixelInclusive.y, vm->sprite->textureWidth,
                           vm->sprite->textureHeight, fontWidth, vm->fontHeight, textColor,
                           outlineType, (char *)" ", vm->sprite->cols, vm->sprite->rows);

    x = vm->sprite->startPixelInclusive.x + vm->sprite->widthPx * vm->sprite->cols -
        (f32)TextHelper::GetLogicalStringWidth(buf) * (f32)fontWidth * vm->sprite->cols / 2.0f;

    this->DrawTextToSprite(vm->sprite->sourceFileIndex, x, vm->sprite->startPixelInclusive.y,
                           vm->sprite->textureWidth, vm->sprite->textureHeight, fontWidth,
                           vm->fontHeight, textColor, outlineType, buf, vm->sprite->cols,
                           vm->sprite->rows);

    vm->visible = 1;
}

void AnmManager::DrawStringFormat2(AnmVm *vm, u32 textColor, u32 outlineType, const char *text, ...)
{
    Lang::RestoreSprite(vm); // mister: a VM that showed a translation gets its own sprite back
    i32 fontWidth;
    char buf[256];
    i32 x;
    va_list args;

    fontWidth = vm->fontWidth <= 0 ? 15 : (i32)vm->fontWidth;
    va_start(args, text);
    vsprintf(buf, text, args);
    va_end(args);

    this->DrawTextToSprite(vm->sprite->sourceFileIndex, vm->sprite->startPixelInclusive.x,
                           vm->sprite->startPixelInclusive.y, vm->sprite->textureWidth,
                           vm->sprite->textureHeight, fontWidth, vm->fontHeight, textColor,
                           outlineType, (char *)" ", vm->sprite->cols, vm->sprite->rows);

    x = (i32)(vm->sprite->startPixelInclusive.x + vm->sprite->widthPx * vm->sprite->cols / 2.0f -
              (f32)TextHelper::GetLogicalStringWidth(buf) * fontWidth * vm->sprite->cols / 4.0f);

    this->DrawTextToSprite(vm->sprite->sourceFileIndex, x, vm->sprite->startPixelInclusive.y,
                           vm->sprite->textureWidth, vm->sprite->textureHeight, fontWidth,
                           vm->fontHeight, textColor, outlineType, buf, vm->sprite->cols,
                           vm->sprite->rows);

    vm->visible = 1;
}

// mister: a picture for LoadSurface decoded ahead on another thread: its file is read here (the archive is not read
//   from two threads), the JPEG decode and LoadSurface's two conversions are made on the thread, and LoadSurface takes
//   the two surfaces when it is asked for the same path (one picture at a time; asked again for the one it has or is
//   making, nothing is done)
static std::string s_SurfaceAheadPath;
static SDL_Surface *s_SurfaceAhead[2];
static std::vector<u8> s_SurfaceAheadStretched; // the second surface's texels stretched to powers of two (below)
static i32 s_SurfaceAheadStretchedW, s_SurfaceAheadStretchedH;
static AheadThread s_SurfaceAheadThread; // after what it fills: destroyed (joined) first

// mister: a surface's texture stretched to powers of two ahead, its surface and its texels: BindSurfaceTexture uploads
//   these in place of the surface's own
static SDL_Surface *s_StretchedSurface;
static std::vector<u8> s_StretchedTexels;
static i32 s_StretchedW, s_StretchedH;

static i32 NextPowerOfTwo(i32 n)
{
    i32 p = 1;
    while (p < n)
    {
        p <<= 1;
    }
    return p;
}

// mister: Pinedra's driver stores a texture of another size than powers of two that repeats (the surfaces' textures,
//   GL_REPEAT) stretched to the next ones, on the game's thread at its first draw: 640 x 480 to 1024 x 512 took ~40 ms
//   of the frame on the MiSTer. This is that stretch, the driver's resample_to_pot (pinedra-driver gl_tex.c, its
//   portable form: bilinear, each weight a multiple of 1 / (2 wp) and 1 / (2 hp), the sum rounded half to even, exact
//   in integers), made ahead on the read-ahead thread; the texture given at that size is stored as it is, so the
//   texels the core samples are the same bytes
static void StretchToPowersOfTwo(const u8 *src, i32 w, i32 h, std::vector<u8> &out, i32 &wpOut, i32 &hpOut)
{
    const i32 wp = NextPowerOfTwo(w);
    const i32 hp = NextPowerOfTwo(h);
    wpOut = wp;
    hpOut = hp;
    out.assign((size_t)wp * hp * 4, 0);
    i32 ld = 1;
    i32 le = 1;
    while ((1 << ld) < 2 * wp)
    {
        ld++;
    }
    while ((1 << le) < 2 * hp)
    {
        le++;
    }
    const u32 D = 1u << ld;
    const u32 E = 1u << le;
    std::vector<i32> xs((size_t)wp * 2);
    std::vector<u16> wx((size_t)wp * 2);
    for (i32 x = 0; x < wp; x++)
    {
        const double fx = (x + 0.5) * w / wp - 0.5;
        i32 x0 = (i32)std::floor(fx);
        x0 = x0 < w - 1 ? x0 : w - 1;
        x0 = x0 > 0 ? x0 : 0;
        const i32 x1 = x0 + 1 < w - 1 ? x0 + 1 : w - 1;
        double tx = fx - x0;
        tx = tx < 1.0 ? tx : 1.0;
        tx = tx > 0.0 ? tx : 0.0;
        xs[2 * x] = x0 * 4;
        xs[2 * x + 1] = x1 * 4;
        wx[2 * x + 1] = (u16)(tx * D);
        wx[2 * x] = (u16)(D - wx[2 * x + 1]);
    }
    std::vector<u32> rows[2] = {std::vector<u32>((size_t)wp * 4), std::vector<u32>((size_t)wp * 4)};
    i32 have[2] = {-1, -1};
    const i32 k = ld + le;
    const u32 half = 1u << (k - 1);
    const u32 mask = (1u << k) - 1;
    for (i32 y = 0; y < hp; y++)
    {
        const double fy = (y + 0.5) * h / hp - 0.5;
        i32 y0 = (i32)std::floor(fy);
        y0 = y0 < h - 1 ? y0 : h - 1;
        y0 = y0 > 0 ? y0 : 0;
        const i32 y1 = y0 + 1 < h - 1 ? y0 + 1 : h - 1;
        double ty = fy - y0;
        ty = ty < 1.0 ? ty : 1.0;
        ty = ty > 0.0 ? ty : 0.0;
        const u32 Y = (u32)(ty * E);
        const u32 *r[2];
        const i32 need[2] = {y0, y1};
        for (i32 i = 0; i < 2; i++)
        {
            i32 slot = have[0] == need[i] ? 0 : have[1] == need[i] ? 1 : -1;
            if (slot < 0)
            {
                slot = i == 0 ? (have[0] == y1 ? 1 : 0) : (r[0] == rows[0].data() ? 1 : 0);
                const u8 *sr = src + (size_t)need[i] * w * 4;
                u32 *d = rows[slot].data();
                for (i32 x = 0; x < wp; x++)
                {
                    const u8 *p0 = sr + xs[2 * x];
                    const u8 *p1 = sr + xs[2 * x + 1];
                    const u32 Xn = wx[2 * x];
                    const u32 X = wx[2 * x + 1];
                    d[4 * x] = p0[0] * Xn + p1[0] * X;
                    d[4 * x + 1] = p0[1] * Xn + p1[1] * X;
                    d[4 * x + 2] = p0[2] * Xn + p1[2] * X;
                    d[4 * x + 3] = p0[3] * Xn + p1[3] * X;
                }
                have[slot] = need[i];
            }
            r[i] = rows[slot].data();
        }
        u8 *o = out.data() + (size_t)y * wp * 4;
        for (i32 i = 0; i < wp * 4; i++)
        {
            const u32 N = r[0][i] * (E - Y) + r[1][i] * Y;
            const u32 v = N >> k;
            const u32 rem = N & mask;
            o[i] = (u8)(v + (rem > half || (rem == half && (v & 1))));
        }
    }
}

void AnmManager::PreloadSurface(const char *path)
{
    if (s_SurfaceAheadPath == path)
    {
        return;
    }
    if (s_SurfaceAheadThread.thread.joinable())
    {
        s_SurfaceAheadThread.thread.join();
    }
    s_SurfaceAheadPath.clear();
    s_SurfaceAheadStretched.clear();
    for (SDL_Surface *&surf : s_SurfaceAhead)
    {
        if (surf != NULL)
        {
            SDL_FreeSurface(surf);
            surf = NULL;
        }
    }
    u8 *data = FileSystem::OpenFile(path, 0);
    if (data == NULL)
    {
        return;
    }
    const u32 size = g_LastFileSize;
    s_SurfaceAheadPath = path;
    const bool stretch = g_GlStretchesNpotTextures;
    s_SurfaceAheadThread.thread = std::thread([data, size, stretch]() {
        SDL_RWops *rw = SDL_RWFromMem(data, size);
        SDL_Surface *surf = IMG_Load_RW(rw, 1);
        free(data);
        if (surf == NULL)
        {
            return;
        }
        SDL_Surface *first = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(surf);
        if (first == NULL)
        {
            return;
        }
        SDL_Surface *second = SDL_ConvertSurfaceFormat(first, SDL_PIXELFORMAT_RGBA32, 0);
        if (second == NULL)
        {
            SDL_FreeSurface(first);
            return;
        }
        // the driver's stretch, where the GL is one that makes it (g_GlStretchesNpotTextures: a PC's samples the
        // surface's own size)
        if (stretch && ((second->w & (second->w - 1)) || (second->h & (second->h - 1))) &&
            second->pitch == second->w * 4)
        {
            StretchToPowersOfTwo((const u8 *)second->pixels, second->w, second->h, s_SurfaceAheadStretched,
                                 s_SurfaceAheadStretchedW, s_SurfaceAheadStretchedH);
        }
        s_SurfaceAhead[0] = first;
        s_SurfaceAhead[1] = second;
    });
}

ZunResult AnmManager::LoadSurface(i32 surfaceIdx, const char *path)
{
    if (this->surfaces[surfaceIdx])
    {
        ReleaseSurface(surfaceIdx);
    }
    // mister: the picture decoded ahead (PreloadSurface), when it is this one
    if (s_SurfaceAheadPath == path)
    {
        s_SurfaceAheadThread.thread.join();
        s_SurfaceAheadPath.clear();
        if (s_SurfaceAhead[0] != NULL)
        {
            this->surfaces[surfaceIdx] = s_SurfaceAhead[0];
            this->surfacesBis[surfaceIdx] = s_SurfaceAhead[1];
            s_SurfaceAhead[0] = s_SurfaceAhead[1] = NULL;
            s_StretchedSurface = this->surfacesBis[surfaceIdx];
            s_StretchedTexels.swap(s_SurfaceAheadStretched);
            s_SurfaceAheadStretched.clear();
            s_StretchedW = s_SurfaceAheadStretchedW;
            s_StretchedH = s_SurfaceAheadStretchedH;
            this->surfaceSourceInfo[surfaceIdx].width = this->surfaces[surfaceIdx]->w;
            this->surfaceSourceInfo[surfaceIdx].height = this->surfaces[surfaceIdx]->h;
            return ZUN_SUCCESS;
        }
    }
    // mister: the language's picture in place of the game's (Lang::PictureFor), if it can be read
    const char *picture = Lang::PictureFor(path, Lang::PictureLang());
    u8 *data = picture != NULL ? FileSystem::OpenFile(picture, 1) : NULL;
    if (data == NULL)
    {
        data = FileSystem::OpenFile(path, 0);
    }
    if (!data)
    {
        g_GameErrorContext.Fatal("%sが読み込めないです。\n", path);
        return ZUN_ERROR;
    }

    SDL_RWops *rw = SDL_RWFromMem(data, g_LastFileSize);
    SDL_Surface *surf = IMG_Load_RW(rw, 1);
    free(data);

    if (!surf)
    {
        return ZUN_ERROR;
    }

    this->surfaces[surfaceIdx] = SDL_ConvertSurfaceFormat(surf, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(surf);

    this->surfaceSourceInfo[surfaceIdx].width = this->surfaces[surfaceIdx]->w;
    this->surfaceSourceInfo[surfaceIdx].height = this->surfaces[surfaceIdx]->h;

    this->surfacesBis[surfaceIdx] =
        SDL_ConvertSurfaceFormat(this->surfaces[surfaceIdx], SDL_PIXELFORMAT_RGBA32, 0);

    return ZUN_SUCCESS;
}

// mister: a surface's texture (CopySurfaceToBackBuffer, DrawEndingRect) is made and filled once and kept until the
//   surface is freed (ForgetSurfaceTexture); upstream made, filled and deleted it each frame, a 640x480 upload per
//   frame on every screen with a background picture (the title, as our Touhou 6 port found on the MiSTer)
void AnmManager::BindSurfaceTexture(SDL_Surface *surf)
{
    SurfaceTexture *free = nullptr;
    for (SurfaceTexture &st : this->surfaceTextures)
    {
        if (st.surface == surf)
        {
            g_Supervisor.gfxDevice->BindTexture(st.handle);
            return;
        }
        if (st.surface == nullptr && free == nullptr)
        {
            free = &st;
        }
    }
    GfxTextureHandle tex = g_Supervisor.gfxDevice->CreateTexture();
    g_Supervisor.gfxDevice->BindTexture(tex);
    if (surf == s_StretchedSurface && !s_StretchedTexels.empty())
    {
        // mister: stretched ahead (StretchToPowersOfTwo), the texture the driver would make of the surface's
        g_Supervisor.gfxDevice->SetTextureImage(s_StretchedW, s_StretchedH, PIXEL_RGBA, PIXEL_UNSIGNED_BYTE,
                                                s_StretchedTexels.data());
    }
    else
    {
        g_Supervisor.gfxDevice->SetTextureImage(surf->w, surf->h, PIXEL_RGBA, PIXEL_UNSIGNED_BYTE, surf->pixels);
    }
    s_StretchedSurface = NULL;
    std::vector<u8>().swap(s_StretchedTexels);
    if (free == nullptr)
    {
        // no room: cannot be (a slot for each of the surfaces that can be alive); the first slot is given up
        free = &this->surfaceTextures[0];
        g_Supervisor.gfxDevice->DeleteTexture(free->handle);
    }
    free->surface = surf;
    free->handle = tex;
}

void AnmManager::ForgetSurfaceTexture(SDL_Surface *surf)
{
    for (SurfaceTexture &st : this->surfaceTextures)
    {
        if (st.surface == surf && surf != nullptr)
        {
            g_Supervisor.gfxDevice->DeleteTexture(st.handle);
            st.surface = nullptr;
            st.handle = {0};
        }
    }
}

void AnmManager::ReleaseSurface(i32 surfaceIdx)
{
    if (this->surfacesBis[surfaceIdx] != NULL && this->surfacesBis[surfaceIdx] == s_StretchedSurface)
    {
        s_StretchedSurface = NULL;
        std::vector<u8>().swap(s_StretchedTexels);
    }
    ForgetSurfaceTexture(this->surfaces[surfaceIdx]);
    ForgetSurfaceTexture(this->surfacesBis[surfaceIdx]);
    if (this->surfaces[surfaceIdx])
    {
        SDL_FreeSurface(this->surfaces[surfaceIdx]);
        this->surfaces[surfaceIdx] = nullptr;
    }
    if (this->surfacesBis[surfaceIdx])
    {
        SDL_FreeSurface(this->surfacesBis[surfaceIdx]);
        this->surfacesBis[surfaceIdx] = nullptr;
    }
}

void AnmManager::CopySurfaceToBackBuffer(i32 surfaceIdx, i32 left, i32 top, i32 x, i32 y)
{
    if (!this->surfacesBis[surfaceIdx])
    {
        return;
    }

    SDL_Surface *surf = this->surfacesBis[surfaceIdx];

    BindSurfaceTexture(surf);

    VertexTex1DiffuseXyzrhw vertices[4];
    f32 width = (f32)this->surfaceSourceInfo[surfaceIdx].width;
    f32 height = (f32)this->surfaceSourceInfo[surfaceIdx].height;

    vertices[0].pos = ZunVec3(x, y, 0.0f);
    vertices[1].pos = ZunVec3(x + width, y, 0.0f);
    vertices[2].pos = ZunVec3(x, y + height, 0.0f);
    vertices[3].pos = ZunVec3(x + width, y + height, 0.0f);
    vertices[0].w = vertices[1].w = vertices[2].w = vertices[3].w = 1.0f;

    f32 u0 = (f32)left / surf->w;
    f32 v0 = (f32)top / surf->h;
    f32 u1 = (f32)this->surfaceSourceInfo[surfaceIdx].width / surf->w;
    f32 v1 = (f32)this->surfaceSourceInfo[surfaceIdx].height / surf->h;

    vertices[0].textureUV = {u0, v0};
    vertices[1].textureUV = {u1, v0};
    vertices[2].textureUV = {u0, v1};
    vertices[3].textureUV = {u1, v1};

    vertices[0].diffuse.color = vertices[1].diffuse.color = vertices[2].diffuse.color =
        vertices[3].diffuse.color = 0xFFFFFFFF;

    g_Supervisor.gfxDevice->SetDepthMask(false);
    g_Supervisor.gfxDevice->SetBlendMode(BLEND_NONE, BLEND_NONE);
    g_Supervisor.gfxDevice->SetColorOp(COMPONENT_RGB, COLOR_OP_MODULATE);
    g_Supervisor.gfxDevice->SetColorOp(COMPONENT_ALPHA, COLOR_OP_MODULATE);
    g_Supervisor.gfxDevice->Disable(CAPS_ALPHA_TEST);
    g_Supervisor.gfxDevice->DrawPrimitiveUP(PRIM_TRIANGLE_STRIP, 2, vertices,
                                            sizeof(VertexTex1DiffuseXyzrhw));
    g_Supervisor.gfxDevice->Enable(CAPS_ALPHA_TEST);
    g_Supervisor.gfxDevice->BindTexture({0}); // as upstream left it (its texture deleted)
}

void AnmManager::DrawEndingRect(i32 surfaceIdx, i32 rectX, i32 rectY, i32 rectLeft, i32 rectTop,
                                i32 width, i32 height)
{
    if (!this->surfacesBis[surfaceIdx])
    {
        return;
    }

    SDL_Surface *surf =
        this->surfaces[surfaceIdx] ? this->surfaces[surfaceIdx] : this->surfacesBis[surfaceIdx];

    BindSurfaceTexture(surf);

    VertexTex1DiffuseXyzrhw vertices[4];
    f32 drawWidth = width;
    f32 drawHeight = height;

    vertices[0].pos = ZunVec3(rectX, rectY, 0.0f);
    vertices[1].pos = ZunVec3(rectX + drawWidth, rectY, 0.0f);
    vertices[2].pos = ZunVec3(rectX, rectY + drawHeight, 0.0f);
    vertices[3].pos = ZunVec3(rectX + drawWidth, rectY + drawHeight, 0.0f);
    vertices[0].w = vertices[1].w = vertices[2].w = vertices[3].w = 1.0f;

    f32 u0 = (f32)rectLeft / surf->w;
    f32 v0 = (f32)rectTop / surf->h;
    f32 u1 = (f32)(rectLeft + width) / surf->w;
    f32 v1 = (f32)(rectTop + height) / surf->h;

    vertices[0].textureUV = {u0, v0};
    vertices[1].textureUV = {u1, v0};
    vertices[2].textureUV = {u0, v1};
    vertices[3].textureUV = {u1, v1};

    vertices[0].diffuse.color = vertices[1].diffuse.color = vertices[2].diffuse.color =
        vertices[3].diffuse.color = 0xFFFFFFFF;

    g_Supervisor.gfxDevice->SetDepthMask(false);
    g_Supervisor.gfxDevice->SetBlendMode(BLEND_NONE, BLEND_NONE);
    g_Supervisor.gfxDevice->SetColorOp(COMPONENT_RGB, COLOR_OP_MODULATE);
    g_Supervisor.gfxDevice->SetColorOp(COMPONENT_ALPHA, COLOR_OP_MODULATE);
    g_Supervisor.gfxDevice->DrawPrimitiveUP(PRIM_TRIANGLE_STRIP, 2, vertices,
                                            sizeof(VertexTex1DiffuseXyzrhw));

    g_Supervisor.gfxDevice->BindTexture({0}); // as upstream left it (its texture deleted)
}

void AnmManager::TakeScreenshot(i32 textureId, i32 srcLeft, i32 srcTop, i32 srcWidth, i32 srcHeight,
                                i32 dstLeft, i32 dstTop, i32 dstWidth, i32 dstHeight)
{
    if (!this->textures[textureId])
    {
        return;
    }

    Flush();

    u32 *pixelData = new u32[srcWidth * srcHeight];
    g_Supervisor.gfxDevice->ReadPixels(srcLeft, srcTop, srcWidth, srcHeight, pixelData);

    if (srcWidth == dstWidth && srcHeight == dstHeight)
    {
        g_Supervisor.gfxDevice->BindTexture(this->textures[textureId]);
        g_Supervisor.gfxDevice->SetTextureSubImage(dstLeft, dstTop, dstWidth, dstHeight, pixelData);
    }
    else
    {
        SDL_Surface *srcSurf =
            SDL_CreateRGBSurfaceFrom(pixelData, srcWidth, srcHeight, 32, srcWidth * 4, 0x000000FF,
                                     0x0000FF00, 0x00FF0000, 0xFF000000);
        SDL_Surface *dstSurf =
            SDL_CreateRGBSurfaceWithFormat(0, dstWidth, dstHeight, 32, SDL_PIXELFORMAT_RGBA32);

        if (srcSurf && dstSurf)
        {
            SDL_BlitScaled(srcSurf, NULL, dstSurf, NULL);
            g_Supervisor.gfxDevice->BindTexture(this->textures[textureId]);
            g_Supervisor.gfxDevice->SetTextureSubImage(dstLeft, dstTop, dstWidth, dstHeight,
                                                       dstSurf->pixels);
        }

        if (srcSurf)
        {
            SDL_FreeSurface(srcSurf);
        }
        if (dstSurf)
        {
            SDL_FreeSurface(dstSurf);
        }
    }

    delete[] pixelData;
}

void AnmManager::CopyTexture(i32 dstIdx, i32 srcIdx, SDL_Rect *dstRect, SDL_Rect *srcRect)
{
    if (!this->textures[dstIdx])
    {
        return;
    }
    if (!this->textures[srcIdx])
    {
        return;
    }

    this->Flush();

    u8 *dstPixels = (u8 *)this->imageDataArray[dstIdx];
    u8 *srcPixels = (u8 *)this->imageDataArray[srcIdx];

    if (!srcPixels || !dstPixels)
    {
        return;
    }

    SDL_Surface *srcSurface = SDL_CreateRGBSurfaceWithFormatFrom(
        srcPixels, this->textureWidths[srcIdx], this->textureHeights[srcIdx], 32,
        this->texturePitches[srcIdx], SDL_PIXELFORMAT_RGBA32);

    SDL_Surface *dstSurface = SDL_CreateRGBSurfaceWithFormatFrom(
        dstPixels, this->textureWidths[dstIdx], this->textureHeights[dstIdx], 32,
        this->texturePitches[dstIdx], SDL_PIXELFORMAT_RGBA32);

    if (srcSurface && dstSurface)
    {
        SDL_SetSurfaceBlendMode(srcSurface, SDL_BLENDMODE_NONE);

        SDL_BlitScaled(srcSurface, srcRect, dstSurface, dstRect);

        g_Supervisor.gfxDevice->BindTexture(this->textures[dstIdx]);
        g_Supervisor.gfxDevice->SetTextureImage(this->textureWidths[dstIdx],
                                                this->textureHeights[dstIdx], PIXEL_RGBA,
                                                PIXEL_UNSIGNED_BYTE, dstPixels);
    }

    if (srcSurface)
    {
        SDL_FreeSurface(srcSurface);
    }
    if (dstSurface)
    {
        SDL_FreeSurface(dstSurface);
    }
}

void AnmManager::SetInterruptActiveVms(AnmVm *vm, i32 vmCount, i16 interrupt)
{
    i32 shouldSetInterrupt;

    while (vmCount != 0)
    {
        if (!vm->sprite)
        {
            shouldSetInterrupt = false;
        }
        else if (vm->sprite->sourceFileIndex < 0)
        {
            shouldSetInterrupt = false;
        }
        else
        {
            shouldSetInterrupt = g_AnmManager->textures[vm->sprite->sourceFileIndex].id != 0;
        }
        if (shouldSetInterrupt)
        {
            vm->pendingInterrupt = interrupt;
        }
        vm++;
        vmCount--;
    }
}

void AnmManager::ExecuteScripts(AnmVm *startVm, i32 count)
{
    while (count != 0)
    {
        if (startVm->anmFileIdx >= 0)
        {
            g_AnmManager->ExecuteScript(startVm);
        }
        startVm++;
        count--;
    }
}

void AnmManager::ExecuteVmsAnms(AnmVm *vm, i32 idx, i32 vmCount)
{
    while (vmCount != 0)
    {
        g_AnmManager->ExecuteAnmIdx(vm, idx);
        vm->baseSpriteIdx = vm->activeSpriteIdx;
        idx++;
        vm++;
        vmCount--;
    }
}

ZunResult AnmManager::UpdateTrail(AnmVm *vm, VertexTex1DiffuseXyzrhw *vertices, i32 count)
{
    f32 num;
    f32 fVar4;
    f32 uvX;
    f32 startuvX;
    VertexTex1DiffuseXyzrhw *vertex;
    i32 i;
    f32 uvY;
    if (count < 3)
    {
        return ZUN_ERROR;
    }

    startuvX = vm->sprite->uvEnd.x + vm->uvScrollPos.x;
    num = vm->sprite->uvEnd.x - vm->sprite->uvStart.x;
    uvY = vm->sprite->uvStart.y + vm->uvScrollPos.y;
    vertex = vertices;
    fVar4 = num / (f32)((i32)((count + 1) / 2) - 1);

    for (i = 0, uvX = startuvX; i < count; i += 2, vertex += 2, uvX = uvX - fVar4)
    {
        vertex->textureUV.x = uvX;
        vertex->textureUV.y = uvY;
        vertex->diffuse.color = vm->color.color;
        vertex->w = 1.0f;
    }

    uvY = vm->sprite->uvEnd.y + vm->uvScrollPos.y;
    vertex = vertices + 1;

    for (i = 1, uvX = startuvX; i < count; i += 2, vertex += 2, uvX = uvX - fVar4)
    {
        vertex->textureUV.x = uvX;
        vertex->textureUV.y = uvY;
        vertex->diffuse.color = vm->color.color;
        vertex->w = 1.0f;
    }

    return ZUN_SUCCESS;
}

ZunResult AnmManager::DrawTriangleStrip(AnmVm *vm, VertexTex1DiffuseXyzrhw *vertices, i32 count)
{
    if (!vm->visible)
    {
        return ZUN_ERROR;
    }

    if (!vm->active)
    {
        return ZUN_ERROR;
    }

    if (!vm->color.bytes.a)
    {
        return ZUN_ERROR;
    }

    if (this->spritesToDraw != 0)
    {
        this->Flush();
    }

    if (this->currentTexture != this->textures[vm->sprite->sourceFileIndex])
    {
        this->currentTexture = this->textures[vm->sprite->sourceFileIndex];
        g_Supervisor.gfxDevice->BindTexture(this->currentTexture);
    }

    if (this->currentVertexShader != 3)
    {
        this->currentVertexShader = 3;
    }

    SetRenderStateForVm(vm);
    g_Supervisor.gfxDevice->DrawPrimitiveUP(PRIM_TRIANGLE_STRIP, count - 2, vertices,
                                            sizeof(VertexTex1DiffuseXyzrhw));
    return ZUN_SUCCESS;
}
