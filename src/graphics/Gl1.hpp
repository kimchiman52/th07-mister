#pragma once

// mister: Gl1Graphics, the renderer for fixed-function OpenGL 1.3+ (Pinedra's GL on the MiSTer is OpenGL 1.4 with no
//   shaders). It draws what GlesGraphics' shaders draw, with the same state model: what GlesGraphics sets at once
//   (blend, depth, viewport, textures) is set at once here, what its shaders read at the draw (matrices, colour ops,
//   texture argument and factor, alpha test, fog) is set at the draw here. One texture unit is enough:
//     colour ops      GL_COMBINE: MODULATE / ADD / REPLACE (texture) / REPLACE (argument) for DISABLE
//     argument        diffuse = the vertex colour (D3D BGRA bytes, swizzled to RGBA per draw), factor = the env colour,
//                     TEXTURE (the shader's 1.0) = a white env colour
//     alpha test      glAlphaFunc(GL_GEQUAL, ref) (the shader discards alpha < ref)
//     fog             linear, on a fog coordinate (GL_EXT_fog_coord / GL 1.4) that is the shader's: the vertex z for
//                     screen-space vertices, the distance to the eye for 3D ones (computed here per vertex)
//     screen space    a projection matrix that maps x, y to the viewport the way the shader does and keeps z
//     texture matrix  the shader's (u, v, 1, 0) rewritten for GL's (u, v, 0, 1)
//   GL entry points are taken through SDL_GL_GetProcAddress: no link to a GL library.

#include <SDL2/SDL_opengl.h>
#include <SDL2/SDL_video.h>
#include <vector>

#include "ZunGraphics.hpp"

// GL work counted for TH07_FRAMESTATS (GameWindow.cpp prints it per frame)
struct GlCounts
{
    u32 draws, vertices, binds, uploads;
    u64 uploadPixels;
};
extern GlCounts g_GlCounts;
// mister: the GL in use stretches a repeating texture of another size than powers of two to the next ones (Pinedra's
//   driver, resample_to_pot): set when the renderer starts, from GL_VENDOR
extern bool g_GlStretchesNpotTextures;

class Gl1Graphics : public ZunGraphics
{
  public:
    static ZunGraphics *Init();

    ~Gl1Graphics() override
    {
        Exit();
    }

    void Exit() override;

    RendererType GetType() override
    {
        return RENDERER_OPENGLES;
    }

    void SetFogRange(f32 nearPlane, f32 farPlane) override;
    void SetFogColor(ZunColor color) override;
    void SetColorOp(TextureOpComponent component, ColorOp op) override;
    void SetTextureFactor(ZunColor factor) override;
    void SetTextureArg(TextureArg arg) override;
    void SetTransformMatrix(TransformMatrix type, const ZunMatrix &matrix) override;
    void SetTextureFilter() override;
    void GetViewport(ZunViewport &viewport) override;
    void SetViewport(const ZunViewport &viewport) override;
    void Enable(Capabilities cap) override;
    void Disable(Capabilities cap) override;
    void SetBlendMode(BlendMode srcMode, BlendMode dstMode) override;
    void SetDepthMask(bool enable) override;
    void SetDepthFunc(DepthFunc func) override;
    void SetClearDepth(f32 depth) override;
    void SetClearColor(ZunColor color) override;
    void SetAlphaTestRef(u8 ref) override;
    void Clear(u32 clearBits) override;
    GfxTextureHandle CreateTexture() override;
    void BindTexture(GfxTextureHandle handle) override;
    void DeleteTexture(GfxTextureHandle handle) override;
    void SetTextureImage(u32 width, u32 height, PixelFormat fmt, PixelDataType type, const void *data) override;
    void SetTextureSubImage(i32 xoffset, i32 yoffset, i32 width, i32 height, const void *data) override;
    void ReadPixels(i32 x, i32 y, i32 width, i32 height, void *pixels) override;
    void DrawPrimitive(PrimitiveType type, i32 startVertex, i32 primitiveCount) override;
    void DrawPrimitiveUP(PrimitiveType type, i32 primitiveCount, const void *vertexData, i32 vertexStride) override;
    void SwapBuffers() override;

  private:
    // the state the shaders read at the draw
    ZunMatrix transforms[4];
    ZunViewport viewport = {};
    u8 alphaRef = 0;
    bool alphaTestEnabled = false;
    bool fogEnabled = false;
    f32 fogNear = 0.0f, fogFar = 1.0f;
    ZunColor fogColor = {0};
    TextureArg texArg = TEX_ARG_DIFFUSE;
    ZunColor textureFactor = {0xFFFFFFFF};
    ColorOp colorOpRgb = COLOR_OP_MODULATE;
    ColorOp colorOpAlpha = COLOR_OP_MODULATE;
    bool depthMaskEnabled = true;

    // what is set in GL now (the draw sets only what changed); -1 / dirty flags: not known yet
    enum MatrixMode3
    {
        MODE_UNKNOWN,
        MODE_SCREEN,
        MODE_3D
    };
    MatrixMode3 glMode = MODE_UNKNOWN;
    bool matricesDirty = true;
    bool textureMatrixDirty = true;
    i32 glTexturing = -1, glColorArray = -1, glTexCoordArray = -1, glFogCoordArray = -1;
    i32 glAlphaTest = -1, glFog = -1;
    u8 glAlphaRef = 0;
    bool glAlphaRefSet = false;
    f32 glFogNear = -1.0f, glFogFar = -1.0f;
    u32 glFogColor = 0;
    bool glFogColorSet = false;
    i32 glCombineRgb = -1, glCombineAlpha = -1, glSrc0Rgb = -1, glSrc0Alpha = -1, glSrc1Rgb = -1, glSrc1Alpha = -1;
    u32 glEnvColor = 0;
    bool glEnvColorSet = false;
    u32 glVertexColor = 0;
    bool glVertexColorSet = false;
    std::vector<f32> fogCoords;
    std::vector<u32> rgbaColors;

    SDL_GLContext ctx = nullptr;

    void Flush();
    void ApplyState(bool screenSpace, bool hasTex, bool hasDiffuse, const u8 *vertices, i32 stride, i32 count);
    void SetEnable(GLenum cap, i32 &cached, bool on);
    void SetClientState(GLenum array, i32 &cached, bool on);
    void SetEnvi(GLenum pname, i32 &cached, GLint value);
    void SetEnvColor(u32 bgra);
    void SetVertexColor(u32 bgra);
};
