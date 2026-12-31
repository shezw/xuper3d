/* xuper3d | Shared Desktop OpenGL 3.3/4.1 Core & OpenGL ES 3.0+ Native RHI Engine | 2026-12-31
 * Included by src/backend/gl/x3d_gl_core.c and src/backend/gles/x3d_gles_rhi.c.
 * Zero compile-time GL/GLES SDK header dependency; 100% routed through dev->alloc.
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */

#ifndef XUPER3D_GL_RHI_COMMON_INC
#define XUPER3D_GL_RHI_COMMON_INC

#include "xuper3d/x3d_rhi.h"
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Zero-SDK Portable GL 3.3/4.3 Core & GLES 3.0/3.1 Types and Constants
 * ========================================================================= */

typedef uint32_t  XglEnum;
typedef uint8_t   XglBoolean;
typedef uint32_t  XglBitfield;
typedef int32_t   XglInt;
typedef uint32_t  XglUint;
typedef int32_t   XglSizei;
typedef float     XglFloat;
typedef double    XglDouble;
typedef ptrdiff_t XglIntptr;
typedef ptrdiff_t XglSizeiptr;
typedef int64_t   XglInt64;
typedef uint64_t  XglUint64;
typedef char      XglChar;

#define XGL_FALSE                                  0u
#define XGL_TRUE                                   1u
#define XGL_NONE                                   0u
#define XGL_ZERO                                   0u
#define XGL_ONE                                    1u
#define XGL_INVALID_INDEX                          0xFFFFFFFFu
#define XGL_ALL_BARRIER_BITS                       0xFFFFFFFFu

#define XGL_NO_ERROR                               0x0000u
#define XGL_DEPTH_BUFFER_BIT                       0x00000100u
#define XGL_STENCIL_BUFFER_BIT                     0x00000400u
#define XGL_COLOR_BUFFER_BIT                       0x00004000u

#define XGL_POINTS                                 0x0000u
#define XGL_LINES                                  0x0001u
#define XGL_LINE_STRIP                             0x0003u
#define XGL_TRIANGLES                              0x0004u
#define XGL_TRIANGLE_STRIP                         0x0005u

#define XGL_NEVER                                  0x0200u
#define XGL_LESS                                   0x0201u
#define XGL_EQUAL                                  0x0202u
#define XGL_LEQUAL                                 0x0203u
#define XGL_GREATER                                0x0204u
#define XGL_NOTEQUAL                               0x0205u
#define XGL_GEQUAL                                 0x0206u
#define XGL_ALWAYS                                 0x0207u

#define XGL_SRC_COLOR                              0x0300u
#define XGL_ONE_MINUS_SRC_COLOR                    0x0301u
#define XGL_SRC_ALPHA                              0x0302u
#define XGL_ONE_MINUS_SRC_ALPHA                    0x0303u
#define XGL_DST_ALPHA                              0x0304u
#define XGL_ONE_MINUS_DST_ALPHA                    0x0305u
#define XGL_DST_COLOR                              0x0306u
#define XGL_ONE_MINUS_DST_COLOR                    0x0307u
#define XGL_SRC_ALPHA_SATURATE                     0x0308u
#define XGL_CONSTANT_COLOR                         0x8001u
#define XGL_ONE_MINUS_CONSTANT_COLOR               0x8002u
#define XGL_FUNC_ADD                               0x8006u
#define XGL_MIN                                    0x8007u
#define XGL_MAX                                    0x8008u
#define XGL_FUNC_SUBTRACT                          0x800Au
#define XGL_FUNC_REVERSE_SUBTRACT                  0x800Bu

#define XGL_FRONT                                  0x0404u
#define XGL_BACK                                   0x0405u
#define XGL_FRONT_AND_BACK                         0x0408u
#define XGL_CW                                     0x0900u
#define XGL_CCW                                    0x0901u
#define XGL_CULL_FACE                              0x0B44u
#define XGL_DEPTH_TEST                             0x0B71u
#define XGL_STENCIL_TEST                           0x0B90u
#define XGL_BLEND                                  0x0BE2u
#define XGL_SCISSOR_TEST                           0x0C11u
#define XGL_POLYGON_OFFSET_FILL                    0x8037u
#define XGL_SAMPLE_ALPHA_TO_COVERAGE               0x809Eu
#define XGL_RASTERIZER_DISCARD                     0x8C89u
#define XGL_FRAMEBUFFER_SRGB                       0x8DB9u
#define XGL_TEXTURE_CUBE_MAP_SEAMLESS              0x884Fu

#define XGL_INVERT                                 0x150Au
#define XGL_KEEP                                   0x1E00u
#define XGL_REPLACE                                0x1E01u
#define XGL_INCR                                   0x1E02u
#define XGL_DECR                                   0x1E03u
#define XGL_INCR_WRAP                              0x8507u
#define XGL_DECR_WRAP                              0x8508u

#define XGL_UNPACK_ROW_LENGTH                      0x0CF2u
#define XGL_UNPACK_IMAGE_HEIGHT                    0x806Eu
#define XGL_UNPACK_ALIGNMENT                       0x0CF5u
#define XGL_PACK_ROW_LENGTH                        0x0D02u
#define XGL_PACK_ALIGNMENT                         0x0D05u

#define XGL_MAX_TEXTURE_SIZE                       0x0D33u
#define XGL_VENDOR                                 0x1F00u
#define XGL_RENDERER                               0x1F01u
#define XGL_VERSION                                0x1F02u
#define XGL_EXTENSIONS                             0x1F03u
#define XGL_MAJOR_VERSION                          0x821Bu
#define XGL_MINOR_VERSION                          0x821Cu
#define XGL_NUM_EXTENSIONS                         0x821Du
#define XGL_MAX_3D_TEXTURE_SIZE                    0x8073u
#define XGL_MAX_CUBE_MAP_TEXTURE_SIZE              0x851Cu
#define XGL_MAX_VERTEX_ATTRIBS                     0x8869u
#define XGL_MAX_ARRAY_TEXTURE_LAYERS               0x88FFu
#define XGL_MAX_DRAW_BUFFERS                       0x8824u
#define XGL_MAX_COLOR_ATTACHMENTS                  0x8CDFu
#define XGL_MAX_SAMPLES                            0x8D57u
#define XGL_MAX_UNIFORM_BLOCK_SIZE                 0x8A30u
#define XGL_UNIFORM_BUFFER_OFFSET_ALIGNMENT        0x8A34u
#define XGL_MAX_SHADER_STORAGE_BLOCK_SIZE          0x90DEu
#define XGL_MAX_COMPUTE_SHARED_MEMORY_SIZE         0x8262u
#define XGL_MAX_COMPUTE_WORK_GROUP_INVOCATIONS     0x90EBu
#define XGL_MAX_COMPUTE_WORK_GROUP_SIZE            0x91BFu
#define XGL_TEXTURE_MAX_ANISOTROPY_EXT             0x84FEu
#define XGL_MAX_TEXTURE_MAX_ANISOTROPY_EXT         0x84FFu

#define XGL_BYTE                                   0x1400u
#define XGL_UNSIGNED_BYTE                          0x1401u
#define XGL_SHORT                                  0x1402u
#define XGL_UNSIGNED_SHORT                         0x1403u
#define XGL_INT                                    0x1404u
#define XGL_UNSIGNED_INT                           0x1405u
#define XGL_FLOAT                                  0x1406u
#define XGL_HALF_FLOAT                             0x140Bu
#define XGL_UNSIGNED_INT_2_10_10_10_REV            0x8368u
#define XGL_UNSIGNED_INT_24_8                      0x84FAu
#define XGL_UNSIGNED_INT_10F_11F_11F_REV           0x8C3Bu
#define XGL_UNSIGNED_INT_5_9_9_9_REV               0x8C3Eu
#define XGL_FLOAT_32_UNSIGNED_INT_24_8_REV         0x8DADu

#define XGL_COLOR                                  0x1800u
#define XGL_DEPTH                                  0x1801u
#define XGL_STENCIL                                0x1802u
#define XGL_STENCIL_INDEX                          0x1901u
#define XGL_DEPTH_COMPONENT                        0x1902u
#define XGL_RED                                    0x1903u
#define XGL_RGB                                    0x1907u
#define XGL_RGBA                                   0x1908u
#define XGL_BGRA                                   0x80E1u
#define XGL_RG                                     0x8227u
#define XGL_RG_INTEGER                             0x8228u
#define XGL_DEPTH_STENCIL                          0x84F9u
#define XGL_RED_INTEGER                            0x8D94u
#define XGL_RGBA_INTEGER                           0x8D99u

#define XGL_RGBA8                                  0x8058u
#define XGL_RGB10_A2                               0x8059u
#define XGL_DEPTH_COMPONENT16                      0x81A5u
#define XGL_DEPTH_COMPONENT24                      0x81A6u
#define XGL_R8                                     0x8229u
#define XGL_RG8                                    0x822Bu
#define XGL_R16F                                   0x822Du
#define XGL_R32F                                   0x822Eu
#define XGL_RG16F                                  0x822Fu
#define XGL_RG32F                                  0x8230u
#define XGL_R8I                                    0x8231u
#define XGL_R8UI                                   0x8232u
#define XGL_R16I                                   0x8233u
#define XGL_R16UI                                  0x8234u
#define XGL_R32I                                   0x8235u
#define XGL_R32UI                                  0x8236u
#define XGL_RG8I                                   0x8237u
#define XGL_RG8UI                                  0x8238u
#define XGL_RG16I                                  0x8239u
#define XGL_RG16UI                                 0x823Au
#define XGL_RG32I                                  0x823Bu
#define XGL_RG32UI                                 0x823Cu
#define XGL_RGBA32F                                0x8814u
#define XGL_RGBA16F                                0x881Au
#define XGL_DEPTH24_STENCIL8                       0x88F0u
#define XGL_R11F_G11F_B10F                         0x8C3Au
#define XGL_RGB9_E5                                0x8C3Du
#define XGL_SRGB8_ALPHA8                           0x8C43u
#define XGL_DEPTH_COMPONENT32F                     0x8CACu
#define XGL_DEPTH32F_STENCIL8                      0x8CADu
#define XGL_STENCIL_INDEX8                         0x8D48u
#define XGL_RGBA32UI                               0x8D70u
#define XGL_RGBA16UI                               0x8D76u
#define XGL_RGBA8UI                                0x8D7Cu
#define XGL_RGBA32I                                0x8D82u
#define XGL_RGBA16I                                0x8D88u
#define XGL_RGBA8I                                 0x8D8Eu
#define XGL_R8_SNORM                               0x8F94u
#define XGL_RG8_SNORM                              0x8F95u
#define XGL_RGBA8_SNORM                            0x8F97u
#define XGL_RGB10_A2UI                             0x906Fu

#define XGL_COMPRESSED_RGBA_S3TC_DXT1_EXT          0x83F1u
#define XGL_COMPRESSED_RGBA_S3TC_DXT3_EXT          0x83F2u
#define XGL_COMPRESSED_RGBA_S3TC_DXT5_EXT          0x83F3u
#define XGL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT    0x8C4Du
#define XGL_COMPRESSED_RGBA_BPTC_UNORM_EXT         0x8E8Cu
#define XGL_COMPRESSED_RGB8_ETC2                   0x9274u
#define XGL_COMPRESSED_SRGB8_ETC2                  0x9275u
#define XGL_COMPRESSED_RGBA8_ETC2_EAC              0x9278u
#define XGL_COMPRESSED_SRGB8_ALPHA8_ETC2_EAC       0x9279u
#define XGL_COMPRESSED_RGBA_ASTC_4x4_KHR           0x93B0u
#define XGL_COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR   0x93D0u

#define XGL_TEXTURE_2D                             0x0DE1u
#define XGL_TEXTURE_3D                             0x806Fu
#define XGL_TEXTURE_CUBE_MAP                       0x8513u
#define XGL_TEXTURE_CUBE_MAP_POSITIVE_X            0x8515u
#define XGL_TEXTURE_2D_ARRAY                       0x8C1Au
#define XGL_TEXTURE_2D_MULTISAMPLE                 0x9100u
#define XGL_TEXTURE0                               0x84C0u
#define XGL_NEAREST                                0x2600u
#define XGL_LINEAR                                 0x2601u
#define XGL_NEAREST_MIPMAP_NEAREST                 0x2700u
#define XGL_LINEAR_MIPMAP_NEAREST                  0x2701u
#define XGL_NEAREST_MIPMAP_LINEAR                  0x2702u
#define XGL_LINEAR_MIPMAP_LINEAR                   0x2703u
#define XGL_TEXTURE_MAG_FILTER                     0x2800u
#define XGL_TEXTURE_MIN_FILTER                     0x2801u
#define XGL_TEXTURE_WRAP_S                         0x2802u
#define XGL_TEXTURE_WRAP_T                         0x2803u
#define XGL_TEXTURE_WRAP_R                         0x8072u
#define XGL_REPEAT                                 0x2901u
#define XGL_CLAMP_TO_EDGE                          0x812Fu
#define XGL_MIRRORED_REPEAT                        0x8370u
#define XGL_TEXTURE_MIN_LOD                        0x813Au
#define XGL_TEXTURE_MAX_LOD                        0x813Bu
#define XGL_TEXTURE_BASE_LEVEL                     0x813Cu
#define XGL_TEXTURE_MAX_LEVEL                      0x813Du
#define XGL_TEXTURE_COMPARE_MODE                   0x884Cu
#define XGL_TEXTURE_COMPARE_FUNC                   0x884Du
#define XGL_COMPARE_REF_TO_TEXTURE                 0x884Eu
#define XGL_READ_WRITE                             0x88BAu

#define XGL_ARRAY_BUFFER                           0x8892u
#define XGL_ELEMENT_ARRAY_BUFFER                   0x8893u
#define XGL_STREAM_DRAW                            0x88E0u
#define XGL_STATIC_DRAW                            0x88E4u
#define XGL_DYNAMIC_DRAW                           0x88E8u
#define XGL_UNIFORM_BUFFER                         0x8A11u
#define XGL_TRANSFORM_FEEDBACK_BUFFER              0x8C8Eu
#define XGL_COPY_READ_BUFFER                       0x8F36u
#define XGL_COPY_WRITE_BUFFER                      0x8F37u
#define XGL_SHADER_STORAGE_BUFFER                  0x90D2u
#define XGL_MAP_READ_BIT                           0x0001u

#define XGL_READ_FRAMEBUFFER                       0x8CA8u
#define XGL_DRAW_FRAMEBUFFER                       0x8CA9u
#define XGL_FRAMEBUFFER                            0x8D40u
#define XGL_RENDERBUFFER                           0x8D41u
#define XGL_COLOR_ATTACHMENT0                      0x8CE0u
#define XGL_DEPTH_ATTACHMENT                       0x8D00u
#define XGL_STENCIL_ATTACHMENT                     0x8D20u
#define XGL_DEPTH_STENCIL_ATTACHMENT               0x821Au
#define XGL_FRAMEBUFFER_COMPLETE                   0x8CD5u

#define XGL_FRAGMENT_SHADER                        0x8B30u
#define XGL_VERTEX_SHADER                          0x8B31u
#define XGL_COMPUTE_SHADER                         0x91B9u
#define XGL_COMPILE_STATUS                         0x8B81u
#define XGL_LINK_STATUS                            0x8B82u
#define XGL_INTERLEAVED_ATTRIBS                    0x8C8Cu
#define XGL_SHADER_STORAGE_BLOCK                   0x92E6u

#define XGL_SAMPLES_PASSED                         0x8914u
#define XGL_ANY_SAMPLES_PASSED                     0x8C2Fu
#define XGL_TIMESTAMP                              0x8E28u
#define XGL_QUERY_RESULT                           0x8866u

/* =========================================================================
 * Dynamic GL/GLES Function Pointer Table & Platform Host Hooks
 * ========================================================================= */

typedef struct {
    XglEnum (*GetError)(void);
    const uint8_t *(*GetString)(XglEnum name);
    const uint8_t *(*GetStringi)(XglEnum name, XglUint index);
    void (*GetIntegerv)(XglEnum pname, XglInt *data);
    void (*GetInteger64v)(XglEnum pname, XglInt64 *data);
    void (*GetIntegeri_v)(XglEnum target, XglUint index, XglInt *data);
    void (*GetFloatv)(XglEnum pname, XglFloat *data);
    void (*Enable)(XglEnum cap);
    void (*Disable)(XglEnum cap);
    void (*Viewport)(XglInt x, XglInt y, XglSizei w, XglSizei h);
    void (*DepthRange)(XglDouble n, XglDouble f);
    void (*DepthRangef)(XglFloat n, XglFloat f);
    void (*Scissor)(XglInt x, XglInt y, XglSizei w, XglSizei h);
    void (*ColorMask)(XglBoolean r, XglBoolean g, XglBoolean b, XglBoolean a);
    void (*ColorMaski)(XglUint buf, XglBoolean r, XglBoolean g, XglBoolean b, XglBoolean a);
    void (*DepthMask)(XglBoolean flag);
    void (*DepthFunc)(XglEnum func);
    void (*StencilMask)(XglUint mask);
    void (*StencilMaskSeparate)(XglEnum face, XglUint mask);
    void (*StencilFuncSeparate)(XglEnum face, XglEnum func, XglInt ref, XglUint mask);
    void (*StencilOpSeparate)(XglEnum face, XglEnum sfail, XglEnum dpfail, XglEnum dppass);
    void (*BlendColor)(XglFloat r, XglFloat g, XglFloat b, XglFloat a);
    void (*BlendEquationSeparate)(XglEnum modeRGB, XglEnum modeAlpha);
    void (*BlendEquationSeparatei)(XglUint buf, XglEnum modeRGB, XglEnum modeAlpha);
    void (*BlendFuncSeparate)(XglEnum srgb, XglEnum drgb, XglEnum sa, XglEnum da);
    void (*BlendFuncSeparatei)(XglUint buf, XglEnum srgb, XglEnum drgb, XglEnum sa, XglEnum da);
    void (*Enablei)(XglEnum cap, XglUint index);
    void (*Disablei)(XglEnum cap, XglUint index);
    void (*CullFace)(XglEnum mode);
    void (*FrontFace)(XglEnum mode);
    void (*PolygonOffset)(XglFloat factor, XglFloat units);
    void (*PixelStorei)(XglEnum pname, XglInt param);
    void (*ClearBufferfv)(XglEnum buffer, XglInt drawbuffer, const XglFloat *value);
    void (*ClearBufferiv)(XglEnum buffer, XglInt drawbuffer, const XglInt *value);
    void (*ClearBufferuiv)(XglEnum buffer, XglInt drawbuffer, const XglUint *value);
    void (*Flush)(void);
    void (*Finish)(void);

    void (*GenBuffers)(XglSizei n, XglUint *buffers);
    void (*DeleteBuffers)(XglSizei n, const XglUint *buffers);
    void (*BindBuffer)(XglEnum target, XglUint buffer);
    void (*BindBufferBase)(XglEnum target, XglUint index, XglUint buffer);
    void (*BindBufferRange)(XglEnum target, XglUint index, XglUint buffer, XglIntptr offset, XglSizeiptr size);
    void (*BufferData)(XglEnum target, XglSizeiptr size, const void *data, XglEnum usage);
    void (*BufferSubData)(XglEnum target, XglIntptr offset, XglSizeiptr size, const void *data);
    void (*CopyBufferSubData)(XglEnum readTarget, XglEnum writeTarget, XglIntptr readOffset, XglIntptr writeOffset, XglSizeiptr size);
    void (*GetBufferSubData)(XglEnum target, XglIntptr offset, XglSizeiptr size, void *data);
    void *(*MapBufferRange)(XglEnum target, XglIntptr offset, XglSizeiptr length, XglBitfield access);
    XglBoolean (*UnmapBuffer)(XglEnum target);

    void (*GenTextures)(XglSizei n, XglUint *textures);
    void (*DeleteTextures)(XglSizei n, const XglUint *textures);
    void (*ActiveTexture)(XglEnum texture);
    void (*BindTexture)(XglEnum target, XglUint texture);
    void (*TexParameteri)(XglEnum target, XglEnum pname, XglInt param);
    void (*TexImage2D)(XglEnum target, XglInt level, XglInt internalformat, XglSizei w, XglSizei h,
                       XglInt border, XglEnum format, XglEnum type, const void *pixels);
    void (*TexSubImage2D)(XglEnum target, XglInt level, XglInt xoff, XglInt yoff, XglSizei w, XglSizei h,
                          XglEnum format, XglEnum type, const void *pixels);
    void (*TexImage3D)(XglEnum target, XglInt level, XglInt internalformat, XglSizei w, XglSizei h, XglSizei d,
                       XglInt border, XglEnum format, XglEnum type, const void *pixels);
    void (*TexSubImage3D)(XglEnum target, XglInt level, XglInt xoff, XglInt yoff, XglInt zoff,
                          XglSizei w, XglSizei h, XglSizei d, XglEnum format, XglEnum type, const void *pixels);
    void (*CompressedTexImage2D)(XglEnum target, XglInt level, XglEnum internalformat, XglSizei w, XglSizei h,
                                 XglInt border, XglSizei imageSize, const void *data);
    void (*CompressedTexSubImage2D)(XglEnum target, XglInt level, XglInt xoff, XglInt yoff, XglSizei w, XglSizei h,
                                    XglEnum format, XglSizei imageSize, const void *data);
    void (*CompressedTexImage3D)(XglEnum target, XglInt level, XglEnum internalformat, XglSizei w, XglSizei h, XglSizei d,
                                 XglInt border, XglSizei imageSize, const void *data);
    void (*CompressedTexSubImage3D)(XglEnum target, XglInt level, XglInt xoff, XglInt yoff, XglInt zoff,
                                    XglSizei w, XglSizei h, XglSizei d, XglEnum format, XglSizei imageSize, const void *data);
    void (*TexImage2DMultisample)(XglEnum target, XglSizei samples, XglEnum internalformat,
                                  XglSizei w, XglSizei h, XglBoolean fixedsamplelocations);
    void (*TexStorage2DMultisample)(XglEnum target, XglSizei samples, XglEnum internalformat,
                                    XglSizei w, XglSizei h, XglBoolean fixedsamplelocations);
    void (*GenerateMipmap)(XglEnum target);
    void (*BindImageTexture)(XglUint unit, XglUint texture, XglInt level, XglBoolean layered,
                             XglInt layer, XglEnum access, XglEnum format);

    void (*GenSamplers)(XglSizei count, XglUint *samplers);
    void (*DeleteSamplers)(XglSizei count, const XglUint *samplers);
    void (*BindSampler)(XglUint unit, XglUint sampler);
    void (*SamplerParameteri)(XglUint sampler, XglEnum pname, XglInt param);
    void (*SamplerParameterf)(XglUint sampler, XglEnum pname, XglFloat param);

    void (*GenRenderbuffers)(XglSizei n, XglUint *renderbuffers);
    void (*DeleteRenderbuffers)(XglSizei n, const XglUint *renderbuffers);
    void (*BindRenderbuffer)(XglEnum target, XglUint renderbuffer);
    void (*RenderbufferStorage)(XglEnum target, XglEnum internalformat, XglSizei w, XglSizei h);
    void (*RenderbufferStorageMultisample)(XglEnum target, XglSizei samples, XglEnum internalformat, XglSizei w, XglSizei h);

    void (*GenFramebuffers)(XglSizei n, XglUint *framebuffers);
    void (*DeleteFramebuffers)(XglSizei n, const XglUint *framebuffers);
    void (*BindFramebuffer)(XglEnum target, XglUint framebuffer);
    void (*FramebufferTexture2D)(XglEnum target, XglEnum attachment, XglEnum textarget, XglUint texture, XglInt level);
    void (*FramebufferTextureLayer)(XglEnum target, XglEnum attachment, XglUint texture, XglInt level, XglInt layer);
    void (*FramebufferRenderbuffer)(XglEnum target, XglEnum attachment, XglEnum rbtarget, XglUint renderbuffer);
    XglEnum (*CheckFramebufferStatus)(XglEnum target);
    void (*DrawBuffers)(XglSizei n, const XglEnum *bufs);
    void (*ReadBuffer)(XglEnum src);
    void (*BlitFramebuffer)(XglInt sx0, XglInt sy0, XglInt sx1, XglInt sy1,
                            XglInt dx0, XglInt dy0, XglInt dx1, XglInt dy1,
                            XglBitfield mask, XglEnum filter);
    void (*ReadPixels)(XglInt x, XglInt y, XglSizei w, XglSizei h, XglEnum format, XglEnum type, void *pixels);
    void (*InvalidateFramebuffer)(XglEnum target, XglSizei numAttachments, const XglEnum *attachments);

    void (*GenVertexArrays)(XglSizei n, XglUint *arrays);
    void (*DeleteVertexArrays)(XglSizei n, const XglUint *arrays);
    void (*BindVertexArray)(XglUint array);
    void (*EnableVertexAttribArray)(XglUint index);
    void (*DisableVertexAttribArray)(XglUint index);
    void (*VertexAttribPointer)(XglUint index, XglInt size, XglEnum type, XglBoolean normalized, XglSizei stride, const void *pointer);
    void (*VertexAttribIPointer)(XglUint index, XglInt size, XglEnum type, XglSizei stride, const void *pointer);
    void (*VertexAttribDivisor)(XglUint index, XglUint divisor);

    void (*DrawArrays)(XglEnum mode, XglInt first, XglSizei count);
    void (*DrawArraysInstanced)(XglEnum mode, XglInt first, XglSizei count, XglSizei instancecount);
    void (*DrawElements)(XglEnum mode, XglSizei count, XglEnum type, const void *indices);
    void (*DrawElementsInstanced)(XglEnum mode, XglSizei count, XglEnum type, const void *indices, XglSizei instancecount);
    void (*DrawElementsBaseVertex)(XglEnum mode, XglSizei count, XglEnum type, const void *indices, XglInt basevertex);
    void (*DrawElementsInstancedBaseVertex)(XglEnum mode, XglSizei count, XglEnum type, const void *indices, XglSizei instancecount, XglInt basevertex);

    XglUint (*CreateShader)(XglEnum type);
    void (*ShaderSource)(XglUint shader, XglSizei count, const XglChar *const *string, const XglInt *length);
    void (*CompileShader)(XglUint shader);
    void (*GetShaderiv)(XglUint shader, XglEnum pname, XglInt *params);
    void (*GetShaderInfoLog)(XglUint shader, XglSizei maxLength, XglSizei *length, XglChar *infoLog);
    void (*DeleteShader)(XglUint shader);

    XglUint (*CreateProgram)(void);
    void (*AttachShader)(XglUint program, XglUint shader);
    void (*BindAttribLocation)(XglUint program, XglUint index, const XglChar *name);
    void (*BindFragDataLocation)(XglUint program, XglUint colorNumber, const XglChar *name);
    void (*TransformFeedbackVaryings)(XglUint program, XglSizei count, const XglChar *const *varyings, XglEnum bufferMode);
    void (*LinkProgram)(XglUint program);
    void (*GetProgramiv)(XglUint program, XglEnum pname, XglInt *params);
    void (*GetProgramInfoLog)(XglUint program, XglSizei maxLength, XglSizei *length, XglChar *infoLog);
    void (*UseProgram)(XglUint program);
    void (*DeleteProgram)(XglUint program);
    XglInt (*GetUniformLocation)(XglUint program, const XglChar *name);
    void (*Uniform1i)(XglInt location, XglInt v0);
    XglUint (*GetUniformBlockIndex)(XglUint program, const XglChar *uniformBlockName);
    void (*UniformBlockBinding)(XglUint program, XglUint uniformBlockIndex, XglUint uniformBlockBinding);
    XglUint (*GetProgramResourceIndex)(XglUint program, XglEnum programInterface, const XglChar *name);
    void (*ShaderStorageBlockBinding)(XglUint program, XglUint storageBlockIndex, XglUint storageBlockBinding);

    void (*BeginTransformFeedback)(XglEnum primitiveMode);
    void (*EndTransformFeedback)(void);

    void (*GenQueries)(XglSizei n, XglUint *ids);
    void (*DeleteQueries)(XglSizei n, const XglUint *ids);
    void (*BeginQuery)(XglEnum target, XglUint id);
    void (*EndQuery)(XglEnum target);
    void (*QueryCounter)(XglUint id, XglEnum target);
    void (*GetQueryObjectuiv)(XglUint id, XglEnum pname, XglUint *params);
    void (*GetQueryObjectui64v)(XglUint id, XglEnum pname, XglUint64 *params);

    void (*DispatchCompute)(XglUint num_groups_x, XglUint num_groups_y, XglUint num_groups_z);
    void (*MemoryBarrier)(XglBitfield barriers);
} XglProcs;

typedef void *(*XglGetProcFn)(void *loader_ctx, const char *name);

typedef struct XglHostHooks {
    void *host_ctx;
    bool  is_gles;
    bool  has_bgra;
    bool  supports_iosurface;
    bool  supports_dmabuf;

    bool      (*make_current)(void *host_ctx);
    void      (*destroy_host)(void *host_ctx, const X3dAllocator *alloc);
    X3dStatus (*create_shareable_surface)(void *host_ctx, uint32_t width, uint32_t height,
                                          X3dTextureFormat fmt, void **out_surface, uint32_t *out_stride);
    void      (*write_shareable_surface)(void *host_ctx, void *surface, uint32_t x, uint32_t y,
                                         uint32_t w, uint32_t h, uint32_t bpp,
                                         const void *pixels, uint32_t src_bpr);
    void      (*read_shareable_surface)(void *host_ctx, void *surface, uint32_t x, uint32_t y,
                                        uint32_t w, uint32_t h, uint32_t bpp,
                                        void *dst_pixels, uint32_t dst_bpr);
    X3dStatus (*export_surface)(void *host_ctx, X3dTexture *tex, void *surface, uint32_t stride,
                                X3dExternalSurfaceDesc *out_desc);
    X3dStatus (*import_surface)(void *host_ctx, const X3dAllocator *alloc,
                                const X3dExternalSurfaceDesc *desc,
                                XglUint *out_gl_tex, bool *out_owned_gl_tex,
                                void **out_surface, uint32_t *out_stride,
                                uint8_t **out_initial_pixels, size_t *out_initial_bytes,
                                uint32_t *out_w, uint32_t *out_h, X3dTextureFormat *out_fmt);
    void      (*release_surface)(void *host_ctx, void *surface);
} XglHostHooks;

/* =========================================================================
 * RHI Resource & State Shadowing Data Structures
 * ========================================================================= */

struct X3dBuffer {
    XglUint  gl_id;
    uint64_t byte_size;
    uint64_t alloc_size;
    uint32_t usage;
};

struct X3dTexture {
    XglUint        gl_id;
    XglEnum        gl_target;
    XglEnum        internal_fmt;
    XglEnum        ext_fmt;
    XglEnum        ext_type;
    bool           is_rbo;
    bool           owned;
    bool           need_bgra_swizzle;
    bool           is_integer;
    X3dTextureDesc desc;
    int32_t        cur_base_level;
    int32_t        cur_max_level;
    void          *ext_surface;
    uint32_t       ext_stride;
    bool           ext_dirty_from_gpu;
};

struct X3dSampler {
    XglUint        gl_id;
    X3dSamplerDesc desc;
};

typedef struct {
    char     name[128];
    uint32_t group;
    uint32_t binding;
    bool     is_storage;
} XglReflBlock;

typedef struct {
    char    name[128];
    int32_t texture_slot;
    uint32_t array_size;
} XglReflSampler;

typedef struct {
    char    name[128];
    int32_t location;
    bool    is_int;
} XglReflVar;

struct X3dShader {
    X3dShaderStage  stage;
    XglUint         gl_id;
    uint64_t        hash;
    uint32_t        workgroup_size[3];
    uint32_t        input_count;
    XglReflVar     *inputs;
    uint32_t        output_count;
    XglReflVar     *outputs;
    uint32_t        block_count;
    XglReflBlock   *blocks;
    uint32_t        sampler_count;
    XglReflSampler *samplers;
    uint32_t        xfb_count;
    char          **xfb_names;
};

struct X3dRenderPipeline {
    XglUint               gl_prog;
    bool                  owns_prog;
    XglEnum               prim_mode;
    XglEnum               xfb_prim_mode;
    bool                  has_xfb;
    uint32_t              vb_count;
    X3dVertexBufferLayout vbs[X3D_MAX_VERTEX_BUFFERS];
    uint32_t              va_count;
    X3dVertexAttr         vas[X3D_MAX_VERTEX_ATTRIBS];
    bool                  va_force_int[X3D_MAX_VERTEX_ATTRIBS];
    X3dCullMode           cull_mode;
    X3dFrontFace          front_face;
    bool                  depth_bias_enable;
    float                 depth_bias_constant;
    float                 depth_bias_slope;
    bool                  depth_test_enable;
    bool                  depth_write_enable;
    X3dCompareFunc        depth_compare;
    bool                  stencil_test_enable;
    X3dStencilFaceState   stencil_front;
    X3dStencilFaceState   stencil_back;
    uint32_t              stencil_read_mask;
    uint32_t              stencil_write_mask;
    bool                  alpha_to_coverage;
    uint32_t              color_target_count;
    X3dColorTargetState   color_targets[X3D_MAX_COLOR_ATTACHMENTS];
};

struct X3dComputePipeline {
    XglUint  gl_prog;
    bool     owns_prog;
    uint32_t workgroup_size[3];
};

struct X3dQuerySet {
    X3dQueryType type;
    uint32_t     count;
    XglEnum      gl_target;
    XglUint     *gl_ids;
    bool        *written;
};

typedef struct {
    bool     occupied;
    uint64_t vs_hash;
    uint64_t fs_hash;
    uint64_t xfb_hash;
    XglUint  gl_prog;
} XglProgCacheEntry;

typedef struct {
    X3dTexture *src;
    uint32_t    src_mip;
    uint32_t    src_slice;
    X3dTexture *dst;
    uint32_t    dst_mip;
    uint32_t    dst_slice;
} XglPassResolve;

typedef struct {
    XglProcs           gl;
    XglHostHooks       host;
    X3dDeviceCaps      caps;
    X3dDeviceStats     stats;
    bool               enable_validation;
    int                ver_major;
    int                ver_minor;
    bool               has_bptc;
    bool               has_base_vertex;

    /* Built-in FBOs, VAO, default samplers & 1x1 dummy texture */
    XglUint            pass_fbo;
    XglUint            scratch_read_fbo;
    XglUint            scratch_draw_fbo;
    XglUint            main_vao;
    XglUint            smp_linear_clamp;
    XglUint            smp_nearest_clamp;
    XglUint            dummy_tex_2d;

    /* Dynamic UBO ring buffer for inline_uniform_data (binding 0) */
    XglUint            ring_ubo;
    size_t             ring_cap;
    size_t             ring_offset;
    uint32_t           ubo_align;

    /* Program hash cache (backed by dev->alloc) */
    XglProgCacheEntry *prog_cache;
    uint32_t           prog_cache_count;
    uint32_t           prog_cache_cap;

    /* Command & pass state */
    bool               in_commands;
    bool               in_render_pass;
    bool               in_compute_pass;
    uint32_t           pass_w;
    uint32_t           pass_h;
    uint32_t           pass_color_count;
    bool               pass_has_depth;
    bool               pass_has_stencil;
    bool               scissor_empty;
    uint32_t           prev_fbo_colors;
    bool               prev_fbo_depth;
    bool               prev_fbo_stencil;

    uint32_t           resolve_count;
    XglPassResolve     resolves[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t           dirty_surf_count;
    X3dTexture        *dirty_surfs[X3D_MAX_COLOR_ATTACHMENTS];

    X3dRenderPipeline *bound_rpipe;
    X3dComputePipeline *bound_cpipe;
    X3dBuffer         *bound_vbs[X3D_MAX_VERTEX_BUFFERS];
    uint64_t           bound_vb_offsets[X3D_MAX_VERTEX_BUFFERS];
    X3dBuffer         *bound_ibuf;
    uint64_t           bound_ibuf_offset;
    X3dIndexFormat     bound_ifmt;
    X3dBuffer         *bound_xfb_buf;
    uint64_t           bound_xfb_offset;
    uint64_t           bound_xfb_size;
    X3dQuerySet       *active_occlusion_qs;
    X3dQuerySet       *running_query_qs;

    /* Dynamic state values */
    float              blend_const[4];
    uint32_t           stencil_front_ref;
    uint32_t           stencil_back_ref;

    /* Shadowed GL hardware state */
    XglUint            cur_prog;
    XglUint            cur_vao;
    uint32_t           enabled_attrib_mask;
    uint32_t           cur_active_unit;
    XglUint            bound_tex[16];
    XglEnum            bound_tex_target[16];
    XglUint            bound_smp[16];
    int                sh_depth_test;
    int                sh_depth_write;
    XglEnum            sh_depth_func;
    int                sh_cull_enable;
    XglEnum            sh_cull_mode;
    XglEnum            sh_front_face;
    int                sh_blend_enable;
    int                sh_scissor_enable;
    int                sh_poly_offset;
    int                sh_alpha_to_cov;
    uint8_t            sh_color_mask;
} X3dGlImpl;

/* =========================================================================
 * Dynamic Symbol Loader, Extension Probing & Format/Enum Mapping
 * ========================================================================= */

static bool xgl_load_procs(XglProcs *p, XglGetProcFn gp, void *lctx, bool is_gles)
{
    memset(p, 0, sizeof(*p));
#define XGL_REQ(fn) do { \
    void *sym = gp(lctx, "gl" #fn); \
    if (!sym) return false; \
    memcpy(&p->fn, &sym, sizeof(sym)); \
} while (0)
#define XGL_OPT(fn) do { \
    void *sym = gp(lctx, "gl" #fn); \
    if (sym) memcpy(&p->fn, &sym, sizeof(sym)); \
} while (0)

    XGL_REQ(GetError); XGL_REQ(GetString); XGL_OPT(GetStringi);
    XGL_REQ(GetIntegerv); XGL_OPT(GetInteger64v); XGL_OPT(GetIntegeri_v); XGL_REQ(GetFloatv);
    XGL_REQ(Enable); XGL_REQ(Disable); XGL_REQ(Viewport);
    XGL_OPT(DepthRange); XGL_OPT(DepthRangef);
    XGL_REQ(Scissor); XGL_REQ(ColorMask); XGL_OPT(ColorMaski);
    XGL_REQ(DepthMask); XGL_REQ(DepthFunc);
    XGL_REQ(StencilMask); XGL_REQ(StencilMaskSeparate);
    XGL_REQ(StencilFuncSeparate); XGL_REQ(StencilOpSeparate);
    XGL_REQ(BlendColor); XGL_REQ(BlendEquationSeparate); XGL_OPT(BlendEquationSeparatei);
    XGL_REQ(BlendFuncSeparate); XGL_OPT(BlendFuncSeparatei);
    XGL_OPT(Enablei); XGL_OPT(Disablei);
    XGL_REQ(CullFace); XGL_REQ(FrontFace); XGL_REQ(PolygonOffset);
    XGL_REQ(PixelStorei);
    XGL_REQ(ClearBufferfv); XGL_REQ(ClearBufferiv); XGL_REQ(ClearBufferuiv);
    XGL_REQ(Flush); XGL_REQ(Finish);

    XGL_REQ(GenBuffers); XGL_REQ(DeleteBuffers); XGL_REQ(BindBuffer);
    XGL_REQ(BindBufferBase); XGL_REQ(BindBufferRange);
    XGL_REQ(BufferData); XGL_REQ(BufferSubData); XGL_REQ(CopyBufferSubData);
    XGL_OPT(GetBufferSubData); XGL_REQ(MapBufferRange); XGL_REQ(UnmapBuffer);

    XGL_REQ(GenTextures); XGL_REQ(DeleteTextures); XGL_REQ(ActiveTexture);
    XGL_REQ(BindTexture); XGL_REQ(TexParameteri);
    XGL_REQ(TexImage2D); XGL_REQ(TexSubImage2D);
    XGL_REQ(TexImage3D); XGL_REQ(TexSubImage3D);
    XGL_REQ(CompressedTexImage2D); XGL_REQ(CompressedTexSubImage2D);
    XGL_REQ(CompressedTexImage3D); XGL_REQ(CompressedTexSubImage3D);
    XGL_OPT(TexImage2DMultisample); XGL_OPT(TexStorage2DMultisample);
    XGL_REQ(GenerateMipmap); XGL_OPT(BindImageTexture);

    XGL_REQ(GenSamplers); XGL_REQ(DeleteSamplers); XGL_REQ(BindSampler);
    XGL_REQ(SamplerParameteri); XGL_REQ(SamplerParameterf);

    XGL_REQ(GenRenderbuffers); XGL_REQ(DeleteRenderbuffers); XGL_REQ(BindRenderbuffer);
    XGL_REQ(RenderbufferStorage); XGL_REQ(RenderbufferStorageMultisample);

    XGL_REQ(GenFramebuffers); XGL_REQ(DeleteFramebuffers); XGL_REQ(BindFramebuffer);
    XGL_REQ(FramebufferTexture2D); XGL_REQ(FramebufferTextureLayer); XGL_REQ(FramebufferRenderbuffer);
    XGL_REQ(CheckFramebufferStatus); XGL_REQ(DrawBuffers); XGL_REQ(ReadBuffer);
    XGL_REQ(BlitFramebuffer); XGL_REQ(ReadPixels); XGL_OPT(InvalidateFramebuffer);

    XGL_REQ(GenVertexArrays); XGL_REQ(DeleteVertexArrays); XGL_REQ(BindVertexArray);
    XGL_REQ(EnableVertexAttribArray); XGL_REQ(DisableVertexAttribArray);
    XGL_REQ(VertexAttribPointer); XGL_REQ(VertexAttribIPointer); XGL_REQ(VertexAttribDivisor);

    XGL_REQ(DrawArrays); XGL_REQ(DrawArraysInstanced);
    XGL_REQ(DrawElements); XGL_REQ(DrawElementsInstanced);
    XGL_OPT(DrawElementsBaseVertex); XGL_OPT(DrawElementsInstancedBaseVertex);

    XGL_REQ(CreateShader); XGL_REQ(ShaderSource); XGL_REQ(CompileShader);
    XGL_REQ(GetShaderiv); XGL_REQ(GetShaderInfoLog); XGL_REQ(DeleteShader);

    XGL_REQ(CreateProgram); XGL_REQ(AttachShader); XGL_REQ(BindAttribLocation);
    XGL_OPT(BindFragDataLocation); XGL_REQ(TransformFeedbackVaryings);
    XGL_REQ(LinkProgram); XGL_REQ(GetProgramiv); XGL_REQ(GetProgramInfoLog);
    XGL_REQ(UseProgram); XGL_REQ(DeleteProgram);
    XGL_REQ(GetUniformLocation); XGL_REQ(Uniform1i);
    XGL_REQ(GetUniformBlockIndex); XGL_REQ(UniformBlockBinding);
    XGL_OPT(GetProgramResourceIndex); XGL_OPT(ShaderStorageBlockBinding);

    XGL_REQ(BeginTransformFeedback); XGL_REQ(EndTransformFeedback);

    XGL_REQ(GenQueries); XGL_REQ(DeleteQueries);
    XGL_REQ(BeginQuery); XGL_REQ(EndQuery); XGL_OPT(QueryCounter);
    XGL_REQ(GetQueryObjectuiv); XGL_OPT(GetQueryObjectui64v);

    XGL_OPT(DispatchCompute); XGL_OPT(MemoryBarrier);

#undef XGL_REQ
#undef XGL_OPT

    if (is_gles) {
        if (!p->DrawElementsBaseVertex) {
            void *s1 = gp(lctx, "glDrawElementsBaseVertexOES");
            if (!s1) s1 = gp(lctx, "glDrawElementsBaseVertexEXT");
            if (s1) memcpy(&p->DrawElementsBaseVertex, &s1, sizeof(s1));
        }
        if (!p->DrawElementsInstancedBaseVertex) {
            void *s2 = gp(lctx, "glDrawElementsInstancedBaseVertexOES");
            if (!s2) s2 = gp(lctx, "glDrawElementsInstancedBaseVertexEXT");
            if (s2) memcpy(&p->DrawElementsInstancedBaseVertex, &s2, sizeof(s2));
        }
        if (!p->QueryCounter) {
            void *s3 = gp(lctx, "glQueryCounterEXT");
            if (s3) memcpy(&p->QueryCounter, &s3, sizeof(s3));
        }
        if (!p->GetQueryObjectui64v) {
            void *s4 = gp(lctx, "glGetQueryObjectui64vEXT");
            if (s4) memcpy(&p->GetQueryObjectui64v, &s4, sizeof(s4));
        }
    }
    return (p->DepthRange != NULL || p->DepthRangef != NULL);
}

static bool xgl_has_ext(const X3dGlImpl *g, const char *ext)
{
    if (!g || !ext || !ext[0]) return false;
    size_t elen = strlen(ext);
    if (g->gl.GetStringi) {
        XglInt n = 0;
        g->gl.GetIntegerv(XGL_NUM_EXTENSIONS, &n);
        (void)g->gl.GetError();
        for (XglInt i = 0; i < n; ++i) {
            const char *s = (const char *)g->gl.GetStringi(XGL_EXTENSIONS, (XglUint)i);
            if (s && strcmp(s, ext) == 0) return true;
        }
        if (n > 0) return false;
    }
    const char *all = (const char *)g->gl.GetString(XGL_EXTENSIONS);
    (void)g->gl.GetError();
    if (!all) return false;
    const char *p = all;
    while ((p = strstr(p, ext)) != NULL) {
        bool start_ok = (p == all || p[-1] == ' ');
        bool end_ok   = (p[elen] == '\0' || p[elen] == ' ');
        if (start_ok && end_ok) return true;
        p += elen;
    }
    return false;
}

static uint32_t xgl_mip_dim(uint32_t base, uint32_t mip)
{
    uint32_t v = base >> (mip < 31u ? mip : 31u);
    return v ? v : 1u;
}

static bool xgl_fmt_is_compressed(X3dTextureFormat fmt, uint32_t *out_bw, uint32_t *out_bh, uint32_t *out_bbytes)
{
    switch (fmt) {
        case X3D_FMT_BC1_RGBA_UNORM:
        case X3D_FMT_BC1_RGBA_UNORM_SRGB:
        case X3D_FMT_ETC2_RGB8_UNORM:
        case X3D_FMT_ETC2_RGB8_UNORM_SRGB:
            if (out_bw) *out_bw = 4u;
            if (out_bh) *out_bh = 4u;
            if (out_bbytes) *out_bbytes = 8u;
            return true;
        case X3D_FMT_BC2_RGBA_UNORM:
        case X3D_FMT_BC3_RGBA_UNORM:
        case X3D_FMT_BC7_RGBA_UNORM:
        case X3D_FMT_ETC2_RGBA8_UNORM:
        case X3D_FMT_ETC2_RGBA8_UNORM_SRGB:
        case X3D_FMT_ASTC_4X4_UNORM:
        case X3D_FMT_ASTC_4X4_UNORM_SRGB:
            if (out_bw) *out_bw = 4u;
            if (out_bh) *out_bh = 4u;
            if (out_bbytes) *out_bbytes = 16u;
            return true;
        default:
            return false;
    }
}

static bool xgl_map_format(const X3dGlImpl *g, X3dTextureFormat fmt,
                           XglEnum *out_ifmt, XglEnum *out_efmt, XglEnum *out_etype,
                           bool *out_bgra_swizzle, bool *out_is_int)
{
    XglEnum ifmt = 0u, efmt = 0u, etype = 0u;
    bool swiz = false, is_int = false;
    switch (fmt) {
        case X3D_FMT_R8_UNORM:         ifmt = XGL_R8;         efmt = XGL_RED;          etype = XGL_UNSIGNED_BYTE; break;
        case X3D_FMT_R8_SNORM:         ifmt = XGL_R8_SNORM;   efmt = XGL_RED;          etype = XGL_BYTE; break;
        case X3D_FMT_R8_UINT:          ifmt = XGL_R8UI;       efmt = XGL_RED_INTEGER;  etype = XGL_UNSIGNED_BYTE; is_int = true; break;
        case X3D_FMT_R8_SINT:          ifmt = XGL_R8I;        efmt = XGL_RED_INTEGER;  etype = XGL_BYTE; is_int = true; break;
        case X3D_FMT_R16_UINT:         ifmt = XGL_R16UI;      efmt = XGL_RED_INTEGER;  etype = XGL_UNSIGNED_SHORT; is_int = true; break;
        case X3D_FMT_R16_SINT:         ifmt = XGL_R16I;       efmt = XGL_RED_INTEGER;  etype = XGL_SHORT; is_int = true; break;
        case X3D_FMT_R16_FLOAT:        ifmt = XGL_R16F;       efmt = XGL_RED;          etype = XGL_HALF_FLOAT; break;
        case X3D_FMT_RG8_UNORM:        ifmt = XGL_RG8;        efmt = XGL_RG;           etype = XGL_UNSIGNED_BYTE; break;
        case X3D_FMT_RG8_SNORM:        ifmt = XGL_RG8_SNORM;  efmt = XGL_RG;           etype = XGL_BYTE; break;
        case X3D_FMT_RG8_UINT:         ifmt = XGL_RG8UI;      efmt = XGL_RG_INTEGER;   etype = XGL_UNSIGNED_BYTE; is_int = true; break;
        case X3D_FMT_RG8_SINT:         ifmt = XGL_RG8I;       efmt = XGL_RG_INTEGER;   etype = XGL_BYTE; is_int = true; break;
        case X3D_FMT_R32_FLOAT:        ifmt = XGL_R32F;       efmt = XGL_RED;          etype = XGL_FLOAT; break;
        case X3D_FMT_R32_UINT:         ifmt = XGL_R32UI;      efmt = XGL_RED_INTEGER;  etype = XGL_UNSIGNED_INT; is_int = true; break;
        case X3D_FMT_R32_SINT:         ifmt = XGL_R32I;       efmt = XGL_RED_INTEGER;  etype = XGL_INT; is_int = true; break;
        case X3D_FMT_RG16_UINT:        ifmt = XGL_RG16UI;     efmt = XGL_RG_INTEGER;   etype = XGL_UNSIGNED_SHORT; is_int = true; break;
        case X3D_FMT_RG16_SINT:        ifmt = XGL_RG16I;      efmt = XGL_RG_INTEGER;   etype = XGL_SHORT; is_int = true; break;
        case X3D_FMT_RG16_FLOAT:       ifmt = XGL_RG16F;      efmt = XGL_RG;           etype = XGL_HALF_FLOAT; break;
        case X3D_FMT_RGBA8_UNORM:      ifmt = XGL_RGBA8;      efmt = XGL_RGBA;         etype = XGL_UNSIGNED_BYTE; break;
        case X3D_FMT_RGBA8_UNORM_SRGB: ifmt = XGL_SRGB8_ALPHA8; efmt = XGL_RGBA;       etype = XGL_UNSIGNED_BYTE; break;
        case X3D_FMT_RGBA8_SNORM:      ifmt = XGL_RGBA8_SNORM; efmt = XGL_RGBA;        etype = XGL_BYTE; break;
        case X3D_FMT_RGBA8_UINT:       ifmt = XGL_RGBA8UI;    efmt = XGL_RGBA_INTEGER; etype = XGL_UNSIGNED_BYTE; is_int = true; break;
        case X3D_FMT_RGBA8_SINT:       ifmt = XGL_RGBA8I;     efmt = XGL_RGBA_INTEGER; etype = XGL_BYTE; is_int = true; break;
        case X3D_FMT_BGRA8_UNORM:
            ifmt = XGL_RGBA8;
            efmt = g->host.has_bgra ? XGL_BGRA : XGL_RGBA;
            etype = XGL_UNSIGNED_BYTE;
            swiz = !g->host.has_bgra;
            break;
        case X3D_FMT_BGRA8_UNORM_SRGB:
            ifmt = XGL_SRGB8_ALPHA8;
            efmt = g->host.has_bgra ? XGL_BGRA : XGL_RGBA;
            etype = XGL_UNSIGNED_BYTE;
            swiz = !g->host.has_bgra;
            break;
        case X3D_FMT_RGB10A2_UNORM:    ifmt = XGL_RGB10_A2;   efmt = XGL_RGBA;         etype = XGL_UNSIGNED_INT_2_10_10_10_REV; break;
        case X3D_FMT_RGB10A2_UINT:     ifmt = XGL_RGB10_A2UI; efmt = XGL_RGBA_INTEGER; etype = XGL_UNSIGNED_INT_2_10_10_10_REV; is_int = true; break;
        case X3D_FMT_RG11B10_UFLOAT:   ifmt = XGL_R11F_G11F_B10F; efmt = XGL_RGB;      etype = XGL_UNSIGNED_INT_10F_11F_11F_REV; break;
        case X3D_FMT_RGB9E5_UFLOAT:    ifmt = XGL_RGB9_E5;    efmt = XGL_RGB;          etype = XGL_UNSIGNED_INT_5_9_9_9_REV; break;
        case X3D_FMT_RG32_FLOAT:       ifmt = XGL_RG32F;      efmt = XGL_RG;           etype = XGL_FLOAT; break;
        case X3D_FMT_RG32_UINT:        ifmt = XGL_RG32UI;     efmt = XGL_RG_INTEGER;   etype = XGL_UNSIGNED_INT; is_int = true; break;
        case X3D_FMT_RG32_SINT:        ifmt = XGL_RG32I;      efmt = XGL_RG_INTEGER;   etype = XGL_INT; is_int = true; break;
        case X3D_FMT_RGBA16_UINT:      ifmt = XGL_RGBA16UI;   efmt = XGL_RGBA_INTEGER; etype = XGL_UNSIGNED_SHORT; is_int = true; break;
        case X3D_FMT_RGBA16_SINT:      ifmt = XGL_RGBA16I;    efmt = XGL_RGBA_INTEGER; etype = XGL_SHORT; is_int = true; break;
        case X3D_FMT_RGBA16_FLOAT:     ifmt = XGL_RGBA16F;    efmt = XGL_RGBA;         etype = XGL_HALF_FLOAT; break;
        case X3D_FMT_RGBA32_FLOAT:     ifmt = XGL_RGBA32F;    efmt = XGL_RGBA;         etype = XGL_FLOAT; break;
        case X3D_FMT_RGBA32_UINT:      ifmt = XGL_RGBA32UI;   efmt = XGL_RGBA_INTEGER; etype = XGL_UNSIGNED_INT; is_int = true; break;
        case X3D_FMT_RGBA32_SINT:      ifmt = XGL_RGBA32I;    efmt = XGL_RGBA_INTEGER; etype = XGL_INT; is_int = true; break;
        case X3D_FMT_DEPTH16_UNORM:    ifmt = XGL_DEPTH_COMPONENT16;  efmt = XGL_DEPTH_COMPONENT; etype = XGL_UNSIGNED_SHORT; break;
        case X3D_FMT_DEPTH24_PLUS:     ifmt = XGL_DEPTH_COMPONENT24;  efmt = XGL_DEPTH_COMPONENT; etype = XGL_UNSIGNED_INT; break;
        case X3D_FMT_DEPTH24_PLUS_STENCIL8:  ifmt = XGL_DEPTH24_STENCIL8;  efmt = XGL_DEPTH_STENCIL; etype = XGL_UNSIGNED_INT_24_8; break;
        case X3D_FMT_DEPTH32_FLOAT:    ifmt = XGL_DEPTH_COMPONENT32F; efmt = XGL_DEPTH_COMPONENT; etype = XGL_FLOAT; break;
        case X3D_FMT_DEPTH32_FLOAT_STENCIL8: ifmt = XGL_DEPTH32F_STENCIL8; efmt = XGL_DEPTH_STENCIL; etype = XGL_FLOAT_32_UNSIGNED_INT_24_8_REV; break;
        case X3D_FMT_STENCIL8:         ifmt = XGL_STENCIL_INDEX8;     efmt = XGL_STENCIL_INDEX;   etype = XGL_UNSIGNED_BYTE; break;
        case X3D_FMT_BC1_RGBA_UNORM:      if (!g->caps.supports_bc_compression) return false; ifmt = XGL_COMPRESSED_RGBA_S3TC_DXT1_EXT; break;
        case X3D_FMT_BC1_RGBA_UNORM_SRGB: if (!g->caps.supports_bc_compression) return false; ifmt = XGL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT; break;
        case X3D_FMT_BC2_RGBA_UNORM:      if (!g->caps.supports_bc_compression) return false; ifmt = XGL_COMPRESSED_RGBA_S3TC_DXT3_EXT; break;
        case X3D_FMT_BC3_RGBA_UNORM:      if (!g->caps.supports_bc_compression) return false; ifmt = XGL_COMPRESSED_RGBA_S3TC_DXT5_EXT; break;
        case X3D_FMT_BC7_RGBA_UNORM:      if (!g->has_bptc) return false; ifmt = XGL_COMPRESSED_RGBA_BPTC_UNORM_EXT; break;
        case X3D_FMT_ETC2_RGB8_UNORM:       if (!g->caps.supports_etc2_compression) return false; ifmt = XGL_COMPRESSED_RGB8_ETC2; break;
        case X3D_FMT_ETC2_RGB8_UNORM_SRGB:  if (!g->caps.supports_etc2_compression) return false; ifmt = XGL_COMPRESSED_SRGB8_ETC2; break;
        case X3D_FMT_ETC2_RGBA8_UNORM:      if (!g->caps.supports_etc2_compression) return false; ifmt = XGL_COMPRESSED_RGBA8_ETC2_EAC; break;
        case X3D_FMT_ETC2_RGBA8_UNORM_SRGB: if (!g->caps.supports_etc2_compression) return false; ifmt = XGL_COMPRESSED_SRGB8_ALPHA8_ETC2_EAC; break;
        case X3D_FMT_ASTC_4X4_UNORM:      if (!g->caps.supports_astc_compression) return false; ifmt = XGL_COMPRESSED_RGBA_ASTC_4x4_KHR; break;
        case X3D_FMT_ASTC_4X4_UNORM_SRGB: if (!g->caps.supports_astc_compression) return false; ifmt = XGL_COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR; break;
        default: return false;
    }
    if (out_ifmt) *out_ifmt = ifmt;
    if (out_efmt) *out_efmt = efmt;
    if (out_etype) *out_etype = etype;
    if (out_bgra_swizzle) *out_bgra_swizzle = swiz;
    if (out_is_int) *out_is_int = is_int;
    return true;
}

static bool xgl_fmt_has_depth(X3dTextureFormat fmt)
{
    return (fmt == X3D_FMT_DEPTH16_UNORM || fmt == X3D_FMT_DEPTH24_PLUS ||
            fmt == X3D_FMT_DEPTH24_PLUS_STENCIL8 || fmt == X3D_FMT_DEPTH32_FLOAT ||
            fmt == X3D_FMT_DEPTH32_FLOAT_STENCIL8);
}

static bool xgl_fmt_has_stencil(X3dTextureFormat fmt)
{
    return (fmt == X3D_FMT_DEPTH24_PLUS_STENCIL8 ||
            fmt == X3D_FMT_DEPTH32_FLOAT_STENCIL8 ||
            fmt == X3D_FMT_STENCIL8);
}

static bool xgl_fmt_is_sint(X3dTextureFormat fmt)
{
    return (fmt == X3D_FMT_R8_SINT || fmt == X3D_FMT_R16_SINT || fmt == X3D_FMT_R32_SINT ||
            fmt == X3D_FMT_RG8_SINT || fmt == X3D_FMT_RG16_SINT || fmt == X3D_FMT_RG32_SINT ||
            fmt == X3D_FMT_RGBA8_SINT || fmt == X3D_FMT_RGBA16_SINT || fmt == X3D_FMT_RGBA32_SINT);
}

static XglEnum xgl_map_cmp(X3dCompareFunc c)
{
    switch (c) {
        case X3D_CMP_NEVER:         return XGL_NEVER;
        case X3D_CMP_LESS:          return XGL_LESS;
        case X3D_CMP_EQUAL:         return XGL_EQUAL;
        case X3D_CMP_LESS_EQUAL:    return XGL_LEQUAL;
        case X3D_CMP_GREATER:       return XGL_GREATER;
        case X3D_CMP_NOT_EQUAL:     return XGL_NOTEQUAL;
        case X3D_CMP_GREATER_EQUAL: return XGL_GEQUAL;
        case X3D_CMP_ALWAYS:        return XGL_ALWAYS;
    }
    return XGL_ALWAYS;
}

static XglEnum xgl_map_stencil_op(X3dStencilOp op)
{
    switch (op) {
        case X3D_STENCIL_KEEP:       return XGL_KEEP;
        case X3D_STENCIL_ZERO:       return XGL_ZERO;
        case X3D_STENCIL_REPLACE:    return XGL_REPLACE;
        case X3D_STENCIL_INCR_CLAMP: return XGL_INCR;
        case X3D_STENCIL_DECR_CLAMP: return XGL_DECR;
        case X3D_STENCIL_INVERT:     return XGL_INVERT;
        case X3D_STENCIL_INCR_WRAP:  return XGL_INCR_WRAP;
        case X3D_STENCIL_DECR_WRAP:  return XGL_DECR_WRAP;
    }
    return XGL_KEEP;
}

static XglEnum xgl_map_blend_factor(X3dBlendFactor f)
{
    switch (f) {
        case X3D_BLEND_ZERO:                return XGL_ZERO;
        case X3D_BLEND_ONE:                 return XGL_ONE;
        case X3D_BLEND_SRC:                 return XGL_SRC_COLOR;
        case X3D_BLEND_ONE_MINUS_SRC:       return XGL_ONE_MINUS_SRC_COLOR;
        case X3D_BLEND_SRC_ALPHA:           return XGL_SRC_ALPHA;
        case X3D_BLEND_ONE_MINUS_SRC_ALPHA: return XGL_ONE_MINUS_SRC_ALPHA;
        case X3D_BLEND_DST:                 return XGL_DST_COLOR;
        case X3D_BLEND_ONE_MINUS_DST:       return XGL_ONE_MINUS_DST_COLOR;
        case X3D_BLEND_DST_ALPHA:           return XGL_DST_ALPHA;
        case X3D_BLEND_ONE_MINUS_DST_ALPHA: return XGL_ONE_MINUS_DST_ALPHA;
        case X3D_BLEND_SRC_ALPHA_SATURATED: return XGL_SRC_ALPHA_SATURATE;
        case X3D_BLEND_CONSTANT:            return XGL_CONSTANT_COLOR;
        case X3D_BLEND_ONE_MINUS_CONSTANT:  return XGL_ONE_MINUS_CONSTANT_COLOR;
    }
    return XGL_ONE;
}

static XglEnum xgl_map_blend_op(X3dBlendOp op)
{
    switch (op) {
        case X3D_BLEND_OP_ADD:              return XGL_FUNC_ADD;
        case X3D_BLEND_OP_SUBTRACT:         return XGL_FUNC_SUBTRACT;
        case X3D_BLEND_OP_REVERSE_SUBTRACT: return XGL_FUNC_REVERSE_SUBTRACT;
        case X3D_BLEND_OP_MIN:              return XGL_MIN;
        case X3D_BLEND_OP_MAX:              return XGL_MAX;
    }
    return XGL_FUNC_ADD;
}

static XglEnum xgl_map_addr(X3dAddressMode mode)
{
    switch (mode) {
        case X3D_ADDRESS_CLAMP_TO_EDGE: return XGL_CLAMP_TO_EDGE;
        case X3D_ADDRESS_REPEAT:        return XGL_REPEAT;
        case X3D_ADDRESS_MIRROR_REPEAT: return XGL_MIRRORED_REPEAT;
    }
    return XGL_CLAMP_TO_EDGE;
}

static bool xgl_map_vert_fmt(X3dVertexFormat fmt, XglInt *out_comps, XglEnum *out_type,
                             XglBoolean *out_norm, bool *out_is_int, uint32_t *out_bytes)
{
    *out_norm = XGL_FALSE;
    *out_is_int = false;
    switch (fmt) {
        case X3D_VERT_FMT_FLOAT32:   *out_comps = 1; *out_type = XGL_FLOAT; *out_bytes = 4u;  return true;
        case X3D_VERT_FMT_FLOAT32X2: *out_comps = 2; *out_type = XGL_FLOAT; *out_bytes = 8u;  return true;
        case X3D_VERT_FMT_FLOAT32X3: *out_comps = 3; *out_type = XGL_FLOAT; *out_bytes = 12u; return true;
        case X3D_VERT_FMT_FLOAT32X4: *out_comps = 4; *out_type = XGL_FLOAT; *out_bytes = 16u; return true;
        case X3D_VERT_FMT_SINT8X2:   *out_comps = 2; *out_type = XGL_BYTE; *out_is_int = true; *out_bytes = 2u; return true;
        case X3D_VERT_FMT_SINT8X4:   *out_comps = 4; *out_type = XGL_BYTE; *out_is_int = true; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_UINT8X2:   *out_comps = 2; *out_type = XGL_UNSIGNED_BYTE; *out_is_int = true; *out_bytes = 2u; return true;
        case X3D_VERT_FMT_UINT8X4:   *out_comps = 4; *out_type = XGL_UNSIGNED_BYTE; *out_is_int = true; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_SNORM8X2:  *out_comps = 2; *out_type = XGL_BYTE; *out_norm = XGL_TRUE; *out_bytes = 2u; return true;
        case X3D_VERT_FMT_SNORM8X4:  *out_comps = 4; *out_type = XGL_BYTE; *out_norm = XGL_TRUE; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_UNORM8X2:  *out_comps = 2; *out_type = XGL_UNSIGNED_BYTE; *out_norm = XGL_TRUE; *out_bytes = 2u; return true;
        case X3D_VERT_FMT_UNORM8X4:  *out_comps = 4; *out_type = XGL_UNSIGNED_BYTE; *out_norm = XGL_TRUE; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_SINT16X2:  *out_comps = 2; *out_type = XGL_SHORT; *out_is_int = true; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_SINT16X4:  *out_comps = 4; *out_type = XGL_SHORT; *out_is_int = true; *out_bytes = 8u; return true;
        case X3D_VERT_FMT_UINT16X2:  *out_comps = 2; *out_type = XGL_UNSIGNED_SHORT; *out_is_int = true; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_UINT16X4:  *out_comps = 4; *out_type = XGL_UNSIGNED_SHORT; *out_is_int = true; *out_bytes = 8u; return true;
        case X3D_VERT_FMT_SNORM16X2: *out_comps = 2; *out_type = XGL_SHORT; *out_norm = XGL_TRUE; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_SNORM16X4: *out_comps = 4; *out_type = XGL_SHORT; *out_norm = XGL_TRUE; *out_bytes = 8u; return true;
        case X3D_VERT_FMT_UNORM16X2: *out_comps = 2; *out_type = XGL_UNSIGNED_SHORT; *out_norm = XGL_TRUE; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_UNORM16X4: *out_comps = 4; *out_type = XGL_UNSIGNED_SHORT; *out_norm = XGL_TRUE; *out_bytes = 8u; return true;
        case X3D_VERT_FMT_SINT32:    *out_comps = 1; *out_type = XGL_INT; *out_is_int = true; *out_bytes = 4u;  return true;
        case X3D_VERT_FMT_SINT32X2:  *out_comps = 2; *out_type = XGL_INT; *out_is_int = true; *out_bytes = 8u;  return true;
        case X3D_VERT_FMT_SINT32X3:  *out_comps = 3; *out_type = XGL_INT; *out_is_int = true; *out_bytes = 12u; return true;
        case X3D_VERT_FMT_SINT32X4:  *out_comps = 4; *out_type = XGL_INT; *out_is_int = true; *out_bytes = 16u; return true;
        case X3D_VERT_FMT_UINT32:    *out_comps = 1; *out_type = XGL_UNSIGNED_INT; *out_is_int = true; *out_bytes = 4u;  return true;
        case X3D_VERT_FMT_UINT32X2:  *out_comps = 2; *out_type = XGL_UNSIGNED_INT; *out_is_int = true; *out_bytes = 8u;  return true;
        case X3D_VERT_FMT_UINT32X3:  *out_comps = 3; *out_type = XGL_UNSIGNED_INT; *out_is_int = true; *out_bytes = 12u; return true;
        case X3D_VERT_FMT_UINT32X4:  *out_comps = 4; *out_type = XGL_UNSIGNED_INT; *out_is_int = true; *out_bytes = 16u; return true;
        case X3D_VERT_FMT_FLOAT16X2: *out_comps = 2; *out_type = XGL_HALF_FLOAT; *out_bytes = 4u; return true;
        case X3D_VERT_FMT_FLOAT16X4: *out_comps = 4; *out_type = XGL_HALF_FLOAT; *out_bytes = 8u; return true;
    }
    return false;
}

static void xgl_swizzle_rb_rows(uint8_t *dst, uint32_t dst_bpr,
                                const uint8_t *src, uint32_t src_bpr,
                                uint32_t w, uint32_t h)
{
    for (uint32_t r = 0u; r < h; ++r) {
        const uint8_t *sp = src + (size_t)r * src_bpr;
        uint8_t *dp = dst + (size_t)r * dst_bpr;
        for (uint32_t c = 0u; c < w; ++c) {
            uint8_t b0 = sp[c * 4u + 0u];
            uint8_t b1 = sp[c * 4u + 1u];
            uint8_t b2 = sp[c * 4u + 2u];
            uint8_t b3 = sp[c * 4u + 3u];
            dp[c * 4u + 0u] = b2;
            dp[c * 4u + 1u] = b1;
            dp[c * 4u + 2u] = b0;
            dp[c * 4u + 3u] = b3;
        }
    }
}

/* =========================================================================
 * Context, State Shadowing, FBO Attachment & Dynamic Ring UBO Helpers
 * ========================================================================= */

static bool xgl_ensure_current(X3dGlImpl *g)
{
    return !g->host.make_current || g->host.make_current(g->host.host_ctx);
}

static void xgl_use_prog(X3dGlImpl *g, XglUint prog)
{
    if (g->cur_prog != prog) {
        g->gl.UseProgram(prog);
        g->cur_prog = prog;
    }
}

static void xgl_set_scissor_en(X3dGlImpl *g, bool en)
{
    int target = en ? 1 : 0;
    if (g->sh_scissor_enable != target) {
        if (en) g->gl.Enable(XGL_SCISSOR_TEST);
        else g->gl.Disable(XGL_SCISSOR_TEST);
        g->sh_scissor_enable = target;
    }
}

static void xgl_bind_unit_tex(X3dGlImpl *g, uint32_t unit, XglEnum target, XglUint tex_id)
{
    if (unit >= 16u) return;
    if (g->cur_active_unit != unit) {
        g->gl.ActiveTexture((XglEnum)(XGL_TEXTURE0 + unit));
        g->cur_active_unit = unit;
    }
    if (g->bound_tex_target[unit] != 0u && g->bound_tex_target[unit] != target && g->bound_tex[unit] != 0u) {
        g->gl.BindTexture(g->bound_tex_target[unit], 0u);
    }
    g->gl.BindTexture(target, tex_id);
    g->bound_tex[unit] = tex_id;
    g->bound_tex_target[unit] = target;
}

static void xgl_fbo_attach(X3dGlImpl *g, XglEnum fb_target, XglEnum att,
                           const X3dTexture *tex, uint32_t mip, uint32_t slice)
{
    if (!tex || !tex->gl_id) {
        g->gl.FramebufferTexture2D(fb_target, att, XGL_TEXTURE_2D, 0u, 0);
        return;
    }
    if (tex->is_rbo) {
        g->gl.FramebufferRenderbuffer(fb_target, att, XGL_RENDERBUFFER, tex->gl_id);
    } else if (tex->desc.dim == X3D_TEX_DIM_RHI_2D) {
        XglEnum tt = (tex->desc.sample_count > 1u) ? XGL_TEXTURE_2D_MULTISAMPLE : XGL_TEXTURE_2D;
        g->gl.FramebufferTexture2D(fb_target, att, tt, tex->gl_id, (XglInt)mip);
    } else if (tex->desc.dim == X3D_TEX_DIM_RHI_CUBE) {
        g->gl.FramebufferTexture2D(fb_target, att,
                                   (XglEnum)(XGL_TEXTURE_CUBE_MAP_POSITIVE_X + (slice % 6u)),
                                   tex->gl_id, (XglInt)mip);
    } else {
        g->gl.FramebufferTextureLayer(fb_target, att, tex->gl_id, (XglInt)mip, (XglInt)slice);
    }
}

static X3dStatus xgl_ring_ubo_upload(X3dGlImpl *g, const void *data, uint32_t bytes,
                                     size_t *out_off, size_t *out_aligned_sz)
{
    uint32_t align = g->ubo_align ? g->ubo_align : 256u;
    size_t asz = ((size_t)bytes + 15u) & ~15u;
    if (asz == 0u) asz = 16u;
    size_t aligned_off = (g->ring_offset + (size_t)align - 1u) & ~((size_t)align - 1u);

    if (aligned_off + asz > g->ring_cap) {
        size_t new_cap = g->ring_cap ? g->ring_cap : (1024u * 1024u);
        while (new_cap < asz * 4u) new_cap *= 2u;
        g->gl.BindBuffer(XGL_UNIFORM_BUFFER, g->ring_ubo);
        /* Orphan previous backing store so driver pipelines in-flight draws without stall */
        g->gl.BufferData(XGL_UNIFORM_BUFFER, (XglSizeiptr)new_cap, NULL, XGL_STREAM_DRAW);
        g->ring_cap = new_cap;
        aligned_off = 0u;
    } else {
        g->gl.BindBuffer(XGL_UNIFORM_BUFFER, g->ring_ubo);
    }

    g->gl.BufferSubData(XGL_UNIFORM_BUFFER, (XglIntptr)aligned_off, (XglSizeiptr)bytes, data);
    g->ring_offset = aligned_off + asz;
    g->stats.ring_bytes_uploaded += bytes;
    *out_off = aligned_off;
    *out_aligned_sz = asz;
    return X3D_OK;
}

static X3dStatus x3d_gl_read_texture(X3dDevice *dev, X3dTexture *tex,
                                     uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                                     uint32_t width, uint32_t height,
                                     void *dst_pixels, uint32_t dst_bytes_per_row);

static void xgl_sync_gpu_to_surface(X3dDevice *dev, X3dTexture *tex)
{
    if (!dev || !dev->impl || !tex || !tex->ext_surface || !tex->ext_dirty_from_gpu) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->host.write_shareable_surface) {
        tex->ext_dirty_from_gpu = false;
        return;
    }
    uint32_t bpp = x3d_format_bytes_per_pixel(tex->desc.format);
    if (!bpp) {
        tex->ext_dirty_from_gpu = false;
        return;
    }
    uint32_t row_bytes = tex->desc.width * bpp;
    size_t total = (size_t)row_bytes * (size_t)tex->desc.height;
    uint8_t *tmp = (uint8_t *)x3d_alloc(&dev->alloc, total);
    if (!tmp) return;

    tex->ext_dirty_from_gpu = false;
    if (x3d_gl_read_texture(dev, tex, 0u, 0u, 0u, 0u,
                            tex->desc.width, tex->desc.height, tmp, row_bytes) == X3D_OK) {
        g->host.write_shareable_surface(g->host.host_ctx, tex->ext_surface,
                                        0u, 0u, tex->desc.width, tex->desc.height, bpp,
                                        tmp, row_bytes);
    }
    x3d_free(&dev->alloc, tmp, total);
}

/* =========================================================================
 * Device Lifecycle, Caps & Stats
 * ========================================================================= */

static void x3d_gl_destroy(X3dDevice *dev)
{
    if (!dev) return;
    X3dAllocator alloc = dev->alloc;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g) {
        if (xgl_ensure_current(g)) {
            if (g->prog_cache) {
                for (uint32_t i = 0u; i < g->prog_cache_cap; ++i) {
                    if (g->prog_cache[i].occupied && g->prog_cache[i].gl_prog) {
                        g->gl.DeleteProgram(g->prog_cache[i].gl_prog);
                    }
                }
            }
            if (g->dummy_tex_2d) g->gl.DeleteTextures(1, &g->dummy_tex_2d);
            if (g->smp_linear_clamp) g->gl.DeleteSamplers(1, &g->smp_linear_clamp);
            if (g->smp_nearest_clamp) g->gl.DeleteSamplers(1, &g->smp_nearest_clamp);
            if (g->ring_ubo) g->gl.DeleteBuffers(1, &g->ring_ubo);
            if (g->pass_fbo) g->gl.DeleteFramebuffers(1, &g->pass_fbo);
            if (g->scratch_read_fbo) g->gl.DeleteFramebuffers(1, &g->scratch_read_fbo);
            if (g->scratch_draw_fbo) g->gl.DeleteFramebuffers(1, &g->scratch_draw_fbo);
            if (g->main_vao) g->gl.DeleteVertexArrays(1, &g->main_vao);
        }
        if (g->prog_cache) {
            x3d_free(&alloc, g->prog_cache, (size_t)g->prog_cache_cap * sizeof(XglProgCacheEntry));
            g->prog_cache = NULL;
        }
        if (g->host.destroy_host) {
            g->host.destroy_host(g->host.host_ctx, &alloc);
        }
        x3d_free(&alloc, g, sizeof(X3dGlImpl));
    }
    x3d_free(&alloc, dev, sizeof(X3dDevice));
}

static X3dStatus x3d_gl_get_caps(X3dDevice *dev, X3dDeviceCaps *out_caps)
{
    if (!dev || !dev->impl || !out_caps) return X3D_ERR_INVALID_ARG;
    const X3dGlImpl *g = (const X3dGlImpl *)dev->impl;
    *out_caps = g->caps;
    return X3D_OK;
}

static void x3d_gl_get_stats(X3dDevice *dev, X3dDeviceStats *out_stats)
{
    if (!dev || !dev->impl || !out_stats) return;
    const X3dGlImpl *g = (const X3dGlImpl *)dev->impl;
    *out_stats = g->stats;
}

static void x3d_gl_reset_stats(X3dDevice *dev)
{
    if (!dev || !dev->impl) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    memset(&g->stats, 0, sizeof(g->stats));
}

/* =========================================================================
 * Buffers (Using GL_COPY_WRITE_BUFFER / GL_COPY_READ_BUFFER to preserve VAO)
 * ========================================================================= */

static X3dStatus x3d_gl_create_buffer(X3dDevice *dev, uint64_t byte_size, uint32_t usage,
                                      const void *initial_data, X3dBuffer **out_buf)
{
    if (!dev || !dev->impl || !out_buf || byte_size == 0u) return X3D_ERR_INVALID_ARG;
    *out_buf = NULL;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    uint64_t alloc_len = (byte_size + 15ULL) & ~15ULL;
    X3dBuffer *b = (X3dBuffer *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dBuffer));
    if (!b) return X3D_ERR_NOMEM;

    XglUint id = 0u;
    g->gl.GenBuffers(1, &id);
    if (!id) {
        x3d_free(&dev->alloc, b, sizeof(X3dBuffer));
        return X3D_ERR_BACKEND;
    }

    XglEnum gl_usage = (usage & (X3D_BUF_MAP_WRITE | X3D_BUF_UNIFORM | X3D_BUF_COPY_DST))
                           ? XGL_DYNAMIC_DRAW : XGL_STATIC_DRAW;
    g->gl.BindBuffer(XGL_COPY_WRITE_BUFFER, id);
    g->gl.BufferData(XGL_COPY_WRITE_BUFFER, (XglSizeiptr)alloc_len, NULL, gl_usage);
    if (initial_data) {
        g->gl.BufferSubData(XGL_COPY_WRITE_BUFFER, 0, (XglSizeiptr)byte_size, initial_data);
    }
    g->gl.BindBuffer(XGL_COPY_WRITE_BUFFER, 0u);

    b->gl_id = id;
    b->byte_size = byte_size;
    b->alloc_size = alloc_len;
    b->usage = usage;
    *out_buf = b;
    return X3D_OK;
}

static void x3d_gl_destroy_buffer(X3dDevice *dev, X3dBuffer *buf)
{
    if (!dev || !buf) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g && buf->gl_id && xgl_ensure_current(g)) {
        for (uint32_t i = 0u; i < X3D_MAX_VERTEX_BUFFERS; ++i) {
            if (g->bound_vbs[i] == buf) g->bound_vbs[i] = NULL;
        }
        if (g->bound_ibuf == buf) g->bound_ibuf = NULL;
        if (g->bound_xfb_buf == buf) g->bound_xfb_buf = NULL;
        g->gl.DeleteBuffers(1, &buf->gl_id);
    }
    x3d_free(&dev->alloc, buf, sizeof(X3dBuffer));
}

static X3dStatus x3d_gl_write_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                                     const void *data, uint64_t bytes)
{
    if (!dev || !dev->impl || !buf || !buf->gl_id || (!data && bytes > 0u)) return X3D_ERR_INVALID_ARG;
    if (offset > buf->byte_size || bytes > buf->byte_size - offset) return X3D_ERR_INVALID_ARG;
    if (bytes == 0u) return X3D_OK;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    g->gl.BindBuffer(XGL_COPY_WRITE_BUFFER, buf->gl_id);
    g->gl.BufferSubData(XGL_COPY_WRITE_BUFFER, (XglIntptr)offset, (XglSizeiptr)bytes, data);
    g->gl.BindBuffer(XGL_COPY_WRITE_BUFFER, 0u);
    return X3D_OK;
}

static X3dStatus x3d_gl_read_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                                    void *dst, uint64_t bytes)
{
    if (!dev || !dev->impl || !buf || !buf->gl_id || (!dst && bytes > 0u)) return X3D_ERR_INVALID_ARG;
    if (offset > buf->byte_size || bytes > buf->byte_size - offset) return X3D_ERR_INVALID_ARG;
    if (bytes == 0u) return X3D_OK;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    if (g->gl.MemoryBarrier) {
        g->gl.MemoryBarrier(XGL_ALL_BARRIER_BITS);
    }
    g->gl.BindBuffer(XGL_COPY_READ_BUFFER, buf->gl_id);
    if (g->gl.GetBufferSubData && !g->host.is_gles) {
        g->gl.GetBufferSubData(XGL_COPY_READ_BUFFER, (XglIntptr)offset, (XglSizeiptr)bytes, dst);
        g->gl.BindBuffer(XGL_COPY_READ_BUFFER, 0u);
        return X3D_OK;
    }
    void *mapped = g->gl.MapBufferRange(XGL_COPY_READ_BUFFER, (XglIntptr)offset,
                                        (XglSizeiptr)bytes, XGL_MAP_READ_BIT);
    if (!mapped) {
        g->gl.BindBuffer(XGL_COPY_READ_BUFFER, 0u);
        return X3D_ERR_BACKEND;
    }
    memcpy(dst, mapped, (size_t)bytes);
    (void)g->gl.UnmapBuffer(XGL_COPY_READ_BUFFER);
    g->gl.BindBuffer(XGL_COPY_READ_BUFFER, 0u);
    return X3D_OK;
}

/* =========================================================================
 * Textures, Mipmaps, Zero-Copy Surfaces & Samplers
 * ========================================================================= */

static X3dStatus x3d_gl_create_texture(X3dDevice *dev, const X3dTextureDesc *desc, X3dTexture **out_tex)
{
    if (!dev || !dev->impl || !desc || !out_tex) return X3D_ERR_INVALID_ARG;
    *out_tex = NULL;
    if (desc->width == 0u || desc->height == 0u) return X3D_ERR_INVALID_ARG;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    XglEnum ifmt = 0u, efmt = 0u, etype = 0u;
    bool swiz = false, is_int = false;
    if (!xgl_map_format(g, desc->format, &ifmt, &efmt, &etype, &swiz, &is_int)) {
        return X3D_ERR_UNSUPPORTED;
    }

    uint32_t samples = desc->sample_count ? desc->sample_count : 1u;
    if (samples != 1u && samples != 4u) return X3D_ERR_UNSUPPORTED;
    if (samples == 4u && !g->caps.supports_msaa_4x) return X3D_ERR_UNSUPPORTED;
    uint32_t mips = desc->mip_level_count ? desc->mip_level_count : 1u;
    if (samples > 1u && (mips > 1u || desc->dim != X3D_TEX_DIM_RHI_2D)) return X3D_ERR_INVALID_ARG;

    uint32_t layers = desc->depth_or_array_layers ? desc->depth_or_array_layers : 1u;
    XglEnum target = XGL_TEXTURE_2D;
    if (desc->dim == X3D_TEX_DIM_RHI_2D) {
        if (desc->width > g->caps.max_texture_2d || desc->height > g->caps.max_texture_2d) return X3D_ERR_LIMIT;
        target = (samples > 1u) ? XGL_TEXTURE_2D_MULTISAMPLE : XGL_TEXTURE_2D;
    } else if (desc->dim == X3D_TEX_DIM_RHI_3D) {
        if (desc->width > g->caps.max_texture_3d || desc->height > g->caps.max_texture_3d ||
            layers > g->caps.max_texture_3d) return X3D_ERR_LIMIT;
        target = XGL_TEXTURE_3D;
    } else if (desc->dim == X3D_TEX_DIM_RHI_CUBE) {
        if (desc->width != desc->height || desc->width > g->caps.max_texture_cube) return X3D_ERR_LIMIT;
        layers = 6u;
        target = XGL_TEXTURE_CUBE_MAP;
    } else if (desc->dim == X3D_TEX_DIM_RHI_2D_ARRAY) {
        if (desc->width > g->caps.max_texture_2d || desc->height > g->caps.max_texture_2d ||
            layers > g->caps.max_array_layers) return X3D_ERR_LIMIT;
        target = XGL_TEXTURE_2D_ARRAY;
    } else {
        return X3D_ERR_INVALID_ARG;
    }

    /* Use Renderbuffer for STENCIL8 or when MSAA sampled texture API is absent (pure GLES 3.0) */
    bool use_rbo = false;
    if (desc->format == X3D_FMT_STENCIL8) {
        if (desc->dim != X3D_TEX_DIM_RHI_2D || mips > 1u || (desc->usage & X3D_TEX_SAMPLED)) {
            return X3D_ERR_UNSUPPORTED;
        }
        use_rbo = true;
    } else if (samples > 1u) {
        bool can_tex_ms = (!g->host.is_gles && g->gl.TexImage2DMultisample != NULL) ||
                          (g->host.is_gles && g->gl.TexStorage2DMultisample != NULL);
        if (!can_tex_ms || (desc->usage & X3D_TEX_SAMPLED) == 0u) {
            use_rbo = true;
        }
    }

    X3dTexture *t = (X3dTexture *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dTexture));
    if (!t) return X3D_ERR_NOMEM;
    t->desc = *desc;
    t->desc.mip_level_count = mips;
    t->desc.sample_count = samples;
    t->desc.depth_or_array_layers = layers;
    t->gl_target = use_rbo ? XGL_RENDERBUFFER : target;
    t->internal_fmt = ifmt;
    t->ext_fmt = efmt;
    t->ext_type = etype;
    t->is_rbo = use_rbo;
    t->owned = true;
    t->need_bgra_swizzle = swiz;
    t->is_integer = is_int;
    t->cur_base_level = 0;
    t->cur_max_level = (int32_t)(mips - 1u);

    (void)g->gl.GetError();
    if (use_rbo) {
        g->gl.GenRenderbuffers(1, &t->gl_id);
        g->gl.BindRenderbuffer(XGL_RENDERBUFFER, t->gl_id);
        if (samples > 1u) {
            g->gl.RenderbufferStorageMultisample(XGL_RENDERBUFFER, (XglSizei)samples, ifmt,
                                                 (XglSizei)desc->width, (XglSizei)desc->height);
        } else {
            g->gl.RenderbufferStorage(XGL_RENDERBUFFER, ifmt,
                                      (XglSizei)desc->width, (XglSizei)desc->height);
        }
        g->gl.BindRenderbuffer(XGL_RENDERBUFFER, 0u);
    } else {
        g->gl.GenTextures(1, &t->gl_id);
        xgl_bind_unit_tex(g, 0u, target, t->gl_id);

        if (samples > 1u) {
            if (!g->host.is_gles && g->gl.TexImage2DMultisample) {
                g->gl.TexImage2DMultisample(XGL_TEXTURE_2D_MULTISAMPLE, (XglSizei)samples, ifmt,
                                            (XglSizei)desc->width, (XglSizei)desc->height, XGL_TRUE);
            } else if (g->gl.TexStorage2DMultisample) {
                g->gl.TexStorage2DMultisample(XGL_TEXTURE_2D_MULTISAMPLE, (XglSizei)samples, ifmt,
                                              (XglSizei)desc->width, (XglSizei)desc->height, XGL_TRUE);
            }
        } else {
            g->gl.TexParameteri(target, XGL_TEXTURE_BASE_LEVEL, 0);
            g->gl.TexParameteri(target, XGL_TEXTURE_MAX_LEVEL, (XglInt)(mips - 1u));
            XglInt def_flt = (is_int || x3d_format_is_depth_stencil(desc->format)) ? (XglInt)XGL_NEAREST : (XglInt)XGL_LINEAR;
            g->gl.TexParameteri(target, XGL_TEXTURE_MIN_FILTER, def_flt);
            g->gl.TexParameteri(target, XGL_TEXTURE_MAG_FILTER, def_flt);
            g->gl.TexParameteri(target, XGL_TEXTURE_WRAP_S, (XglInt)XGL_CLAMP_TO_EDGE);
            g->gl.TexParameteri(target, XGL_TEXTURE_WRAP_T, (XglInt)XGL_CLAMP_TO_EDGE);
            if (target == XGL_TEXTURE_3D || target == XGL_TEXTURE_CUBE_MAP) {
                g->gl.TexParameteri(target, XGL_TEXTURE_WRAP_R, (XglInt)XGL_CLAMP_TO_EDGE);
            }

            uint32_t bw = 1u, bh = 1u, bbytes = 0u;
            bool is_comp = xgl_fmt_is_compressed(desc->format, &bw, &bh, &bbytes);

            for (uint32_t lv = 0u; lv < mips; ++lv) {
                uint32_t mw = xgl_mip_dim(desc->width, lv);
                uint32_t mh = xgl_mip_dim(desc->height, lv);
                uint32_t md = (desc->dim == X3D_TEX_DIM_RHI_3D) ? xgl_mip_dim(layers, lv) : layers;
                if (is_comp) {
                    size_t slice_sz = (size_t)((mw + bw - 1u) / bw) * (size_t)((mh + bh - 1u) / bh) * bbytes;
                    size_t tot_sz = slice_sz * ((target == XGL_TEXTURE_3D || target == XGL_TEXTURE_2D_ARRAY) ? md : 1u);
                    void *zero_blk = x3d_calloc(&dev->alloc, 1u, tot_sz ? tot_sz : 16u);
                    if (!zero_blk) {
                        g->gl.DeleteTextures(1, &t->gl_id);
                        x3d_free(&dev->alloc, t, sizeof(X3dTexture));
                        return X3D_ERR_NOMEM;
                    }
                    if (target == XGL_TEXTURE_2D) {
                        g->gl.CompressedTexImage2D(target, (XglInt)lv, ifmt, (XglSizei)mw, (XglSizei)mh,
                                                   0, (XglSizei)slice_sz, zero_blk);
                    } else if (target == XGL_TEXTURE_CUBE_MAP) {
                        for (uint32_t f = 0u; f < 6u; ++f) {
                            g->gl.CompressedTexImage2D((XglEnum)(XGL_TEXTURE_CUBE_MAP_POSITIVE_X + f),
                                                       (XglInt)lv, ifmt, (XglSizei)mw, (XglSizei)mh,
                                                       0, (XglSizei)slice_sz, zero_blk);
                        }
                    } else {
                        g->gl.CompressedTexImage3D(target, (XglInt)lv, ifmt,
                                                   (XglSizei)mw, (XglSizei)mh, (XglSizei)md,
                                                   0, (XglSizei)tot_sz, zero_blk);
                    }
                    x3d_free(&dev->alloc, zero_blk, tot_sz ? tot_sz : 16u);
                } else if (target == XGL_TEXTURE_2D) {
                    g->gl.TexImage2D(target, (XglInt)lv, (XglInt)ifmt, (XglSizei)mw, (XglSizei)mh,
                                     0, efmt, etype, NULL);
                } else if (target == XGL_TEXTURE_CUBE_MAP) {
                    for (uint32_t f = 0u; f < 6u; ++f) {
                        g->gl.TexImage2D((XglEnum)(XGL_TEXTURE_CUBE_MAP_POSITIVE_X + f), (XglInt)lv,
                                         (XglInt)ifmt, (XglSizei)mw, (XglSizei)mh, 0, efmt, etype, NULL);
                    }
                } else {
                    g->gl.TexImage3D(target, (XglInt)lv, (XglInt)ifmt,
                                     (XglSizei)mw, (XglSizei)mh, (XglSizei)md, 0, efmt, etype, NULL);
                }
            }
        }
        xgl_bind_unit_tex(g, 0u, target, 0u);
    }

    if (g->gl.GetError() != XGL_NO_ERROR || !t->gl_id) {
        if (t->gl_id) {
            if (use_rbo) g->gl.DeleteRenderbuffers(1, &t->gl_id);
            else g->gl.DeleteTextures(1, &t->gl_id);
        }
        x3d_free(&dev->alloc, t, sizeof(X3dTexture));
        return X3D_ERR_BACKEND;
    }

    if ((desc->usage & X3D_TEX_SHAREABLE_SURFACE) &&
        desc->dim == X3D_TEX_DIM_RHI_2D && mips == 1u && samples == 1u &&
        g->host.create_shareable_surface) {
        void *surf = NULL;
        uint32_t stride = 0u;
        if (g->host.create_shareable_surface(g->host.host_ctx, desc->width, desc->height,
                                             desc->format, &surf, &stride) == X3D_OK) {
            t->ext_surface = surf;
            t->ext_stride = stride;
        }
    }

    *out_tex = t;
    return X3D_OK;
}

static void x3d_gl_destroy_texture(X3dDevice *dev, X3dTexture *tex)
{
    if (!dev || !tex) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g && tex->owned && tex->gl_id && xgl_ensure_current(g)) {
        if (tex->is_rbo) {
            g->gl.DeleteRenderbuffers(1, &tex->gl_id);
        } else {
            for (uint32_t u = 0u; u < 16u; ++u) {
                if (g->bound_tex[u] == tex->gl_id) {
                    g->bound_tex[u] = 0u;
                    g->bound_tex_target[u] = 0u;
                }
            }
            g->gl.DeleteTextures(1, &tex->gl_id);
        }
    }
    if (g && tex->ext_surface && g->host.release_surface) {
        g->host.release_surface(g->host.host_ctx, tex->ext_surface);
    }
    x3d_free(&dev->alloc, tex, sizeof(X3dTexture));
}

static X3dStatus x3d_gl_write_texture(X3dDevice *dev, X3dTexture *tex,
                                      uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                                      uint32_t width, uint32_t height, uint32_t depth_or_layers,
                                      const void *pixels, uint32_t bytes_per_row, uint32_t rows_per_image)
{
    if (!dev || !dev->impl || !tex || !tex->gl_id || !pixels) return X3D_ERR_INVALID_ARG;
    if (width == 0u || height == 0u || mip_level >= tex->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (tex->desc.sample_count > 1u || tex->is_rbo) return X3D_ERR_UNSUPPORTED;

    uint32_t mip_w = xgl_mip_dim(tex->desc.width, mip_level);
    uint32_t mip_h = xgl_mip_dim(tex->desc.height, mip_level);
    if (x > mip_w || width > mip_w - x || y > mip_h || height > mip_h - y) return X3D_ERR_INVALID_ARG;

    uint32_t d_or_l = depth_or_layers ? depth_or_layers : 1u;
    if (tex->desc.dim == X3D_TEX_DIM_RHI_3D) {
        uint32_t mip_d = xgl_mip_dim(tex->desc.depth_or_array_layers, mip_level);
        if (z_or_slice > mip_d || d_or_l > mip_d - z_or_slice) return X3D_ERR_INVALID_ARG;
    } else {
        uint32_t max_sl = (tex->desc.dim == X3D_TEX_DIM_RHI_2D) ? 1u : tex->desc.depth_or_array_layers;
        if (z_or_slice > max_sl || d_or_l > max_sl - z_or_slice) return X3D_ERR_INVALID_ARG;
    }

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    uint32_t bw = 1u, bh = 1u, bbytes = 0u;
    if (xgl_fmt_is_compressed(tex->desc.format, &bw, &bh, &bbytes)) {
        uint32_t blocks_w = (width + bw - 1u) / bw;
        uint32_t blocks_h = (height + bh - 1u) / bh;
        uint32_t bpr = bytes_per_row ? bytes_per_row : (blocks_w * bbytes);
        uint32_t rpi = rows_per_image ? rows_per_image : blocks_h;
        size_t slice_sz = (size_t)blocks_w * (size_t)blocks_h * bbytes;
        size_t bpi = (size_t)bpr * (size_t)rpi;

        xgl_bind_unit_tex(g, 0u, tex->gl_target, tex->gl_id);
        const uint8_t *sp = (const uint8_t *)pixels;
        if (tex->desc.dim == X3D_TEX_DIM_RHI_2D) {
            g->gl.CompressedTexSubImage2D(XGL_TEXTURE_2D, (XglInt)mip_level, (XglInt)x, (XglInt)y,
                                          (XglSizei)width, (XglSizei)height, tex->internal_fmt,
                                          (XglSizei)slice_sz, sp);
        } else if (tex->desc.dim == X3D_TEX_DIM_RHI_CUBE) {
            for (uint32_t l = 0u; l < d_or_l; ++l) {
                g->gl.CompressedTexSubImage2D((XglEnum)(XGL_TEXTURE_CUBE_MAP_POSITIVE_X + z_or_slice + l),
                                              (XglInt)mip_level, (XglInt)x, (XglInt)y,
                                              (XglSizei)width, (XglSizei)height, tex->internal_fmt,
                                              (XglSizei)slice_sz, sp + (size_t)l * bpi);
            }
        } else {
            g->gl.CompressedTexSubImage3D(tex->gl_target, (XglInt)mip_level,
                                          (XglInt)x, (XglInt)y, (XglInt)z_or_slice,
                                          (XglSizei)width, (XglSizei)height, (XglSizei)d_or_l,
                                          tex->internal_fmt, (XglSizei)(slice_sz * d_or_l), sp);
        }
        xgl_bind_unit_tex(g, 0u, tex->gl_target, 0u);
        return X3D_OK;
    }

    uint32_t bpp = x3d_format_bytes_per_pixel(tex->desc.format);
    if (!bpp) return X3D_ERR_UNSUPPORTED;
    uint32_t bpr = bytes_per_row ? bytes_per_row : (width * bpp);
    uint32_t rpi = rows_per_image ? rows_per_image : height;
    if (bpr < width * bpp || rpi < height) return X3D_ERR_INVALID_ARG;
    size_t bpi = (size_t)bpr * (size_t)rpi;

    uint8_t *swiz_buf = NULL;
    size_t swiz_bytes = 0u;
    const uint8_t *upload_p = (const uint8_t *)pixels;
    uint32_t upload_bpr = bpr;
    uint32_t upload_rpi = rpi;

    if (tex->need_bgra_swizzle || (bpr % bpp) != 0u) {
        upload_bpr = width * bpp;
        upload_rpi = height;
        swiz_bytes = (size_t)upload_bpr * (size_t)height * (size_t)d_or_l;
        swiz_buf = (uint8_t *)x3d_alloc(&dev->alloc, swiz_bytes);
        if (!swiz_buf) return X3D_ERR_NOMEM;
        for (uint32_t l = 0u; l < d_or_l; ++l) {
            const uint8_t *src_slice = (const uint8_t *)pixels + (size_t)l * bpi;
            uint8_t *dst_slice = swiz_buf + (size_t)l * (size_t)upload_bpr * height;
            if (tex->need_bgra_swizzle) {
                xgl_swizzle_rb_rows(dst_slice, upload_bpr, src_slice, bpr, width, height);
            } else {
                for (uint32_t r = 0u; r < height; ++r) {
                    memcpy(dst_slice + (size_t)r * upload_bpr, src_slice + (size_t)r * bpr, upload_bpr);
                }
            }
        }
        upload_p = swiz_buf;
    }

    size_t up_bpi = (size_t)upload_bpr * (size_t)upload_rpi;
    xgl_bind_unit_tex(g, 0u, tex->gl_target, tex->gl_id);
    g->gl.PixelStorei(XGL_UNPACK_ALIGNMENT, (bpp == 4u || bpp == 8u || bpp == 16u) ? 4 : 1);
    g->gl.PixelStorei(XGL_UNPACK_ROW_LENGTH, (upload_bpr == width * bpp) ? 0 : (XglInt)(upload_bpr / bpp));
    g->gl.PixelStorei(XGL_UNPACK_IMAGE_HEIGHT, (upload_rpi == height) ? 0 : (XglInt)upload_rpi);

    if (tex->desc.dim == X3D_TEX_DIM_RHI_2D) {
        g->gl.TexSubImage2D(XGL_TEXTURE_2D, (XglInt)mip_level, (XglInt)x, (XglInt)y,
                            (XglSizei)width, (XglSizei)height, tex->ext_fmt, tex->ext_type, upload_p);
    } else if (tex->desc.dim == X3D_TEX_DIM_RHI_CUBE) {
        for (uint32_t l = 0u; l < d_or_l; ++l) {
            g->gl.TexSubImage2D((XglEnum)(XGL_TEXTURE_CUBE_MAP_POSITIVE_X + z_or_slice + l),
                                (XglInt)mip_level, (XglInt)x, (XglInt)y,
                                (XglSizei)width, (XglSizei)height,
                                tex->ext_fmt, tex->ext_type, upload_p + (size_t)l * up_bpi);
        }
    } else {
        g->gl.TexSubImage3D(tex->gl_target, (XglInt)mip_level,
                            (XglInt)x, (XglInt)y, (XglInt)z_or_slice,
                            (XglSizei)width, (XglSizei)height, (XglSizei)d_or_l,
                            tex->ext_fmt, tex->ext_type, upload_p);
    }

    g->gl.PixelStorei(XGL_UNPACK_ROW_LENGTH, 0);
    g->gl.PixelStorei(XGL_UNPACK_IMAGE_HEIGHT, 0);
    xgl_bind_unit_tex(g, 0u, tex->gl_target, 0u);

    if (swiz_buf) x3d_free(&dev->alloc, swiz_buf, swiz_bytes);

    if (tex->ext_surface && mip_level == 0u && z_or_slice == 0u && g->host.write_shareable_surface) {
        if (tex->ext_dirty_from_gpu) xgl_sync_gpu_to_surface(dev, tex);
        g->host.write_shareable_surface(g->host.host_ctx, tex->ext_surface,
                                        x, y, width, height, bpp, pixels, bpr);
    }
    return X3D_OK;
}

static X3dStatus x3d_gl_read_texture(X3dDevice *dev, X3dTexture *tex,
                                     uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                                     uint32_t width, uint32_t height,
                                     void *dst_pixels, uint32_t dst_bytes_per_row)
{
    if (!dev || !dev->impl || !tex || !tex->gl_id || !dst_pixels) return X3D_ERR_INVALID_ARG;
    if (width == 0u || height == 0u || mip_level >= tex->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (tex->desc.sample_count > 1u) return X3D_ERR_UNSUPPORTED;

    uint32_t mip_w = xgl_mip_dim(tex->desc.width, mip_level);
    uint32_t mip_h = xgl_mip_dim(tex->desc.height, mip_level);
    if (x > mip_w || width > mip_w - x || y > mip_h || height > mip_h - y) return X3D_ERR_INVALID_ARG;

    uint32_t bpp = x3d_format_bytes_per_pixel(tex->desc.format);
    if (!bpp) return X3D_ERR_UNSUPPORTED;
    uint32_t dst_bpr = dst_bytes_per_row ? dst_bytes_per_row : (width * bpp);
    if (dst_bpr < width * bpp) return X3D_ERR_INVALID_ARG;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    if (g->gl.MemoryBarrier) {
        g->gl.MemoryBarrier(XGL_ALL_BARRIER_BITS);
    }

    bool is_ds = x3d_format_is_depth_stencil(tex->desc.format);
    bool has_d = xgl_fmt_has_depth(tex->desc.format);
    bool has_s = xgl_fmt_has_stencil(tex->desc.format);
    if (is_ds && g->host.is_gles) return X3D_ERR_UNSUPPORTED;

    g->gl.BindFramebuffer(XGL_READ_FRAMEBUFFER, g->scratch_read_fbo);
    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_DEPTH_ATTACHMENT, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_STENCIL_ATTACHMENT, NULL, 0u, 0u);

    if (is_ds) {
        XglEnum att = (has_d && has_s) ? XGL_DEPTH_STENCIL_ATTACHMENT :
                      (has_d ? XGL_DEPTH_ATTACHMENT : XGL_STENCIL_ATTACHMENT);
        xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, att, tex, mip_level, z_or_slice);
        g->gl.ReadBuffer(XGL_NONE);
    } else {
        xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, tex, mip_level, z_or_slice);
        g->gl.ReadBuffer(XGL_COLOR_ATTACHMENT0);
    }

    if (g->gl.CheckFramebufferStatus(XGL_READ_FRAMEBUFFER) != XGL_FRAMEBUFFER_COMPLETE) {
        xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, NULL, 0u, 0u);
        xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_DEPTH_ATTACHMENT, NULL, 0u, 0u);
        xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_STENCIL_ATTACHMENT, NULL, 0u, 0u);
        g->gl.BindFramebuffer(XGL_READ_FRAMEBUFFER, 0u);
        return X3D_ERR_UNSUPPORTED;
    }

    uint32_t tight_bpr = width * bpp;
    bool need_tmp = tex->need_bgra_swizzle || ((dst_bpr != tight_bpr) && ((dst_bpr % bpp) != 0u));
    uint8_t *tmp = NULL;
    size_t tmp_bytes = 0u;
    if (need_tmp) {
        tmp_bytes = (size_t)tight_bpr * (size_t)height;
        tmp = (uint8_t *)x3d_alloc(&dev->alloc, tmp_bytes);
        if (!tmp) {
            g->gl.BindFramebuffer(XGL_READ_FRAMEBUFFER, 0u);
            return X3D_ERR_NOMEM;
        }
    }

    (void)g->gl.GetError();
    g->gl.PixelStorei(XGL_PACK_ALIGNMENT, (bpp == 4u || bpp == 8u || bpp == 16u) ? 4 : 1);
    g->gl.PixelStorei(XGL_PACK_ROW_LENGTH, need_tmp ? 0 : ((dst_bpr == tight_bpr) ? 0 : (XglInt)(dst_bpr / bpp)));

    void *read_dst = need_tmp ? (void *)tmp : dst_pixels;
    g->gl.ReadPixels((XglInt)x, (XglInt)y, (XglSizei)width, (XglSizei)height,
                     tex->ext_fmt, tex->ext_type, read_dst);
    XglEnum rerr = g->gl.GetError();

    /* Strict GLES 3.0 fallback for 1/2-channel 8-bit color FBOs requiring GL_RGBA readback */
    if (rerr != XGL_NO_ERROR && g->host.is_gles && !is_ds && !tex->is_integer &&
        tex->ext_type == XGL_UNSIGNED_BYTE && bpp < 4u) {
        size_t rgba_bytes = (size_t)width * (size_t)height * 4u;
        uint8_t *rgba_tmp = (uint8_t *)x3d_alloc(&dev->alloc, rgba_bytes);
        if (rgba_tmp) {
            g->gl.PixelStorei(XGL_PACK_ROW_LENGTH, 0);
            g->gl.ReadPixels((XglInt)x, (XglInt)y, (XglSizei)width, (XglSizei)height,
                             XGL_RGBA, XGL_UNSIGNED_BYTE, rgba_tmp);
            if (g->gl.GetError() == XGL_NO_ERROR) {
                uint8_t *dp = (uint8_t *)dst_pixels;
                for (uint32_t r = 0u; r < height; ++r) {
                    const uint8_t *sr = rgba_tmp + (size_t)r * width * 4u;
                    uint8_t *dr = dp + (size_t)r * dst_bpr;
                    for (uint32_t c = 0u; c < width; ++c) {
                        for (uint32_t ch = 0u; ch < bpp; ++ch) {
                            dr[c * bpp + ch] = sr[c * 4u + ch];
                        }
                    }
                }
                rerr = XGL_NO_ERROR;
                if (tmp) {
                    x3d_free(&dev->alloc, tmp, tmp_bytes);
                    tmp = NULL;
                    need_tmp = false;
                }
            }
            x3d_free(&dev->alloc, rgba_tmp, rgba_bytes);
        }
    }

    g->gl.PixelStorei(XGL_PACK_ROW_LENGTH, 0);
    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_DEPTH_ATTACHMENT, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_STENCIL_ATTACHMENT, NULL, 0u, 0u);
    g->gl.BindFramebuffer(XGL_READ_FRAMEBUFFER, 0u);

    if (need_tmp && tmp) {
        if (rerr == XGL_NO_ERROR) {
            if (tex->need_bgra_swizzle) {
                xgl_swizzle_rb_rows((uint8_t *)dst_pixels, dst_bpr, tmp, tight_bpr, width, height);
            } else {
                uint8_t *dp = (uint8_t *)dst_pixels;
                for (uint32_t r = 0u; r < height; ++r) {
                    memcpy(dp + (size_t)r * dst_bpr, tmp + (size_t)r * tight_bpr, tight_bpr);
                }
            }
        }
        x3d_free(&dev->alloc, tmp, tmp_bytes);
    }

    return (rerr == XGL_NO_ERROR) ? X3D_OK : X3D_ERR_BACKEND;
}

static X3dStatus x3d_gl_generate_mipmaps(X3dDevice *dev, X3dTexture *tex)
{
    if (!dev || !dev->impl || !tex || !tex->gl_id) return X3D_ERR_INVALID_ARG;
    if (tex->desc.mip_level_count <= 1u) return X3D_OK;
    if (tex->is_rbo || tex->desc.sample_count > 1u || tex->is_integer ||
        x3d_format_is_depth_stencil(tex->desc.format) ||
        xgl_fmt_is_compressed(tex->desc.format, NULL, NULL, NULL)) {
        return X3D_ERR_UNSUPPORTED;
    }

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g->in_render_pass || g->in_compute_pass) return X3D_ERR_VALIDATION;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    xgl_bind_unit_tex(g, 0u, tex->gl_target, tex->gl_id);
    if (tex->cur_base_level != 0) {
        g->gl.TexParameteri(tex->gl_target, XGL_TEXTURE_BASE_LEVEL, 0);
        tex->cur_base_level = 0;
    }
    int32_t max_lv = (int32_t)(tex->desc.mip_level_count - 1u);
    if (tex->cur_max_level != max_lv) {
        g->gl.TexParameteri(tex->gl_target, XGL_TEXTURE_MAX_LEVEL, max_lv);
        tex->cur_max_level = max_lv;
    }
    g->gl.GenerateMipmap(tex->gl_target);
    xgl_bind_unit_tex(g, 0u, tex->gl_target, 0u);
    return X3D_OK;
}

static X3dStatus x3d_gl_export_surface(X3dDevice *dev, X3dTexture *tex, X3dExternalSurfaceDesc *out_desc)
{
    if (!dev || !dev->impl || !tex || !tex->gl_id || !out_desc) return X3D_ERR_INVALID_ARG;
    memset(out_desc, 0, sizeof(*out_desc));
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;

    if (tex->ext_surface) {
        if (tex->ext_dirty_from_gpu) {
            xgl_sync_gpu_to_surface(dev, tex);
        }
        if (g->host.export_surface) {
            return g->host.export_surface(g->host.host_ctx, tex, tex->ext_surface, tex->ext_stride, out_desc);
        }
    }

    if (tex->is_rbo) return X3D_ERR_UNSUPPORTED;
    if (xgl_ensure_current(g)) g->gl.Flush();
    out_desc->kind = X3D_EXT_SURFACE_GL_TEXTURE;
    out_desc->handle = (void *)(uintptr_t)tex->gl_id;
    out_desc->width = tex->desc.width;
    out_desc->height = tex->desc.height;
    out_desc->stride_bytes = tex->desc.width * x3d_format_bytes_per_pixel(tex->desc.format);
    out_desc->format = tex->desc.format;
    return X3D_OK;
}

static X3dStatus x3d_gl_import_surface(X3dDevice *dev, const X3dExternalSurfaceDesc *desc, X3dTexture **out_tex)
{
    if (!dev || !dev->impl || !desc || !desc->handle || !out_tex) return X3D_ERR_INVALID_ARG;
    *out_tex = NULL;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    XglUint gl_tex = 0u;
    bool owned_tex = false;
    void *ext_surf = NULL;
    uint32_t ext_stride = 0u;
    uint8_t *init_px = NULL;
    size_t init_bytes = 0u;
    uint32_t w = desc->width;
    uint32_t h = desc->height;
    X3dTextureFormat fmt = (desc->format != X3D_FMT_UNDEFINED) ? desc->format : X3D_FMT_BGRA8_UNORM;

    if (desc->kind == X3D_EXT_SURFACE_GL_TEXTURE) {
        if (!w || !h) return X3D_ERR_INVALID_ARG;
        gl_tex = (XglUint)(uintptr_t)desc->handle;
        owned_tex = false;
    } else if (g->host.import_surface) {
        X3dStatus st = g->host.import_surface(g->host.host_ctx, &dev->alloc, desc,
                                              &gl_tex, &owned_tex, &ext_surf, &ext_stride,
                                              &init_px, &init_bytes, &w, &h, &fmt);
        if (st != X3D_OK) return st;
    } else {
        return X3D_ERR_UNSUPPORTED;
    }

    XglEnum ifmt = 0u, efmt = 0u, etype = 0u;
    bool swiz = false, is_int = false;
    if (!xgl_map_format(g, fmt, &ifmt, &efmt, &etype, &swiz, &is_int)) {
        if (init_px) x3d_free(&dev->alloc, init_px, init_bytes);
        if (ext_surf && g->host.release_surface) g->host.release_surface(g->host.host_ctx, ext_surf);
        if (owned_tex && gl_tex) g->gl.DeleteTextures(1, &gl_tex);
        return X3D_ERR_UNSUPPORTED;
    }

    if (gl_tex == 0u) {
        g->gl.GenTextures(1, &gl_tex);
        if (!gl_tex) {
            if (init_px) x3d_free(&dev->alloc, init_px, init_bytes);
            if (ext_surf && g->host.release_surface) g->host.release_surface(g->host.host_ctx, ext_surf);
            return X3D_ERR_BACKEND;
        }
        owned_tex = true;
        xgl_bind_unit_tex(g, 0u, XGL_TEXTURE_2D, gl_tex);
        g->gl.TexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_MIN_FILTER, (XglInt)XGL_LINEAR);
        g->gl.TexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_MAG_FILTER, (XglInt)XGL_LINEAR);
        g->gl.TexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_WRAP_S, (XglInt)XGL_CLAMP_TO_EDGE);
        g->gl.TexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_WRAP_T, (XglInt)XGL_CLAMP_TO_EDGE);
        g->gl.TexImage2D(XGL_TEXTURE_2D, 0, (XglInt)ifmt, (XglSizei)w, (XglSizei)h, 0, efmt, etype, NULL);
        xgl_bind_unit_tex(g, 0u, XGL_TEXTURE_2D, 0u);
    }

    X3dTexture *t = (X3dTexture *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dTexture));
    if (!t) {
        if (init_px) x3d_free(&dev->alloc, init_px, init_bytes);
        if (ext_surf && g->host.release_surface) g->host.release_surface(g->host.host_ctx, ext_surf);
        if (owned_tex && gl_tex) g->gl.DeleteTextures(1, &gl_tex);
        return X3D_ERR_NOMEM;
    }

    t->gl_id = gl_tex;
    t->gl_target = XGL_TEXTURE_2D;
    t->internal_fmt = ifmt;
    t->ext_fmt = efmt;
    t->ext_type = etype;
    t->owned = owned_tex;
    t->need_bgra_swizzle = swiz;
    t->is_integer = is_int;
    t->cur_base_level = 0;
    t->cur_max_level = 0;
    t->ext_surface = ext_surf;
    t->ext_stride = ext_stride;
    t->desc.dim = X3D_TEX_DIM_RHI_2D;
    t->desc.format = fmt;
    t->desc.width = w;
    t->desc.height = h;
    t->desc.depth_or_array_layers = 1u;
    t->desc.mip_level_count = 1u;
    t->desc.sample_count = 1u;
    t->desc.usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT |
                    X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST |
                    (ext_surf ? X3D_TEX_SHAREABLE_SURFACE : 0u);

    if (init_px) {
        void *saved_surf = t->ext_surface;
        t->ext_surface = NULL;
        (void)x3d_gl_write_texture(dev, t, 0u, 0u, 0u, 0u, w, h, 1u, init_px,
                                   w * x3d_format_bytes_per_pixel(fmt), h);
        t->ext_surface = saved_surf;
        x3d_free(&dev->alloc, init_px, init_bytes);
    }

    *out_tex = t;
    return X3D_OK;
}

static X3dStatus x3d_gl_create_sampler(X3dDevice *dev, const X3dSamplerDesc *desc, X3dSampler **out_samp)
{
    if (!dev || !dev->impl || !desc || !out_samp) return X3D_ERR_INVALID_ARG;
    *out_samp = NULL;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    X3dSampler *s = (X3dSampler *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dSampler));
    if (!s) return X3D_ERR_NOMEM;

    XglUint id = 0u;
    g->gl.GenSamplers(1, &id);
    if (!id) {
        x3d_free(&dev->alloc, s, sizeof(X3dSampler));
        return X3D_ERR_BACKEND;
    }

    g->gl.SamplerParameteri(id, XGL_TEXTURE_WRAP_S, (XglInt)xgl_map_addr(desc->address_u));
    g->gl.SamplerParameteri(id, XGL_TEXTURE_WRAP_T, (XglInt)xgl_map_addr(desc->address_v));
    g->gl.SamplerParameteri(id, XGL_TEXTURE_WRAP_R, (XglInt)xgl_map_addr(desc->address_w));

    XglEnum mag_f = (desc->mag_filter == X3D_FILTER_LINEAR) ? XGL_LINEAR : XGL_NEAREST;
    XglEnum min_f = (desc->min_filter == X3D_FILTER_LINEAR) ? XGL_LINEAR : XGL_NEAREST;
    if (desc->use_mipmaps) {
        if (desc->mipmap_filter == X3D_FILTER_LINEAR) {
            min_f = (desc->min_filter == X3D_FILTER_LINEAR) ? XGL_LINEAR_MIPMAP_LINEAR : XGL_NEAREST_MIPMAP_LINEAR;
        } else {
            min_f = (desc->min_filter == X3D_FILTER_LINEAR) ? XGL_LINEAR_MIPMAP_NEAREST : XGL_NEAREST_MIPMAP_NEAREST;
        }
        float min_lod = desc->lod_min_clamp >= 0.0f ? desc->lod_min_clamp : 0.0f;
        float max_lod = (desc->lod_max_clamp > 0.0f) ? desc->lod_max_clamp :
                        (desc->lod_min_clamp > 0.0f ? desc->lod_min_clamp : 1000.0f);
        if (max_lod < min_lod) max_lod = min_lod;
        g->gl.SamplerParameterf(id, XGL_TEXTURE_MIN_LOD, min_lod);
        g->gl.SamplerParameterf(id, XGL_TEXTURE_MAX_LOD, max_lod);
        if (g->caps.max_anisotropy > 1.0f && desc->max_anisotropy > 1u &&
            desc->min_filter == X3D_FILTER_LINEAR && desc->mag_filter == X3D_FILTER_LINEAR &&
            desc->mipmap_filter == X3D_FILTER_LINEAR) {
            float aniso = (float)desc->max_anisotropy;
            if (aniso > g->caps.max_anisotropy) aniso = g->caps.max_anisotropy;
            g->gl.SamplerParameterf(id, XGL_TEXTURE_MAX_ANISOTROPY_EXT, aniso);
        }
    } else {
        g->gl.SamplerParameterf(id, XGL_TEXTURE_MIN_LOD, -1000.0f);
        g->gl.SamplerParameterf(id, XGL_TEXTURE_MAX_LOD, 1000.0f);
    }
    g->gl.SamplerParameteri(id, XGL_TEXTURE_MAG_FILTER, (XglInt)mag_f);
    g->gl.SamplerParameteri(id, XGL_TEXTURE_MIN_FILTER, (XglInt)min_f);

    if (desc->compare_enable) {
        g->gl.SamplerParameteri(id, XGL_TEXTURE_COMPARE_MODE, (XglInt)XGL_COMPARE_REF_TO_TEXTURE);
        g->gl.SamplerParameteri(id, XGL_TEXTURE_COMPARE_FUNC, (XglInt)xgl_map_cmp(desc->compare));
    } else {
        g->gl.SamplerParameteri(id, XGL_TEXTURE_COMPARE_MODE, (XglInt)XGL_NONE);
    }

    s->gl_id = id;
    s->desc = *desc;
    *out_samp = s;
    return X3D_OK;
}

static void x3d_gl_destroy_sampler(X3dDevice *dev, X3dSampler *samp)
{
    if (!dev || !samp) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g && samp->gl_id && xgl_ensure_current(g)) {
        for (uint32_t u = 0u; u < 16u; ++u) {
            if (g->bound_smp[u] == samp->gl_id) {
                g->gl.BindSampler(u, 0u);
                g->bound_smp[u] = 0u;
            }
        }
        g->gl.DeleteSamplers(1, &samp->gl_id);
    }
    x3d_free(&dev->alloc, samp, sizeof(X3dSampler));
}

/* =========================================================================
 * Shaders, Program Cache, Uniform/Block/Sampler Binding & Pipelines
 * ========================================================================= */

static bool xgl_refl_is_int(X3dReflType t)
{
    return (t >= X3D_REFL_INT && t <= X3D_REFL_UVEC4);
}

static char *xgl_ensure_vs_y_flip(const X3dAllocator *alloc, const char *code, size_t len, size_t *out_len)
{
    if (!code) return NULL;
    if (strstr(code, "gl_Position.y = -") || strstr(code, "-gl_Position.y") ||
        strstr(code, "gl_Position.y *= -1")) {
        return NULL;
    }
    const char *last_main = NULL;
    const char *p = code;
    while ((p = strstr(p, "void main")) != NULL) {
        const char *q = p + 9;
        while (*q == ' ' || *q == '\t') q++;
        if (*q == '(') last_main = p;
        p += 9;
    }
    if (!last_main) return NULL;

    static const char *const k_repl = "void _x3d_orig_main";
    static const char *const k_epilogue =
        "\nvoid main(void) {\n    _x3d_orig_main();\n    gl_Position.y = -gl_Position.y;\n}\n";
    size_t pre_len = (size_t)(last_main - code);
    size_t post_len = len - (pre_len + 9u);
    size_t rlen = strlen(k_repl);
    size_t elen = strlen(k_epilogue);
    size_t total = pre_len + rlen + post_len + elen;

    char *buf = (char *)x3d_alloc(alloc, total + 1u);
    if (!buf) return NULL;
    memcpy(buf, code, pre_len);
    memcpy(buf + pre_len, k_repl, rlen);
    memcpy(buf + pre_len + rlen, last_main + 9u, post_len);
    memcpy(buf + pre_len + rlen + post_len, k_epilogue, elen);
    buf[total] = '\0';
    if (out_len) *out_len = total;
    return buf;
}

static void x3d_gl_destroy_shader(X3dDevice *dev, X3dShader *sh)
{
    if (!dev || !sh) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g && sh->gl_id && xgl_ensure_current(g)) {
        g->gl.DeleteShader(sh->gl_id);
    }
    if (sh->inputs) x3d_free(&dev->alloc, sh->inputs, (size_t)sh->input_count * sizeof(XglReflVar));
    if (sh->outputs) x3d_free(&dev->alloc, sh->outputs, (size_t)sh->output_count * sizeof(XglReflVar));
    if (sh->blocks) x3d_free(&dev->alloc, sh->blocks, (size_t)sh->block_count * sizeof(XglReflBlock));
    if (sh->samplers) x3d_free(&dev->alloc, sh->samplers, (size_t)sh->sampler_count * sizeof(XglReflSampler));
    if (sh->xfb_names) {
        for (uint32_t i = 0u; i < sh->xfb_count; ++i) {
            if (sh->xfb_names[i]) {
                x3d_free(&dev->alloc, sh->xfb_names[i], strlen(sh->xfb_names[i]) + 1u);
            }
        }
        x3d_free(&dev->alloc, sh->xfb_names, (size_t)sh->xfb_count * sizeof(char *));
    }
    x3d_free(&dev->alloc, sh, sizeof(X3dShader));
}

static X3dStatus x3d_gl_create_shader_from_source(X3dDevice *dev, const char *src, size_t len,
                                                  const X3dCompileOptions *opts,
                                                  X3dCompileResult *out_compiled,
                                                  X3dShader **out_shader)
{
    if (out_shader) *out_shader = NULL;
    if (out_compiled) memset(out_compiled, 0, sizeof(*out_compiled));
    if (!dev || !dev->impl || !src || !opts || !out_shader) return X3D_ERR_INVALID_ARG;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (opts->stage == X3D_STAGE_COMPUTE && !g->caps.supports_compute) {
        return X3D_ERR_UNSUPPORTED;
    }
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;
    if (len == 0u) len = strlen(src);

    X3dCompileOptions gl_opts = *opts;
    gl_opts.target_lang = g->host.is_gles ? X3D_TARGET_GLSL_ES3 : X3D_TARGET_GLSL_330;
    gl_opts.remap_depth_zero_to_one = false;
    gl_opts.flip_ndc_y = !opts->flip_ndc_y;

    X3dCompileResult compiled;
    memset(&compiled, 0, sizeof(compiled));
    X3dStatus st = x3d_compile_shader(&dev->alloc, src, len, &gl_opts, &compiled);
    if (st != X3D_OK || !compiled.text_code) {
        if (out_compiled) *out_compiled = compiled;
        else x3d_compile_result_free(&compiled);
        return (st != X3D_OK) ? st : X3D_ERR_COMPILE;
    }

    size_t code_len = compiled.text_len ? compiled.text_len : strlen(compiled.text_code);
    const char *glsl_src = compiled.text_code;
    char *patched_vs = NULL;
    size_t patched_len = 0u;
    if (gl_opts.stage == X3D_STAGE_VERTEX && gl_opts.flip_ndc_y) {
        patched_vs = xgl_ensure_vs_y_flip(&dev->alloc, glsl_src, code_len, &patched_len);
        if (patched_vs) {
            glsl_src = patched_vs;
            code_len = patched_len;
        }
    }

    XglEnum gl_stage = (gl_opts.stage == X3D_STAGE_VERTEX) ? XGL_VERTEX_SHADER :
                       ((gl_opts.stage == X3D_STAGE_FRAGMENT) ? XGL_FRAGMENT_SHADER : XGL_COMPUTE_SHADER);
    XglUint sid = g->gl.CreateShader(gl_stage);
    if (!sid) {
        if (patched_vs) x3d_free(&dev->alloc, patched_vs, patched_len + 1u);
        if (out_compiled) *out_compiled = compiled;
        else x3d_compile_result_free(&compiled);
        return X3D_ERR_BACKEND;
    }

    const XglChar *ptrs[1] = { glsl_src };
    XglInt lens[1] = { (XglInt)code_len };
    g->gl.ShaderSource(sid, 1, ptrs, lens);
    g->gl.CompileShader(sid);

    XglInt ok = 0;
    g->gl.GetShaderiv(sid, XGL_COMPILE_STATUS, &ok);
    if (!ok) {
        if (g->enable_validation) {
            char log[1024];
            XglSizei llen = 0;
            g->gl.GetShaderInfoLog(sid, (XglSizei)sizeof(log), &llen, log);
            fprintf(stderr, "[x3d_gl] GLSL compile error: %s\n", log);
        }
        g->gl.DeleteShader(sid);
        if (patched_vs) x3d_free(&dev->alloc, patched_vs, patched_len + 1u);
        if (out_compiled) *out_compiled = compiled;
        else x3d_compile_result_free(&compiled);
        return X3D_ERR_COMPILE;
    }

    uint64_t sh_hash = x3d_hash64(glsl_src, code_len, 0x474C534C5F534844ULL);
    if (patched_vs) x3d_free(&dev->alloc, patched_vs, patched_len + 1u);

    X3dShader *sh = (X3dShader *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dShader));
    if (!sh) {
        g->gl.DeleteShader(sid);
        if (out_compiled) *out_compiled = compiled;
        else x3d_compile_result_free(&compiled);
        return X3D_ERR_NOMEM;
    }

    sh->stage = gl_opts.stage;
    sh->gl_id = sid;
    sh->hash = sh_hash;
    sh->workgroup_size[0] = compiled.reflection.workgroup_size[0] ? compiled.reflection.workgroup_size[0] : 1u;
    sh->workgroup_size[1] = compiled.reflection.workgroup_size[1] ? compiled.reflection.workgroup_size[1] : 1u;
    sh->workgroup_size[2] = compiled.reflection.workgroup_size[2] ? compiled.reflection.workgroup_size[2] : 1u;

    const X3dShaderReflection *r = &compiled.reflection;
    if (r->input_count > 0u) {
        sh->inputs = (XglReflVar *)x3d_calloc(&dev->alloc, r->input_count, sizeof(XglReflVar));
        if (sh->inputs) {
            sh->input_count = r->input_count;
            for (uint32_t i = 0u; i < r->input_count; ++i) {
                memcpy(sh->inputs[i].name, r->inputs[i].name, sizeof(sh->inputs[i].name));
                sh->inputs[i].location = r->inputs[i].location;
                sh->inputs[i].is_int = xgl_refl_is_int(r->inputs[i].type);
            }
        }
    }
    if (r->output_count > 0u) {
        sh->outputs = (XglReflVar *)x3d_calloc(&dev->alloc, r->output_count, sizeof(XglReflVar));
        if (sh->outputs) {
            sh->output_count = r->output_count;
            for (uint32_t i = 0u; i < r->output_count; ++i) {
                memcpy(sh->outputs[i].name, r->outputs[i].name, sizeof(sh->outputs[i].name));
                sh->outputs[i].location = r->outputs[i].location;
                sh->outputs[i].is_int = xgl_refl_is_int(r->outputs[i].type);
            }
        }
    }
    if (r->block_count > 0u) {
        sh->blocks = (XglReflBlock *)x3d_calloc(&dev->alloc, r->block_count, sizeof(XglReflBlock));
        if (sh->blocks) {
            sh->block_count = r->block_count;
            for (uint32_t i = 0u; i < r->block_count; ++i) {
                memcpy(sh->blocks[i].name, r->blocks[i].name, sizeof(sh->blocks[i].name));
                sh->blocks[i].group = r->blocks[i].group;
                sh->blocks[i].binding = r->blocks[i].binding;
                sh->blocks[i].is_storage = r->blocks[i].is_storage;
            }
        }
    }
    uint32_t samp_n = 0u;
    for (uint32_t i = 0u; i < r->uniform_count; ++i) {
        if (r->uniforms[i].texture_slot >= 0) samp_n++;
    }
    if (samp_n > 0u) {
        sh->samplers = (XglReflSampler *)x3d_calloc(&dev->alloc, samp_n, sizeof(XglReflSampler));
        if (sh->samplers) {
            uint32_t k = 0u;
            for (uint32_t i = 0u; i < r->uniform_count; ++i) {
                if (r->uniforms[i].texture_slot >= 0) {
                    memcpy(sh->samplers[k].name, r->uniforms[i].name, sizeof(sh->samplers[k].name));
                    sh->samplers[k].texture_slot = r->uniforms[i].texture_slot;
                    sh->samplers[k].array_size = r->uniforms[i].array_size ? r->uniforms[i].array_size : 1u;
                    k++;
                }
            }
            sh->sampler_count = k;
        }
    }
    if (opts->stage == X3D_STAGE_VERTEX && opts->xfb_varying_count > 0u && opts->xfb_varyings) {
        sh->xfb_names = (char **)x3d_calloc(&dev->alloc, opts->xfb_varying_count, sizeof(char *));
        if (sh->xfb_names) {
            sh->xfb_count = opts->xfb_varying_count;
            for (uint32_t i = 0u; i < opts->xfb_varying_count; ++i) {
                sh->xfb_names[i] = x3d_strdup(&dev->alloc, opts->xfb_varyings[i] ? opts->xfb_varyings[i] : "");
            }
        }
    }

    if (out_compiled) *out_compiled = compiled;
    else x3d_compile_result_free(&compiled);
    *out_shader = sh;
    return X3D_OK;
}

static XglUint xgl_prog_cache_find(const X3dGlImpl *g, uint64_t vh, uint64_t fh, uint64_t xh)
{
    if (!g->prog_cache || g->prog_cache_cap == 0u) return 0u;
    uint32_t mask = g->prog_cache_cap - 1u;
    uint32_t idx = (uint32_t)(vh ^ (fh * 0x9e3779b97f4a7c15ULL) ^ xh) & mask;
    for (uint32_t n = 0u; n < g->prog_cache_cap; ++n) {
        const XglProgCacheEntry *e = &g->prog_cache[(idx + n) & mask];
        if (!e->occupied) return 0u;
        if (e->vs_hash == vh && e->fs_hash == fh && e->xfb_hash == xh) return e->gl_prog;
    }
    return 0u;
}

static bool xgl_prog_cache_insert(X3dDevice *dev, uint64_t vh, uint64_t fh, uint64_t xh, XglUint prog)
{
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if ((g->prog_cache_count + 1u) * 10u >= g->prog_cache_cap * 7u) {
        uint32_t new_cap = g->prog_cache_cap ? g->prog_cache_cap * 2u : 64u;
        XglProgCacheEntry *nt = (XglProgCacheEntry *)x3d_calloc(&dev->alloc, new_cap, sizeof(XglProgCacheEntry));
        if (!nt) return false;
        uint32_t mask = new_cap - 1u;
        for (uint32_t i = 0u; i < g->prog_cache_cap; ++i) {
            if (g->prog_cache[i].occupied) {
                uint32_t idx = (uint32_t)(g->prog_cache[i].vs_hash ^
                                          (g->prog_cache[i].fs_hash * 0x9e3779b97f4a7c15ULL) ^
                                          g->prog_cache[i].xfb_hash) & mask;
                while (nt[idx].occupied) idx = (idx + 1u) & mask;
                nt[idx] = g->prog_cache[i];
            }
        }
        if (g->prog_cache) {
            x3d_free(&dev->alloc, g->prog_cache, (size_t)g->prog_cache_cap * sizeof(XglProgCacheEntry));
        }
        g->prog_cache = nt;
        g->prog_cache_cap = new_cap;
    }
    uint32_t mask = g->prog_cache_cap - 1u;
    uint32_t idx = (uint32_t)(vh ^ (fh * 0x9e3779b97f4a7c15ULL) ^ xh) & mask;
    while (g->prog_cache[idx].occupied) idx = (idx + 1u) & mask;
    g->prog_cache[idx].occupied = true;
    g->prog_cache[idx].vs_hash = vh;
    g->prog_cache[idx].fs_hash = fh;
    g->prog_cache[idx].xfb_hash = xh;
    g->prog_cache[idx].gl_prog = prog;
    g->prog_cache_count++;
    return true;
}

static void xgl_bind_shader_refl(X3dGlImpl *g, XglUint prog, const X3dShader *sh)
{
    if (!sh) return;
    for (uint32_t i = 0u; i < sh->block_count; ++i) {
        uint32_t slot = 1u + sh->blocks[i].group * 8u + sh->blocks[i].binding;
        if (!sh->blocks[i].is_storage) {
            XglUint bi = g->gl.GetUniformBlockIndex(prog, sh->blocks[i].name);
            if (bi == XGL_INVALID_INDEX) {
                char alt[64];
                snprintf(alt, sizeof(alt), "_x3d_ubo_%u_%u", sh->blocks[i].group, sh->blocks[i].binding);
                bi = g->gl.GetUniformBlockIndex(prog, alt);
            }
            if (bi != XGL_INVALID_INDEX) {
                g->gl.UniformBlockBinding(prog, bi, slot);
            }
        } else if (!g->host.is_gles && g->gl.GetProgramResourceIndex && g->gl.ShaderStorageBlockBinding) {
            XglUint si = g->gl.GetProgramResourceIndex(prog, XGL_SHADER_STORAGE_BLOCK, sh->blocks[i].name);
            if (si != XGL_INVALID_INDEX) {
                g->gl.ShaderStorageBlockBinding(prog, si, slot);
            }
        }
    }
    for (uint32_t i = 0u; i < sh->sampler_count; ++i) {
        int32_t base_slot = sh->samplers[i].texture_slot;
        XglInt loc = g->gl.GetUniformLocation(prog, sh->samplers[i].name);
        if (loc >= 0) g->gl.Uniform1i(loc, base_slot);
        if (sh->samplers[i].array_size > 1u) {
            for (uint32_t k = 0u; k < sh->samplers[i].array_size; ++k) {
                char ename[160];
                snprintf(ename, sizeof(ename), "%s[%u]", sh->samplers[i].name, k);
                XglInt eloc = g->gl.GetUniformLocation(prog, ename);
                if (eloc >= 0) g->gl.Uniform1i(eloc, base_slot + (int32_t)k);
            }
        }
    }
}

static void xgl_setup_program_bindings(X3dGlImpl *g, XglUint prog,
                                       const X3dShader *sh_a, const X3dShader *sh_b)
{
    XglUint def_bi = g->gl.GetUniformBlockIndex(prog, "X3dDefaultUniforms");
    if (def_bi != XGL_INVALID_INDEX) {
        g->gl.UniformBlockBinding(prog, def_bi, 0u);
    }
    XglUint def_vs = g->gl.GetUniformBlockIndex(prog, "X3dDefaultUniformsVS");
    if (def_vs != XGL_INVALID_INDEX) {
        g->gl.UniformBlockBinding(prog, def_vs, 0u);
    }
    XglUint def_fs = g->gl.GetUniformBlockIndex(prog, "X3dDefaultUniformsFS");
    if (def_fs != XGL_INVALID_INDEX) {
        g->gl.UniformBlockBinding(prog, def_fs, 0u);
    }

    xgl_use_prog(g, prog);
    for (uint32_t u = 0u; u < 16u; ++u) {
        char tname[32];
        snprintf(tname, sizeof(tname), "_x3d_tex_%u", u);
        XglInt loc = g->gl.GetUniformLocation(prog, tname);
        if (loc >= 0) g->gl.Uniform1i(loc, (XglInt)u);
    }
    xgl_bind_shader_refl(g, prog, sh_a);
    xgl_bind_shader_refl(g, prog, sh_b);
}

static X3dStatus x3d_gl_create_render_pipeline(X3dDevice *dev, const X3dRenderPipelineDesc *desc,
                                               X3dRenderPipeline **out_pipe)
{
    if (!dev || !dev->impl || !desc || !desc->vertex_shader || !out_pipe) return X3D_ERR_INVALID_ARG;
    *out_pipe = NULL;
    if (desc->vertex_buffer_count > X3D_MAX_VERTEX_BUFFERS ||
        desc->vertex_attr_count > X3D_MAX_VERTEX_ATTRIBS ||
        desc->color_target_count > X3D_MAX_COLOR_ATTACHMENTS) {
        return X3D_ERR_LIMIT;
    }

    uint32_t samples = desc->sample_count ? desc->sample_count : 1u;
    if (samples != 1u && samples != 4u) return X3D_ERR_UNSUPPORTED;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    for (uint32_t i = 0u; i < desc->vertex_attr_count; ++i) {
        const X3dVertexAttr *va = &desc->vertex_attrs[i];
        if (va->shader_location >= X3D_MAX_VERTEX_ATTRIBS || va->buffer_slot >= X3D_MAX_VERTEX_BUFFERS) {
            return X3D_ERR_LIMIT;
        }
        XglInt comps = 0; XglEnum tp = 0u; XglBoolean nm = 0u; bool ii = false; uint32_t ab = 0u;
        if (!xgl_map_vert_fmt(va->format, &comps, &tp, &nm, &ii, &ab)) {
            return X3D_ERR_INVALID_ARG;
        }
    }
    for (uint32_t i = 0u; i < desc->color_target_count; ++i) {
        if (!xgl_map_format(g, desc->color_targets[i].format, NULL, NULL, NULL, NULL, NULL)) {
            return X3D_ERR_UNSUPPORTED;
        }
    }
    if (desc->depth_stencil_format != X3D_FMT_UNDEFINED &&
        !xgl_map_format(g, desc->depth_stencil_format, NULL, NULL, NULL, NULL, NULL)) {
        return X3D_ERR_UNSUPPORTED;
    }

    const X3dShader *vs = desc->vertex_shader;
    const X3dShader *fs = desc->fragment_shader;
    uint64_t xfb_h = 0ULL;
    for (uint32_t i = 0u; i < vs->xfb_count; ++i) {
        if (vs->xfb_names[i]) {
            xfb_h = x3d_hash64(vs->xfb_names[i], strlen(vs->xfb_names[i]), xfb_h ^ (uint64_t)(i + 1u));
        }
    }
    uint64_t fs_h = fs ? fs->hash : 0ULL;

    bool cached_prog = true;
    XglUint prog = xgl_prog_cache_find(g, vs->hash, fs_h, xfb_h);
    if (prog) {
        g->stats.pso_cache_hits++;
    } else {
        g->stats.pso_cache_misses++;
        prog = g->gl.CreateProgram();
        if (!prog) return X3D_ERR_BACKEND;

        g->gl.AttachShader(prog, vs->gl_id);
        XglUint dummy_fs = 0u;
        if (fs) {
            g->gl.AttachShader(prog, fs->gl_id);
        } else {
            const char *dsrc = g->host.is_gles
                                   ? "#version 300 es\nprecision mediump float;\nvoid main(){}\n"
                                   : "#version 330 core\nvoid main(){}\n";
            dummy_fs = g->gl.CreateShader(XGL_FRAGMENT_SHADER);
            if (dummy_fs) {
                g->gl.ShaderSource(dummy_fs, 1, &dsrc, NULL);
                g->gl.CompileShader(dummy_fs);
                g->gl.AttachShader(prog, dummy_fs);
            }
        }

        for (uint32_t i = 0u; i < vs->input_count; ++i) {
            if (vs->inputs[i].location >= 0 && vs->inputs[i].name[0]) {
                g->gl.BindAttribLocation(prog, (XglUint)vs->inputs[i].location, vs->inputs[i].name);
            }
        }
        if (fs && g->gl.BindFragDataLocation && !g->host.is_gles) {
            for (uint32_t i = 0u; i < fs->output_count; ++i) {
                if (fs->outputs[i].location >= 0 && fs->outputs[i].name[0]) {
                    g->gl.BindFragDataLocation(prog, (XglUint)fs->outputs[i].location, fs->outputs[i].name);
                }
            }
        }
        if (vs->xfb_count > 0u && vs->xfb_names) {
            g->gl.TransformFeedbackVaryings(prog, (XglSizei)vs->xfb_count,
                                            (const XglChar *const *)vs->xfb_names, XGL_INTERLEAVED_ATTRIBS);
        }

        g->gl.LinkProgram(prog);
        if (dummy_fs) g->gl.DeleteShader(dummy_fs);

        XglInt ok = 0;
        g->gl.GetProgramiv(prog, XGL_LINK_STATUS, &ok);
        if (!ok) {
            if (g->enable_validation) {
                char log[1024];
                XglSizei llen = 0;
                g->gl.GetProgramInfoLog(prog, (XglSizei)sizeof(log), &llen, log);
                fprintf(stderr, "[x3d_gl] Program link error: %s\n", log);
            }
            g->gl.DeleteProgram(prog);
            return X3D_ERR_LINK;
        }

        xgl_setup_program_bindings(g, prog, vs, fs);
        cached_prog = xgl_prog_cache_insert(dev, vs->hash, fs_h, xfb_h, prog);
    }

    X3dRenderPipeline *rp = (X3dRenderPipeline *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dRenderPipeline));
    if (!rp) {
        if (!cached_prog) g->gl.DeleteProgram(prog);
        return X3D_ERR_NOMEM;
    }

    rp->gl_prog = prog;
    rp->owns_prog = !cached_prog;
    rp->has_xfb = (vs->xfb_count > 0u);
    switch (desc->topology) {
        case X3D_TOPO_POINT_LIST:     rp->prim_mode = XGL_POINTS; rp->xfb_prim_mode = XGL_POINTS; break;
        case X3D_TOPO_LINE_LIST:      rp->prim_mode = XGL_LINES; rp->xfb_prim_mode = XGL_LINES; break;
        case X3D_TOPO_LINE_STRIP:     rp->prim_mode = XGL_LINE_STRIP; rp->xfb_prim_mode = XGL_LINES; break;
        case X3D_TOPO_TRIANGLE_LIST:  rp->prim_mode = XGL_TRIANGLES; rp->xfb_prim_mode = XGL_TRIANGLES; break;
        case X3D_TOPO_TRIANGLE_STRIP: rp->prim_mode = XGL_TRIANGLE_STRIP; rp->xfb_prim_mode = XGL_TRIANGLES; break;
    }

    rp->vb_count = desc->vertex_buffer_count;
    if (desc->vertex_buffer_count > 0u && desc->vertex_buffers) {
        memcpy(rp->vbs, desc->vertex_buffers, (size_t)desc->vertex_buffer_count * sizeof(X3dVertexBufferLayout));
    }
    rp->va_count = desc->vertex_attr_count;
    if (desc->vertex_attr_count > 0u && desc->vertex_attrs) {
        memcpy(rp->vas, desc->vertex_attrs, (size_t)desc->vertex_attr_count * sizeof(X3dVertexAttr));
        for (uint32_t i = 0u; i < desc->vertex_attr_count; ++i) {
            XglInt c = 0; XglEnum t = 0u; XglBoolean nm = 0u; bool fmt_int = false; uint32_t ab = 0u;
            (void)xgl_map_vert_fmt(rp->vas[i].format, &c, &t, &nm, &fmt_int, &ab);
            bool use_ip = fmt_int;
            for (uint32_t r = 0u; r < vs->input_count; ++r) {
                if (vs->inputs[r].location == (int32_t)rp->vas[i].shader_location) {
                    use_ip = vs->inputs[r].is_int;
                    break;
                }
            }
            rp->va_force_int[i] = use_ip;
        }
    }

    rp->cull_mode = desc->cull_mode;
    rp->front_face = desc->front_face;
    rp->depth_bias_enable = desc->depth_bias_enable;
    rp->depth_bias_constant = desc->depth_bias_constant;
    rp->depth_bias_slope = desc->depth_bias_slope;

    bool ds_has_d = xgl_fmt_has_depth(desc->depth_stencil_format);
    bool ds_has_s = xgl_fmt_has_stencil(desc->depth_stencil_format);
    rp->depth_test_enable = desc->depth_test_enable && ds_has_d;
    rp->depth_write_enable = rp->depth_test_enable && desc->depth_write_enable;
    rp->depth_compare = desc->depth_compare;
    rp->stencil_test_enable = desc->stencil_test_enable && ds_has_s;
    rp->stencil_front = desc->stencil_front;
    rp->stencil_back = desc->stencil_back;
    rp->stencil_read_mask = desc->stencil_read_mask;
    rp->stencil_write_mask = desc->stencil_write_mask;
    rp->alpha_to_coverage = desc->alpha_to_coverage;
    rp->color_target_count = desc->color_target_count;
    if (desc->color_target_count > 0u && desc->color_targets) {
        memcpy(rp->color_targets, desc->color_targets,
               (size_t)desc->color_target_count * sizeof(X3dColorTargetState));
    }

    *out_pipe = rp;
    return X3D_OK;
}

static void x3d_gl_destroy_render_pipeline(X3dDevice *dev, X3dRenderPipeline *pipe)
{
    if (!dev || !pipe) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g && g->bound_rpipe == pipe) g->bound_rpipe = NULL;
    if (g && pipe->owns_prog && pipe->gl_prog && xgl_ensure_current(g)) {
        if (g->cur_prog == pipe->gl_prog) xgl_use_prog(g, 0u);
        g->gl.DeleteProgram(pipe->gl_prog);
    }
    x3d_free(&dev->alloc, pipe, sizeof(X3dRenderPipeline));
}

static X3dStatus x3d_gl_create_compute_pipeline(X3dDevice *dev, const X3dComputePipelineDesc *desc,
                                                X3dComputePipeline **out_pipe)
{
    if (!dev || !dev->impl || !desc || !desc->compute_shader || !out_pipe) return X3D_ERR_INVALID_ARG;
    *out_pipe = NULL;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->caps.supports_compute || !g->gl.DispatchCompute) return X3D_ERR_UNSUPPORTED;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    const X3dShader *cs = desc->compute_shader;
    bool cached_prog = true;
    XglUint prog = xgl_prog_cache_find(g, cs->hash, 0x434F4D50555445ULL, 0ULL);
    if (prog) {
        g->stats.pso_cache_hits++;
    } else {
        g->stats.pso_cache_misses++;
        prog = g->gl.CreateProgram();
        if (!prog) return X3D_ERR_BACKEND;
        g->gl.AttachShader(prog, cs->gl_id);
        g->gl.LinkProgram(prog);
        XglInt ok = 0;
        g->gl.GetProgramiv(prog, XGL_LINK_STATUS, &ok);
        if (!ok) {
            if (g->enable_validation) {
                char log[1024];
                XglSizei llen = 0;
                g->gl.GetProgramInfoLog(prog, (XglSizei)sizeof(log), &llen, log);
                fprintf(stderr, "[x3d_gl] Compute program link error: %s\n", log);
            }
            g->gl.DeleteProgram(prog);
            return X3D_ERR_LINK;
        }
        xgl_setup_program_bindings(g, prog, cs, NULL);
        cached_prog = xgl_prog_cache_insert(dev, cs->hash, 0x434F4D50555445ULL, 0ULL, prog);
    }

    X3dComputePipeline *cp = (X3dComputePipeline *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dComputePipeline));
    if (!cp) {
        if (!cached_prog) g->gl.DeleteProgram(prog);
        return X3D_ERR_NOMEM;
    }
    cp->gl_prog = prog;
    cp->owns_prog = !cached_prog;
    cp->workgroup_size[0] = cs->workgroup_size[0];
    cp->workgroup_size[1] = cs->workgroup_size[1];
    cp->workgroup_size[2] = cs->workgroup_size[2];
    *out_pipe = cp;
    return X3D_OK;
}

static void x3d_gl_destroy_compute_pipeline(X3dDevice *dev, X3dComputePipeline *pipe)
{
    if (!dev || !pipe) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g && g->bound_cpipe == pipe) g->bound_cpipe = NULL;
    if (g && pipe->owns_prog && pipe->gl_prog && xgl_ensure_current(g)) {
        if (g->cur_prog == pipe->gl_prog) xgl_use_prog(g, 0u);
        g->gl.DeleteProgram(pipe->gl_prog);
    }
    x3d_free(&dev->alloc, pipe, sizeof(X3dComputePipeline));
}

/* =========================================================================
 * Occlusion & Timestamp Queries
 * ========================================================================= */

static X3dStatus x3d_gl_create_query_set(X3dDevice *dev, X3dQueryType type, uint32_t count, X3dQuerySet **out_qs)
{
    if (!dev || !dev->impl || count == 0u || !out_qs) return X3D_ERR_INVALID_ARG;
    *out_qs = NULL;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (type == X3D_QUERY_TIMESTAMP && !g->caps.supports_timestamp_query) {
        return X3D_ERR_UNSUPPORTED;
    }
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    X3dQuerySet *qs = (X3dQuerySet *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dQuerySet));
    if (!qs) return X3D_ERR_NOMEM;

    qs->gl_ids = (XglUint *)x3d_calloc(&dev->alloc, count, sizeof(XglUint));
    qs->written = (bool *)x3d_calloc(&dev->alloc, count, sizeof(bool));
    if (!qs->gl_ids || !qs->written) {
        if (qs->gl_ids) x3d_free(&dev->alloc, qs->gl_ids, (size_t)count * sizeof(XglUint));
        if (qs->written) x3d_free(&dev->alloc, qs->written, (size_t)count * sizeof(bool));
        x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
        return X3D_ERR_NOMEM;
    }

    qs->type = type;
    qs->count = count;
    qs->gl_target = (type == X3D_QUERY_TIMESTAMP) ? XGL_TIMESTAMP :
                    (g->host.is_gles ? XGL_ANY_SAMPLES_PASSED : XGL_SAMPLES_PASSED);
    g->gl.GenQueries((XglSizei)count, qs->gl_ids);
    *out_qs = qs;
    return X3D_OK;
}

static void x3d_gl_destroy_query_set(X3dDevice *dev, X3dQuerySet *qs)
{
    if (!dev || !qs) return;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g && qs->gl_ids && xgl_ensure_current(g)) {
        g->gl.DeleteQueries((XglSizei)qs->count, qs->gl_ids);
    }
    if (qs->gl_ids) x3d_free(&dev->alloc, qs->gl_ids, (size_t)qs->count * sizeof(XglUint));
    if (qs->written) x3d_free(&dev->alloc, qs->written, (size_t)qs->count * sizeof(bool));
    x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
}

static X3dStatus x3d_gl_read_query_results(X3dDevice *dev, X3dQuerySet *qs,
                                           uint32_t first, uint32_t count, uint64_t *out_vals)
{
    if (!dev || !dev->impl || !qs || (!out_vals && count > 0u)) return X3D_ERR_INVALID_ARG;
    if (first > qs->count || count > qs->count - first) return X3D_ERR_INVALID_ARG;
    if (count == 0u) return X3D_OK;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    g->gl.Flush();
    for (uint32_t i = 0u; i < count; ++i) {
        uint32_t idx = first + i;
        if (!qs->written[idx] || !qs->gl_ids[idx]) {
            out_vals[i] = 0ULL;
            continue;
        }
        if (g->gl.GetQueryObjectui64v) {
            XglUint64 v64 = 0ULL;
            g->gl.GetQueryObjectui64v(qs->gl_ids[idx], XGL_QUERY_RESULT, &v64);
            out_vals[i] = (uint64_t)v64;
        } else {
            XglUint v32 = 0u;
            g->gl.GetQueryObjectuiv(qs->gl_ids[idx], XGL_QUERY_RESULT, &v32);
            out_vals[i] = (uint64_t)v32;
        }
    }
    return X3D_OK;
}

/* =========================================================================
 * Command Encoding & Render Pass
 * ========================================================================= */

static X3dStatus x3d_gl_begin_commands(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g->in_commands) return X3D_ERR_VALIDATION;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    g->in_commands = true;
    g->in_render_pass = false;
    g->in_compute_pass = false;
    return X3D_OK;
}

static X3dStatus x3d_gl_begin_render_pass(X3dDevice *dev, const X3dRenderPassDesc *desc)
{
    if (!dev || !dev->impl || !desc) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_commands || g->in_render_pass || g->in_compute_pass) return X3D_ERR_VALIDATION;
    if (desc->color_attachment_count > X3D_MAX_COLOR_ATTACHMENTS) return X3D_ERR_LIMIT;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    g->gl.BindFramebuffer(XGL_FRAMEBUFFER, g->pass_fbo);

    for (uint32_t i = desc->color_attachment_count; i < g->prev_fbo_colors; ++i) {
        xgl_fbo_attach(g, XGL_FRAMEBUFFER, (XglEnum)(XGL_COLOR_ATTACHMENT0 + i), NULL, 0u, 0u);
    }
    if (g->prev_fbo_depth) xgl_fbo_attach(g, XGL_FRAMEBUFFER, XGL_DEPTH_ATTACHMENT, NULL, 0u, 0u);
    if (g->prev_fbo_stencil) xgl_fbo_attach(g, XGL_FRAMEBUFFER, XGL_STENCIL_ATTACHMENT, NULL, 0u, 0u);

    uint32_t fb_w = 0u, fb_h = 0u;
    XglEnum draw_bufs[X3D_MAX_COLOR_ATTACHMENTS];
    g->resolve_count = 0u;
    g->dirty_surf_count = 0u;

    for (uint32_t i = 0u; i < desc->color_attachment_count; ++i) {
        const X3dColorAttachment *ca = &desc->color_attachments[i];
        if (!ca->texture || !ca->texture->gl_id) {
            xgl_fbo_attach(g, XGL_FRAMEBUFFER, (XglEnum)(XGL_COLOR_ATTACHMENT0 + i), NULL, 0u, 0u);
            draw_bufs[i] = XGL_NONE;
            continue;
        }
        xgl_fbo_attach(g, XGL_FRAMEBUFFER, (XglEnum)(XGL_COLOR_ATTACHMENT0 + i),
                       ca->texture, ca->mip_level, ca->slice);
        draw_bufs[i] = (XglEnum)(XGL_COLOR_ATTACHMENT0 + i);
        if (fb_w == 0u) {
            fb_w = xgl_mip_dim(ca->texture->desc.width, ca->mip_level);
            fb_h = xgl_mip_dim(ca->texture->desc.height, ca->mip_level);
        }
        if (ca->texture->ext_surface && g->dirty_surf_count < X3D_MAX_COLOR_ATTACHMENTS) {
            ca->texture->ext_dirty_from_gpu = true;
            g->dirty_surfs[g->dirty_surf_count++] = ca->texture;
        }
        if (ca->resolve_target && ca->resolve_target->gl_id && ca->texture->desc.sample_count > 1u) {
            XglPassResolve *pr = &g->resolves[g->resolve_count++];
            pr->src = ca->texture;
            pr->src_mip = ca->mip_level;
            pr->src_slice = ca->slice;
            pr->dst = ca->resolve_target;
            pr->dst_mip = ca->resolve_mip;
            pr->dst_slice = ca->resolve_slice;
            if (ca->resolve_target->ext_surface && g->dirty_surf_count < X3D_MAX_COLOR_ATTACHMENTS) {
                ca->resolve_target->ext_dirty_from_gpu = true;
                g->dirty_surfs[g->dirty_surf_count++] = ca->resolve_target;
            }
        }
    }

    if (desc->color_attachment_count > 0u) {
        g->gl.DrawBuffers((XglSizei)desc->color_attachment_count, draw_bufs);
    } else {
        XglEnum none_buf = XGL_NONE;
        g->gl.DrawBuffers(1, &none_buf);
        g->gl.ReadBuffer(XGL_NONE);
    }

    g->pass_has_depth = false;
    g->pass_has_stencil = false;
    if (desc->depth_stencil_attachment && desc->depth_stencil_attachment->texture &&
        desc->depth_stencil_attachment->texture->gl_id) {
        const X3dDepthStencilAttachment *dsa = desc->depth_stencil_attachment;
        bool has_d = xgl_fmt_has_depth(dsa->texture->desc.format);
        bool has_s = xgl_fmt_has_stencil(dsa->texture->desc.format);
        if (has_d && has_s) {
            xgl_fbo_attach(g, XGL_FRAMEBUFFER, XGL_DEPTH_STENCIL_ATTACHMENT,
                           dsa->texture, dsa->mip_level, dsa->slice);
        } else if (has_d) {
            xgl_fbo_attach(g, XGL_FRAMEBUFFER, XGL_DEPTH_ATTACHMENT,
                           dsa->texture, dsa->mip_level, dsa->slice);
        } else if (has_s) {
            xgl_fbo_attach(g, XGL_FRAMEBUFFER, XGL_STENCIL_ATTACHMENT,
                           dsa->texture, dsa->mip_level, dsa->slice);
        }
        g->pass_has_depth = has_d;
        g->pass_has_stencil = has_s;
        if (fb_w == 0u) {
            fb_w = xgl_mip_dim(dsa->texture->desc.width, dsa->mip_level);
            fb_h = xgl_mip_dim(dsa->texture->desc.height, dsa->mip_level);
        }
    }

    g->prev_fbo_colors = desc->color_attachment_count;
    g->prev_fbo_depth = g->pass_has_depth;
    g->prev_fbo_stencil = g->pass_has_stencil;
    g->pass_color_count = desc->color_attachment_count;

    if (fb_w > 0u && g->gl.CheckFramebufferStatus(XGL_FRAMEBUFFER) != XGL_FRAMEBUFFER_COMPLETE) {
        g->gl.BindFramebuffer(XGL_FRAMEBUFFER, 0u);
        return X3D_ERR_BACKEND;
    }
    if (fb_w == 0u) { fb_w = 1u; fb_h = 1u; }

    /* Unmask scissor & write masks before executing attachment LoadOp::Clear */
    xgl_set_scissor_en(g, false);
    g->gl.Disable(XGL_RASTERIZER_DISCARD);

    for (uint32_t i = 0u; i < desc->color_attachment_count; ++i) {
        const X3dColorAttachment *ca = &desc->color_attachments[i];
        if (!ca->texture || ca->load_op != X3D_LOAD_CLEAR) continue;
        if (g->gl.ColorMaski) g->gl.ColorMaski(i, XGL_TRUE, XGL_TRUE, XGL_TRUE, XGL_TRUE);
        else g->gl.ColorMask(XGL_TRUE, XGL_TRUE, XGL_TRUE, XGL_TRUE);
        g->sh_color_mask = 0xFFu;

        if (ca->texture->is_integer) {
            if (xgl_fmt_is_sint(ca->texture->desc.format)) {
                XglInt iv[4] = {
                    (XglInt)ca->clear_color[0], (XglInt)ca->clear_color[1],
                    (XglInt)ca->clear_color[2], (XglInt)ca->clear_color[3]
                };
                g->gl.ClearBufferiv(XGL_COLOR, (XglInt)i, iv);
            } else {
                XglUint uv[4] = {
                    (XglUint)ca->clear_color[0], (XglUint)ca->clear_color[1],
                    (XglUint)ca->clear_color[2], (XglUint)ca->clear_color[3]
                };
                g->gl.ClearBufferuiv(XGL_COLOR, (XglInt)i, uv);
            }
        } else {
            g->gl.ClearBufferfv(XGL_COLOR, (XglInt)i, ca->clear_color);
        }
    }

    if (desc->depth_stencil_attachment && desc->depth_stencil_attachment->texture) {
        const X3dDepthStencilAttachment *dsa = desc->depth_stencil_attachment;
        if (g->pass_has_depth && dsa->depth_load_op == X3D_LOAD_CLEAR) {
            g->gl.DepthMask(XGL_TRUE);
            g->sh_depth_write = -1;
            XglFloat cd = dsa->clear_depth;
            g->gl.ClearBufferfv(XGL_DEPTH, 0, &cd);
        }
        if (g->pass_has_stencil && dsa->stencil_load_op == X3D_LOAD_CLEAR) {
            g->gl.StencilMask(0xFFFFFFFFu);
            XglInt cs = (XglInt)dsa->clear_stencil;
            g->gl.ClearBufferiv(XGL_STENCIL, 0, &cs);
        }
    }

    g->in_render_pass = true;
    g->pass_w = fb_w;
    g->pass_h = fb_h;
    g->scissor_empty = false;
    g->bound_rpipe = NULL;
    g->bound_ibuf = NULL;
    g->bound_ibuf_offset = 0u;
    g->bound_xfb_buf = NULL;
    g->active_occlusion_qs = (desc->occlusion_query_set &&
                              desc->occlusion_query_set->type == X3D_QUERY_OCCLUSION)
                                 ? desc->occlusion_query_set : NULL;
    g->running_query_qs = NULL;
    memset(g->bound_vbs, 0, sizeof(g->bound_vbs));
    memset(g->bound_vb_offsets, 0, sizeof(g->bound_vb_offsets));

    if (g->cur_vao != g->main_vao) {
        g->gl.BindVertexArray(g->main_vao);
        g->cur_vao = g->main_vao;
    }
    g->gl.Viewport(0, 0, (XglSizei)fb_w, (XglSizei)fb_h);
    if (g->gl.DepthRange) g->gl.DepthRange(0.0, 1.0);
    else if (g->gl.DepthRangef) g->gl.DepthRangef(0.0f, 1.0f);
    return X3D_OK;
}

static void xgl_apply_stencil_state(X3dGlImpl *g, const X3dRenderPipeline *p)
{
    if (!p->stencil_test_enable || !g->pass_has_stencil) {
        g->gl.Disable(XGL_STENCIL_TEST);
        return;
    }
    g->gl.Enable(XGL_STENCIL_TEST);
    g->gl.StencilFuncSeparate(XGL_FRONT, xgl_map_cmp(p->stencil_front.compare),
                              (XglInt)g->stencil_front_ref, p->stencil_read_mask);
    g->gl.StencilOpSeparate(XGL_FRONT,
                            xgl_map_stencil_op(p->stencil_front.fail_op),
                            xgl_map_stencil_op(p->stencil_front.depth_fail_op),
                            xgl_map_stencil_op(p->stencil_front.pass_op));
    g->gl.StencilFuncSeparate(XGL_BACK, xgl_map_cmp(p->stencil_back.compare),
                              (XglInt)g->stencil_back_ref, p->stencil_read_mask);
    g->gl.StencilOpSeparate(XGL_BACK,
                            xgl_map_stencil_op(p->stencil_back.fail_op),
                            xgl_map_stencil_op(p->stencil_back.depth_fail_op),
                            xgl_map_stencil_op(p->stencil_back.pass_op));
    g->gl.StencilMaskSeparate(XGL_FRONT_AND_BACK, p->stencil_write_mask);
}

static X3dStatus x3d_gl_set_render_pipeline(X3dDevice *dev, X3dRenderPipeline *pipe)
{
    if (!dev || !dev->impl || !pipe || !pipe->gl_prog) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;

    xgl_use_prog(g, pipe->gl_prog);

    /* Top-left Y-flipped NDC mirrors polygon winding relative to Metal:
     * X3D_FRONT_CCW -> GL_CW, X3D_FRONT_CW -> GL_CCW */
    XglEnum gl_ff = (pipe->front_face == X3D_FRONT_CW) ? XGL_CCW : XGL_CW;
    if (g->sh_front_face != gl_ff) {
        g->gl.FrontFace(gl_ff);
        g->sh_front_face = gl_ff;
    }

    if (pipe->cull_mode == X3D_CULL_NONE) {
        if (g->sh_cull_enable != 0) { g->gl.Disable(XGL_CULL_FACE); g->sh_cull_enable = 0; }
    } else {
        if (g->sh_cull_enable != 1) { g->gl.Enable(XGL_CULL_FACE); g->sh_cull_enable = 1; }
        XglEnum cm = (pipe->cull_mode == X3D_CULL_FRONT) ? XGL_FRONT : XGL_BACK;
        if (g->sh_cull_mode != cm) { g->gl.CullFace(cm); g->sh_cull_mode = cm; }
    }

    if (pipe->depth_bias_enable) {
        if (g->sh_poly_offset != 1) { g->gl.Enable(XGL_POLYGON_OFFSET_FILL); g->sh_poly_offset = 1; }
        g->gl.PolygonOffset(pipe->depth_bias_slope, pipe->depth_bias_constant);
    } else if (g->sh_poly_offset != 0) {
        g->gl.Disable(XGL_POLYGON_OFFSET_FILL);
        g->sh_poly_offset = 0;
    }

    int a2c = pipe->alpha_to_coverage ? 1 : 0;
    if (g->sh_alpha_to_cov != a2c) {
        if (a2c) g->gl.Enable(XGL_SAMPLE_ALPHA_TO_COVERAGE);
        else g->gl.Disable(XGL_SAMPLE_ALPHA_TO_COVERAGE);
        g->sh_alpha_to_cov = a2c;
    }

    bool use_d = pipe->depth_test_enable && g->pass_has_depth;
    if (use_d) {
        if (g->sh_depth_test != 1) { g->gl.Enable(XGL_DEPTH_TEST); g->sh_depth_test = 1; }
        int dw = pipe->depth_write_enable ? 1 : 0;
        if (g->sh_depth_write != dw) { g->gl.DepthMask(dw ? XGL_TRUE : XGL_FALSE); g->sh_depth_write = dw; }
        XglEnum df = xgl_map_cmp(pipe->depth_compare);
        if (g->sh_depth_func != df) { g->gl.DepthFunc(df); g->sh_depth_func = df; }
    } else {
        if (g->sh_depth_test != 0) { g->gl.Disable(XGL_DEPTH_TEST); g->sh_depth_test = 0; }
        if (g->sh_depth_write != 0) { g->gl.DepthMask(XGL_FALSE); g->sh_depth_write = 0; }
    }

    xgl_apply_stencil_state(g, pipe);

    if (pipe->color_target_count == 0u && g->pass_color_count == 0u && !g->pass_has_depth && !g->pass_has_stencil) {
        g->gl.Enable(XGL_RASTERIZER_DISCARD);
    } else {
        g->gl.Disable(XGL_RASTERIZER_DISCARD);
    }

    bool per_buf_blend = (g->gl.Enablei && g->gl.Disablei &&
                          g->gl.BlendFuncSeparatei && g->gl.BlendEquationSeparatei && g->gl.ColorMaski);
    for (uint32_t i = 0u; i < pipe->color_target_count; ++i) {
        const X3dColorTargetState *ct = &pipe->color_targets[i];
        XglBoolean mr = (ct->write_mask & 1u) ? XGL_TRUE : XGL_FALSE;
        XglBoolean mg = (ct->write_mask & 2u) ? XGL_TRUE : XGL_FALSE;
        XglBoolean mb = (ct->write_mask & 4u) ? XGL_TRUE : XGL_FALSE;
        XglBoolean ma = (ct->write_mask & 8u) ? XGL_TRUE : XGL_FALSE;
        if (per_buf_blend) {
            g->gl.ColorMaski(i, mr, mg, mb, ma);
            if (ct->blend_enable) {
                g->gl.Enablei(XGL_BLEND, i);
                g->gl.BlendFuncSeparatei(i, xgl_map_blend_factor(ct->color_src),
                                         xgl_map_blend_factor(ct->color_dst),
                                         xgl_map_blend_factor(ct->alpha_src),
                                         xgl_map_blend_factor(ct->alpha_dst));
                g->gl.BlendEquationSeparatei(i, xgl_map_blend_op(ct->color_op),
                                             xgl_map_blend_op(ct->alpha_op));
            } else {
                g->gl.Disablei(XGL_BLEND, i);
            }
            g->sh_blend_enable = -1;
            g->sh_color_mask = 0xFFu;
        } else if (i == 0u) {
            g->gl.ColorMask(mr, mg, mb, ma);
            g->sh_color_mask = ct->write_mask;
            if (ct->blend_enable) {
                g->gl.Enable(XGL_BLEND);
                g->sh_blend_enable = 1;
                g->gl.BlendFuncSeparate(xgl_map_blend_factor(ct->color_src),
                                        xgl_map_blend_factor(ct->color_dst),
                                        xgl_map_blend_factor(ct->alpha_src),
                                        xgl_map_blend_factor(ct->alpha_dst));
                g->gl.BlendEquationSeparate(xgl_map_blend_op(ct->color_op),
                                            xgl_map_blend_op(ct->alpha_op));
            } else {
                g->gl.Disable(XGL_BLEND);
                g->sh_blend_enable = 0;
            }
        }
    }

    g->bound_rpipe = pipe;
    return X3D_OK;
}

static X3dStatus x3d_gl_set_viewport(X3dDevice *dev, float x, float y, float w, float h,
                                     float min_depth, float max_depth)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;
    if (w < 0.0f || h < 0.0f) return X3D_ERR_INVALID_ARG;

    /* Because gl_Position.y is flipped and RHI row 0 == GL FBO y 0,
     * top-left viewport (x, y, w, h) maps 1:1 to glViewport(x, y, w, h)! */
    g->gl.Viewport((XglInt)lroundf(x), (XglInt)lroundf(y), (XglSizei)lroundf(w), (XglSizei)lroundf(h));
    if (g->gl.DepthRange) g->gl.DepthRange((XglDouble)min_depth, (XglDouble)max_depth);
    else if (g->gl.DepthRangef) g->gl.DepthRangef(min_depth, max_depth);
    return X3D_OK;
}

static X3dStatus x3d_gl_set_scissor(X3dDevice *dev, int32_t x, int32_t y, uint32_t w, uint32_t h)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;

    int64_t x0 = x;
    int64_t y0 = y;
    int64_t x1 = x0 + (int64_t)w;
    int64_t y1 = y0 + (int64_t)h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int64_t)g->pass_w) x1 = (int64_t)g->pass_w;
    if (y1 > (int64_t)g->pass_h) y1 = (int64_t)g->pass_h;

    if (x1 <= x0 || y1 <= y0) {
        g->scissor_empty = true;
        return X3D_OK;
    }
    g->scissor_empty = false;
    xgl_set_scissor_en(g, true);
    g->gl.Scissor((XglInt)x0, (XglInt)y0, (XglSizei)(x1 - x0), (XglSizei)(y1 - y0));
    return X3D_OK;
}

static X3dStatus x3d_gl_set_blend_constant(X3dDevice *dev, const float rgba[4])
{
    if (!dev || !dev->impl || !rgba) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;

    memcpy(g->blend_const, rgba, 4u * sizeof(float));
    g->gl.BlendColor(rgba[0], rgba[1], rgba[2], rgba[3]);
    return X3D_OK;
}

static X3dStatus x3d_gl_set_stencil_reference(X3dDevice *dev, uint32_t front_ref, uint32_t back_ref)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;

    g->stencil_front_ref = front_ref;
    g->stencil_back_ref = back_ref;
    if (g->bound_rpipe && g->bound_rpipe->stencil_test_enable && g->pass_has_stencil) {
        g->gl.StencilFuncSeparate(XGL_FRONT, xgl_map_cmp(g->bound_rpipe->stencil_front.compare),
                                  (XglInt)front_ref, g->bound_rpipe->stencil_read_mask);
        g->gl.StencilFuncSeparate(XGL_BACK, xgl_map_cmp(g->bound_rpipe->stencil_back.compare),
                                  (XglInt)back_ref, g->bound_rpipe->stencil_read_mask);
    }
    return X3D_OK;
}

static X3dStatus x3d_gl_set_vertex_buffer(X3dDevice *dev, uint32_t slot, X3dBuffer *buf, uint64_t offset)
{
    if (!dev || !dev->impl || !buf || !buf->gl_id) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;
    if (slot >= X3D_MAX_VERTEX_BUFFERS) return X3D_ERR_LIMIT;
    if (offset > buf->byte_size) return X3D_ERR_INVALID_ARG;

    g->bound_vbs[slot] = buf;
    g->bound_vb_offsets[slot] = offset;
    return X3D_OK;
}

static X3dStatus x3d_gl_set_index_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset, X3dIndexFormat fmt)
{
    if (!dev || !dev->impl || !buf || !buf->gl_id) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;
    if (offset > buf->byte_size) return X3D_ERR_INVALID_ARG;

    g->bound_ibuf = buf;
    g->bound_ibuf_offset = offset;
    g->bound_ifmt = fmt;
    return X3D_OK;
}

static X3dStatus xgl_bind_resources_common(X3dGlImpl *g, const X3dResourceBindings *bindings, bool is_compute)
{
    if (bindings->inline_uniform_bytes > 0u && bindings->inline_uniform_data) {
        size_t off = 0u, asz = 0u;
        X3dStatus st = xgl_ring_ubo_upload(g, bindings->inline_uniform_data,
                                           bindings->inline_uniform_bytes, &off, &asz);
        if (st != X3D_OK) return st;
        g->gl.BindBufferRange(XGL_UNIFORM_BUFFER, 0u, g->ring_ubo, (XglIntptr)off, (XglSizeiptr)asz);
    }

    for (uint32_t i = 0u; i < bindings->buffer_count; ++i) {
        const X3dBufferBinding *bb = &bindings->buffers[i];
        if (!bb->buffer || !bb->buffer->gl_id) continue;
        uint32_t slot = 1u + bb->group * 8u + bb->binding;
        if (bb->is_storage && !(!g->host.is_gles && g->gl.GetProgramResourceIndex && g->gl.ShaderStorageBlockBinding)) {
            slot = bb->group * 8u + bb->binding;
        }
        if (slot >= 31u) return X3D_ERR_LIMIT;
        XglEnum target = bb->is_storage ? XGL_SHADER_STORAGE_BUFFER : XGL_UNIFORM_BUFFER;
        if (bb->is_storage && g->caps.max_storage_buffer_bytes == 0ULL) {
            return X3D_ERR_UNSUPPORTED;
        }
        uint64_t rem = (bb->offset < bb->buffer->byte_size) ? (bb->buffer->byte_size - bb->offset) : 0ULL;
        uint64_t sz = bb->size ? bb->size : rem;
        if (bb->offset == 0ULL && (bb->size == 0ULL || sz >= bb->buffer->byte_size)) {
            g->gl.BindBufferBase(target, slot, bb->buffer->gl_id);
        } else if (sz > 0ULL) {
            g->gl.BindBufferRange(target, slot, bb->buffer->gl_id, (XglIntptr)bb->offset, (XglSizeiptr)sz);
        }
    }

    if (!is_compute) {
        g->bound_xfb_buf = bindings->xfb_buffer;
        g->bound_xfb_offset = bindings->xfb_offset;
        g->bound_xfb_size = bindings->xfb_size;
    }

    for (uint32_t i = 0u; i < bindings->texture_count; ++i) {
        const X3dTextureBinding *tb = &bindings->textures[i];
        uint32_t unit = tb->texture_slot;
        if (unit >= 16u) continue;

        if (tb->texture && tb->texture->gl_id && !tb->texture->is_rbo) {
            X3dTexture *t = tb->texture;
            xgl_bind_unit_tex(g, unit, t->gl_target, t->gl_id);
            if (t->desc.sample_count <= 1u) {
                uint32_t tot_mips = t->desc.mip_level_count;
                uint32_t bmip = (tb->base_mip < tot_mips) ? tb->base_mip : (tot_mips - 1u);
                uint32_t emips = tb->mip_count ? tb->mip_count : (tot_mips - bmip);
                if (bmip + emips > tot_mips) emips = tot_mips - bmip;
                int32_t max_lv = (int32_t)(bmip + emips - 1u);
                if (t->cur_base_level != (int32_t)bmip) {
                    g->gl.TexParameteri(t->gl_target, XGL_TEXTURE_BASE_LEVEL, (XglInt)bmip);
                    t->cur_base_level = (int32_t)bmip;
                }
                if (t->cur_max_level != max_lv) {
                    g->gl.TexParameteri(t->gl_target, XGL_TEXTURE_MAX_LEVEL, (XglInt)max_lv);
                    t->cur_max_level = max_lv;
                }
            }
            if (is_compute && (t->desc.usage & X3D_TEX_STORAGE) && g->gl.BindImageTexture) {
                XglBoolean layered = (t->desc.dim != X3D_TEX_DIM_RHI_2D && tb->layer_count != 1u) ? XGL_TRUE : XGL_FALSE;
                g->gl.BindImageTexture(unit, t->gl_id, (XglInt)tb->base_mip, layered,
                                       (XglInt)tb->base_layer, XGL_READ_WRITE, t->internal_fmt);
            }

            XglUint smp_id = 0u;
            if (tb->sampler && tb->sampler->gl_id) {
                smp_id = tb->sampler->gl_id;
            } else {
                bool need_nearest = t->is_integer || x3d_format_is_depth_stencil(t->desc.format) ||
                                    (!g->caps.supports_float32_filterable &&
                                     (t->desc.format == X3D_FMT_R32_FLOAT ||
                                      t->desc.format == X3D_FMT_RG32_FLOAT ||
                                      t->desc.format == X3D_FMT_RGBA32_FLOAT));
                smp_id = need_nearest ? g->smp_nearest_clamp : g->smp_linear_clamp;
            }
            if (g->bound_smp[unit] != smp_id) {
                g->gl.BindSampler(unit, smp_id);
                g->bound_smp[unit] = smp_id;
            }
        } else {
            xgl_bind_unit_tex(g, unit, XGL_TEXTURE_2D, g->dummy_tex_2d);
            if (g->bound_smp[unit] != g->smp_nearest_clamp) {
                g->gl.BindSampler(unit, g->smp_nearest_clamp);
                g->bound_smp[unit] = g->smp_nearest_clamp;
            }
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_gl_set_render_resources(X3dDevice *dev, const X3dResourceBindings *bindings)
{
    if (!dev || !dev->impl || !bindings) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;
    return xgl_bind_resources_common(g, bindings, false);
}

static X3dStatus x3d_gl_begin_query(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass || qs->type != X3D_QUERY_OCCLUSION ||
        qs != g->active_occlusion_qs || g->running_query_qs != NULL) {
        return X3D_ERR_VALIDATION;
    }
    if (index >= qs->count) return X3D_ERR_INVALID_ARG;

    g->gl.BeginQuery(qs->gl_target, qs->gl_ids[index]);
    qs->written[index] = true;
    g->running_query_qs = qs;
    return X3D_OK;
}

static X3dStatus x3d_gl_end_query(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass || qs->type != X3D_QUERY_OCCLUSION ||
        qs != g->active_occlusion_qs || g->running_query_qs != qs) {
        return X3D_ERR_VALIDATION;
    }
    if (index >= qs->count) return X3D_ERR_INVALID_ARG;

    g->gl.EndQuery(qs->gl_target);
    g->running_query_qs = NULL;
    return X3D_OK;
}

static X3dStatus xgl_bind_draw_vao(X3dGlImpl *g, int32_t sw_base_vert, uint32_t first_inst)
{
    const X3dRenderPipeline *p = g->bound_rpipe;
    if (g->cur_vao != g->main_vao) {
        g->gl.BindVertexArray(g->main_vao);
        g->cur_vao = g->main_vao;
    }

    uint32_t min_stride[X3D_MAX_VERTEX_BUFFERS];
    memset(min_stride, 0, sizeof(min_stride));
    for (uint32_t i = 0u; i < p->va_count; ++i) {
        XglInt comps = 0; XglEnum tp = 0u; XglBoolean nm = 0u; bool ii = false; uint32_t ab = 0u;
        (void)xgl_map_vert_fmt(p->vas[i].format, &comps, &tp, &nm, &ii, &ab);
        uint32_t sl = p->vas[i].buffer_slot;
        if (p->vas[i].offset + ab > min_stride[sl]) min_stride[sl] = p->vas[i].offset + ab;
    }

    uint32_t used_mask = 0u;
    for (uint32_t i = 0u; i < p->va_count; ++i) {
        const X3dVertexAttr *va = &p->vas[i];
        uint32_t slot = va->buffer_slot;
        X3dBuffer *vb = g->bound_vbs[slot];
        if (!vb || !vb->gl_id) return X3D_ERR_VALIDATION;

        bool per_inst = (slot < p->vb_count) ? p->vbs[slot].step_per_instance : false;
        uint32_t step_rate = (slot < p->vb_count && per_inst) ? p->vbs[slot].instance_step_rate : 0u;
        uint32_t stride = (slot < p->vb_count && p->vbs[slot].array_stride)
                              ? p->vbs[slot].array_stride
                              : ((min_stride[slot] + 3u) & ~3u);

        int64_t byte_off = (int64_t)g->bound_vb_offsets[slot] + (int64_t)va->offset;
        if (!per_inst && sw_base_vert != 0) {
            byte_off += (int64_t)sw_base_vert * (int64_t)stride;
        } else if (per_inst && first_inst > 0u && step_rate > 0u) {
            byte_off += (int64_t)(first_inst / step_rate) * (int64_t)stride;
        }
        if (byte_off < 0) return X3D_ERR_INVALID_ARG;

        XglInt comps = 0; XglEnum tp = 0u; XglBoolean nm = 0u; bool ii = false; uint32_t ab = 0u;
        (void)xgl_map_vert_fmt(va->format, &comps, &tp, &nm, &ii, &ab);

        uint32_t loc = va->shader_location;
        used_mask |= (1u << loc);
        if ((g->enabled_attrib_mask & (1u << loc)) == 0u) {
            g->gl.EnableVertexAttribArray(loc);
            g->enabled_attrib_mask |= (1u << loc);
        }
        g->gl.BindBuffer(XGL_ARRAY_BUFFER, vb->gl_id);
        if (p->va_force_int[i] && nm == XGL_FALSE) {
            g->gl.VertexAttribIPointer(loc, comps, tp, (XglSizei)stride, (const void *)(uintptr_t)byte_off);
        } else {
            g->gl.VertexAttribPointer(loc, comps, tp, nm, (XglSizei)stride, (const void *)(uintptr_t)byte_off);
        }
        g->gl.VertexAttribDivisor(loc, per_inst ? step_rate : 0u);
    }

    uint32_t stale = g->enabled_attrib_mask & ~used_mask;
    if (stale) {
        for (uint32_t loc = 0u; loc < 16u; ++loc) {
            if (stale & (1u << loc)) {
                g->gl.DisableVertexAttribArray(loc);
            }
        }
        g->enabled_attrib_mask = used_mask;
    }
    return X3D_OK;
}

static void xgl_begin_xfb_if_needed(X3dGlImpl *g)
{
    if (g->bound_rpipe && g->bound_rpipe->has_xfb && g->bound_xfb_buf && g->bound_xfb_buf->gl_id) {
        uint64_t rem = (g->bound_xfb_offset < g->bound_xfb_buf->byte_size)
                           ? (g->bound_xfb_buf->byte_size - g->bound_xfb_offset) : 0ULL;
        uint64_t sz = g->bound_xfb_size ? g->bound_xfb_size : rem;
        if (g->bound_xfb_offset == 0ULL && (g->bound_xfb_size == 0ULL || sz >= g->bound_xfb_buf->byte_size)) {
            g->gl.BindBufferBase(XGL_TRANSFORM_FEEDBACK_BUFFER, 0u, g->bound_xfb_buf->gl_id);
        } else if (sz > 0ULL) {
            g->gl.BindBufferRange(XGL_TRANSFORM_FEEDBACK_BUFFER, 0u, g->bound_xfb_buf->gl_id,
                                  (XglIntptr)g->bound_xfb_offset, (XglSizeiptr)sz);
        }
        g->gl.BeginTransformFeedback(g->bound_rpipe->xfb_prim_mode);
    }
}

static void xgl_end_xfb_if_needed(X3dGlImpl *g)
{
    if (g->bound_rpipe && g->bound_rpipe->has_xfb && g->bound_xfb_buf && g->bound_xfb_buf->gl_id) {
        g->gl.EndTransformFeedback();
    }
}

static X3dStatus x3d_gl_draw(X3dDevice *dev, uint32_t vertex_count, uint32_t instance_count,
                             uint32_t first_vertex, uint32_t first_instance)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass || !g->bound_rpipe) return X3D_ERR_VALIDATION;
    if (vertex_count == 0u || instance_count == 0u) return X3D_OK;

    X3dStatus st = xgl_bind_draw_vao(g, 0, first_instance);
    if (st != X3D_OK) return st;

    g->stats.draw_calls++;
    if (g->scissor_empty) return X3D_OK;

    xgl_begin_xfb_if_needed(g);
    if (instance_count == 1u) {
        g->gl.DrawArrays(g->bound_rpipe->prim_mode, (XglInt)first_vertex, (XglSizei)vertex_count);
    } else {
        g->gl.DrawArraysInstanced(g->bound_rpipe->prim_mode, (XglInt)first_vertex,
                                  (XglSizei)vertex_count, (XglSizei)instance_count);
    }
    xgl_end_xfb_if_needed(g);
    return X3D_OK;
}

static X3dStatus x3d_gl_draw_indexed(X3dDevice *dev, uint32_t index_count, uint32_t instance_count,
                                     uint32_t first_index, int32_t base_vertex, uint32_t first_instance)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass || !g->bound_rpipe || !g->bound_ibuf) return X3D_ERR_VALIDATION;
    if (index_count == 0u || instance_count == 0u) return X3D_OK;

    uint64_t elem_bytes = (g->bound_ifmt == X3D_INDEX_UINT32) ? 4ULL : 2ULL;
    uint64_t byte_off = g->bound_ibuf_offset + (uint64_t)first_index * elem_bytes;
    if (byte_off + (uint64_t)index_count * elem_bytes > g->bound_ibuf->byte_size) {
        return X3D_ERR_INVALID_ARG;
    }

    bool hw_bv = (base_vertex == 0) ||
                 (instance_count == 1u ? (g->gl.DrawElementsBaseVertex != NULL)
                                       : (g->gl.DrawElementsInstancedBaseVertex != NULL));
    X3dStatus st = xgl_bind_draw_vao(g, hw_bv ? 0 : base_vertex, first_instance);
    if (st != X3D_OK) return st;

    g->stats.draw_calls++;
    if (g->scissor_empty) return X3D_OK;

    g->gl.BindBuffer(XGL_ELEMENT_ARRAY_BUFFER, g->bound_ibuf->gl_id);
    XglEnum idx_type = (g->bound_ifmt == X3D_INDEX_UINT32) ? XGL_UNSIGNED_INT : XGL_UNSIGNED_SHORT;
    const void *idx_ptr = (const void *)(uintptr_t)byte_off;

    xgl_begin_xfb_if_needed(g);
    if (base_vertex != 0 && hw_bv) {
        if (instance_count == 1u) {
            g->gl.DrawElementsBaseVertex(g->bound_rpipe->prim_mode, (XglSizei)index_count,
                                         idx_type, idx_ptr, (XglInt)base_vertex);
        } else {
            g->gl.DrawElementsInstancedBaseVertex(g->bound_rpipe->prim_mode, (XglSizei)index_count,
                                                  idx_type, idx_ptr, (XglSizei)instance_count, (XglInt)base_vertex);
        }
    } else {
        if (instance_count == 1u) {
            g->gl.DrawElements(g->bound_rpipe->prim_mode, (XglSizei)index_count, idx_type, idx_ptr);
        } else {
            g->gl.DrawElementsInstanced(g->bound_rpipe->prim_mode, (XglSizei)index_count,
                                        idx_type, idx_ptr, (XglSizei)instance_count);
        }
    }
    xgl_end_xfb_if_needed(g);
    return X3D_OK;
}

static X3dStatus x3d_gl_end_render_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_render_pass) return X3D_ERR_VALIDATION;

    if (g->running_query_qs) {
        g->gl.EndQuery(g->running_query_qs->gl_target);
        g->running_query_qs = NULL;
    }
    g->gl.Disable(XGL_RASTERIZER_DISCARD);

    /* Hardware MSAA resolve via glBlitFramebuffer */
    if (g->resolve_count > 0u) {
        xgl_set_scissor_en(g, false);
        for (uint32_t i = 0u; i < g->resolve_count; ++i) {
            const XglPassResolve *pr = &g->resolves[i];
            uint32_t rw = xgl_mip_dim(pr->src->desc.width, pr->src_mip);
            uint32_t rh = xgl_mip_dim(pr->src->desc.height, pr->src_mip);

            g->gl.BindFramebuffer(XGL_READ_FRAMEBUFFER, g->scratch_read_fbo);
            xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, pr->src, pr->src_mip, pr->src_slice);
            g->gl.ReadBuffer(XGL_COLOR_ATTACHMENT0);

            g->gl.BindFramebuffer(XGL_DRAW_FRAMEBUFFER, g->scratch_draw_fbo);
            xgl_fbo_attach(g, XGL_DRAW_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, pr->dst, pr->dst_mip, pr->dst_slice);
            XglEnum att0 = XGL_COLOR_ATTACHMENT0;
            g->gl.DrawBuffers(1, &att0);

            g->gl.BlitFramebuffer(0, 0, (XglInt)rw, (XglInt)rh,
                                  0, 0, (XglInt)rw, (XglInt)rh,
                                  XGL_COLOR_BUFFER_BIT, XGL_NEAREST);

            xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, NULL, 0u, 0u);
            xgl_fbo_attach(g, XGL_DRAW_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, NULL, 0u, 0u);
        }
    }

    g->gl.BindFramebuffer(XGL_FRAMEBUFFER, 0u);
    g->in_render_pass = false;
    g->bound_rpipe = NULL;
    g->bound_ibuf = NULL;
    g->active_occlusion_qs = NULL;
    return X3D_OK;
}

/* =========================================================================
 * Compute Pass
 * ========================================================================= */

static X3dStatus x3d_gl_begin_compute_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_commands || g->in_render_pass || g->in_compute_pass) return X3D_ERR_VALIDATION;
    if (!g->caps.supports_compute || !g->gl.DispatchCompute) return X3D_ERR_UNSUPPORTED;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    g->in_compute_pass = true;
    g->bound_cpipe = NULL;
    return X3D_OK;
}

static X3dStatus x3d_gl_set_compute_pipeline(X3dDevice *dev, X3dComputePipeline *pipe)
{
    if (!dev || !dev->impl || !pipe || !pipe->gl_prog) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_compute_pass) return X3D_ERR_VALIDATION;

    xgl_use_prog(g, pipe->gl_prog);
    g->bound_cpipe = pipe;
    return X3D_OK;
}

static X3dStatus x3d_gl_set_compute_resources(X3dDevice *dev, const X3dResourceBindings *bindings)
{
    if (!dev || !dev->impl || !bindings) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_compute_pass) return X3D_ERR_VALIDATION;
    return xgl_bind_resources_common(g, bindings, true);
}

static X3dStatus x3d_gl_dispatch_workgroups(X3dDevice *dev, uint32_t x, uint32_t y, uint32_t z)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_compute_pass || !g->bound_cpipe || !g->gl.DispatchCompute) return X3D_ERR_VALIDATION;
    if (x == 0u || y == 0u || z == 0u) return X3D_OK;

    g->stats.compute_dispatches++;
    g->gl.DispatchCompute((XglUint)x, (XglUint)y, (XglUint)z);
    if (g->gl.MemoryBarrier) {
        g->gl.MemoryBarrier(XGL_ALL_BARRIER_BITS);
    }
    return X3D_OK;
}

static X3dStatus x3d_gl_end_compute_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_compute_pass) return X3D_ERR_VALIDATION;

    if (g->gl.MemoryBarrier) {
        g->gl.MemoryBarrier(XGL_ALL_BARRIER_BITS);
    }
    g->in_compute_pass = false;
    g->bound_cpipe = NULL;
    return X3D_OK;
}

/* =========================================================================
 * Transfers, Scaled/Flipped Blit, Timestamps & Submission
 * ========================================================================= */

static X3dStatus x3d_gl_copy_buffer_to_buffer(X3dDevice *dev, X3dBuffer *src, uint64_t src_off,
                                              X3dBuffer *dst, uint64_t dst_off, uint64_t bytes)
{
    if (!dev || !dev->impl || !src || !dst || !src->gl_id || !dst->gl_id) return X3D_ERR_INVALID_ARG;
    if (src_off > src->byte_size || bytes > src->byte_size - src_off) return X3D_ERR_INVALID_ARG;
    if (dst_off > dst->byte_size || bytes > dst->byte_size - dst_off) return X3D_ERR_INVALID_ARG;
    if (bytes == 0u) return X3D_OK;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g->in_render_pass || g->in_compute_pass) return X3D_ERR_VALIDATION;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    g->gl.BindBuffer(XGL_COPY_READ_BUFFER, src->gl_id);
#if defined(__APPLE__)
    /* Avoid noisy Apple Silicon GL-on-Metal stderr log from gldCopyBufferSubData */
    if (src->gl_id != dst->gl_id) {
        const void *mapped = g->gl.MapBufferRange(XGL_COPY_READ_BUFFER, (XglIntptr)src_off,
                                                  (XglSizeiptr)bytes, XGL_MAP_READ_BIT);
        if (mapped) {
            g->gl.BindBuffer(XGL_COPY_WRITE_BUFFER, dst->gl_id);
            g->gl.BufferSubData(XGL_COPY_WRITE_BUFFER, (XglIntptr)dst_off, (XglSizeiptr)bytes, mapped);
            (void)g->gl.UnmapBuffer(XGL_COPY_READ_BUFFER);
            g->gl.BindBuffer(XGL_COPY_READ_BUFFER, 0u);
            g->gl.BindBuffer(XGL_COPY_WRITE_BUFFER, 0u);
            return X3D_OK;
        }
    } else {
        void *tmp = x3d_alloc(&dev->alloc, (size_t)bytes);
        if (tmp) {
            if (g->gl.GetBufferSubData) {
                g->gl.GetBufferSubData(XGL_COPY_READ_BUFFER, (XglIntptr)src_off, (XglSizeiptr)bytes, tmp);
                g->gl.BufferSubData(XGL_COPY_READ_BUFFER, (XglIntptr)dst_off, (XglSizeiptr)bytes, tmp);
                g->gl.BindBuffer(XGL_COPY_READ_BUFFER, 0u);
                x3d_free(&dev->alloc, tmp, (size_t)bytes);
                return X3D_OK;
            }
            x3d_free(&dev->alloc, tmp, (size_t)bytes);
        }
    }
#endif
    g->gl.BindBuffer(XGL_COPY_WRITE_BUFFER, dst->gl_id);
    g->gl.CopyBufferSubData(XGL_COPY_READ_BUFFER, XGL_COPY_WRITE_BUFFER,
                            (XglIntptr)src_off, (XglIntptr)dst_off, (XglSizeiptr)bytes);
    g->gl.BindBuffer(XGL_COPY_READ_BUFFER, 0u);
    g->gl.BindBuffer(XGL_COPY_WRITE_BUFFER, 0u);
    return X3D_OK;
}

static X3dStatus xgl_blit_fbo_slice(X3dGlImpl *g,
                                    const X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                                    int32_t sx0, int32_t sy0, int32_t sx1, int32_t sy1,
                                    X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                                    int32_t dx0, int32_t dy0, int32_t dx1, int32_t dy1,
                                    XglEnum filter)
{
    bool is_ds = x3d_format_is_depth_stencil(src->desc.format);
    bool has_d = xgl_fmt_has_depth(src->desc.format);
    bool has_s = xgl_fmt_has_stencil(src->desc.format);

    xgl_set_scissor_en(g, false);
    g->gl.BindFramebuffer(XGL_READ_FRAMEBUFFER, g->scratch_read_fbo);
    g->gl.BindFramebuffer(XGL_DRAW_FRAMEBUFFER, g->scratch_draw_fbo);

    XglBitfield mask = XGL_COLOR_BUFFER_BIT;
    if (is_ds) {
        XglEnum att = (has_d && has_s) ? XGL_DEPTH_STENCIL_ATTACHMENT :
                      (has_d ? XGL_DEPTH_ATTACHMENT : XGL_STENCIL_ATTACHMENT);
        xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, att, src, src_mip, src_slice);
        xgl_fbo_attach(g, XGL_DRAW_FRAMEBUFFER, att, dst, dst_mip, dst_slice);
        g->gl.ReadBuffer(XGL_NONE);
        XglEnum none_buf = XGL_NONE;
        g->gl.DrawBuffers(1, &none_buf);
        mask = (has_d ? XGL_DEPTH_BUFFER_BIT : 0u) | (has_s ? XGL_STENCIL_BUFFER_BIT : 0u);
        filter = XGL_NEAREST;
    } else {
        xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, src, src_mip, src_slice);
        xgl_fbo_attach(g, XGL_DRAW_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, dst, dst_mip, dst_slice);
        g->gl.ReadBuffer(XGL_COLOR_ATTACHMENT0);
        XglEnum att0 = XGL_COLOR_ATTACHMENT0;
        g->gl.DrawBuffers(1, &att0);
    }

    X3dStatus st = X3D_OK;
    if (g->gl.CheckFramebufferStatus(XGL_READ_FRAMEBUFFER) != XGL_FRAMEBUFFER_COMPLETE ||
        g->gl.CheckFramebufferStatus(XGL_DRAW_FRAMEBUFFER) != XGL_FRAMEBUFFER_COMPLETE) {
        st = X3D_ERR_UNSUPPORTED;
    } else {
        (void)g->gl.GetError();
        g->gl.BlitFramebuffer(sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, mask, filter);
        if (g->gl.GetError() != XGL_NO_ERROR) st = X3D_ERR_BACKEND;
    }

    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_DEPTH_ATTACHMENT, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_READ_FRAMEBUFFER, XGL_STENCIL_ATTACHMENT, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_DRAW_FRAMEBUFFER, XGL_COLOR_ATTACHMENT0, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_DRAW_FRAMEBUFFER, XGL_DEPTH_ATTACHMENT, NULL, 0u, 0u);
    xgl_fbo_attach(g, XGL_DRAW_FRAMEBUFFER, XGL_STENCIL_ATTACHMENT, NULL, 0u, 0u);
    g->gl.BindFramebuffer(XGL_FRAMEBUFFER, 0u);

    if (st == X3D_OK && dst->ext_surface) dst->ext_dirty_from_gpu = true;
    return st;
}

static X3dStatus x3d_gl_copy_texture_to_texture(X3dDevice *dev,
                                                X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                                                uint32_t sx, uint32_t sy, uint32_t sz,
                                                X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                                                uint32_t dx, uint32_t dy, uint32_t dz,
                                                uint32_t w, uint32_t h, uint32_t d)
{
    if (!dev || !dev->impl || !src || !dst || !src->gl_id || !dst->gl_id) return X3D_ERR_INVALID_ARG;
    if (src_mip >= src->desc.mip_level_count || dst_mip >= dst->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (w == 0u || h == 0u || d == 0u) return X3D_OK;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g->in_render_pass || g->in_compute_pass) return X3D_ERR_VALIDATION;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    for (uint32_t layer = 0u; layer < d; ++layer) {
        X3dStatus st = xgl_blit_fbo_slice(g,
                                          src, src_mip, src_slice + sz + layer,
                                          (int32_t)sx, (int32_t)sy, (int32_t)(sx + w), (int32_t)(sy + h),
                                          dst, dst_mip, dst_slice + dz + layer,
                                          (int32_t)dx, (int32_t)dy, (int32_t)(dx + w), (int32_t)(dy + h),
                                          XGL_NEAREST);
        if (st != X3D_OK) return st;
    }
    return X3D_OK;
}

static X3dStatus x3d_gl_blit_texture(X3dDevice *dev,
                                     X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                                     int32_t sx0, int32_t sy0, int32_t sx1, int32_t sy1,
                                     X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                                     int32_t dx0, int32_t dy0, int32_t dx1, int32_t dy1,
                                     X3dFilterMode filter)
{
    if (!dev || !dev->impl || !src || !dst || !src->gl_id || !dst->gl_id) return X3D_ERR_INVALID_ARG;
    if (src_mip >= src->desc.mip_level_count || dst_mip >= dst->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (dst->desc.sample_count > 1u || x3d_format_is_depth_stencil(dst->desc.format)) return X3D_ERR_UNSUPPORTED;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (g->in_render_pass || g->in_compute_pass) return X3D_ERR_VALIDATION;
    if (dx0 == dx1 || dy0 == dy1 || sx0 == sx1 || sy0 == sy1) return X3D_OK;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    XglEnum gl_flt = (filter == X3D_FILTER_LINEAR && !src->is_integer && !dst->is_integer)
                         ? XGL_LINEAR : XGL_NEAREST;

    /* GL 3.3 / GLES 3.0 forbid scaled/flipped glBlitFramebuffer directly from MSAA source:
     * resolve 1:1 to a temporary 1x texture first, then scale/flip to dst! */
    if (src->desc.sample_count > 1u) {
        bool is_1to1 = (sx1 > sx0 && sy1 > sy0 && dx1 > dx0 && dy1 > dy0 &&
                        (sx1 - sx0) == (dx1 - dx0) && (sy1 - sy0) == (dy1 - dy0));
        if (is_1to1) {
            return xgl_blit_fbo_slice(g, src, src_mip, src_slice, sx0, sy0, sx1, sy1,
                                      dst, dst_mip, dst_slice, dx0, dy0, dx1, dy1, XGL_NEAREST);
        }
        X3dTextureDesc td;
        memset(&td, 0, sizeof(td));
        td.dim = X3D_TEX_DIM_RHI_2D;
        td.format = src->desc.format;
        td.width = src->desc.width;
        td.height = src->desc.height;
        td.depth_or_array_layers = 1u;
        td.mip_level_count = 1u;
        td.sample_count = 1u;
        td.usage = X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST;
        X3dTexture *tmp_1x = NULL;
        X3dStatus st = x3d_gl_create_texture(dev, &td, &tmp_1x);
        if (st != X3D_OK) return st;

        st = xgl_blit_fbo_slice(g, src, 0u, 0u, 0, 0, (int32_t)td.width, (int32_t)td.height,
                                tmp_1x, 0u, 0u, 0, 0, (int32_t)td.width, (int32_t)td.height, XGL_NEAREST);
        if (st == X3D_OK) {
            st = xgl_blit_fbo_slice(g, tmp_1x, 0u, 0u, sx0, sy0, sx1, sy1,
                                    dst, dst_mip, dst_slice, dx0, dy0, dx1, dy1, gl_flt);
        }
        x3d_gl_destroy_texture(dev, tmp_1x);
        return st;
    }

    return xgl_blit_fbo_slice(g, src, src_mip, src_slice, sx0, sy0, sx1, sy1,
                              dst, dst_mip, dst_slice, dx0, dy0, dx1, dy1, gl_flt);
}

static X3dStatus x3d_gl_write_timestamp(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    if (qs->type != X3D_QUERY_TIMESTAMP || index >= qs->count) return X3D_ERR_INVALID_ARG;

    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_commands) return X3D_ERR_VALIDATION;
    if (!g->gl.QueryCounter) return X3D_ERR_UNSUPPORTED;

    g->gl.QueryCounter(qs->gl_ids[index], XGL_TIMESTAMP);
    qs->written[index] = true;
    return X3D_OK;
}

static X3dStatus x3d_gl_submit_commands(X3dDevice *dev, bool wait_for_completion)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!g->in_commands) return X3D_ERR_VALIDATION;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;

    if (g->in_render_pass) (void)x3d_gl_end_render_pass(dev);
    if (g->in_compute_pass) (void)x3d_gl_end_compute_pass(dev);
    g->in_commands = false;

    for (uint32_t i = 0u; i < g->dirty_surf_count; ++i) {
        if (g->dirty_surfs[i] && g->dirty_surfs[i]->ext_dirty_from_gpu) {
            xgl_sync_gpu_to_surface(dev, g->dirty_surfs[i]);
        }
    }
    g->dirty_surf_count = 0u;

    if (wait_for_completion) g->gl.Finish();
    else g->gl.Flush();
    return X3D_OK;
}

static X3dStatus x3d_gl_wait_idle(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dGlImpl *g = (X3dGlImpl *)dev->impl;
    if (!xgl_ensure_current(g)) return X3D_ERR_BACKEND;
    g->gl.Finish();
    return X3D_OK;
}

static const X3dDeviceOps k_x3d_gl_ops = {
    .destroy                   = x3d_gl_destroy,
    .get_caps                  = x3d_gl_get_caps,
    .get_stats                 = x3d_gl_get_stats,
    .reset_stats               = x3d_gl_reset_stats,
    .create_buffer             = x3d_gl_create_buffer,
    .destroy_buffer            = x3d_gl_destroy_buffer,
    .write_buffer              = x3d_gl_write_buffer,
    .read_buffer               = x3d_gl_read_buffer,
    .create_texture            = x3d_gl_create_texture,
    .destroy_texture           = x3d_gl_destroy_texture,
    .write_texture             = x3d_gl_write_texture,
    .read_texture              = x3d_gl_read_texture,
    .generate_mipmaps          = x3d_gl_generate_mipmaps,
    .export_surface            = x3d_gl_export_surface,
    .import_surface            = x3d_gl_import_surface,
    .create_sampler            = x3d_gl_create_sampler,
    .destroy_sampler           = x3d_gl_destroy_sampler,
    .create_shader_from_source = x3d_gl_create_shader_from_source,
    .destroy_shader            = x3d_gl_destroy_shader,
    .create_render_pipeline    = x3d_gl_create_render_pipeline,
    .destroy_render_pipeline   = x3d_gl_destroy_render_pipeline,
    .create_compute_pipeline   = x3d_gl_create_compute_pipeline,
    .destroy_compute_pipeline  = x3d_gl_destroy_compute_pipeline,
    .create_query_set          = x3d_gl_create_query_set,
    .destroy_query_set         = x3d_gl_destroy_query_set,
    .read_query_results        = x3d_gl_read_query_results,
    .begin_commands            = x3d_gl_begin_commands,
    .begin_render_pass         = x3d_gl_begin_render_pass,
    .set_render_pipeline       = x3d_gl_set_render_pipeline,
    .set_viewport              = x3d_gl_set_viewport,
    .set_scissor               = x3d_gl_set_scissor,
    .set_blend_constant        = x3d_gl_set_blend_constant,
    .set_stencil_reference     = x3d_gl_set_stencil_reference,
    .set_vertex_buffer         = x3d_gl_set_vertex_buffer,
    .set_index_buffer          = x3d_gl_set_index_buffer,
    .set_render_resources      = x3d_gl_set_render_resources,
    .begin_query               = x3d_gl_begin_query,
    .end_query                 = x3d_gl_end_query,
    .draw                      = x3d_gl_draw,
    .draw_indexed              = x3d_gl_draw_indexed,
    .end_render_pass           = x3d_gl_end_render_pass,
    .begin_compute_pass        = x3d_gl_begin_compute_pass,
    .set_compute_pipeline      = x3d_gl_set_compute_pipeline,
    .set_compute_resources     = x3d_gl_set_compute_resources,
    .dispatch_workgroups       = x3d_gl_dispatch_workgroups,
    .end_compute_pass          = x3d_gl_end_compute_pass,
    .copy_buffer_to_buffer     = x3d_gl_copy_buffer_to_buffer,
    .copy_texture_to_texture   = x3d_gl_copy_texture_to_texture,
    .blit_texture              = x3d_gl_blit_texture,
    .write_timestamp           = x3d_gl_write_timestamp,
    .submit_commands           = x3d_gl_submit_commands,
    .wait_idle                 = x3d_gl_wait_idle
};

static X3dStatus x3d_gl_common_init_device(X3dBackendKind kind,
                                           const X3dAllocator *alloc,
                                           bool enable_validation,
                                           XglGetProcFn get_proc, void *loader_ctx,
                                           const XglHostHooks *hooks,
                                           X3dDevice **out_dev)
{
    if (!alloc || !get_proc || !hooks || !out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;

    X3dDevice *dev = (X3dDevice *)x3d_calloc(alloc, 1u, sizeof(X3dDevice));
    if (!dev) {
        if (hooks->destroy_host) hooks->destroy_host(hooks->host_ctx, alloc);
        return X3D_ERR_NOMEM;
    }

    X3dGlImpl *g = (X3dGlImpl *)x3d_calloc(alloc, 1u, sizeof(X3dGlImpl));
    if (!g) {
        if (hooks->destroy_host) hooks->destroy_host(hooks->host_ctx, alloc);
        x3d_free(alloc, dev, sizeof(X3dDevice));
        return X3D_ERR_NOMEM;
    }

    dev->abi_version = X3D_ABI_VERSION;
    dev->kind = kind;
    dev->alloc = *alloc;
    dev->ops = &k_x3d_gl_ops;
    dev->impl = g;
    g->host = *hooks;
    g->enable_validation = enable_validation;

    if (!xgl_ensure_current(g)) {
        x3d_gl_destroy(dev);
        return X3D_ERR_BACKEND;
    }
    if (!xgl_load_procs(&g->gl, get_proc, loader_ctx, g->host.is_gles)) {
        x3d_gl_destroy(dev);
        return X3D_ERR_UNSUPPORTED;
    }

    (void)g->gl.GetError();
    XglInt maj = 0, min = 0;
    g->gl.GetIntegerv(XGL_MAJOR_VERSION, &maj);
    g->gl.GetIntegerv(XGL_MINOR_VERSION, &min);
    if (g->gl.GetError() != XGL_NO_ERROR || maj <= 0) {
        const char *vstr = (const char *)g->gl.GetString(XGL_VERSION);
        maj = 3; min = g->host.is_gles ? 0 : 3;
        if (vstr) {
            const char *p = vstr;
            while (*p && (*p < '0' || *p > '9')) p++;
            if (*p) {
                maj = atoi(p);
                while (*p >= '0' && *p <= '9') p++;
                if (*p == '.') min = atoi(p + 1);
            }
        }
    }
    g->ver_major = (int)maj;
    g->ver_minor = (int)min;
    int ver_num = g->ver_major * 10 + g->ver_minor;
    if ((g->host.is_gles && ver_num < 30) || (!g->host.is_gles && ver_num < 32)) {
        x3d_gl_destroy(dev);
        return X3D_ERR_UNSUPPORTED;
    }

    if (!g->host.is_gles) {
        g->gl.Enable(XGL_FRAMEBUFFER_SRGB);
        g->gl.Enable(XGL_TEXTURE_CUBE_MAP_SEAMLESS);
        (void)g->gl.GetError();
    }

    const char *vend = (const char *)g->gl.GetString(XGL_VENDOR);
    const char *rend = (const char *)g->gl.GetString(XGL_RENDERER);
    const char *vers = (const char *)g->gl.GetString(XGL_VERSION);

    X3dDeviceCaps *c = &g->caps;
    c->backend = kind;
    snprintf(c->vendor_name, sizeof(c->vendor_name), "%s", vend ? vend : "OpenGL");
    snprintf(c->renderer_name, sizeof(c->renderer_name), "%s",
             rend ? rend : (g->host.is_gles ? "OpenGL ES 3.0 GPU" : "OpenGL Core GPU"));
    snprintf(c->api_version, sizeof(c->api_version), "%s",
             vers ? vers : (g->host.is_gles ? "OpenGL ES 3.0" : "OpenGL 3.3 Core"));

    XglInt iv = 0;
    iv = 4096; g->gl.GetIntegerv(XGL_MAX_TEXTURE_SIZE, &iv);          c->max_texture_2d = iv > 0 ? (uint32_t)iv : 4096u;
    iv = 256;  g->gl.GetIntegerv(XGL_MAX_3D_TEXTURE_SIZE, &iv);       c->max_texture_3d = iv > 0 ? (uint32_t)iv : 256u;
    iv = 4096; g->gl.GetIntegerv(XGL_MAX_CUBE_MAP_TEXTURE_SIZE, &iv); c->max_texture_cube = iv > 0 ? (uint32_t)iv : 4096u;
    iv = 256;  g->gl.GetIntegerv(XGL_MAX_ARRAY_TEXTURE_LAYERS, &iv);  c->max_array_layers = iv > 0 ? (uint32_t)iv : 256u;

    XglInt mca = 4, mdb = 4;
    g->gl.GetIntegerv(XGL_MAX_COLOR_ATTACHMENTS, &mca);
    g->gl.GetIntegerv(XGL_MAX_DRAW_BUFFERS, &mdb);
    uint32_t ca = (mca > 0 && mdb > 0) ? (uint32_t)(mca < mdb ? mca : mdb) : 4u;
    c->max_color_attachments = ca > X3D_MAX_COLOR_ATTACHMENTS ? X3D_MAX_COLOR_ATTACHMENTS : ca;

    iv = 16; g->gl.GetIntegerv(XGL_MAX_VERTEX_ATTRIBS, &iv);
    c->max_vertex_attribs = (iv > 0 && iv < 16) ? (uint32_t)iv : 16u;
    c->max_vertex_buffers = 16u;

    iv = 16384; g->gl.GetIntegerv(XGL_MAX_UNIFORM_BLOCK_SIZE, &iv);
    c->max_uniform_block_bytes = iv > 0 ? (uint32_t)iv : 16384u;

    XglInt ualign = 256;
    g->gl.GetIntegerv(XGL_UNIFORM_BUFFER_OFFSET_ALIGNMENT, &ualign);
    g->ubo_align = (ualign > 0) ? (uint32_t)ualign : 256u;
    if (g->ubo_align < 16u) g->ubo_align = 16u;

    bool has_ssbo = (!g->host.is_gles && (ver_num >= 43 || xgl_has_ext(g, "GL_ARB_shader_storage_buffer_object"))) ||
                    (g->host.is_gles && ver_num >= 31);
    if (has_ssbo) {
        if (g->gl.GetInteger64v) {
            XglInt64 sb = 0;
            g->gl.GetInteger64v(XGL_MAX_SHADER_STORAGE_BLOCK_SIZE, &sb);
            c->max_storage_buffer_bytes = sb > 0 ? (uint64_t)sb : (16ULL * 1024ULL * 1024ULL);
        } else {
            c->max_storage_buffer_bytes = 16ULL * 1024ULL * 1024ULL;
        }
    }

    c->supports_compute = (g->gl.DispatchCompute != NULL) &&
                          ((!g->host.is_gles && (ver_num >= 43 || xgl_has_ext(g, "GL_ARB_compute_shader"))) ||
                           (g->host.is_gles && ver_num >= 31));
    if (c->supports_compute) {
        if (g->gl.GetIntegeri_v) {
            for (XglUint axis = 0u; axis < 3u; ++axis) {
                XglInt ws = 64;
                g->gl.GetIntegeri_v(XGL_MAX_COMPUTE_WORK_GROUP_SIZE, axis, &ws);
                c->max_compute_workgroup_size[axis] = ws > 0 ? (uint32_t)ws : 64u;
            }
        } else {
            c->max_compute_workgroup_size[0] = 256u;
            c->max_compute_workgroup_size[1] = 256u;
            c->max_compute_workgroup_size[2] = 64u;
        }
        iv = 256; g->gl.GetIntegerv(XGL_MAX_COMPUTE_WORK_GROUP_INVOCATIONS, &iv);
        c->max_compute_invocations = iv > 0 ? (uint32_t)iv : 256u;
        iv = 16384; g->gl.GetIntegerv(XGL_MAX_COMPUTE_SHARED_MEMORY_SIZE, &iv);
        c->max_compute_shared_bytes = iv > 0 ? (uint32_t)iv : 16384u;
    }

    if ((!g->host.is_gles && ver_num >= 46) ||
        xgl_has_ext(g, "GL_EXT_texture_filter_anisotropic") ||
        xgl_has_ext(g, "GL_ARB_texture_filter_anisotropic")) {
        XglFloat aniso = 1.0f;
        g->gl.GetFloatv(XGL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &aniso);
        c->max_anisotropy = aniso >= 1.0f ? aniso : 1.0f;
    } else {
        c->max_anisotropy = 1.0f;
    }

    XglInt max_smp = 0;
    g->gl.GetIntegerv(XGL_MAX_SAMPLES, &max_smp);
    c->supports_msaa_4x = (max_smp >= 4);
    c->supports_float32_filterable = !g->host.is_gles || xgl_has_ext(g, "GL_OES_texture_float_linear");
    c->supports_float_color_attachment = !g->host.is_gles || ver_num >= 32 || xgl_has_ext(g, "GL_EXT_color_buffer_float");
    c->supports_depth24_stencil8 = true;
    c->supports_depth32f_stencil8 = true;
    c->supports_timestamp_query = (g->gl.QueryCounter != NULL) &&
                                  ((!g->host.is_gles && (ver_num >= 33 || xgl_has_ext(g, "GL_ARB_timer_query"))) ||
                                   xgl_has_ext(g, "GL_EXT_disjoint_timer_query"));
    c->supports_bc_compression = xgl_has_ext(g, "GL_EXT_texture_compression_s3tc");
    g->has_bptc = (!g->host.is_gles && ver_num >= 42) ||
                  xgl_has_ext(g, "GL_ARB_texture_compression_bptc") ||
                  xgl_has_ext(g, "GL_EXT_texture_compression_bptc");
    c->supports_etc2_compression = g->host.is_gles || ver_num >= 43 || xgl_has_ext(g, "GL_ARB_ES3_compatibility");
    c->supports_astc_compression = xgl_has_ext(g, "GL_KHR_texture_compression_astc_ldr");
    c->supports_iosurface = g->host.supports_iosurface;
    c->supports_dmabuf = g->host.supports_dmabuf;
    (void)g->gl.GetError();

    g->gl.GenFramebuffers(1, &g->pass_fbo);
    g->gl.GenFramebuffers(1, &g->scratch_read_fbo);
    g->gl.GenFramebuffers(1, &g->scratch_draw_fbo);
    g->gl.GenVertexArrays(1, &g->main_vao);
    g->gl.GenSamplers(1, &g->smp_linear_clamp);
    g->gl.GenSamplers(1, &g->smp_nearest_clamp);
    g->gl.GenBuffers(1, &g->ring_ubo);
    g->gl.GenTextures(1, &g->dummy_tex_2d);

    if (!g->pass_fbo || !g->scratch_read_fbo || !g->scratch_draw_fbo || !g->main_vao ||
        !g->smp_linear_clamp || !g->smp_nearest_clamp || !g->ring_ubo || !g->dummy_tex_2d) {
        x3d_gl_destroy(dev);
        return X3D_ERR_BACKEND;
    }

    g->gl.SamplerParameteri(g->smp_linear_clamp, XGL_TEXTURE_MIN_FILTER, (XglInt)XGL_LINEAR);
    g->gl.SamplerParameteri(g->smp_linear_clamp, XGL_TEXTURE_MAG_FILTER, (XglInt)XGL_LINEAR);
    g->gl.SamplerParameteri(g->smp_linear_clamp, XGL_TEXTURE_WRAP_S, (XglInt)XGL_CLAMP_TO_EDGE);
    g->gl.SamplerParameteri(g->smp_linear_clamp, XGL_TEXTURE_WRAP_T, (XglInt)XGL_CLAMP_TO_EDGE);
    g->gl.SamplerParameteri(g->smp_linear_clamp, XGL_TEXTURE_WRAP_R, (XglInt)XGL_CLAMP_TO_EDGE);

    g->gl.SamplerParameteri(g->smp_nearest_clamp, XGL_TEXTURE_MIN_FILTER, (XglInt)XGL_NEAREST);
    g->gl.SamplerParameteri(g->smp_nearest_clamp, XGL_TEXTURE_MAG_FILTER, (XglInt)XGL_NEAREST);
    g->gl.SamplerParameteri(g->smp_nearest_clamp, XGL_TEXTURE_WRAP_S, (XglInt)XGL_CLAMP_TO_EDGE);
    g->gl.SamplerParameteri(g->smp_nearest_clamp, XGL_TEXTURE_WRAP_T, (XglInt)XGL_CLAMP_TO_EDGE);
    g->gl.SamplerParameteri(g->smp_nearest_clamp, XGL_TEXTURE_WRAP_R, (XglInt)XGL_CLAMP_TO_EDGE);

    uint32_t white = 0xFFFFFFFFu;
    xgl_bind_unit_tex(g, 0u, XGL_TEXTURE_2D, g->dummy_tex_2d);
    g->gl.TexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_MIN_FILTER, (XglInt)XGL_NEAREST);
    g->gl.TexParameteri(XGL_TEXTURE_2D, XGL_TEXTURE_MAG_FILTER, (XglInt)XGL_NEAREST);
    g->gl.TexImage2D(XGL_TEXTURE_2D, 0, (XglInt)XGL_RGBA8, 1, 1, 0, XGL_RGBA, XGL_UNSIGNED_BYTE, &white);
    xgl_bind_unit_tex(g, 0u, XGL_TEXTURE_2D, 0u);

    g->ring_cap = 1024u * 1024u;
    g->gl.BindBuffer(XGL_UNIFORM_BUFFER, g->ring_ubo);
    g->gl.BufferData(XGL_UNIFORM_BUFFER, (XglSizeiptr)g->ring_cap, NULL, XGL_STREAM_DRAW);
    g->gl.BindBuffer(XGL_UNIFORM_BUFFER, 0u);

    g->sh_depth_test = -1;
    g->sh_depth_write = -1;
    g->sh_depth_func = 0u;
    g->sh_cull_enable = -1;
    g->sh_cull_mode = 0u;
    g->sh_front_face = 0u;
    g->sh_blend_enable = -1;
    g->sh_scissor_enable = -1;
    g->sh_poly_offset = -1;
    g->sh_alpha_to_cov = -1;
    g->sh_color_mask = 0xFFu;

    *out_dev = dev;
    return X3D_OK;
}

#endif /* XUPER3D_GL_RHI_COMMON_INC */
