#pragma once
// mister: the Language setting (MiSTer_TH07's OSD line "Language", th07-mister.cfg "language = ..."): the game's text in
// a thpatch translation (packs made by mister/lang/thpatch2pack.py). Japanese is the game as it always was: none of the
// code here changes anything then (DrawText and the patches return at once, the game draws as before).
//
// The setting is taken up while the game runs, each kind of text at its next natural load point:
//   spell / bomb / character names and the program's own strings at their next draw; dialogue at the next stage start
//   (Gui::LoadMsg); an ending when it starts; the music room when it opens. The texts drawn ahead (dialogue, spell and
//   bomb names, menu lines, the music room) are drawn on a thread of their own at those load points, and again for the
//   new language when the setting changes, so a translated line on screen costs its upload only.
// Text only ever changes how text is drawn: no game state, replay or score file byte depends on the language (spell
// names are translated when drawn, by spell number, never copied into the score record).
#include <string>
#include <vector>

#include "AnmVm.hpp"
#include "inttypes.hpp"

class LangPack;

namespace Lang
{
enum Id
{
    JA = 0,
    EN,
    KO,
    ZH,
    FR,
    ES,
    COUNT
};

// Where a text is drawn: decides its room on screen and its alignment.
enum Kind
{
    KIND_DIALOGUE,      // text.anm sprites 0/1, the dialogue box (made wider for a translation)
    KIND_INTRO,         // 2/3, boss name and title, right-aligned
    KIND_BOMB,          // 4, the player's bomb name, left-aligned
    KIND_SPELL,         // 5, the boss's spell card name, right-aligned
    KIND_MENU,          // the title menus' description lines, centred
    KIND_MUSIC_TITLE,   // music room list (music00.anm)
    KIND_MUSIC_COMMENT, // music room comment lines
    KIND_ENDING,        // ending text
    KIND_RESULT_SPELL,  // result screen spell card list and its line below
    KIND_RESULT_NAME,   // result screen character name, centred
    KIND_RESULT_STATS,  // result screen statistics rows (label translated, numbers as the game's)
    KIND_COUNT
};

// At start: the first language (TH07_LANG, else th07-mister.cfg), and the packs loaded on a thread of their own.
void Init();
// Once a frame from the game's update: every 60th call th07-mister.cfg is looked at (file time and size) and read when
// it changed. TH07_LANG (a test hook) fixes the language and turns this off.
void Poll();
// The language now (Japanese while its pack is still loading or missing).
Id Current();
const LangPack *Pack(Id lang);
const char *Name(Id lang);

// Pictures: the language's replacement for the game's picture [path] ("lang/<code>/<name>", a file on the card, not in
// the DAT), or null (Japanese, or none): taken when a screen loads its pictures. The language is the one chosen as soon
// as its pack is read (pictures need no font). PictureLang: that language.
Id PictureLang();
const char *PictureFor(const char *path, Id lang);

// The translation of one of the program's own Japanese strings (bomb names, menu lines, result screen names) in
// [lang], or null.
const char *Str(Id lang, const char *japanese);
// Spell card [number]'s name in [lang], or null.
const char *Spell(Id lang, i32 number);
// EclManager: the spell card that begins next (its number, for its name's translation).
void NoteSpell(i32 number);
i32 NotedSpell();

// Draws [text] (UTF-8, layout markup) into [vm] as [kind] in [lang]'s font, the colours as the game's draws have them.
// Returns false and does nothing (but put back the VM's own sprite) for Japanese: the caller then draws as the game
// always did.
bool DrawText(AnmVm *vm, Kind kind, Id lang, u32 textColor, u32 outlineType, const char *text);
// One of the program's own strings: its translation in the current language drawn as [kind] (Str + DrawText).
bool DrawString(AnmVm *vm, Kind kind, u32 textColor, u32 outlineType, const char *japanese);
// A result screen statistics row as the game formatted it ([row]: Japanese label, then numbers): the label translated.
bool DrawStatsRow(AnmVm *vm, u32 textColor, u32 outlineType, const char *row);
// For the game's own text draws: a VM that showed a translation gets its own sprite back first.
void RestoreSprite(AnmVm *vm);
// The last translated draw's text width in screen px (spell / bomb bar length).
f32 LastWidth();

// Dialogue box: whether the stage's dialogue is a translation (the box is drawn wider then).
bool MsgTranslated();
Id MsgLang();
// Gui::LoadMsg: the translation of the current language put into the msg file (returns the game's buffer or a new one,
// g_LastFileSize set), its lines drawn ahead. The language is kept for the stage.
u8 *LoadMsg(const char *path, u8 *data, const u32 *colorsA, const u32 *colorsB);
// Ending: the language is taken when the ending starts (BeginEnding) and kept for its chained files.
void BeginEnding();
bool EndingTranslated();
Id EndingLang();
u8 *LoadEnding(const char *path, u8 *data);
// EclManager::Load: the stage's spell card numbers; their names (and the bomb names) drawn ahead now and again when
// the setting changes.
void StageSpells(const std::vector<i32> &numbers);
// MainMenu: the menus' description lines drawn ahead (and again when the setting changes).
void MenuAhead();
// The music room: the language taken when it opens (BeginMusicRoom), its titles and comment lines drawn ahead when
// the title menu starts (MusicAhead) and again when the setting changes.
void BeginMusicRoom();
Id MusicLang();
void MusicAhead();
// Music room comment lines of track [track] (1-based) in [lang], made to fit the 8 lines ("@" = the numbered title
// line); empty if the pack has none.
std::vector<std::string> MusicComment(Id lang, i32 track);

// Test hook TH07_LANGTEST=DIR: draws every line of every pack as the game would, checks that nothing is cut off and
// writes a report to DIR; then the game ends. Returns true when it ran.
bool RunFitTest();
} // namespace Lang
