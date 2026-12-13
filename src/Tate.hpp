#pragma once
#include "inttypes.hpp"

// Tate: the game drawn turned 90 degrees for a monitor on its side, straight into the window (no extra pass).
// TH07_TATE=right (the monitor turned clockwise: the OSD's Orientation cw) or left (ccw); anything else, or not set:
// the game as it always was. Only the GL1 renderer turns (it calls Tate::Init; the MiSTer's only renderer).
//
// The game keeps drawing in its own 640x480 coordinates; the GL1 renderer maps each viewport the game sets through the
// current region's map (a 90-degree turn, a scale and a move) and turns the projection to match, so everything the
// game draws in that viewport lands turned in the 480x640 portrait:
//   PLAYFIELD  while playing: the 384x448 playfield at 1.25x, 480x560 at portrait (0, 24) (the full width)
//   HUD        the HUD strips: game coordinates are portrait coordinates (1:1); the game sets a 480x640 viewport
//              (hiscore and score in the 24 lines above the playfield; player, bomb, power, graze and point in three
//              rows in the 56 lines below)
//   FULL       menus, title, results, ending, music room: the whole 640x480 frame at 0.75x, 480x360 in the middle
namespace Tate
{
enum Region
{
    PLAYFIELD,
    HUD,
    FULL,
};

// the GL1 renderer at its start: reads TH07_TATE
void Init();
bool On();
// at the start of each frame's drawing: PLAYFIELD while the game plays, FULL otherwise
void BeginFrame();
Region Get();
// the next viewport set is mapped through this region (the caller flushes the sprites drawn before)
void Set(Region region);

// the HUD while playing: an element of the 640x480 sidebar at (x, y) moved to its place in the HUD strips (portrait
// coordinates); false (unmoved) for what tate does not show there
bool HudPos(f32 *x, f32 *y);
// the sidebar's label I (0 hiscore, 1 score, 2 player, 3 bomb, 4 power, 5 graze, 6 point) at (x, y), moved to its
// place: its offset from its resting place (432, the row's y) kept, so the labels slide in as the game animates them
void HudLabelPos(i32 i, f32 *x, f32 *y);

// for the GL backend: a viewport in GL conventions (y up, in the 640x480 window) mapped to the window
void MapViewport(i32 x, i32 y, i32 w, i32 h, i32 out[4]);
// the projection matrix (column-major) turned to match
void TurnProjection(const f32 in[16], f32 out[16]);
// the game's GL-convention rectangle (x, y, w, h) of the playfield read back un-turned: reads the window through
// read(x, y, w, h, buf) and writes w x h RGBA pixels, bottom row first, as glReadPixels of the untilted frame would
void ReadPixels(i32 x, i32 y, i32 w, i32 h, u8 *out, void (*read)(i32, i32, i32, i32, u8 *));
// the FULL region's frame in the window (GL conventions), for a clear that leaves the bars around it black
void FullFrameRect(i32 out[4]);
} // namespace Tate
