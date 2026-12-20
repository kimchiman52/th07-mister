#include "Lang.hpp"

#include "AnmManager.hpp"
#include "FileSystem.hpp"
#include "Supervisor.hpp"
#include "TextHelper.hpp"
#include "lang/LangPack.hpp"
#include "lang/MsgPatch.hpp"
#include "lang/TextLayout.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <pthread.h>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unordered_map>

namespace Lang
{
namespace
{
const char *const kNames[COUNT] = {"japanese", "english", "korean", "chinese", "french", "spanish"};
const char *const kCodes[COUNT] = {"ja", "en", "ko", "zh-hans", "fr", "es"};
const char *const kCfg = "th07-mister.cfg";

// The translated text's fonts: Noto Sans SemiCondensed for Latin script (narrower than the CJK font's half-width
// Latin, so long lines fit), Noto Sans Mono CJK JP (the game's) for Korean and Chinese and for what the Latin font lacks.
const char *const kLatinFont = "NotoSans-SemiCondensed.ttf";
const char *const kCjkFont = "NotoSansMonoCJKjp-Regular.otf";

LangPack s_Packs[COUNT];
std::atomic<bool> s_Ready[COUNT];
std::atomic<int> s_Wanted{JA};
bool s_Fixed; // TH07_LANG given
f32 s_LastWidth;
i32 s_NotedSpell = -1;
Id s_MsgLang = JA, s_EndLang = JA, s_MusicLang = JA;
std::vector<i32> s_StageSpells;
bool s_StageAhead, s_MenuAhead, s_MusicAheadAsked;

// The program's own Japanese strings and their thpatch ids (base_tsa th07/stringlocs.v1.00b.js names them by address;
// the ids are the packs' S records). Bomb names (BombData.cpp), the menus' description lines (MainMenu.cpp), the result
// screen's names (ResultScreen.cpp).
struct StrId
{
    const char *ja;
    const char *id;
};
const StrId kStrings[] = {
    {"霊符「夢想封印　散」", "th07 Bomb Reimu A unfocused"},
    {"霊符「夢想封印　集」", "th07 Bomb Reimu A focused"},
    {"夢符「封魔陣」", "th06 Bomb Reimu B"},
    {"夢符「二重結界」", "th07 Bomb Reimu B focused"},
    {"魔符「スターダストレヴァリエ」", "th06 Bomb Marisa A"},
    {"魔符「ミルキーウェイ」", "th07 Bomb Marisa A focused"},
    {"恋符「ノンディレクショナルレーザー」", "th07 Bomb Marisa B unfocused"},
    {"恋符「マスタースパーク」", "th06 Bomb Marisa B"},
    {"幻符「インディスクリミネイト」", "th07 Bomb Sakuya A unfocused"},
    {"幻符「殺人ドール」", "th07 Bomb Sakuya A focused"},
    {"時符「パーフェクトスクウェア」", "th07 Bomb Sakuya B unfocused"},
    {"時符「プライベートスクウェア」", "th07 Bomb Sakuya B focused"},
    {"ショット、決定ボタンを設定します", "th07 Key Shot"},
    {"ボム、キャンセルボタンを設定します", "th07 Key Bomb"},
    {"低速移動ボタンを設定します", "th07 Key Slow"},
    {"メッセージスキップボタンを設定します", "th07 Key Skip"},
    {"ポーズボタンを設定します", "th07 Key Pause"},
    {"上移動ボタンを設定します", "th07 Key Up"},
    {"下移動ボタンを設定します", "th07 Key Down"},
    {"左移動ボタンを設定します", "th07 Key Left"},
    {"右移動ボタンを設定します", "th07 Key Right"},
    {"ショット押しっぱなしで低速移動になるようにします", "th07 Key ShotSlow"},
    {"初期設定に戻します", "th07 Key Reset"},
    {"おおよそ終了します", "th07 Key Quit"},
    {"プレイヤーの初期数を変更します。（初期設定　３）", "th07 Option Player"},
    {"画面の色数を変更します。３２ＢＩＴだと最も綺麗に表示されます。", "th07 Option Graphic"},
    {"ＢＧＭの再生方法を変更します。（初期設定　ＷＡＶ）", "th07 Option BGM"},
    {"効果音を再生するか選択します", "th07 Option Sound"},
    {"ウィンドウかフルスクリーンか選択します", "th07 Option Window Mode"},
    {"弾が多い場面でわざと処理落ちさせます(スコア、リプレイ記録不可)", "th07 Option Slow Mode"},
    {"全て初期設定にします", "th07 Option Reset"},
    {"パッド操作のボタン配置を変更します", "th07 Option Key Config"},
    {"おいそれと終了します", "th07 Option Quit"},
    {"ゲームを開始します", "th07 Menu Start"},
    {"エキストラステージを開始します", "th07 Menu Extra Start"},
    {"ステージを選択し、練習を開始します", "th07 Menu Practice Start"},
    {"リプレイを鑑賞できます", "th07 Menu Replay"},
    {"過去のスコアやスペルカードの取得歴を見られます", "th07 Menu Result"},
    {"音楽を聴けます", "th07 Menu Music Room"},
    {"各種設定できます", "th07 Menu Option"},
    {"いろいろと終了します", "th07 Menu Quit"},
    {"博麗 霊夢 (霊)　", "th07 Stats ReimuA"},
    {"博麗 霊夢 (夢)　", "th07 Stats ReimuB"},
    {"霧雨 魔理沙 (魔)", "th07 Stats MarisaA"},
    {"霧雨 魔理沙 (恋)", "th07 Stats MarisaB"},
    {"十六夜 咲夜 (幻)", "th07 Stats SakuyaA"},
    {"十六夜 咲夜 (時)", "th07 Stats SakuyaB"},
    {"全主人公合計  　", "th07 Stats Total (All Characters)"},
};
// Ids of the strings above that some packs have under th06's name only
const char *AltId(const char *id)
{
    static const char *const kAlt[][2] = {{"th07 Stats ReimuA", "th06 Stats ReimuA"},
                                          {"th07 Stats ReimuB", "th06 Stats ReimuB"},
                                          {"th07 Stats MarisaA", "th06 Stats MarisaA"},
                                          {"th07 Stats MarisaB", "th06 Stats MarisaB"}};
    for (auto &a : kAlt)
    {
        if (std::strcmp(a[0], id) == 0)
        {
            return a[1];
        }
    }
    return NULL;
}

// The result screen's statistics rows: the Japanese label each row starts with, its id, and whether the numbers after
// it stand in columns under the header (else they follow the label)
struct StatsLabel
{
    const char *ja;
    const char *id;
    bool columns;
};
const StatsLabel kStats[] = {
    {"総起動時間", "th07 Stats Time Since Startup", false},
    {"総プレイ時間", "th07 Stats Total Playtime", false},
    {"プレイ回数", "th07 Stats Play Count", true},
    {"クリア回数", "th07 Stats Clear Count", true},
    {"コンティニュー", "th07 Stats Continue", true},
    {"プラクティス", "th07 Stats Practice", true},
    {"リトライ回数", "th07 Stats Retries", true},
};

// Each kind's room, chosen so the text stays where the game shows it (same anchor side) and inside the playfield (32 to
// 416) or the screen. [left] / [right]: screen px added to the game's sprite on that side; [room]: the text's widest,
// px (a wider line is narrowed to it); [align]: 0 left, 1 centre, 2 right; [fromNewLeft]: left-aligned text starts at
// the new left edge (else where the game starts it). The dialogue's text starts at 44 instead of 72 and the box is
// drawn 36 to 412 for it (48 to 400).
struct Geom
{
    i32 left, right, room, align;
    bool fromNewLeft;
    i32 origW; // the game's sprite width (the fit test's, and the ahead drawings' guess)
};
const Geom kGeom[KIND_COUNT] = {
    /* DIALOGUE */ {28, 12, 360, 0, true, 320},
    /* INTRO */ {96, 0, 352, 2, false, 256},
    /* BOMB */ {0, 28, 348, 0, false, 320},
    /* SPELL */ {56, 0, 376, 2, false, 320}, // the playfield's width (its left edge at 32 to the name's right edge)
    /* MENU */ {64, 64, 620, 1, false, 512}, // centred on the screen: its width
    /* MUSIC_TITLE */ {0, 0, 380, 0, false, 512}, // to the picture on the right
    /* MUSIC_COMMENT */ {0, 64, 560, 0, false, 512}, // from x 64 to the screen's right edge
    /* ENDING */ {0, 64, 560, 0, false, 512}, // from x 64 (text.anm's ending scripts) to the right edge
    /* RESULT_SPELL */ {0, 0, 512, 0, false, 512},
    /* RESULT_NAME */ {0, 0, 512, 1, false, 512},
    /* RESULT_STATS */ {0, 0, 512, 0, false, 512},
};
const char *const kKindNames[KIND_COUNT] = {"dialogue",      "intro",   "bomb",         "spell",
                                            "menu",          "music title", "music comment", "ending",
                                            "result spell",  "result name", "result stats"};

// Our textures for translated text: 8 of 1024 x 128, rows of 18 px (the game's text sprites are 17 px tall, 18 apart),
// one row for each game sprite a translation was drawn for (the game never shows two texts on one sprite at once). Small
// ones: Pinedra's driver puts a texture changed by a sub-image into new memory whole (copy-on-write), so a line written
// into one 1024 x 1024 texture cost a 4 MB copy (about 4 ms on the MiSTer); into one of these, 512 KB.
constexpr i32 kTexCount = 8;
// texture slots no ANM file uses (MAX_ANM_FILES: theirs are below 50), inside imageDataArray (256: lang07's slot 263 was
//   past its end)
constexpr i32 kTexBase = 256 - kTexCount;
static_assert(kTexBase >= MAX_ANM_FILES && kTexBase + kTexCount <= 256, "the translations' texture slots");
constexpr i32 kTexW = 1024, kTexH = 128, kRowH = 18, kRowsPerTex = kTexH / kRowH, kRows = kRowsPerTex * kTexCount;
bool s_TexMade[kTexCount]; // made when a row of it is first used (rows are taken in order while unused)
AnmLoadedSprite s_Sprites[kRows];
AnmLoadedSprite *s_Orig[kRows];
u32 s_RowUsed[kRows];
u32 s_DrawCount;

// A thread's fonts (SDL_ttf fonts are used by one thread each). Opened on the Lang thread (LangThread), never on the
//   game thread, under TextHelper's font lock (FreeType opens faces on one thread at a time)
struct Fonts
{
    TTF_Font *latin = NULL, *cjk = NULL;
    i32 latinSize = 0, cjkSize = 0;
    bool tried = false;
    void Open()
    {
        if (tried)
        {
            return;
        }
        tried = true;
        std::lock_guard<std::mutex> lock(TextHelper::FontMutex());
        TTF_Init(); // a reference of our own (SDL_ttf counts them)
        cjk = TTF_OpenFont("msgothic.ttc", 20);
        if (cjk == NULL)
        {
            cjk = TTF_OpenFontIndex(kCjkFont, 20, 0);
        }
        latin = TTF_OpenFont(kLatinFont, 20);
        if (latin == NULL)
        {
            std::fprintf(stderr, "th07 lang: no %s, Latin text in the CJK font\n", kLatinFont);
        }
    }
    // TTF_SetFontSize empties the font's glyph cache: set only when it changes
    void Size(i32 px)
    {
        if (latin != NULL && latinSize != px)
        {
            TTF_SetFontSize(latin, px);
            latinSize = px;
        }
        if (cjk != NULL && cjkSize != px)
        {
            TTF_SetFontSize(cjk, px);
            cjkSize = px;
        }
    }
};
// the game thread's (a translation not drawn ahead, the dialogue boxes' fit at a stage's load, a music comment not made
//   ahead) and the Lang thread's: both opened by the Lang thread before s_FontsReady
Fonts s_MainFonts;
Fonts s_AheadFonts;
std::atomic<bool> s_FontsReady;

bool IsLatin(Id lang)
{
    return lang == EN || lang == FR || lang == ES;
}

// A drawn translation: the pixels to upload (sprite width x fontWidth)
struct Drawn
{
    std::vector<u32> px;
    i32 spriteW = 0, rows = 0;
    i32 textW = 0;          // the text's width on screen, px
    i32 natural2 = 0;       // its width before any narrowing, 2x px
    i32 boxA = 0, boxB = 0; // its room in the sprite
    i32 bufW2 = 0;          // the white drawing's width, 2x px
    i32 x = 0;              // where it was put in the sprite, px
    i32 inkLo2 = 0, inkHi2 = -1; // its lit columns, 2x px (the fit test's check)
    f32 sizeK = 1.0f;              // a line too wide drawn smaller first: its letters' size, of the normal
    f32 squeeze = 1.0f;            // then narrowed sideways: its width, of the drawn letters'
};

// The sprite and room for a game sprite [W] px wide, anchored left or centred
struct Placement
{
    i32 spriteW, origin, a, b, posShift;
};
Placement Place(Kind kind, i32 W, bool anchorLeft)
{
    const Geom &g = kGeom[kind];
    Placement p;
    if (anchorLeft)
    {
        p.spriteW = W + g.left + g.right;
        p.origin = g.left;
        p.posShift = -g.left;
    }
    else
    {
        const i32 e = std::max(g.left, g.right);
        p.spriteW = W + 2 * e;
        p.origin = e;
        p.posShift = 0;
    }
    // at most the screen's width (TextHelper::ComposeWhite's buffer)
    if (p.spriteW > 640)
    {
        p.spriteW = 640;
        p.origin = std::min(p.origin, 640 - W);
    }
    if (g.align == 0)
    {
        p.a = g.fromNewLeft ? p.origin - g.left : p.origin;
        p.b = p.a + g.room;
    }
    else if (g.align == 2)
    {
        p.b = p.origin + W;
        p.a = p.b - g.room;
    }
    else
    {
        const i32 c = p.origin + W / 2;
        p.a = c - g.room / 2;
        p.b = c + g.room / 2;
    }
    p.a = std::max(p.a, 0);
    p.b = std::min(p.b, p.spriteW);
    return p;
}

// Lays out [text] and draws it white (with its alpha) into a new ARGB8888 surface at the 2x size; [tail] (the stats
// rows' numbers) drawn after it in the CJK font from [tailX2]. Returns null without fonts. [natural2]: the width.
SDL_Surface *RenderWhite(Fonts &f, Id lang, i32 fontSize, const char *text, i32 room2, i32 &natural2,
                         std::vector<int> &tabs)
{
    TextLayout::FontSet fonts;
    fonts.main = IsLatin(lang) && f.latin != NULL ? f.latin : f.cjk;
    fonts.fallback = fonts.main == f.cjk ? NULL : f.cjk;
    if (fonts.main == NULL)
    {
        return NULL;
    }
    f.Size(fontSize);
    TextLayout::Line line;
    TextLayout::Lay(text, fonts, room2, tabs, line, TTF_STYLE_BOLD);
    const i32 left = std::min(0, line.left);
    natural2 = std::max(line.right - left, 1);
    const i32 h = TTF_FontHeight(fonts.main) + 4;
    SDL_Surface *out = SDL_CreateRGBSurfaceWithFormat(0, natural2 + 2, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (out == NULL)
    {
        return NULL;
    }
    SDL_FillRect(out, NULL, 0x00FFFFFF);
    const SDL_Color white = {255, 255, 255, 255};
    for (const TextLayout::Run &r : line.runs)
    {
        // the style left as set (a change empties the font's glyph cache: see TextLayout's SizeWith)
        if (TTF_GetFontStyle(r.font) != r.style)
        {
            TTF_SetFontStyle(r.font, r.style);
        }
        SDL_Surface *s = TTF_RenderUTF8_Blended(r.font, r.text.c_str(), white);
        if (s == NULL)
        {
            continue;
        }
        SDL_Surface *c = s->format->format == SDL_PIXELFORMAT_ARGB8888 ? s : SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0);
        if (c != NULL)
        {
            const i32 dy = r.font != fonts.main ? TTF_FontAscent(fonts.main) - TTF_FontAscent(r.font) : 0;
            const i32 x0 = r.x - left, y0 = dy;
            for (i32 y = 0; y < c->h; y++)
            {
                const i32 ty = y0 + y;
                if (ty < 0 || ty >= out->h)
                {
                    continue;
                }
                const u32 *src = (const u32 *)((const u8 *)c->pixels + y * c->pitch);
                u32 *dst = (u32 *)((u8 *)out->pixels + ty * out->pitch);
                for (i32 x = 0; x < c->w; x++)
                {
                    const i32 tx = x0 + x;
                    if (tx < 0 || tx >= out->w)
                    {
                        continue;
                    }
                    const u32 sa = src[x] >> 24, da = dst[tx] >> 24;
                    const u32 a = sa + da * (255 - sa) / 255; // runs over one another: alpha "over", colour white
                    dst[tx] = (a << 24) | 0xFFFFFF;
                }
            }
            if (c != s)
            {
                SDL_FreeSurface(c);
            }
        }
        SDL_FreeSurface(s);
    }
    return out;
}

i32 BaselineShift(Fonts &f, Id lang, i32 fontSize)
{
    TTF_Font *main = IsLatin(lang) && f.latin != NULL ? f.latin : f.cjk;
    return main != NULL ? std::max(0, TTF_FontAscent(main) - (i32)(fontSize * 0.86f + 0.5f)) : 0;
}

// Draws [text] as [kind] for a game sprite [W] px wide: the game's look (TextHelper::ComposeWhite), the fit rule's last
// step (a line wider than its room narrowed sideways to fit, never cut). [tail]: a stats row's numbers, drawn in the
// CJK font from [tailCells] half-width cells (the label narrowed to the room before them when [columns]).
bool Render(Fonts &f, Kind kind, Id lang, i32 W, bool anchorLeft, i32 fontHeight, i32 fontWidth, u32 textColor,
            u32 outlineType, const char *text, Drawn &out, const char *tail = NULL, i32 tailCells = 0,
            bool columns = false)
{
    const Placement p = Place(kind, W, anchorLeft);
    const i32 fontSize = fontHeight * 2 - 2;
    if (fontSize <= 0)
    {
        return false;
    }
    std::vector<int> tabs;
    i32 room2 = (p.b - p.a) * 2 - 6; // the shadow / outline's 4 px and a margin
    i32 labelRoom2 = room2;
    const i32 cell2 = fontHeight; // a half-width cell at 2x: fontHeight px
    if (tail != NULL && columns)
    {
        labelRoom2 = std::max(tailCells * cell2 - cell2 / 2, 8);
    }
    i32 natural2 = 0;
    SDL_Surface *white = RenderWhite(f, lang, fontSize, text, labelRoom2, natural2, tabs);
    if (white == NULL)
    {
        return false;
    }
    out.natural2 = natural2;
    out.sizeK = 1.0f;
    i32 drawnFontSize = fontSize;
    // a line too wide: its letters smaller first (down to 80% of their height, natural proportions), then narrowed
    //   sideways for what is left (TH07_LANG_SQUEEZEONLY=1: narrowed only, for comparison)
    static const bool squeezeOnly = std::getenv("TH07_LANG_SQUEEZEONLY") != NULL;
    if (natural2 > labelRoom2 && tail == NULL && !squeezeOnly)
    {
        const f32 k = std::max(0.8f, (f32)labelRoom2 / natural2);
        const i32 small = std::max((i32)(fontSize * k + 0.5f), 1);
        i32 n2 = 0;
        std::vector<int> tabs2;
        SDL_Surface *w2 = RenderWhite(f, lang, small, text, labelRoom2, n2, tabs2);
        if (w2 != NULL)
        {
            SDL_FreeSurface(white);
            white = w2;
            natural2 = n2;
            drawnFontSize = small;
            out.sizeK = (f32)small / fontSize;
        }
    }
    i32 drawn2 = std::min(natural2, labelRoom2);
    out.squeeze = natural2 > 0 ? (f32)drawn2 / natural2 : 1.0f;
    if (natural2 > labelRoom2)
    {
        SDL_Surface *narrow = SDL_CreateRGBSurfaceWithFormat(0, drawn2, white->h, 32, SDL_PIXELFORMAT_ARGB8888);
        if (narrow != NULL)
        {
            SDL_Rect src = {0, 0, natural2, white->h};
            SDL_Rect dst = {0, 0, drawn2, white->h};
            SDL_SoftStretchLinear(white, &src, narrow, &dst);
            SDL_FreeSurface(white);
            white = narrow;
        }
    }
    if (tail != NULL)
    {
        // the numbers in the game's font (monospaced like the game's columns) after the label
        if (f.cjk != NULL)
        {
            const i32 x2 = columns ? tailCells * cell2 : drawn2 + cell2 * std::max(tailCells, 1);
            TextLayout::FontSet cjk;
            cjk.main = f.cjk;
            i32 tailNatural = 0;
            std::vector<int> t2;
            SDL_Surface *ts = RenderWhite(f, KO, fontSize, tail, 4096, tailNatural, t2);
            if (ts != NULL)
            {
                const i32 w = std::min(x2 + tailNatural + 2, room2);
                SDL_Surface *both = SDL_CreateRGBSurfaceWithFormat(0, std::max(w, white->w), std::max(white->h, ts->h),
                                                                  32, SDL_PIXELFORMAT_ARGB8888);
                if (both != NULL)
                {
                    SDL_FillRect(both, NULL, 0x00FFFFFF);
                    SDL_SetSurfaceBlendMode(white, SDL_BLENDMODE_NONE);
                    SDL_SetSurfaceBlendMode(ts, SDL_BLENDMODE_NONE);
                    // the CJK font's baseline where the label's is
                    const i32 dy = TTF_FontAscent(IsLatin(lang) && f.latin != NULL ? f.latin : f.cjk) -
                                   TTF_FontAscent(f.cjk);
                    SDL_Rect d1 = {0, 0, white->w, white->h};
                    SDL_BlitSurface(white, NULL, both, &d1);
                    SDL_Rect d2 = {x2, dy, ts->w, ts->h};
                    SDL_BlitSurface(ts, NULL, both, &d2);
                    SDL_FreeSurface(white);
                    white = both;
                    drawn2 = std::min(x2 + tailNatural, room2);
                    out.natural2 = std::max(out.natural2, x2 + tailNatural);
                }
                SDL_FreeSurface(ts);
            }
        }
    }
    const i32 g = kGeom[kind].align;
    // the text's left edge in the sprite, px; the game draws at x*2+2 in its 2x buffer
    const i32 x = g == 0 ? p.a : g == 2 ? p.b - (drawn2 + 4) / 2 : (p.a + p.b) / 2 - (drawn2 + 4) / 4;
    i32 shift = BaselineShift(f, lang, fontSize);
    if (drawnFontSize != fontSize)
    {
        // smaller letters on the same baseline
        TTF_Font *main = IsLatin(lang) && f.latin != NULL ? f.latin : f.cjk;
        f.Size(fontSize);
        const i32 bigAscent = main != NULL ? TTF_FontAscent(main) : 0;
        f.Size(drawnFontSize);
        const i32 smallAscent = main != NULL ? TTF_FontAscent(main) : 0;
        shift = BaselineShift(f, lang, drawnFontSize) - (bigAscent - smallAscent);
    }
    out.spriteW = p.spriteW;
    out.rows = fontWidth;
    out.textW = (drawn2 + 1) / 2;
    out.boxA = p.a;
    out.boxB = p.b;
    out.bufW2 = white->w;
    out.x = x;
    out.inkLo2 = white->w;
    out.inkHi2 = -1;
    for (i32 yy = 0; yy < white->h; yy++)
    {
        const u32 *row = (const u32 *)((const u8 *)white->pixels + yy * white->pitch);
        for (i32 xx = 0; xx < white->w; xx++)
        {
            if ((row[xx] >> 24) > 32)
            {
                out.inkLo2 = std::min(out.inkLo2, xx);
                out.inkHi2 = std::max(out.inkHi2, xx);
            }
        }
    }
    const bool ok = TextHelper::ComposeWhite(white, x, shift, p.spriteW, fontHeight, fontWidth, textColor, outlineType,
                                             out.px);
    SDL_FreeSurface(white);
    return ok;
}

// ---- drawing ahead: a thread of its own with its own fonts
struct Job
{
    std::string key;
    Kind kind;
    Id lang;
    i32 W;
    bool anchorLeft;
    i32 fontHeight;
    u32 textColor, outlineType;
    std::string text;
    i32 state; // 0 waiting, 1 being drawn, 2 drawn, 3 failed
    Drawn drawn;
    u32 order;
};
std::mutex s_Mutex;
std::condition_variable s_Work, s_Done;
std::deque<Job *> s_Queue;
std::deque<std::function<void()>> s_Tasks; // work for the Lang thread other than drawing (the music comments' fit)
std::map<i32, std::vector<std::string>> s_Comments; // the music comments as fitted, by language * 64 + track
std::unordered_map<std::string, Job *> s_Cache;
u32 s_Order;
const size_t kCacheMax = 600;

// A drawing's key: what it shows and its place in the sprite (a game sprite anchored left or centred gets the same
//   drawing when the kind's room is the same both ways)
std::string Key(Kind kind, Id lang, i32 W, bool anchorLeft, i32 fontHeight, u32 textColor, u32 outlineType,
                const char *text)
{
    const Placement p = Place(kind, W, anchorLeft);
    char head[96];
    std::snprintf(head, sizeof(head), "%d/%d/%d/%d/%d/%d/%x/%x/", kind, lang, p.spriteW, p.a, p.b, fontHeight,
                  textColor, outlineType);
    return std::string(head) + text;
}

void AheadThread()
{
    Fonts &fonts = s_AheadFonts;
    std::unique_lock<std::mutex> lock(s_Mutex);
    for (;;)
    {
        while (s_Queue.empty() && s_Tasks.empty())
        {
            s_Work.wait(lock);
        }
        if (!s_Tasks.empty())
        {
            std::function<void()> t = std::move(s_Tasks.front());
            s_Tasks.pop_front();
            lock.unlock();
            t();
            lock.lock();
            continue;
        }
        Job *j = s_Queue.front();
        s_Queue.pop_front();
        if (j->state != 0)
        {
            continue;
        }
        j->state = 1;
        lock.unlock();
        Drawn d;
        const bool ok = Render(fonts, j->kind, j->lang, j->W, j->anchorLeft, j->fontHeight, j->fontHeight, j->textColor,
                               j->outlineType, j->text.c_str(), d);
        lock.lock();
        j->drawn = std::move(d);
        j->state = ok ? 2 : 3;
        s_Done.notify_all();
    }
}

// Queues [text] to be drawn ahead as [kind] in [lang] (for the kind's usual sprite)
void Ahead(Kind kind, Id lang, u32 textColor, u32 outlineType, const char *text, i32 W = -1, bool anchorLeft = true)
{
    if (lang == JA || text == NULL || text[0] == '\0' || std::getenv("TH07_NOAHEAD") != NULL)
    {
        return;
    }
    if (W < 0)
    {
        W = kGeom[kind].origW;
    }
    const std::string key = Key(kind, lang, W, anchorLeft, 15, textColor, outlineType, text);
    std::lock_guard<std::mutex> lock(s_Mutex);
    auto it = s_Cache.find(key);
    if (it != s_Cache.end())
    {
        it->second->order = ++s_Order;
        return;
    }
    if (s_Cache.size() >= kCacheMax)
    {
        // the oldest drawn ones go
        std::vector<std::pair<u32, std::string>> old;
        for (auto &[k, j] : s_Cache)
        {
            if (j->state >= 2)
            {
                old.push_back({j->order, k});
            }
        }
        std::sort(old.begin(), old.end());
        for (size_t i = 0; i < old.size() && i < kCacheMax / 4; i++)
        {
            auto o = s_Cache.find(old[i].second);
            delete o->second;
            s_Cache.erase(o);
        }
    }
    Job *j = new Job{key, kind, lang, W, anchorLeft, 15, textColor, outlineType, text, 0, Drawn(), ++s_Order};
    s_Cache[key] = j;
    s_Queue.push_back(j);
    s_Work.notify_one();
}

// The drawing made ahead for exactly this draw (copied into [out]); false if none (or not drawn yet)
bool TakeAhead(const std::string &key, Drawn &out)
{
    std::unique_lock<std::mutex> lock(s_Mutex);
    auto it = s_Cache.find(key);
    if (it == s_Cache.end() || it->second->state == 0 || it->second->state == 3)
    {
        return false;
    }
    // a line the thread is drawing right now is waited for at most 4 ms; then the caller draws it itself (the
    //   game never waits on the thread without a limit)
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(4);
    while (it->second->state == 1)
    {
        if (s_Done.wait_until(lock, until) == std::cv_status::timeout && it->second->state == 1)
        {
            return false;
        }
    }
    if (it->second->state != 2)
    {
        return false;
    }
    out = it->second->drawn;
    it->second->order = ++s_Order;
    return true;
}

Id FromName(const char *s)
{
    for (int i = 0; i < COUNT; i++)
    {
        if (std::strncmp(s, kNames[i], std::strlen(kNames[i])) == 0 || std::strcmp(s, kCodes[i]) == 0)
        {
            return (Id)i;
        }
    }
    return JA;
}

// th07-mister.cfg's last "language = NAME" line (the OSD writes it); -1 if none
int ReadCfg()
{
    FILE *f = std::fopen(kCfg, "r");
    if (f == NULL)
    {
        return -1;
    }
    char line[256];
    int found = -1;
    while (std::fgets(line, sizeof(line), f) != NULL)
    {
        const char *c = line + std::strspn(line, " \t");
        if (std::strncmp(c, "language", 8) != 0)
        {
            continue;
        }
        c += 8;
        c += std::strspn(c, " \t");
        if (*c != '=')
        {
            continue;
        }
        c++;
        c += std::strspn(c, " \t");
        found = FromName(c);
    }
    std::fclose(f);
    return found;
}

void LoadPacks()
{
    const u64 t0 = SDL_GetTicks64();
    for (int i = 1; i < COUNT; i++)
    {
        char path[64];
        std::snprintf(path, sizeof(path), "lang/%s.txt", kCodes[i]);
        if (s_Packs[i].Load(path))
        {
            s_Ready[i].store(true, std::memory_order_release);
        }
        else
        {
            std::fprintf(stderr, "th07 lang: no %s\n", path);
        }
    }
    std::fprintf(stderr, "th07 lang: packs loaded in %u ms (a thread of their own)\n", (unsigned)(SDL_GetTicks64() - t0));
}

// The Lang thread: loads the packs, opens the fonts (both sets: the game thread's too) once a translation is wanted,
//   then draws ahead. The game thread never opens a font or waits for this thread's work.
void LangThread()
{
    pthread_setname_np(pthread_self(), "th07-lang"); // its name in /proc (board probes)
    LoadPacks();
    {
        std::unique_lock<std::mutex> lock(s_Mutex);
        while (s_Wanted.load() == JA)
        {
            s_Work.wait(lock);
        }
    }
    const u64 t0 = SDL_GetTicks64();
    s_MainFonts.Open();
    s_AheadFonts.Open();
    s_FontsReady.store(true, std::memory_order_release);
    std::fprintf(stderr, "th07 lang: fonts opened in %u ms (the Lang thread)\n", (unsigned)(SDL_GetTicks64() - t0));
    AheadThread();
}

const char *Basename(const char *path)
{
    const char *b = path;
    for (const char *p = path; *p; p++)
    {
        if (*p == '/' || *p == '\\')
        {
            b = p + 1;
        }
    }
    return b;
}

bool IsOurs(const AnmLoadedSprite *s)
{
    return s >= &s_Sprites[0] && s < &s_Sprites[kRows];
}

bool EnsureTexture(i32 t)
{
    if (s_TexMade[t])
    {
        return true;
    }
    if (g_AnmManager->CreateEmptyTexture(kTexBase + t, kTexW, kTexH) != ZUN_SUCCESS)
    {
        return false;
    }
    g_AnmManager->currentTexture = 0;
    s_TexMade[t] = true;
    return true;
}

// Our row for the game's sprite [orig]: its own, else the least recently drawn one
i32 RowFor(AnmLoadedSprite *orig)
{
    i32 best = 0;
    for (i32 r = 0; r < kRows; r++)
    {
        if (s_Orig[r] == orig)
        {
            return r;
        }
        if (s_RowUsed[r] < s_RowUsed[best])
        {
            best = r;
        }
    }
    return best;
}

std::string StripLabel(const char *s)
{
    // "<l$Label>", "<tl$Label\t$...>" or plain: the label's text, tabs and spaces at its end left out
    std::string r = s;
    if (!r.empty() && r[0] == '<')
    {
        const size_t d = r.find('$');
        if (d != std::string::npos)
        {
            const size_t e = r.find_first_of("$>", d + 1);
            r = r.substr(d + 1, e == std::string::npos ? std::string::npos : e - d - 1);
        }
    }
    while (!r.empty() && (r.back() == '\t' || r.back() == ' '))
    {
        r.pop_back();
    }
    return r;
}

bool Upload(AnmVm *vm, Kind kind, const Drawn &d)
{
    AnmLoadedSprite *orig = vm->sprite;
    const i32 row = RowFor(orig);
    s_RowUsed[row] = ++s_DrawCount;
    if (!EnsureTexture(row / kRowsPerTex))
    {
        return false;
    }
    const i32 tex = kTexBase + row / kRowsPerTex;
    const i32 y = row % kRowsPerTex * kRowH;
    std::vector<u32> rowPx((size_t)d.spriteW * kRowH, 0);
    std::memcpy(rowPx.data(), d.px.data(), (size_t)d.spriteW * std::min(d.rows, kRowH) * 4);
    g_Supervisor.gfxDevice->BindTexture(g_AnmManager->textures[tex]);
    g_Supervisor.gfxDevice->SetTextureSubImage(0, y, d.spriteW, kRowH, rowPx.data());
    g_AnmManager->currentTexture = 0;

    const Placement p = Place(kind, (i32)orig->widthPx, (vm->anchor & 1) != 0);
    AnmLoadedSprite &s = s_Sprites[row];
    s = *orig;
    s.sourceFileIndex = tex;
    s.startPixelInclusive.x = 0.0f;
    s.startPixelInclusive.y = (f32)y;
    s.endPixelInclusive.x = (f32)d.spriteW;
    s.endPixelInclusive.y = (f32)y + orig->heightPx;
    s.textureWidth = (f32)kTexW;
    s.textureHeight = (f32)kTexH;
    s.uvStart.x = s.startPixelInclusive.x / s.textureWidth;
    s.uvEnd.x = s.endPixelInclusive.x / s.textureWidth;
    s.uvStart.y = s.startPixelInclusive.y / s.textureHeight;
    s.uvEnd.y = s.endPixelInclusive.y / s.textureHeight;
    s.widthPx = (f32)d.spriteW;
    s.cols = 1.0f;
    s.rows = 1.0f;
    s_Orig[row] = orig;
    vm->sprite = &s;
    vm->pos.x += (f32)p.posShift;
    vm->visible = 1;
    s_LastWidth = (f32)d.textW;
    return true;
}

bool DrawImpl(AnmVm *vm, Kind kind, Id lang, u32 textColor, u32 outlineType, const char *text, const char *tail,
              i32 tailCells, bool columns)
{
    RestoreSprite(vm);
    if (lang == JA || Pack(lang) == NULL || vm->sprite == NULL)
    {
        return false;
    }
    AnmLoadedSprite *orig = vm->sprite;
    // the game's DrawTextToSprite: the font size from the VM, scaled by the sprite's texture scale
    const i32 fontHeight = (i32)((vm->fontWidth > 0 ? vm->fontWidth : 15) * orig->cols);
    const i32 fontWidth = (i32)((vm->fontHeight > 0 ? vm->fontHeight : 15) * orig->rows);
    const i32 W = (i32)orig->widthPx;
    const bool anchorLeft = (vm->anchor & 1) != 0;
    // Test hook TH07_LANG_NOFIT=1: the translation drawn by the game's own code (its font, its sprites, its byte-count
    //   widths): the picture without this file's fit, for comparison and for the fit test's failing run
    static const bool noFit = std::getenv("TH07_LANG_NOFIT") != NULL;
    if (noFit)
    {
        return false;
    }
    // Test hook TH07_LANGTIME=1: each translated draw's time on the game thread, to stderr
    static const bool timeHook = std::getenv("TH07_LANGTIME") != NULL;
    const u64 t0 = timeHook ? SDL_GetPerformanceCounter() : 0;
    Drawn d;
    bool ahead = false;
    if (tail == NULL && fontHeight == fontWidth)
    {
        ahead = TakeAhead(Key(kind, lang, W, anchorLeft, fontHeight, textColor, outlineType, text), d);
    }
    if (!ahead && !Render(s_MainFonts, kind, lang, W, anchorLeft, fontHeight, fontWidth, textColor, outlineType, text,
                          d, tail, tailCells, columns))
    {
        return false;
    }
    if (!Upload(vm, kind, d))
    {
        return false;
    }
    if (timeHook)
    {
        std::fprintf(stderr, "th07 lang: draw %s %.2f ms%s (sprite %d px, %s, x %.0f)\n", kKindNames[kind],
                     (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency(),
                     ahead ? " (drawn ahead)" : "", W, anchorLeft ? "left" : "centred", vm->pos.x);
    }
    return true;
}

void QueueStage(Id lang)
{
    for (i32 n : s_StageSpells)
    {
        Ahead(KIND_SPELL, lang, 0xfff0f0, 0, Spell(lang, n), -1, false);
    }
    for (size_t i = 0; i < 12; i++)
    {
        Ahead(KIND_BOMB, lang, 0xf0f0ff, 0, Str(lang, kStrings[i].ja), -1, false);
    }
}

void QueueMenu(Id lang)
{
    for (size_t i = 41; i-- > 12;) // the title's own lines (the last ones) first
    {
        Ahead(KIND_MENU, lang, 0xfff0e0, 0x300000, Str(lang, kStrings[i].ja), 512, false);
    }
}

// A music comment's lines in [lang] fitted to the room, measured with [f]
std::vector<std::string> MusicCommentWith(Fonts &f, Id lang, i32 track)
{
    const LangPack *pack = Pack(lang);
    std::vector<std::string> out;
    if (pack == NULL || pack->Comment(track) == NULL)
    {
        return out;
    }
    const char *fmt = pack->String("Music Room Numbered Title");
    const char *theme = pack->Theme(track);
    for (const std::string &l : *pack->Comment(track))
    {
        if (l == "@")
        {
            char buf[512];
            std::snprintf(buf, sizeof(buf), fmt != NULL ? fmt : "No.%2d  %s", track, theme != NULL ? theme : "");
            out.push_back(buf);
        }
        else
        {
            out.push_back(l);
        }
    }
    // a line wider than the comment's room broken at spaces into the next lines when the comment then still has at
    //   most 8 lines (blank lines after a broken one give way); otherwise the lines as they are (each narrowed to fit
    //   when drawn)
    TextLayout::FontSet fonts;
    fonts.main = IsLatin(lang) && f.latin != NULL ? f.latin : f.cjk;
    fonts.fallback = fonts.main == f.cjk ? NULL : f.cjk;
    if (fonts.main != NULL)
    {
        f.Size(28);
        const i32 room2 = kGeom[KIND_MUSIC_COMMENT].room * 2 - 6;
        auto width = [&](const std::string &s) { return TextLayout::PlainWidth(s.c_str(), fonts, TTF_STYLE_BOLD); };
        // each line's pieces when broken at spaces into the room
        auto pieces = [&](const std::string &l) {
            std::vector<std::string> r;
            std::string rest = l;
            while (width(rest) > room2)
            {
                size_t cut = std::string::npos;
                for (size_t sp = rest.find(' '); sp != std::string::npos; sp = rest.find(' ', sp + 1))
                {
                    if (width(rest.substr(0, sp)) > room2)
                    {
                        break;
                    }
                    cut = sp;
                }
                if (cut == std::string::npos || cut == 0)
                {
                    break;
                }
                r.push_back(rest.substr(0, cut));
                rest = rest.substr(cut + 1);
            }
            r.push_back(rest);
            return r;
        };
        // the widest lines broken first, each while the comment still fits 8 lines (blank lines give way, the last
        //   first); a line left whole is narrowed when drawn
        std::vector<std::vector<std::string>> parts;
        std::vector<i32> widths;
        i32 blanks = 0, total = 0;
        for (const std::string &l : out)
        {
            parts.push_back({l});
            widths.push_back(l.find('<') != std::string::npos ? 0 : width(l));
            blanks += l.empty();
            total++;
        }
        for (;;)
        {
            i32 pick = -1;
            for (size_t i = 0; i < parts.size(); i++)
            {
                if (parts[i].size() == 1 && widths[i] > room2 && (pick < 0 || widths[i] > widths[pick]))
                {
                    pick = (i32)i;
                }
            }
            if (pick < 0)
            {
                break;
            }
            std::vector<std::string> p = pieces(out[pick]);
            widths[pick] = 0; // tried
            if (total + (i32)p.size() - 1 - blanks <= 8 && p.size() > 1)
            {
                total += (i32)p.size() - 1;
                parts[pick] = p;
            }
        }
        std::vector<std::string> wrapped;
        for (auto &p : parts)
        {
            wrapped.insert(wrapped.end(), p.begin(), p.end());
        }
        for (size_t i = wrapped.size(); i-- > 0 && wrapped.size() > 8;)
        {
            if (wrapped[i].empty())
            {
                wrapped.erase(wrapped.begin() + i);
            }
        }
        out.swap(wrapped);
    }
    // 8 description lines: the rest is cut (no pack has more)
    if (out.size() > 8)
    {
        out.resize(8);
    }
    return out;
}

// The music room's titles and comments drawn ahead: the comments' fit too, on the Lang thread (it measures every line)
void QueueMusic(Id lang)
{
    const LangPack *pack = Pack(lang);
    if (pack == NULL || std::getenv("TH07_NOAHEAD") != NULL)
    {
        return;
    }
    std::lock_guard<std::mutex> lock(s_Mutex);
    s_Tasks.push_back([lang, pack] {
        for (i32 t = 1; t <= 20; t++)
        {
            Ahead(KIND_MUSIC_TITLE, lang, 0xc0e0ff, 0x302080, pack->Theme(t), 512, false);
            const i32 key = lang * 64 + t;
            std::vector<std::string> lines;
            {
                std::lock_guard<std::mutex> l(s_Mutex);
                auto it = s_Comments.find(key);
                if (it != s_Comments.end())
                {
                    lines = it->second;
                }
            }
            if (lines.empty())
            {
                lines = MusicCommentWith(s_AheadFonts, lang, t);
                std::lock_guard<std::mutex> l(s_Mutex);
                s_Comments[key] = lines;
            }
            for (const std::string &l : lines)
            {
                Ahead(KIND_MUSIC_COMMENT, lang, 0xffe0c0, 0x300000, l.c_str(), 512, true);
            }
        }
    });
    s_Work.notify_one();
}
} // namespace

void Init()
{
    const char *e = std::getenv("TH07_LANG");
    if (e != NULL)
    {
        s_Fixed = true;
        s_Wanted = FromName(e);
    }
    else
    {
        const int c = ReadCfg();
        s_Wanted = c < 0 ? JA : c;
    }
    if (std::getenv("TH07_LANGTEST") == NULL) // the fit test loads them itself
    {
        std::thread(LangThread).detach();
    }
}

void Poll()
{
    static u32 calls;
    static Id last = JA;
    // the texts drawn ahead, again for a language that became ready or was chosen
    const Id now = Current();
    if (now != last)
    {
        last = now;
        // the game thread's fonts opened now, at the switch, not at the first draw (as lang06)
        static const bool timeHook = std::getenv("TH07_LANGTIME") != NULL;
        const u64 t0 = SDL_GetPerformanceCounter();
        if (s_StageAhead)
        {
            QueueStage(now);
        }
        // the menu lines at once (the title's menu comes right after start: queued only when it loads, they were
        //   not drawn yet when first shown)
        QueueMenu(now);
        if (s_MusicAheadAsked)
        {
            QueueMusic(now);
        }
        if (timeHook)
        {
            std::fprintf(stderr, "th07 lang: %s in use, its lines queued in %.2f ms\n", kNames[now],
                         (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency());
        }
    }
    static struct timespec seen;
    static off_t seenSize = -1;
    struct stat st;
    if (s_Fixed || calls++ % 60 != 0 || stat(kCfg, &st) != 0)
    {
        return;
    }
    if (st.st_mtim.tv_sec == seen.tv_sec && st.st_mtim.tv_nsec == seen.tv_nsec && st.st_size == seenSize)
    {
        return;
    }
    seen = st.st_mtim;
    seenSize = st.st_size;
    const int c = ReadCfg();
    if (c >= 0 && c != s_Wanted.load())
    {
        {
            std::lock_guard<std::mutex> lock(s_Mutex);
            s_Wanted = c;
        }
        s_Work.notify_all(); // the Lang thread opens the fonts at the first translation wanted
        std::fprintf(stderr, "th07 lang: %s (taken up at frame %u)\n", kNames[c], calls);
    }
}

Id Current()
{
    const int w = s_Wanted.load();
    return w != JA && s_Ready[w].load(std::memory_order_acquire) && s_FontsReady.load(std::memory_order_acquire)
               ? (Id)w
               : JA;
}

const LangPack *Pack(Id lang)
{
    // the fit test (TH07_LANGTEST) has fonts of its own
    static const bool test = std::getenv("TH07_LANGTEST") != NULL;
    return lang != JA && lang < COUNT && s_Ready[lang].load(std::memory_order_acquire) &&
                   (test || s_FontsReady.load(std::memory_order_acquire))
               ? &s_Packs[lang]
               : NULL;
}

Id PictureLang()
{
    const int w = s_Wanted.load();
    return w != JA && w < COUNT && s_Ready[w].load(std::memory_order_acquire) ? (Id)w : JA;
}

const char *PictureFor(const char *path, Id lang)
{
    if (lang == JA || lang >= COUNT || !s_Ready[lang].load(std::memory_order_acquire))
    {
        return NULL;
    }
    const char *base = Basename(path);
    if (!s_Packs[lang].HasImage(base))
    {
        return NULL;
    }
    static char buf[128];
    std::snprintf(buf, sizeof(buf), "lang/%s/%s", kCodes[lang], base);
    return buf;
}

const char *Name(Id lang)
{
    return lang < COUNT ? kNames[lang] : "?";
}

const char *Str(Id lang, const char *japanese)
{
    const LangPack *pack = Pack(lang);
    if (pack == NULL || japanese == NULL)
    {
        return NULL;
    }
    for (const StrId &s : kStrings)
    {
        if (std::strcmp(s.ja, japanese) == 0)
        {
            const char *t = pack->String(s.id);
            if (t == NULL && AltId(s.id) != NULL)
            {
                t = pack->String(AltId(s.id));
            }
            return t;
        }
    }
    return NULL;
}

const char *Spell(Id lang, i32 number)
{
    const LangPack *pack = Pack(lang);
    return pack != NULL ? pack->Spell(number) : NULL;
}

void NoteSpell(i32 number)
{
    s_NotedSpell = number;
}

i32 NotedSpell()
{
    return s_NotedSpell;
}

void RestoreSprite(AnmVm *vm)
{
    if (IsOurs(vm->sprite))
    {
        vm->sprite = s_Orig[vm->sprite - s_Sprites];
    }
}

f32 LastWidth()
{
    return s_LastWidth;
}

bool DrawText(AnmVm *vm, Kind kind, Id lang, u32 textColor, u32 outlineType, const char *text)
{
    if (text == NULL)
    {
        RestoreSprite(vm);
        return false;
    }
    return DrawImpl(vm, kind, lang, textColor, outlineType, text, NULL, 0, false);
}

bool DrawString(AnmVm *vm, Kind kind, u32 textColor, u32 outlineType, const char *japanese)
{
    const Id lang = Current();
    return DrawText(vm, kind, lang, textColor, outlineType, Str(lang, japanese));
}

bool DrawStatsRow(AnmVm *vm, u32 textColor, u32 outlineType, const char *row)
{
    const Id lang = Current();
    const LangPack *pack = Pack(lang);
    RestoreSprite(vm);
    if (pack == NULL)
    {
        return false;
    }
    std::string label;
    size_t jaLen = 0;
    bool columns = true;
    for (const StatsLabel &s : kStats)
    {
        if (std::strncmp(row, s.ja, std::strlen(s.ja)) == 0 && pack->String(s.id) != NULL)
        {
            label = StripLabel(pack->String(s.id));
            jaLen = std::strlen(s.ja);
            columns = s.columns;
            break;
        }
    }
    if (jaLen == 0)
    {
        for (size_t i = 41; i < sizeof(kStrings) / sizeof(kStrings[0]); i++)
        {
            const size_t n = std::strlen(kStrings[i].ja);
            if (std::strncmp(row, kStrings[i].ja, n) == 0 && Str(lang, kStrings[i].ja) != NULL)
            {
                label = StripLabel(Str(lang, kStrings[i].ja));
                jaLen = n;
                break;
            }
        }
    }
    if (jaLen == 0)
    {
        return false;
    }
    // the numbers start where they do in the game's row: the label's cells and the spaces after it
    const char *tail = row + jaLen;
    std::string pad;
    while (std::strncmp(tail, "　", 3) == 0 || *tail == ' ')
    {
        pad += *tail == ' ' ? std::string(" ") : std::string("　");
        tail += *tail == ' ' ? 1 : 3;
    }
    const std::string head(row, tail - row);
    const i32 cells = TextHelper::GetLogicalStringWidth(head.c_str());
    return DrawImpl(vm, KIND_RESULT_STATS, lang, textColor, outlineType, label.c_str(), tail,
                    columns ? cells : 2, columns);
}

bool MsgTranslated()
{
    return s_MsgLang != JA;
}

Id MsgLang()
{
    return s_MsgLang;
}

// A dialogue box made to fit the game's 2 rows without narrowing where it can: a box of 1 or 2 lines with a line wider
//   than the room is joined and broken again at the space that keeps the wider of its 2 rows narrowest, when that row
//   is narrower than the widest line was (lines with layout markup stay as they are). [box] itself when nothing changes.
const MsgPatch::Box *FitDialogueBox(Fonts &f, Id lang, const MsgPatch::Box *box, std::deque<MsgPatch::Box> &made)
{
    if (box == NULL || box->empty() || box->size() > 2)
    {
        return box;
    }
    std::string all;
    for (const MsgPatch::Line &l : *box)
    {
        if (!l.valid || l.text.find('<') != std::string::npos)
        {
            return box;
        }
        all += (all.empty() || l.text.empty() ? "" : " ") + l.text;
    }
    TextLayout::FontSet fonts;
    fonts.main = IsLatin(lang) && f.latin != NULL ? f.latin : f.cjk;
    fonts.fallback = fonts.main == f.cjk ? NULL : f.cjk;
    if (fonts.main == NULL)
    {
        return box;
    }
    f.Size(28);
    auto width = [&](const std::string &s) { return TextLayout::PlainWidth(s.c_str(), fonts, TTF_STYLE_BOLD); };
    const i32 room2 = kGeom[KIND_DIALOGUE].room * 2 - 6;
    i32 widest = 0;
    for (const MsgPatch::Line &l : *box)
    {
        widest = std::max(widest, width(l.text));
    }
    if (widest <= room2)
    {
        return box;
    }
    size_t best = std::string::npos;
    i32 bestW = widest;
    for (size_t sp = all.find(' '); sp != std::string::npos; sp = all.find(' ', sp + 1))
    {
        const i32 w = std::max(width(all.substr(0, sp)), width(all.substr(sp + 1)));
        if (w < bestW)
        {
            bestW = w;
            best = sp;
        }
    }
    if (best == std::string::npos)
    {
        return box;
    }
    made.push_back({{true, all.substr(0, best)}, {true, all.substr(best + 1)}});
    return &made.back();
}

u8 *LoadMsg(const char *path, u8 *data, const u32 *colorsA, const u32 *colorsB)
{
    static const bool timeHook = std::getenv("TH07_LANGTIME") != NULL;
    const u64 t0 = timeHook ? SDL_GetPerformanceCounter() : 0;
    s_MsgLang = Current();
    const LangPack *pack = Pack(s_MsgLang);
    if (pack == NULL || data == NULL)
    {
        s_MsgLang = JA;
        return data;
    }
    const std::string file = Basename(path);
    std::deque<MsgPatch::Box> made; // boxes broken again to fit (FitDialogueBox)
    std::vector<uint8_t> out = MsgPatch::PatchMsg(
        data, g_LastFileSize, [&](int entry) { return pack->MsgHasEntry(file, entry); },
        [&](int entry, const char *key) {
            const MsgPatch::Box *b = pack->MsgBox(file, entry, key);
            return std::strstr(key, "h1") != NULL ? b : FitDialogueBox(s_MainFonts, s_MsgLang, b, made);
        });
    u8 *buf = (u8 *)std::malloc(out.size() + 1);
    if (buf == NULL)
    {
        s_MsgLang = JA;
        return data;
    }
    std::memcpy(buf, out.data(), out.size());
    buf[out.size()] = 0;
    // the game has 2 dialogue and 2 intro lines: a pack box with more lines (none has) would write past them, so then
    //   the game's own file stays
    for (u32 m = 0, count = *(const u32 *)out.data(); m < count && 4 + (u64)count * 4 <= out.size(); m++)
    {
        for (u32 at = *(const u32 *)(out.data() + 4 + m * 4), n = 0; n < 4096 && at + 4 <= out.size(); n++)
        {
            const u8 op = out[at + 2], len = out[at + 3];
            if (op == 0 || at + 4 + len > out.size())
            {
                break;
            }
            if ((op == 3 || op == 8) && len >= 4 && (out[at + 6] | (out[at + 7] << 8)) >= 2)
            {
                std::fprintf(stderr, "th07 lang: %s has a line past the game's 2, kept in Japanese\n", path);
                std::free(buf);
                s_MsgLang = JA;
                return data;
            }
            at += 4 + len;
        }
    }
    std::free(data);
    g_LastFileSize = (u32)out.size();
    // its lines drawn ahead: dialogue (opcode 3) in its colours, intro names (8)
    const u32 size = g_LastFileSize;
    u32 count;
    std::memcpy(&count, buf, 4);
    for (u32 m = 0; m < count && 4 + (u64)count * 4 <= size; m++)
    {
        u32 at;
        std::memcpy(&at, buf + 4 + m * 4, 4);
        for (i32 n = 0; n < 4096 && at + 4 <= size; n++)
        {
            const u8 op = buf[at + 2], len = buf[at + 3];
            if (at + 4 + len > size || op == 0)
            {
                break;
            }
            if ((op == 3 || op == 8) && len > 4 && std::memchr(buf + at + 8, 0, len - 4) != NULL)
            {
                i16 color;
                std::memcpy(&color, buf + at + 4, 2);
                const char *text = (const char *)buf + at + 8;
                if (color >= 0 && color < 2)
                {
                    Ahead(op == 3 ? KIND_DIALOGUE : KIND_INTRO, s_MsgLang, colorsA[color], colorsB[color], text, -1,
                          op == 3);
                }
            }
            at += 4 + len;
        }
    }
    if (timeHook)
    {
        std::fprintf(stderr, "th07 lang: %s patched and fitted in %.2f ms\n", path,
                     (SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency());
    }
    return buf;
}

void BeginEnding()
{
    s_EndLang = Current();
}

Id EndingLang()
{
    return s_EndLang;
}

bool EndingTranslated()
{
    return s_EndLang != JA && Pack(s_EndLang) != NULL;
}

u8 *LoadEnding(const char *path, u8 *data)
{
    const LangPack *pack = Pack(s_EndLang);
    if (pack == NULL || data == NULL)
    {
        return data;
    }
    const std::string file = Basename(path);
    std::vector<uint8_t> out =
        MsgPatch::PatchEnd(data, g_LastFileSize, [&](int line) { return pack->EndBlock(file, line); });
    u8 *buf = (u8 *)std::malloc(out.size() + 1);
    if (buf == NULL)
    {
        return data;
    }
    std::memcpy(buf, out.data(), out.size());
    buf[out.size()] = 0;
    std::free(data);
    g_LastFileSize = (u32)out.size();
    // its text lines drawn ahead, in the colour the last "@c" line set (the game's default white before)
    u32 color = 0xffffff;
    for (size_t at = 0; at < out.size();)
    {
        const size_t len = strnlen((const char *)buf + at, out.size() - at);
        const char *l = (const char *)buf + at;
        if (l[0] == '@' && l[1] == 'c')
        {
            color = (u32)std::atol(l + 2);
        }
        else if (l[0] != '@' && len > 0)
        {
            Ahead(KIND_ENDING, s_EndLang, color, 0xffffffff, l, 512, true); // the ending's sprites: 512 px, left
        }
        at += len + 1;
        while (at < out.size() && (buf[at] == '\n' || buf[at] == '\r'))
        {
            at++;
        }
    }
    return buf;
}

void StageSpells(const std::vector<i32> &numbers)
{
    s_StageSpells = numbers;
    s_StageAhead = true;
    QueueStage(Current());
}

void MenuAhead()
{
    s_MenuAhead = true;
    QueueMenu(Current());
}

void BeginMusicRoom()
{
    s_MusicLang = Current();
}

Id MusicLang()
{
    return Pack(s_MusicLang) != NULL ? s_MusicLang : JA;
}

void MusicAhead()
{
    s_MusicAheadAsked = true;
    QueueMusic(Current());
}

std::vector<std::string> MusicComment(Id lang, i32 track)
{
    const i32 key = lang * 64 + track;
    {
        std::lock_guard<std::mutex> lock(s_Mutex);
        auto it = s_Comments.find(key);
        if (it != s_Comments.end())
        {
            return it->second;
        }
    }
    // not made ahead yet: fitted here (the game thread's fonts)
    std::vector<std::string> out = MusicCommentWith(s_MainFonts, lang, track);
    std::lock_guard<std::mutex> lock(s_Mutex);
    s_Comments[key] = out;
    return out;
}

bool RunFitTest()
{
    const char *dir = std::getenv("TH07_LANGTEST");
    if (dir == NULL)
    {
        return false;
    }
    // With TH07_LANG_NOFIT=1 the lines are measured as the game's own drawing has them (its CJK font, its sprite
    // widths): the run that must fail
    const bool noFit = std::getenv("TH07_LANG_NOFIT") != NULL;
    std::string path = std::string(dir) + "/fit.txt";
    FILE *out = std::fopen(path.c_str(), "w");
    if (out == NULL)
    {
        return true;
    }
    Fonts fonts;
    fonts.Open();
    i32 totalCut = 0;
    for (int lang = EN; lang < COUNT; lang++)
    {
        char packPath[64];
        std::snprintf(packPath, sizeof(packPath), "lang/%s.txt", kCodes[lang]);
        if (!s_Ready[lang].load() && s_Packs[lang].Load(packPath))
        {
            s_Ready[lang].store(true);
        }
        const LangPack &pack = s_Packs[lang];
        struct Count
        {
            i32 lines, narrowed, cut, under80, under70, under60;
            f32 minScale;
        } counts[KIND_COUNT] = {};
        for (Count &c : counts)
        {
            c.minScale = 1.0f;
        }
        std::vector<std::pair<Kind, std::string>> uses;
        for (const LangPack::Item &it : pack.AllText())
        {
            const std::string &c = it.category;
            if (c == "dlg")
            {
                // below, from the boxes as the game gets them
            }
            else if (c == "intro")
            {
                uses.push_back({KIND_INTRO, it.text});
            }
            else if (c == "end")
            {
                uses.push_back({KIND_ENDING, it.text});
            }
            else if (c == "spell")
            {
                uses.push_back({KIND_SPELL, it.text});
                uses.push_back({KIND_RESULT_SPELL, it.text});
            }
            else if (c == "theme")
            {
                uses.push_back({KIND_MUSIC_TITLE, it.text});
            }
        }
        std::deque<MsgPatch::Box> made;
        for (auto &[key, box] : pack.Boxes())
        {
            if (key.find("_h1_") == std::string::npos)
            {
                for (const MsgPatch::Line &l : *FitDialogueBox(fonts, (Id)lang, &box, made))
                {
                    if (l.valid)
                    {
                        uses.push_back({KIND_DIALOGUE, l.text});
                    }
                }
            }
        }
        for (i32 t = 1; t <= 20; t++)
        {
            for (const std::string &l : MusicCommentWith(fonts, (Id)lang, t))
            {
                uses.push_back({KIND_MUSIC_COMMENT, l});
            }
        }
        for (size_t i = 0; i < sizeof(kStrings) / sizeof(kStrings[0]); i++)
        {
            const char *t = Str((Id)lang, kStrings[i].ja);
            if (t != NULL)
            {
                uses.push_back({i < 12 ? KIND_BOMB : i < 41 ? KIND_MENU : KIND_RESULT_NAME, t});
            }
        }
        const char *sel = pack.String("th07 Spell Result Character Select");
        if (sel != NULL)
        {
            char buf[512];
            for (size_t i = 41; i < 47; i++)
            {
                std::snprintf(buf, sizeof(buf), sel, Str((Id)lang, kStrings[i].ja), 141, 141);
                uses.push_back({KIND_RESULT_SPELL, buf});
            }
        }
        for (auto &[kind, text] : uses)
        {
            const Geom &g = kGeom[kind];
            Count &n = counts[kind];
            n.lines++;
            bool cut = false;
            f32 scale = 1.0f;
            Drawn d;
            if (noFit)
            {
                // the game's drawing: the CJK font at the game's size into the game's sprite; what passes its edge
                //   is lost
                fonts.Open();
                fonts.Size(28);
                TextLayout::FontSet f;
                f.main = fonts.cjk;
                const i32 w = (TextLayout::PlainWidth(text.c_str(), f, TTF_STYLE_BOLD) + 4 + 1) / 2;
                cut = w > g.origW;
            }
            else
            {
                // as the game's VMs are (seen in TH07_LANGTIME's log): these centred, the others anchored left
                const bool anchorLeft = kind != KIND_MENU && kind != KIND_BOMB && kind != KIND_SPELL &&
                                        kind != KIND_INTRO && kind != KIND_MUSIC_TITLE;
                const bool ok = Render(fonts, kind, (Id)lang, g.origW, anchorLeft, 15, 15, 0xffffff, 0, text.c_str(), d);
                // the lit columns: inside the kind's room, and as wide as the drawing should be (a line cut in the
                //   drawing buffer would come out narrower)
                i32 lo = d.spriteW, hi = -1;
                for (i32 y = 0; ok && y < d.rows; y++)
                {
                    for (i32 x = 0; x < d.spriteW; x++)
                    {
                        if ((d.px[(size_t)y * d.spriteW + x] >> 24) != 0)
                        {
                            lo = std::min(lo, x);
                            hi = std::max(hi, x);
                        }
                    }
                }
                // the sideways narrowing (after smaller letters, if any)
                scale = d.squeeze;
                const bool blank = hi < 0;
                // the lit columns reach as far as the drawn text's ink does (else the line was cut on its way into
                //   the sprite) and stay inside the room
                const bool shorter = d.inkHi2 >= 0 && (blank || hi < d.x + d.inkHi2 / 2 - 1 || lo > d.x + d.inkLo2 / 2 + 2);
                cut = !ok || (!blank && (lo < d.boxA || hi > d.boxB)) || shorter;
            }
            if (scale < 0.999f)
            {
                n.narrowed++;
                n.minScale = std::min(n.minScale, scale);
                n.under80 += scale < 0.8f;
                n.under70 += scale < 0.7f;
                n.under60 += scale < 0.6f;
                if ((scale < 0.8f || d.sizeK < 0.999f) && !noFit)
                {
                    // the line as drawn (its sprite over a dark box, as on screen): pictures of the worst squeezes
                    static i32 picN;
                    std::vector<u32> img(d.px);
                    for (u32 &v : img)
                    {
                        const u32 a = v >> 24, bg[3] = {0x20, 0x18, 0x30};
                        u32 o = 0xff000000;
                        for (int c = 0; c < 3; c++)
                        {
                            const u32 fg = v >> (c * 8) & 0xff;
                            o |= ((fg * a + bg[c] * (255 - a)) / 255) << (c * 8);
                        }
                        v = o;
                    }
                    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormatFrom(img.data(), d.spriteW, d.rows, 32,
                                                                         d.spriteW * 4, SDL_PIXELFORMAT_ARGB8888);
                    char pic[512];
                    std::snprintf(pic, sizeof(pic), "%s/sq-%02d-%02d-%s-%s-%03d.bmp", dir, (int)(scale * 100.0f),
                                  (int)(d.sizeK * 100.0f), kCodes[lang], kKindNames[kind], picN++);
                    for (char *c = pic + std::strlen(dir); *c; c++)
                    {
                        *c = *c == ' ' ? '_' : *c;
                    }
                    if (sf != NULL)
                    {
                        SDL_SaveBMP(sf, pic);
                        SDL_FreeSurface(sf);
                    }
                }
                if (scale < 0.8f)
                {
                    std::fprintf(out, "SQUEEZE %3.0f%% (letters %3.0f%%) %s %s: %s\n", scale * 100.0f,
                                 d.sizeK * 100.0f, kNames[lang], kKindNames[kind], text.c_str());
                }
            }
            if (cut)
            {
                n.cut++;
                totalCut++;
                std::fprintf(out, "CUT %s %s: %s\n", kNames[lang], kKindNames[kind], text.c_str());
            }
        }
        for (int k = 0; k < KIND_COUNT; k++)
        {
            if (counts[k].lines != 0)
            {
                std::fprintf(out,
                             "%-8s %-14s lines %4d  narrowed %3d (narrowest %3.0f%%; under 80%% %d, 70%% %d, 60%% %d)  "
                             "cut %d\n",
                             kNames[lang], kKindNames[k], counts[k].lines, counts[k].narrowed,
                             counts[k].minScale * 100.0f, counts[k].under80, counts[k].under70, counts[k].under60,
                             counts[k].cut);
            }
        }
    }
    std::fprintf(out, "%s: %d lines cut off\n", totalCut == 0 ? "PASS" : "FAIL", totalCut);
    std::fclose(out);
    std::printf("th07 lang fit test: %s (%d cut), %s\n", totalCut == 0 ? "PASS" : "FAIL", totalCut, path.c_str());
    return true;
}
} // namespace Lang
