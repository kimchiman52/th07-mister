#include "Gl1.hpp"

#include <SDL2/SDL.h>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "AnmManager.hpp"
#include "GameWindow.hpp"
#include "Supervisor.hpp"
#include "Tate.hpp"

#ifndef GL_FOG_COORDINATE_SOURCE
#define GL_FOG_COORDINATE_SOURCE 0x8450
#endif
#ifndef GL_FOG_COORDINATE
#define GL_FOG_COORDINATE 0x8451
#endif
#ifndef GL_FOG_COORDINATE_ARRAY
#define GL_FOG_COORDINATE_ARRAY 0x8457
#endif

GlCounts g_GlCounts;
bool g_GlStretchesNpotTextures;

// The GL 1.x entry points this renderer uses, taken through SDL_GL_GetProcAddress
#define GL1_FUNCS                                                                                                    \
    X(void, glAlphaFunc, (GLenum, GLclampf))                                                                         \
    X(void, glBindTexture, (GLenum, GLuint))                                                                         \
    X(void, glBlendFunc, (GLenum, GLenum))                                                                           \
    X(void, glClear, (GLbitfield))                                                                                   \
    X(void, glClearColor, (GLclampf, GLclampf, GLclampf, GLclampf))                                                  \
    X(void, glClearDepth, (GLclampd))                                                                                \
    X(void, glColor4ub, (GLubyte, GLubyte, GLubyte, GLubyte))                                                        \
    X(void, glColorPointer, (GLint, GLenum, GLsizei, const GLvoid *))                                                \
    X(void, glDeleteTextures, (GLsizei, const GLuint *))                                                             \
    X(void, glDepthFunc, (GLenum))                                                                                   \
    X(void, glDepthMask, (GLboolean))                                                                                \
    X(void, glDisable, (GLenum))                                                                                     \
    X(void, glDisableClientState, (GLenum))                                                                          \
    X(void, glDrawArrays, (GLenum, GLint, GLsizei))                                                                  \
    X(void, glEnable, (GLenum))                                                                                      \
    X(void, glEnableClientState, (GLenum))                                                                           \
    X(void, glFogCoordPointer, (GLenum, GLsizei, const GLvoid *))                                                    \
    X(void, glFogf, (GLenum, GLfloat))                                                                               \
    X(void, glFogfv, (GLenum, const GLfloat *))                                                                      \
    X(void, glFogi, (GLenum, GLint))                                                                                 \
    X(void, glGenTextures, (GLsizei, GLuint *))                                                                      \
    X(const GLubyte *, glGetString, (GLenum))                                                                        \
    X(void, glLoadIdentity, (void))                                                                                  \
    X(void, glLoadMatrixf, (const GLfloat *))                                                                        \
    X(void, glMatrixMode, (GLenum))                                                                                  \
    X(void, glMultMatrixf, (const GLfloat *))                                                                        \
    X(void, glReadPixels, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, GLvoid *))                                \
    X(void, glScissor, (GLint, GLint, GLsizei, GLsizei))                                                             \
    X(void, glTexCoordPointer, (GLint, GLenum, GLsizei, const GLvoid *))                                             \
    X(void, glTexEnvfv, (GLenum, GLenum, const GLfloat *))                                                           \
    X(void, glTexEnvi, (GLenum, GLenum, GLint))                                                                      \
    X(void, glTexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const GLvoid *))           \
    X(void, glTexParameteri, (GLenum, GLenum, GLint))                                                                \
    X(void, glTexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const GLvoid *))        \
    X(void, glVertexPointer, (GLint, GLenum, GLsizei, const GLvoid *))                                               \
    X(void, glViewport, (GLint, GLint, GLsizei, GLsizei))

namespace
{
struct Gl1Funcs
{
#define X(ret, name, args) ret(APIENTRY *name) args;
    GL1_FUNCS
#undef X
};
Gl1Funcs gl;

bool LoadFuncs()
{
    bool ok = true;
#define X(ret, name, args)                                                                                           \
    gl.name = (ret(APIENTRY *) args)SDL_GL_GetProcAddress(#name);                                                    \
    if (gl.name == nullptr && std::strcmp(#name, "glFogCoordPointer") == 0)                                          \
    {                                                                                                                \
        gl.name = (ret(APIENTRY *) args)SDL_GL_GetProcAddress("glFogCoordPointerEXT");                               \
    }                                                                                                                \
    if (gl.name == nullptr)                                                                                          \
    {                                                                                                                \
        Supervisor::DebugPrint("gl1: no %s\n", #name);                                                               \
        ok = false;                                                                                                  \
    }
    GL1_FUNCS
#undef X
    return ok;
}

GLenum GlPrimitive(PrimitiveType type, i32 primitiveCount, i32 &vertexCount)
{
    switch (type)
    {
    case PRIM_TRIANGLE_STRIP:
        vertexCount = primitiveCount + 2;
        return GL_TRIANGLE_STRIP;
    case PRIM_TRIANGLE_FAN:
        vertexCount = primitiveCount + 2;
        return GL_TRIANGLE_FAN;
    case PRIM_TRIANGLES:
    default:
        vertexCount = primitiveCount * 3;
        return GL_TRIANGLES;
    }
}

// GlesGraphics' unit quad (its unitQuadVao): drawn by DrawPrimitive with a white diffuse colour
// mister: tate (Tate.hpp): the projection loaded turned, and the window read as it is (for Tate::ReadPixels)
void LoadProjection(const GLfloat *m)
{
    gl.glMatrixMode(GL_PROJECTION);
    if (Tate::On())
    {
        GLfloat turned[16];
        Tate::TurnProjection(m, turned);
        gl.glLoadMatrixf(turned);
    }
    else
    {
        gl.glLoadMatrixf(m);
    }
}

void ReadWindow(i32 x, i32 y, i32 width, i32 height, u8 *pixels)
{
    gl.glReadPixels(x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
}

GLfloat g_ClearColor[4]; // the clear colour the game set, for tate's clear

// tate, the FULL region: the bars above and below the turned frame made black before the frame is shown or read (the
// menus do not clear every frame, and what an earlier frame left there would stay)
void ClearTateBars()
{
    if (!Tate::On() || Tate::Get() != Tate::FULL)
        return;
    i32 r[4];
    Tate::FullFrameRect(r);
    gl.glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    gl.glEnable(GL_SCISSOR_TEST);
    if (r[0] > 0)
    {
        gl.glScissor(0, 0, r[0], 480);
        gl.glClear(GL_COLOR_BUFFER_BIT);
    }
    if (r[0] + r[2] < 640)
    {
        gl.glScissor(r[0] + r[2], 0, 640 - (r[0] + r[2]), 480);
        gl.glClear(GL_COLOR_BUFFER_BIT);
    }
    gl.glDisable(GL_SCISSOR_TEST);
    gl.glClearColor(g_ClearColor[0], g_ClearColor[1], g_ClearColor[2], g_ClearColor[3]);
}

const RenderVertexInfo g_UnitQuad[4] = {{{-128.0f, -128.0f, 0.0f}, {0.0f, 0.0f}},
                                        {{128.0f, -128.0f, 0.0f}, {1.0f, 0.0f}},
                                        {{-128.0f, 128.0f, 0.0f}, {0.0f, 1.0f}},
                                        {{128.0f, 128.0f, 0.0f}, {1.0f, 1.0f}}};
} // namespace

ZunGraphics *Gl1Graphics::Init()
{
    SDL_GLContext ctx = SDL_GL_CreateContext(g_GameWindow.window);
    if (!ctx)
    {
        Supervisor::DebugPrint("gl1 renderer create failed: %s\n", SDL_GetError());
        return nullptr;
    }
    SDL_GL_MakeCurrent(g_GameWindow.window, ctx);
    if (!LoadFuncs())
    {
        SDL_GL_DeleteContext(ctx);
        return nullptr;
    }

    Gl1Graphics *gfx = new Gl1Graphics;
    gfx->ctx = ctx;
    Tate::Init();

    // TH07_SWAP=N: the swap interval (0: the swap does not wait for the display, vsync off; the game's own timer
    //   paces 60 frames a second then, Supervisor::LoadConfig). Default 1, as GlesGraphics
    const char *swap = std::getenv("TH07_SWAP");
    if (SDL_GL_SetSwapInterval(swap != nullptr ? std::atoi(swap) : 1) < 0)
    {
        Supervisor::DebugPrint("SDL_GL_SetSwapInterval failed: %s\n", SDL_GetError());
    }

    for (i32 i = 0; i < 4; i++)
    {
        gfx->transforms[i].Identity();
    }

    gl.glEnableClientState(GL_VERTEX_ARRAY);
    gl.glFogi(GL_FOG_MODE, GL_LINEAR);
    gl.glFogi(GL_FOG_COORDINATE_SOURCE, GL_FOG_COORDINATE);
    gl.glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    gl.glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
    gl.glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);
    gl.glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
    gl.glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);

    const char *vendor = (const char *)gl.glGetString(GL_VENDOR);
    g_GlStretchesNpotTextures = vendor != NULL && std::strcmp(vendor, "Pinedra") == 0;
    Supervisor::DebugPrint("using gl1 rendering: %s, %s\n", (const char *)gl.glGetString(GL_RENDERER),
                           (const char *)gl.glGetString(GL_VERSION));
    return gfx;
}

void Gl1Graphics::Exit()
{
    if (this->ctx)
    {
        SDL_GL_DeleteContext(this->ctx);
        this->ctx = nullptr;
    }
}

void Gl1Graphics::Flush()
{
    if (g_AnmManager && g_AnmManager->spritesToDraw != 0)
    {
        g_AnmManager->Flush();
    }
}

void Gl1Graphics::SetFogRange(f32 nearPlane, f32 farPlane)
{
    fogNear = nearPlane;
    fogFar = farPlane;
}

void Gl1Graphics::SetFogColor(ZunColor color)
{
    fogColor = color;
}

void Gl1Graphics::SetColorOp(TextureOpComponent component, ColorOp op)
{
    if (component == COMPONENT_RGB)
    {
        colorOpRgb = op;
    }
    else
    {
        colorOpAlpha = op;
    }
}

void Gl1Graphics::SetTextureFactor(ZunColor factor)
{
    textureFactor = factor;
}

void Gl1Graphics::SetTextureArg(TextureArg arg)
{
    texArg = arg;
}

void Gl1Graphics::SetTransformMatrix(TransformMatrix type, const ZunMatrix &matrix)
{
    transforms[type] = matrix;
    if (type == MATRIX_TEXTURE)
    {
        textureMatrixDirty = true;
    }
    else
    {
        matricesDirty = true;
    }
}

void Gl1Graphics::SetTextureFilter()
{
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}

void Gl1Graphics::GetViewport(ZunViewport &viewport)
{
    viewport = this->viewport;
}

void Gl1Graphics::SetViewport(const ZunViewport &viewport)
{
    if (std::memcmp(&this->viewport, &viewport, sizeof(viewport)) != 0 && glMode == MODE_SCREEN)
    {
        matricesDirty = true;
    }
    this->viewport = viewport;
    if (Tate::On())
    {
        // mister: tate: the viewport mapped through the current region (Tate.hpp); the HUD's starts below the window
        i32 v[4];
        Tate::MapViewport((i32)viewport.x, 480 - (i32)(viewport.y + viewport.height), (i32)viewport.width,
                          (i32)viewport.height, v);
        gl.glViewport(v[0], v[1], v[2], v[3]);
        return;
    }
    gl.glViewport(viewport.x, 480 - (viewport.y + viewport.height), viewport.width, viewport.height);
}

void Gl1Graphics::Enable(Capabilities cap)
{
    switch (cap)
    {
    case CAPS_BLEND:
        gl.glEnable(GL_BLEND);
        break;
    case CAPS_DEPTH_TEST:
        gl.glEnable(GL_DEPTH_TEST);
        break;
    case CAPS_ALPHA_TEST:
        alphaTestEnabled = true;
        break;
    case CAPS_FOG:
        fogEnabled = true;
        break;
    }
}

void Gl1Graphics::Disable(Capabilities cap)
{
    switch (cap)
    {
    case CAPS_BLEND:
        gl.glDisable(GL_BLEND);
        break;
    case CAPS_DEPTH_TEST:
        gl.glDisable(GL_DEPTH_TEST);
        break;
    case CAPS_ALPHA_TEST:
        alphaTestEnabled = false;
        break;
    case CAPS_FOG:
        fogEnabled = false;
        break;
    }
}

void Gl1Graphics::SetBlendMode(BlendMode srcMode, BlendMode dstMode)
{
    Flush();

    GLenum src = srcMode == BLEND_ALPHA ? GL_SRC_ALPHA : GL_ONE;
    GLenum dst = dstMode == BLEND_ALPHA ? GL_ONE_MINUS_SRC_ALPHA : dstMode == BLEND_ONE ? GL_ONE : GL_ZERO;
    gl.glBlendFunc(src, dst);
}

void Gl1Graphics::SetDepthMask(bool enable)
{
    Flush();

    depthMaskEnabled = enable;
    gl.glDepthMask(enable);
}

void Gl1Graphics::SetDepthFunc(DepthFunc func)
{
    Flush();

    gl.glDepthFunc(func == DEPTH_FUNC_ALWAYS ? GL_ALWAYS : GL_LEQUAL);
}

void Gl1Graphics::SetClearDepth(f32 depth)
{
    gl.glClearDepth(depth);
}

void Gl1Graphics::SetClearColor(ZunColor color)
{
    g_ClearColor[0] = color.bytes.r / 255.0f, g_ClearColor[1] = color.bytes.g / 255.0f;
    g_ClearColor[2] = color.bytes.b / 255.0f, g_ClearColor[3] = color.bytes.a / 255.0f;
    gl.glClearColor(g_ClearColor[0], g_ClearColor[1], g_ClearColor[2], g_ClearColor[3]);
}

void Gl1Graphics::SetAlphaTestRef(u8 ref)
{
    alphaRef = ref;
}

void Gl1Graphics::Clear(u32 clearBits)
{
    GLbitfield bits = 0;
    if (clearBits & CLEAR_COLOR_BUFFER)
    {
        bits |= GL_COLOR_BUFFER_BIT;
    }
    if (clearBits & CLEAR_DEPTH_BUFFER)
    {
        bits |= GL_DEPTH_BUFFER_BIT;
        if (!depthMaskEnabled)
        {
            gl.glDepthMask(GL_TRUE);
        }
    }
    if (Tate::On() && Tate::Get() == Tate::FULL && (bits & GL_COLOR_BUFFER_BIT))
    {
        // mister: tate: the bars above and below the turned frame black, the frame in the game's colour
        i32 r[4];
        Tate::FullFrameRect(r);
        gl.glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        gl.glClear(GL_COLOR_BUFFER_BIT);
        gl.glClearColor(g_ClearColor[0], g_ClearColor[1], g_ClearColor[2], g_ClearColor[3]);
        gl.glScissor(r[0], r[1], r[2], r[3]);
        gl.glEnable(GL_SCISSOR_TEST);
        gl.glClear(bits);
        gl.glDisable(GL_SCISSOR_TEST);
    }
    else
    {
        gl.glClear(bits);
    }
    if ((clearBits & CLEAR_DEPTH_BUFFER) && !depthMaskEnabled)
    {
        gl.glDepthMask(GL_FALSE);
    }
}

GfxTextureHandle Gl1Graphics::CreateTexture()
{
    GLuint tex;
    gl.glGenTextures(1, &tex);
    return GfxTextureHandle(tex);
}

void Gl1Graphics::BindTexture(GfxTextureHandle handle)
{
    g_GlCounts.binds++;
    gl.glBindTexture(GL_TEXTURE_2D, handle.id);
}

void Gl1Graphics::DeleteTexture(GfxTextureHandle handle)
{
    GLuint tex = handle.id;
    gl.glDeleteTextures(1, &tex);
}

void Gl1Graphics::SetTextureImage(u32 width, u32 height, PixelFormat fmt, PixelDataType type, const void *data)
{
    GLenum format = fmt == PIXEL_RGB ? GL_RGB : GL_RGBA;
    GLenum datatype = GL_UNSIGNED_BYTE;
    switch (type)
    {
    case PIXEL_UNSIGNED_BYTE:
        datatype = GL_UNSIGNED_BYTE;
        break;
    case PIXEL_UNSIGNED_SHORT_5_5_5_1:
        datatype = GL_UNSIGNED_SHORT_5_5_5_1;
        break;
    case PIXEL_UNSIGNED_SHORT_5_6_5:
        datatype = GL_UNSIGNED_SHORT_5_6_5;
        break;
    case PIXEL_UNSIGNED_SHORT_4_4_4_4:
        datatype = GL_UNSIGNED_SHORT_4_4_4_4;
        break;
    }

    g_GlCounts.uploads++;
    g_GlCounts.uploadPixels += (u64)width * height;
    gl.glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, datatype, data);

    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}

void Gl1Graphics::SetTextureSubImage(i32 xoffset, i32 yoffset, i32 width, i32 height, const void *data)
{
    g_GlCounts.uploads++;
    g_GlCounts.uploadPixels += (u64)width * height;
    gl.glTexSubImage2D(GL_TEXTURE_2D, 0, xoffset, yoffset, width, height, GL_RGBA, GL_UNSIGNED_BYTE, data);
}

void Gl1Graphics::ReadPixels(i32 x, i32 y, i32 width, i32 height, void *pixels)
{
    if (Tate::On() && !(x == 0 && y == 0 && width == 640 && height == 480))
    {
        // mister: tate: the playfield read back as the untilted frame would have it (the pause menu's picture); the
        //   whole window (test pictures, the game's snapshot key) is read as it is shown, turned
        Tate::ReadPixels(x, 480 - (y + height), width, height, (u8 *)pixels, ReadWindow);
    }
    else
    {
        ClearTateBars();
        gl.glReadPixels(x, 480 - (y + height), width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    }

    u32 rowSize = width * 4;
    u8 *p = (u8 *)pixels;
    std::vector<u8> tempRow(rowSize);
    for (i32 i = 0; i < height / 2; ++i)
    {
        u8 *top = p + i * rowSize;
        u8 *bottom = p + (height - 1 - i) * rowSize;
        std::memcpy(tempRow.data(), top, rowSize);
        std::memcpy(top, bottom, rowSize);
        std::memcpy(bottom, tempRow.data(), rowSize);
    }
}

void Gl1Graphics::SetEnable(GLenum cap, i32 &cached, bool on)
{
    if (cached != (i32)on)
    {
        on ? gl.glEnable(cap) : gl.glDisable(cap);
        cached = on;
    }
}

void Gl1Graphics::SetClientState(GLenum array, i32 &cached, bool on)
{
    if (cached != (i32)on)
    {
        on ? gl.glEnableClientState(array) : gl.glDisableClientState(array);
        cached = on;
    }
}

void Gl1Graphics::SetEnvi(GLenum pname, i32 &cached, GLint value)
{
    if (cached != value)
    {
        gl.glTexEnvi(GL_TEXTURE_ENV, pname, value);
        cached = value;
    }
}

void Gl1Graphics::SetEnvColor(u32 bgra)
{
    if (!glEnvColorSet || glEnvColor != bgra)
    {
        ZunColor c = {bgra};
        GLfloat v[4] = {c.bytes.r / 255.0f, c.bytes.g / 255.0f, c.bytes.b / 255.0f, c.bytes.a / 255.0f};
        gl.glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, v);
        glEnvColor = bgra;
        glEnvColorSet = true;
    }
}

void Gl1Graphics::SetVertexColor(u32 bgra)
{
    // the current colour (used when the colour array is off); GL may change it after a draw with the colour array on,
    // so the cache is dropped there (ApplyState)
    if (!glVertexColorSet || glVertexColor != bgra)
    {
        ZunColor c = {bgra};
        gl.glColor4ub(c.bytes.r, c.bytes.g, c.bytes.b, c.bytes.a);
        glVertexColor = bgra;
        glVertexColorSet = true;
    }
}

// Sets what GlesGraphics' shaders take from their uniforms for a draw of COUNT vertices at VERTICES (STRIDE bytes
// apart; position first, colour BGRA bytes after the position (at 12 or 16) when HASDIFFUSE, then the UV)
void Gl1Graphics::ApplyState(bool screenSpace, bool hasTex, bool hasDiffuse, const u8 *vertices, i32 stride,
                             i32 count)
{
    // matrices: screen space is the shader's u_ScreenSpace mapping onto the viewport, z kept
    MatrixMode3 mode = screenSpace ? MODE_SCREEN : MODE_3D;
    if (mode != glMode || matricesDirty)
    {
        if (screenSpace)
        {
            const f32 vx = (f32)viewport.x, vy = (f32)viewport.y, vw = (f32)viewport.width,
                      vh = (f32)viewport.height;
            GLfloat proj[16] = {};
            proj[0] = 2.0f / vw;
            proj[5] = -2.0f / vh;
            proj[10] = 1.0f;
            proj[12] = -2.0f * vx / vw - 1.0f;
            proj[13] = 1.0f + 2.0f * vy / vh;
            proj[15] = 1.0f;
            LoadProjection(proj);
            gl.glMatrixMode(GL_MODELVIEW);
            gl.glLoadIdentity();
        }
        else
        {
            LoadProjection(&transforms[MATRIX_PROJECTION].m[0][0]);
            gl.glMatrixMode(GL_MODELVIEW);
            gl.glLoadMatrixf(&transforms[MATRIX_VIEW].m[0][0]);
            gl.glMultMatrixf(&transforms[MATRIX_MODEL].m[0][0]);
        }
        textureMatrixDirty = textureMatrixDirty || mode != glMode;
        glMode = mode;
        matricesDirty = false;
    }
    if (textureMatrixDirty)
    {
        // the shader: uv' = (T * (u, v, 1, 0)).xy in 3D, uv' = uv in screen space; GL takes (u, v, 0, 1)
        GLfloat tex[16] = {};
        if (screenSpace)
        {
            tex[0] = tex[5] = tex[10] = tex[15] = 1.0f;
        }
        else
        {
            const ZunMatrix &t = transforms[MATRIX_TEXTURE];
            tex[0] = t.m[0][0];
            tex[1] = t.m[0][1];
            tex[4] = t.m[1][0];
            tex[5] = t.m[1][1];
            tex[12] = t.m[2][0];
            tex[13] = t.m[2][1];
            tex[15] = 1.0f;
        }
        gl.glMatrixMode(GL_TEXTURE);
        gl.glLoadMatrixf(tex);
        gl.glMatrixMode(GL_MODELVIEW);
        textureMatrixDirty = false;
    }

    // vertex arrays
    gl.glVertexPointer(3, GL_FLOAT, stride, vertices);
    SetClientState(GL_TEXTURE_COORD_ARRAY, glTexCoordArray, hasTex);
    if (hasTex)
    {
        gl.glTexCoordPointer(2, GL_FLOAT, stride, vertices + stride - 8);
    }

    // the colour: GL_COMBINE on the texture with the argument, or the argument alone without a texture
    const bool argDiffuse = texArg == TEX_ARG_DIFFUSE;
    const u32 argColor = texArg == TEX_ARG_TFACTOR ? textureFactor.color : 0xFFFFFFFF;
    SetEnable(GL_TEXTURE_2D, glTexturing, hasTex);
    if (hasTex)
    {
        SetClientState(GL_COLOR_ARRAY, glColorArray, hasDiffuse && argDiffuse);
        if (argDiffuse && !hasDiffuse)
        {
            SetVertexColor(0xFFFFFFFF); // GlesGraphics' unit quad: diffuse attribute (1, 1, 1, 1)
        }
        const GLint arg = argDiffuse ? GL_PRIMARY_COLOR : GL_CONSTANT;
        if (!argDiffuse)
        {
            SetEnvColor(argColor);
        }
        static const GLint combine[4] = {GL_MODULATE, GL_ADD, GL_REPLACE, GL_REPLACE};
        SetEnvi(GL_COMBINE_RGB, glCombineRgb, combine[colorOpRgb]);
        SetEnvi(GL_SRC0_RGB, glSrc0Rgb, colorOpRgb == COLOR_OP_DISABLE ? arg : GL_TEXTURE);
        SetEnvi(GL_SRC1_RGB, glSrc1Rgb, arg);
        SetEnvi(GL_COMBINE_ALPHA, glCombineAlpha, combine[colorOpAlpha]);
        SetEnvi(GL_SRC0_ALPHA, glSrc0Alpha, colorOpAlpha == COLOR_OP_DISABLE ? arg : GL_TEXTURE);
        SetEnvi(GL_SRC1_ALPHA, glSrc1Alpha, arg);
    }
    else
    {
        SetClientState(GL_COLOR_ARRAY, glColorArray, hasDiffuse && argDiffuse);
        if (!(hasDiffuse && argDiffuse))
        {
            SetVertexColor(argDiffuse ? 0xFFFFFFFF : argColor);
        }
    }
    if (glColorArray == 1)
    {
        // the diffuse is D3D's BGRA bytes; swizzled here to RGBA because Pinedra's driver sends array draws with
        //   GL_BGRA colours down its exact (slow) path (pinedra-driver gl_fast.c, fast_mode)
        const u8 *src = vertices + (screenSpace ? 16 : 12);
        rgbaColors.resize(count);
        for (i32 i = 0; i < count; i++, src += stride)
        {
            u32 c;
            std::memcpy(&c, src, 4);
            rgbaColors[i] = (c & 0xFF00FF00) | ((c >> 16) & 0xFF) | ((c & 0xFF) << 16);
        }
        gl.glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgbaColors.data());
        glVertexColorSet = false;
    }

    // alpha test: the shader discards alpha < ref
    SetEnable(GL_ALPHA_TEST, glAlphaTest, alphaTestEnabled);
    if (alphaTestEnabled && (!glAlphaRefSet || glAlphaRef != alphaRef))
    {
        gl.glAlphaFunc(GL_GEQUAL, alphaRef / 255.0f);
        glAlphaRef = alphaRef;
        glAlphaRefSet = true;
    }

    // fog on the shader's coordinate: z in screen space, the distance to the eye in 3D
    SetEnable(GL_FOG, glFog, fogEnabled);
    SetClientState(GL_FOG_COORDINATE_ARRAY, glFogCoordArray, fogEnabled);
    if (fogEnabled)
    {
        if (glFogNear != fogNear || glFogFar != fogFar)
        {
            gl.glFogf(GL_FOG_START, fogNear);
            gl.glFogf(GL_FOG_END, fogFar);
            glFogNear = fogNear;
            glFogFar = fogFar;
        }
        if (!glFogColorSet || glFogColor != fogColor.color)
        {
            GLfloat v[4] = {fogColor.bytes.r / 255.0f, fogColor.bytes.g / 255.0f, fogColor.bytes.b / 255.0f,
                            fogColor.bytes.a / 255.0f};
            gl.glFogfv(GL_FOG_COLOR, v);
            glFogColor = fogColor.color;
            glFogColorSet = true;
        }
        if (screenSpace)
        {
            gl.glFogCoordPointer(GL_FLOAT, stride, vertices + 8);
        }
        else
        {
            // viewPos = View * (Model * pos), in the shader's (GL's column) order on the D3D-laid matrices
            const ZunMatrix &mo = transforms[MATRIX_MODEL], &vi = transforms[MATRIX_VIEW];
            fogCoords.resize(count);
            for (i32 i = 0; i < count; i++)
            {
                const f32 *p = (const f32 *)(vertices + i * stride);
                f32 w[3], v[3];
                for (i32 r = 0; r < 3; r++)
                {
                    w[r] = mo.m[0][r] * p[0] + mo.m[1][r] * p[1] + mo.m[2][r] * p[2] + mo.m[3][r];
                }
                for (i32 r = 0; r < 3; r++)
                {
                    v[r] = vi.m[0][r] * w[0] + vi.m[1][r] * w[1] + vi.m[2][r] * w[2] + vi.m[3][r];
                }
                fogCoords[i] = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            }
            gl.glFogCoordPointer(GL_FLOAT, 0, fogCoords.data());
        }
    }
}

void Gl1Graphics::DrawPrimitive(PrimitiveType type, i32 startVertex, i32 primitiveCount)
{
    i32 vertexCount;
    GLenum mode = GlPrimitive(type, primitiveCount, vertexCount);

    ApplyState(false, true, false, (const u8 *)g_UnitQuad, sizeof(RenderVertexInfo), 4);
    g_GlCounts.draws++;
    g_GlCounts.vertices += vertexCount;
    gl.glDrawArrays(mode, startVertex, vertexCount);
}

void Gl1Graphics::DrawPrimitiveUP(PrimitiveType type, i32 primitiveCount, const void *vertexData, i32 vertexStride)
{
    i32 vertexCount;
    GLenum mode = GlPrimitive(type, primitiveCount, vertexCount);

    bool screenSpace = false, hasTex = false;
    switch (vertexStride)
    {
    case sizeof(VertexTex1DiffuseXyzrhw):
        screenSpace = true;
        hasTex = true;
        break;
    case sizeof(VertexTex1DiffuseXyz):
        screenSpace = false;
        hasTex = true;
        break;
    case sizeof(VertexDiffuseXyzrhw):
        screenSpace = true;
        hasTex = false;
        break;
    }
    ApplyState(screenSpace, hasTex, true, (const u8 *)vertexData, vertexStride, vertexCount);
    g_GlCounts.draws++;
    g_GlCounts.vertices += vertexCount;
    gl.glDrawArrays(mode, 0, vertexCount);
}

void Gl1Graphics::SwapBuffers()
{
    ClearTateBars();
    SDL_GL_SwapWindow(g_GameWindow.window);
}
