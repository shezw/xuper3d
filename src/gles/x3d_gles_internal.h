/* xuper3d | Internal Stateful WebGL 1.0/2.0 (GLES 2.0/3.0) Engine Types & Constants | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_GLES_INTERNAL_H
#define XUPER3D_GLES_INTERNAL_H

#include "xuper3d/x3d_gles.h"
#include <stddef.h>
#include <stdint.h>

/* ==========================================================================
 * Standard OpenGL ES 2.0 / 3.0 & WebGL 1.0 / 2.0 Symbolic Constants
 * ========================================================================== */
#define GL_FALSE                                     0u
#define GL_TRUE                                      1u
#define GL_NONE                                      0u
#define GL_ZERO                                      0u
#define GL_ONE                                       1u
#define GL_INVALID_INDEX                             0xFFFFFFFFu
#define GL_TIMEOUT_IGNORED                           0xFFFFFFFFFFFFFFFFULL

/* Errors */
#define GL_NO_ERROR                                  0x0000u
#define GL_INVALID_ENUM                              0x0500u
#define GL_INVALID_VALUE                             0x0501u
#define GL_INVALID_OPERATION                         0x0502u
#define GL_OUT_OF_MEMORY                             0x0505u
#define GL_INVALID_FRAMEBUFFER_OPERATION             0x0506u
#define GL_CONTEXT_LOST_WEBGL                        0x9242u

/* Clear mask bits */
#define GL_DEPTH_BUFFER_BIT                          0x00000100u
#define GL_STENCIL_BUFFER_BIT                        0x00000400u
#define GL_COLOR_BUFFER_BIT                          0x00004000u

/* Primitive topologies */
#define GL_POINTS                                    0x0000u
#define GL_LINES                                     0x0001u
#define GL_LINE_LOOP                                 0x0002u
#define GL_LINE_STRIP                                0x0003u
#define GL_TRIANGLES                                 0x0004u
#define GL_TRIANGLE_STRIP                            0x0005u
#define GL_TRIANGLE_FAN                              0x0006u

/* Blending */
#define GL_SRC_COLOR                                 0x0300u
#define GL_ONE_MINUS_SRC_COLOR                       0x0301u
#define GL_SRC_ALPHA                                 0x0302u
#define GL_ONE_MINUS_SRC_ALPHA                       0x0303u
#define GL_DST_ALPHA                                 0x0304u
#define GL_ONE_MINUS_DST_ALPHA                       0x0305u
#define GL_DST_COLOR                                 0x0306u
#define GL_ONE_MINUS_DST_COLOR                       0x0307u
#define GL_SRC_ALPHA_SATURATE                        0x0308u
#define GL_CONSTANT_COLOR                            0x8001u
#define GL_ONE_MINUS_CONSTANT_COLOR                  0x8002u
#define GL_CONSTANT_ALPHA                            0x8003u
#define GL_ONE_MINUS_CONSTANT_ALPHA                  0x8004u
#define GL_BLEND_COLOR                               0x8005u
#define GL_FUNC_ADD                                  0x8006u
#define GL_MIN                                       0x8007u
#define GL_MAX                                       0x8008u
#define GL_BLEND_EQUATION                            0x8009u
#define GL_BLEND_EQUATION_RGB                        0x8009u
#define GL_BLEND_EQUATION_ALPHA                      0x883Du
#define GL_FUNC_SUBTRACT                             0x800Au
#define GL_FUNC_REVERSE_SUBTRACT                     0x800Bu
#define GL_BLEND_DST_RGB                             0x80C8u
#define GL_BLEND_SRC_RGB                             0x80C9u
#define GL_BLEND_DST_ALPHA                           0x80CAu
#define GL_BLEND_SRC_ALPHA                           0x80CBu

/* Capabilities & Raster State */
#define GL_FRONT                                     0x0404u
#define GL_BACK                                      0x0405u
#define GL_FRONT_AND_BACK                            0x0408u
#define GL_CW                                        0x0900u
#define GL_CCW                                       0x0901u
#define GL_LINE_WIDTH                                0x0B21u
#define GL_CULL_FACE                                 0x0B44u
#define GL_CULL_FACE_MODE                            0x0B45u
#define GL_FRONT_FACE                                0x0B46u
#define GL_DEPTH_RANGE                               0x0B70u
#define GL_DEPTH_TEST                                0x0B71u
#define GL_DEPTH_WRITEMASK                           0x0B72u
#define GL_DEPTH_CLEAR_VALUE                         0x0B73u
#define GL_DEPTH_FUNC                                0x0B74u
#define GL_STENCIL_TEST                              0x0B90u
#define GL_STENCIL_CLEAR_VALUE                       0x0B91u
#define GL_STENCIL_FUNC                              0x0B92u
#define GL_STENCIL_VALUE_MASK                        0x0B93u
#define GL_STENCIL_FAIL                              0x0B94u
#define GL_STENCIL_PASS_DEPTH_FAIL                   0x0B95u
#define GL_STENCIL_PASS_DEPTH_PASS                   0x0B96u
#define GL_STENCIL_REF                               0x0B97u
#define GL_STENCIL_WRITEMASK                         0x0B98u
#define GL_VIEWPORT                                  0x0BA2u
#define GL_DITHER                                    0x0BD0u
#define GL_BLEND                                     0x0BE2u
#define GL_READ_BUFFER                               0x0C02u
#define GL_SCISSOR_BOX                               0x0C10u
#define GL_SCISSOR_TEST                              0x0C11u
#define GL_COLOR_CLEAR_VALUE                         0x0C22u
#define GL_COLOR_WRITEMASK                           0x0C23u
#define GL_POLYGON_OFFSET_UNITS                      0x2A00u
#define GL_POLYGON_OFFSET_FILL                       0x8037u
#define GL_POLYGON_OFFSET_FACTOR                     0x8038u
#define GL_SAMPLE_ALPHA_TO_COVERAGE                  0x809Eu
#define GL_SAMPLE_COVERAGE                           0x80A0u
#define GL_SAMPLE_BUFFERS                            0x80A8u
#define GL_SAMPLES                                   0x80A9u
#define GL_SAMPLE_COVERAGE_VALUE                     0x80AAu
#define GL_SAMPLE_COVERAGE_INVERT                    0x80ABu
#define GL_STENCIL_BACK_FUNC                         0x8800u
#define GL_STENCIL_BACK_FAIL                         0x8801u
#define GL_STENCIL_BACK_PASS_DEPTH_FAIL              0x8802u
#define GL_STENCIL_BACK_PASS_DEPTH_PASS              0x8803u
#define GL_STENCIL_BACK_REF                          0x8CA3u
#define GL_STENCIL_BACK_VALUE_MASK                   0x8CA4u
#define GL_STENCIL_BACK_WRITEMASK                    0x8CA5u
#define GL_RASTERIZER_DISCARD                        0x8C89u
#define GL_PRIMITIVE_RESTART_FIXED_INDEX             0x8D69u

/* Compare & Stencil Operations */
#define GL_NEVER                                     0x0200u
#define GL_LESS                                      0x0201u
#define GL_EQUAL                                     0x0202u
#define GL_LEQUAL                                    0x0203u
#define GL_GREATER                                   0x0204u
#define GL_NOTEQUAL                                  0x0205u
#define GL_GEQUAL                                    0x0206u
#define GL_ALWAYS                                    0x0207u
#define GL_INVERT                                    0x150Au
#define GL_KEEP                                      0x1E00u
#define GL_REPLACE                                   0x1E01u
#define GL_INCR                                      0x1E02u
#define GL_DECR                                      0x1E03u
#define GL_INCR_WRAP                                 0x8507u
#define GL_DECR_WRAP                                 0x8508u

/* Pixel Store & WebGL Unpack Parameters */
#define GL_UNPACK_ROW_LENGTH                         0x0CF2u
#define GL_UNPACK_SKIP_ROWS                          0x0CF3u
#define GL_UNPACK_SKIP_PIXELS                        0x0CF4u
#define GL_UNPACK_ALIGNMENT                          0x0CF5u
#define GL_PACK_ROW_LENGTH                           0x0D02u
#define GL_PACK_SKIP_ROWS                            0x0D03u
#define GL_PACK_SKIP_PIXELS                          0x0D04u
#define GL_PACK_ALIGNMENT                            0x0D05u
#define GL_UNPACK_SKIP_IMAGES                        0x806Du
#define GL_UNPACK_IMAGE_HEIGHT                       0x806Eu
#define GL_UNPACK_FLIP_Y_WEBGL                       0x9240u
#define GL_UNPACK_PREMULTIPLY_ALPHA_WEBGL            0x9241u
#define GL_UNPACK_COLORSPACE_CONVERSION_WEBGL        0x9243u
#define GL_BROWSER_DEFAULT_WEBGL                     0x9244u

/* Implementation Limits & Strings */
#define GL_MAX_TEXTURE_SIZE                          0x0D33u
#define GL_MAX_VIEWPORT_DIMS                         0x0D3Au
#define GL_SUBPIXEL_BITS                             0x0D50u
#define GL_RED_BITS                                  0x0D52u
#define GL_GREEN_BITS                                0x0D53u
#define GL_BLUE_BITS                                 0x0D54u
#define GL_ALPHA_BITS                                0x0D55u
#define GL_DEPTH_BITS                                0x0D56u
#define GL_STENCIL_BITS                              0x0D57u
#define GL_DONT_CARE                                 0x1100u
#define GL_FASTEST                                   0x1101u
#define GL_NICEST                                    0x1102u
#define GL_VENDOR                                    0x1F00u
#define GL_RENDERER                                  0x1F01u
#define GL_VERSION                                   0x1F02u
#define GL_EXTENSIONS                                0x1F03u
#define GL_SHADING_LANGUAGE_VERSION                  0x8B8Cu
#define GL_UNMASKED_VENDOR_WEBGL                     0x9245u
#define GL_UNMASKED_RENDERER_WEBGL                   0x9246u
#define GL_ALIASED_POINT_SIZE_RANGE                  0x846Du
#define GL_ALIASED_LINE_WIDTH_RANGE                  0x846Eu
#define GL_GENERATE_MIPMAP_HINT                      0x8192u
#define GL_FRAGMENT_SHADER_DERIVATIVE_HINT           0x8B8Bu
#define GL_MAX_3D_TEXTURE_SIZE                       0x8073u
#define GL_MAX_ELEMENTS_VERTICES                     0x80E8u
#define GL_MAX_ELEMENTS_INDICES                      0x80E9u
#define GL_MAX_RENDERBUFFER_SIZE                     0x84E8u
#define GL_MAX_CUBE_MAP_TEXTURE_SIZE                 0x851Cu
#define GL_MAX_VERTEX_ATTRIBS                        0x8869u
#define GL_MAX_TEXTURE_IMAGE_UNITS                   0x8872u
#define GL_MAX_ARRAY_TEXTURE_LAYERS                  0x88FFu
#define GL_MAX_DRAW_BUFFERS                          0x8824u
#define GL_DRAW_BUFFER0                              0x8825u
#define GL_DRAW_BUFFER1                              0x8826u
#define GL_DRAW_BUFFER2                              0x8827u
#define GL_DRAW_BUFFER3                              0x8828u
#define GL_DRAW_BUFFER4                              0x8829u
#define GL_DRAW_BUFFER5                              0x882Au
#define GL_DRAW_BUFFER6                              0x882Bu
#define GL_DRAW_BUFFER7                              0x882Cu
#define GL_MAX_VERTEX_TEXTURE_IMAGE_UNITS            0x8B4Cu
#define GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS          0x8B4Du
#define GL_IMPLEMENTATION_COLOR_READ_TYPE            0x8B9Au
#define GL_IMPLEMENTATION_COLOR_READ_FORMAT          0x8B9Bu
#define GL_MAX_COLOR_ATTACHMENTS                     0x8CDFu
#define GL_MAX_SAMPLES                               0x8D57u
#define GL_MAX_VERTEX_UNIFORM_VECTORS                0x8DFBu
#define GL_MAX_VARYING_VECTORS                       0x8DFCu
#define GL_MAX_FRAGMENT_UNIFORM_VECTORS              0x8DFDu
#define GL_MAX_VERTEX_UNIFORM_COMPONENTS             0x8B4Au
#define GL_MAX_FRAGMENT_UNIFORM_COMPONENTS           0x8B49u
#define GL_MAX_UNIFORM_BUFFER_BINDINGS               0x8A2Fu
#define GL_MAX_UNIFORM_BLOCK_SIZE                    0x8A30u
#define GL_MAX_VERTEX_UNIFORM_BLOCKS                 0x8A2Bu
#define GL_MAX_FRAGMENT_UNIFORM_BLOCKS               0x8A2Du
#define GL_MAX_COMBINED_UNIFORM_BLOCKS               0x8A2Eu
#define GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT           0x8A34u
#define GL_MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS 0x8C8Au
#define GL_MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS   0x8C8Bu
#define GL_MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS 0x8C80u
#define GL_MAX_TEXTURE_LOD_BIAS                      0x84FDu

/* Component Types */
#define GL_BYTE                                      0x1400u
#define GL_UNSIGNED_BYTE                             0x1401u
#define GL_SHORT                                     0x1402u
#define GL_UNSIGNED_SHORT                            0x1403u
#define GL_INT                                       0x1404u
#define GL_UNSIGNED_INT                              0x1405u
#define GL_FLOAT                                     0x1406u
#define GL_HALF_FLOAT                                0x140Bu
#define GL_FIXED                                     0x140Cu
#define GL_UNSIGNED_SHORT_4_4_4_4                    0x8033u
#define GL_UNSIGNED_SHORT_5_5_5_1                    0x8034u
#define GL_UNSIGNED_SHORT_5_6_5                      0x8363u
#define GL_UNSIGNED_INT_2_10_10_10_REV               0x8368u
#define GL_UNSIGNED_INT_24_8                         0x84FAu
#define GL_UNSIGNED_INT_10F_11F_11F_REV              0x8C3Bu
#define GL_UNSIGNED_INT_5_9_9_9_REV                  0x8C3Eu
#define GL_HALF_FLOAT_OES                            0x8D61u
#define GL_INT_2_10_10_10_REV                        0x8D9Fu
#define GL_FLOAT_32_UNSIGNED_INT_24_8_REV            0x8DADu

/* Pixel & Internal Formats */
#define GL_COLOR                                     0x1800u
#define GL_DEPTH                                     0x1801u
#define GL_STENCIL                                   0x1802u
#define GL_STENCIL_INDEX                             0x1901u
#define GL_DEPTH_COMPONENT                           0x1902u
#define GL_RED                                       0x1903u
#define GL_GREEN                                     0x1904u
#define GL_BLUE                                      0x1905u
#define GL_ALPHA                                     0x1906u
#define GL_RGB                                       0x1907u
#define GL_RGBA                                      0x1908u
#define GL_LUMINANCE                                 0x1909u
#define GL_LUMINANCE_ALPHA                           0x190Au
#define GL_RGB8                                      0x8051u
#define GL_RGBA4                                     0x8056u
#define GL_RGB5_A1                                   0x8057u
#define GL_RGBA8                                     0x8058u
#define GL_RGB10_A2                                  0x8059u
#define GL_BGRA_EXT                                  0x80E1u
#define GL_DEPTH_COMPONENT16                         0x81A5u
#define GL_DEPTH_COMPONENT24                         0x81A6u
#define GL_RG                                        0x8227u
#define GL_RG_INTEGER                                0x8228u
#define GL_R8                                        0x8229u
#define GL_RG8                                       0x822Bu
#define GL_R16F                                      0x822Du
#define GL_R32F                                      0x822Eu
#define GL_RG16F                                     0x822Fu
#define GL_RG32F                                     0x8230u
#define GL_R8I                                       0x8231u
#define GL_R8UI                                      0x8232u
#define GL_R16I                                      0x8233u
#define GL_R16UI                                     0x8234u
#define GL_R32I                                      0x8235u
#define GL_R32UI                                     0x8236u
#define GL_RG8I                                      0x8237u
#define GL_RG8UI                                     0x8238u
#define GL_RG16I                                     0x8239u
#define GL_RG16UI                                    0x823Au
#define GL_RG32I                                     0x823Bu
#define GL_RG32UI                                    0x823Cu
#define GL_DEPTH_STENCIL                             0x84F9u
#define GL_RGBA32F                                   0x8814u
#define GL_RGB32F                                    0x8815u
#define GL_RGBA16F                                   0x881Au
#define GL_RGB16F                                    0x881Bu
#define GL_DEPTH24_STENCIL8                          0x88F0u
#define GL_R11F_G11F_B10F                            0x8C3Au
#define GL_RGB9_E5                                   0x8C3Du
#define GL_SRGB                                      0x8C40u
#define GL_SRGB8                                     0x8C41u
#define GL_SRGB_ALPHA_EXT                            0x8C42u
#define GL_SRGB8_ALPHA8                              0x8C43u
#define GL_DEPTH_COMPONENT32F                        0x8CACu
#define GL_DEPTH32F_STENCIL8                         0x8CADu
#define GL_STENCIL_INDEX8                            0x8D48u
#define GL_RGB565                                    0x8D62u
#define GL_RGBA32UI                                  0x8D70u
#define GL_RGB32UI                                   0x8D71u
#define GL_RGBA16UI                                  0x8D76u
#define GL_RGB16UI                                   0x8D77u
#define GL_RGBA8UI                                   0x8D7Cu
#define GL_RGB8UI                                    0x8D7Du
#define GL_RGBA32I                                   0x8D82u
#define GL_RGB32I                                    0x8D83u
#define GL_RGBA16I                                   0x8D88u
#define GL_RGB16I                                    0x8D89u
#define GL_RGBA8I                                    0x8D8Eu
#define GL_RGB8I                                     0x8D8Fu
#define GL_RED_INTEGER                               0x8D94u
#define GL_RGB_INTEGER                               0x8D98u
#define GL_RGBA_INTEGER                              0x8D99u
#define GL_R8_SNORM                                  0x8F94u
#define GL_RG8_SNORM                                 0x8F95u
#define GL_RGB8_SNORM                                0x8F96u
#define GL_RGBA8_SNORM                               0x8F97u
#define GL_RGB10_A2UI                                0x906Fu

/* Compressed Texture Formats (S3TC / BPTC / ETC2 / ASTC) */
#define GL_COMPRESSED_RGB_S3TC_DXT1_EXT              0x83F0u
#define GL_COMPRESSED_RGBA_S3TC_DXT1_EXT             0x83F1u
#define GL_COMPRESSED_RGBA_S3TC_DXT3_EXT             0x83F2u
#define GL_COMPRESSED_RGBA_S3TC_DXT5_EXT             0x83F3u
#define GL_COMPRESSED_SRGB_S3TC_DXT1_EXT             0x8C4Cu
#define GL_COMPRESSED_SRGB_ALPHA_S3TC_DXT1_EXT       0x8C4Du
#define GL_COMPRESSED_RGBA_BPTC_UNORM_EXT            0x8E8Cu
#define GL_COMPRESSED_RGB8_ETC2                      0x9274u
#define GL_COMPRESSED_SRGB8_ETC2                     0x9275u
#define GL_COMPRESSED_RGBA8_ETC2_EAC                 0x9278u
#define GL_COMPRESSED_SRGB8_ALPHA8_ETC2_EAC          0x9279u
#define GL_COMPRESSED_RGBA_ASTC_4x4_KHR              0x93B0u
#define GL_COMPRESSED_SRGB8_ALPHA8_ASTC_4x4_KHR      0x93D0u

/* Textures & Samplers */
#define GL_TEXTURE                                   0x1702u
#define GL_TEXTURE_2D                                0x0DE1u
#define GL_NEAREST                                   0x2600u
#define GL_LINEAR                                    0x2601u
#define GL_NEAREST_MIPMAP_NEAREST                    0x2700u
#define GL_LINEAR_MIPMAP_NEAREST                     0x2701u
#define GL_NEAREST_MIPMAP_LINEAR                     0x2702u
#define GL_LINEAR_MIPMAP_LINEAR                      0x2703u
#define GL_TEXTURE_MAG_FILTER                        0x2800u
#define GL_TEXTURE_MIN_FILTER                        0x2801u
#define GL_TEXTURE_WRAP_S                            0x2802u
#define GL_TEXTURE_WRAP_T                            0x2803u
#define GL_REPEAT                                    0x2901u
#define GL_TEXTURE_BINDING_2D                        0x8069u
#define GL_TEXTURE_BINDING_3D                        0x806Au
#define GL_TEXTURE_3D                                0x806Fu
#define GL_TEXTURE_WRAP_R                            0x8072u
#define GL_CLAMP_TO_EDGE                             0x812Fu
#define GL_TEXTURE_MIN_LOD                           0x813Au
#define GL_TEXTURE_MAX_LOD                           0x813Bu
#define GL_TEXTURE_BASE_LEVEL                        0x813Cu
#define GL_TEXTURE_MAX_LEVEL                         0x813Du
#define GL_TEXTURE_IMMUTABLE_LEVELS                  0x82DFu
#define GL_MIRRORED_REPEAT                           0x8370u
#define GL_TEXTURE0                                  0x84C0u
#define GL_TEXTURE1                                  0x84C1u
#define GL_TEXTURE2                                  0x84C2u
#define GL_TEXTURE3                                  0x84C3u
#define GL_ACTIVE_TEXTURE                            0x84E0u
#define GL_TEXTURE_MAX_ANISOTROPY_EXT                0x84FEu
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT            0x84FFu
#define GL_TEXTURE_CUBE_MAP                          0x8513u
#define GL_TEXTURE_BINDING_CUBE_MAP                  0x8514u
#define GL_TEXTURE_CUBE_MAP_POSITIVE_X               0x8515u
#define GL_TEXTURE_CUBE_MAP_NEGATIVE_X               0x8516u
#define GL_TEXTURE_CUBE_MAP_POSITIVE_Y               0x8517u
#define GL_TEXTURE_CUBE_MAP_NEGATIVE_Y               0x8518u
#define GL_TEXTURE_CUBE_MAP_POSITIVE_Z               0x8519u
#define GL_TEXTURE_CUBE_MAP_NEGATIVE_Z               0x851Au
#define GL_TEXTURE_COMPARE_MODE                      0x884Cu
#define GL_TEXTURE_COMPARE_FUNC                      0x884Du
#define GL_COMPARE_REF_TO_TEXTURE                    0x884Eu
#define GL_SAMPLER_BINDING                           0x8919u
#define GL_TEXTURE_2D_ARRAY                          0x8C1Au
#define GL_TEXTURE_BINDING_2D_ARRAY                  0x8C1Du
#define GL_TEXTURE_IMMUTABLE_FORMAT                  0x912Fu

/* Buffers */
#define GL_BUFFER_SIZE                               0x8764u
#define GL_BUFFER_USAGE                              0x8765u
#define GL_ARRAY_BUFFER                              0x8892u
#define GL_ELEMENT_ARRAY_BUFFER                      0x8893u
#define GL_ARRAY_BUFFER_BINDING                      0x8894u
#define GL_ELEMENT_ARRAY_BUFFER_BINDING              0x8895u
#define GL_STREAM_DRAW                               0x88E0u
#define GL_STREAM_READ                               0x88E1u
#define GL_STREAM_COPY                               0x88E2u
#define GL_STATIC_DRAW                               0x88E4u
#define GL_STATIC_READ                               0x88E5u
#define GL_STATIC_COPY                               0x88E6u
#define GL_DYNAMIC_DRAW                              0x88E8u
#define GL_DYNAMIC_READ                              0x88E9u
#define GL_DYNAMIC_COPY                              0x88EAu
#define GL_PIXEL_PACK_BUFFER                         0x88EBu
#define GL_PIXEL_UNPACK_BUFFER                       0x88ECu
#define GL_PIXEL_PACK_BUFFER_BINDING                 0x88EDu
#define GL_PIXEL_UNPACK_BUFFER_BINDING               0x88EFu
#define GL_UNIFORM_BUFFER                            0x8A11u
#define GL_UNIFORM_BUFFER_BINDING                    0x8A28u
#define GL_UNIFORM_BUFFER_START                      0x8A29u
#define GL_UNIFORM_BUFFER_SIZE                       0x8A2Au
#define GL_TRANSFORM_FEEDBACK_BUFFER                 0x8C8Eu
#define GL_TRANSFORM_FEEDBACK_BUFFER_BINDING         0x8C8Fu
#define GL_TRANSFORM_FEEDBACK_BUFFER_START           0x8C84u
#define GL_TRANSFORM_FEEDBACK_BUFFER_SIZE            0x8C85u
#define GL_COPY_READ_BUFFER                          0x8F36u
#define GL_COPY_WRITE_BUFFER                         0x8F37u
#define GL_COPY_READ_BUFFER_BINDING                  0x8F36u
#define GL_COPY_WRITE_BUFFER_BINDING                 0x8F37u

/* Vertex Arrays & Attributes */
#define GL_VERTEX_ARRAY_BINDING                      0x85B5u
#define GL_VERTEX_ATTRIB_ARRAY_ENABLED               0x8622u
#define GL_VERTEX_ATTRIB_ARRAY_SIZE                  0x8623u
#define GL_VERTEX_ATTRIB_ARRAY_STRIDE                0x8624u
#define GL_VERTEX_ATTRIB_ARRAY_TYPE                  0x8625u
#define GL_CURRENT_VERTEX_ATTRIB                     0x8626u
#define GL_VERTEX_ATTRIB_ARRAY_POINTER               0x8645u
#define GL_VERTEX_ATTRIB_ARRAY_NORMALIZED            0x886Au
#define GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING        0x889Fu
#define GL_VERTEX_ATTRIB_ARRAY_INTEGER               0x88FDu
#define GL_VERTEX_ATTRIB_ARRAY_DIVISOR               0x88FEu

/* Framebuffers & Renderbuffers */
#define GL_FRAMEBUFFER_ATTACHMENT_COLOR_ENCODING     0x8210u
#define GL_FRAMEBUFFER_ATTACHMENT_COMPONENT_TYPE     0x8211u
#define GL_FRAMEBUFFER_ATTACHMENT_RED_SIZE           0x8212u
#define GL_FRAMEBUFFER_ATTACHMENT_GREEN_SIZE         0x8213u
#define GL_FRAMEBUFFER_ATTACHMENT_BLUE_SIZE          0x8214u
#define GL_FRAMEBUFFER_ATTACHMENT_ALPHA_SIZE         0x8215u
#define GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE         0x8216u
#define GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE       0x8217u
#define GL_FRAMEBUFFER_DEFAULT                       0x8218u
#define GL_DEPTH_STENCIL_ATTACHMENT                  0x821Au
#define GL_UNSIGNED_NORMALIZED                       0x8C17u
#define GL_SIGNED_NORMALIZED                         0x8F9Cu
#define GL_FRAMEBUFFER_BINDING                       0x8CA6u
#define GL_DRAW_FRAMEBUFFER_BINDING                  0x8CA6u
#define GL_RENDERBUFFER_BINDING                      0x8CA7u
#define GL_READ_FRAMEBUFFER                          0x8CA8u
#define GL_DRAW_FRAMEBUFFER                          0x8CA9u
#define GL_READ_FRAMEBUFFER_BINDING                  0x8CAAu
#define GL_RENDERBUFFER_SAMPLES                      0x8CABu
#define GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE        0x8CD0u
#define GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME        0x8CD1u
#define GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LEVEL      0x8CD2u
#define GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_CUBE_MAP_FACE 0x8CD3u
#define GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LAYER      0x8CD4u
#define GL_FRAMEBUFFER_COMPLETE                      0x8CD5u
#define GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT         0x8CD6u
#define GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT 0x8CD7u
#define GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS         0x8CD9u
#define GL_FRAMEBUFFER_UNSUPPORTED                   0x8CDDu
#define GL_COLOR_ATTACHMENT0                         0x8CE0u
#define GL_COLOR_ATTACHMENT1                         0x8CE1u
#define GL_COLOR_ATTACHMENT2                         0x8CE2u
#define GL_COLOR_ATTACHMENT3                         0x8CE3u
#define GL_COLOR_ATTACHMENT4                         0x8CE4u
#define GL_COLOR_ATTACHMENT5                         0x8CE5u
#define GL_COLOR_ATTACHMENT6                         0x8CE6u
#define GL_COLOR_ATTACHMENT7                         0x8CE7u
#define GL_DEPTH_ATTACHMENT                          0x8D00u
#define GL_STENCIL_ATTACHMENT                        0x8D20u
#define GL_FRAMEBUFFER                               0x8D40u
#define GL_RENDERBUFFER                              0x8D41u
#define GL_RENDERBUFFER_WIDTH                        0x8D42u
#define GL_RENDERBUFFER_HEIGHT                       0x8D43u
#define GL_RENDERBUFFER_INTERNAL_FORMAT              0x8D44u
#define GL_RENDERBUFFER_RED_SIZE                     0x8D50u
#define GL_RENDERBUFFER_GREEN_SIZE                   0x8D51u
#define GL_RENDERBUFFER_BLUE_SIZE                    0x8D52u
#define GL_RENDERBUFFER_ALPHA_SIZE                   0x8D53u
#define GL_RENDERBUFFER_DEPTH_SIZE                   0x8D54u
#define GL_RENDERBUFFER_STENCIL_SIZE                 0x8D55u
#define GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE        0x8D56u

/* Shaders, Programs, Uniforms & UBOs */
#define GL_FRAGMENT_SHADER                           0x8B30u
#define GL_VERTEX_SHADER                             0x8B31u
#define GL_SHADER_TYPE                               0x8B4Fu
#define GL_FLOAT_VEC2                                0x8B50u
#define GL_FLOAT_VEC3                                0x8B51u
#define GL_FLOAT_VEC4                                0x8B52u
#define GL_INT_VEC2                                  0x8B53u
#define GL_INT_VEC3                                  0x8B54u
#define GL_INT_VEC4                                  0x8B55u
#define GL_BOOL                                      0x8B56u
#define GL_BOOL_VEC2                                 0x8B57u
#define GL_BOOL_VEC3                                 0x8B58u
#define GL_BOOL_VEC4                                 0x8B59u
#define GL_FLOAT_MAT2                                0x8B5Au
#define GL_FLOAT_MAT3                                0x8B5Bu
#define GL_FLOAT_MAT4                                0x8B5Cu
#define GL_SAMPLER_2D                                0x8B5Eu
#define GL_SAMPLER_3D                                0x8B5Fu
#define GL_SAMPLER_CUBE                              0x8B60u
#define GL_SAMPLER_2D_SHADOW                         0x8B62u
#define GL_FLOAT_MAT2x3                              0x8B65u
#define GL_FLOAT_MAT2x4                              0x8B66u
#define GL_FLOAT_MAT3x2                              0x8B67u
#define GL_FLOAT_MAT3x4                              0x8B68u
#define GL_FLOAT_MAT4x2                              0x8B69u
#define GL_FLOAT_MAT4x3                              0x8B6Au
#define GL_DELETE_STATUS                             0x8B80u
#define GL_COMPILE_STATUS                            0x8B81u
#define GL_LINK_STATUS                               0x8B82u
#define GL_VALIDATE_STATUS                           0x8B83u
#define GL_INFO_LOG_LENGTH                           0x8B84u
#define GL_ATTACHED_SHADERS                          0x8B85u
#define GL_ACTIVE_UNIFORMS                           0x8B86u
#define GL_ACTIVE_UNIFORM_MAX_LENGTH                 0x8B87u
#define GL_SHADER_SOURCE_LENGTH                      0x8B88u
#define GL_ACTIVE_ATTRIBUTES                         0x8B89u
#define GL_ACTIVE_ATTRIBUTE_MAX_LENGTH               0x8B8Au
#define GL_CURRENT_PROGRAM                           0x8B8Du
#define GL_SAMPLER_2D_ARRAY                          0x8DC1u
#define GL_SAMPLER_2D_ARRAY_SHADOW                   0x8DC4u
#define GL_SAMPLER_CUBE_SHADOW                       0x8DC5u
#define GL_UNSIGNED_INT_VEC2                         0x8DC6u
#define GL_UNSIGNED_INT_VEC3                         0x8DC7u
#define GL_UNSIGNED_INT_VEC4                         0x8DC8u
#define GL_INT_SAMPLER_2D                            0x8DCAu
#define GL_INT_SAMPLER_3D                            0x8DCBu
#define GL_INT_SAMPLER_CUBE                          0x8DCCu
#define GL_INT_SAMPLER_2D_ARRAY                      0x8DCFu
#define GL_UNSIGNED_INT_SAMPLER_2D                   0x8DD2u
#define GL_UNSIGNED_INT_SAMPLER_3D                   0x8DD3u
#define GL_UNSIGNED_INT_SAMPLER_CUBE                 0x8DD4u
#define GL_UNSIGNED_INT_SAMPLER_2D_ARRAY             0x8DD7u
#define GL_LOW_FLOAT                                 0x8DF0u
#define GL_MEDIUM_FLOAT                              0x8DF1u
#define GL_HIGH_FLOAT                                0x8DF2u
#define GL_LOW_INT                                   0x8DF3u
#define GL_MEDIUM_INT                                0x8DF4u
#define GL_HIGH_INT                                  0x8DF5u
#define GL_ACTIVE_UNIFORM_BLOCK_MAX_NAME_LENGTH      0x8A35u
#define GL_ACTIVE_UNIFORM_BLOCKS                     0x8A36u
#define GL_UNIFORM_TYPE                              0x8A37u
#define GL_UNIFORM_SIZE                              0x8A38u
#define GL_UNIFORM_NAME_LENGTH                       0x8A39u
#define GL_UNIFORM_BLOCK_INDEX                       0x8A3Au
#define GL_UNIFORM_OFFSET                            0x8A3Bu
#define GL_UNIFORM_ARRAY_STRIDE                      0x8A3Cu
#define GL_UNIFORM_MATRIX_STRIDE                     0x8A3Du
#define GL_UNIFORM_IS_ROW_MAJOR                      0x8A3Eu
#define GL_UNIFORM_BLOCK_BINDING                     0x8A3Fu
#define GL_UNIFORM_BLOCK_DATA_SIZE                   0x8A40u
#define GL_UNIFORM_BLOCK_NAME_LENGTH                 0x8A41u
#define GL_UNIFORM_BLOCK_ACTIVE_UNIFORMS             0x8A42u
#define GL_UNIFORM_BLOCK_ACTIVE_UNIFORM_INDICES      0x8A43u
#define GL_UNIFORM_BLOCK_REFERENCED_BY_VERTEX_SHADER 0x8A44u
#define GL_UNIFORM_BLOCK_REFERENCED_BY_FRAGMENT_SHADER 0x8A46u

/* Transform Feedback, Queries & Sync Fences */
#define GL_CURRENT_QUERY                             0x8865u
#define GL_QUERY_RESULT                              0x8866u
#define GL_QUERY_RESULT_AVAILABLE                    0x8867u
#define GL_TIME_ELAPSED_EXT                          0x88BFu
#define GL_ANY_SAMPLES_PASSED                        0x8C2Fu
#define GL_TRANSFORM_FEEDBACK_VARYING_MAX_LENGTH     0x8C76u
#define GL_TRANSFORM_FEEDBACK_BUFFER_MODE            0x8C7Fu
#define GL_TRANSFORM_FEEDBACK_VARYINGS               0x8C83u
#define GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN     0x8C88u
#define GL_INTERLEAVED_ATTRIBS                       0x8C8Cu
#define GL_SEPARATE_ATTRIBS                          0x8C8Du
#define GL_ANY_SAMPLES_PASSED_CONSERVATIVE           0x8D6Au
#define GL_TRANSFORM_FEEDBACK                        0x8E22u
#define GL_TRANSFORM_FEEDBACK_PAUSED                 0x8E23u
#define GL_TRANSFORM_FEEDBACK_ACTIVE                 0x8E24u
#define GL_TRANSFORM_FEEDBACK_BINDING                0x8E25u
#define GL_TIMESTAMP_EXT                             0x8E28u
#define GL_OBJECT_TYPE                               0x9112u
#define GL_SYNC_CONDITION                            0x9113u
#define GL_SYNC_STATUS                               0x9114u
#define GL_SYNC_FLAGS                                0x9115u
#define GL_SYNC_FENCE                                0x9116u
#define GL_SYNC_GPU_COMMANDS_COMPLETE                0x9117u
#define GL_UNSIGNALED                                0x9118u
#define GL_SIGNALED                                  0x9119u
#define GL_ALREADY_SIGNALED                          0x911Au
#define GL_TIMEOUT_EXPIRED                           0x911Bu
#define GL_CONDITION_SATISFIED                       0x911Cu
#define GL_WAIT_FAILED                               0x911Du
#define GL_SYNC_FLUSH_COMMANDS_BIT                   0x00000001u

/* ==========================================================================
 * Engine Capacities & Object Data Structures
 * ========================================================================== */
enum {
    X3D_GLES_MAX_TEX_UNITS      = 32,
    X3D_GLES_MAX_VERTEX_ATTRIBS = 16,
    X3D_GLES_MAX_COLOR_ATT      = 8,
    X3D_GLES_MAX_UBO_BINDINGS   = 16,
    X3D_GLES_MAX_XFB_BINDINGS   = 8,
    X3D_GLES_MAX_MIP_LEVELS     = 16,
    X3D_GLES_PSO_CACHE_CAP      = 256,
    X3D_GLES_SAMPLER_CACHE_CAP  = 64,
    X3D_GLES_INDEX_CACHE_SLOTS  = 4
};

typedef enum {
    X3D_BUF_ROLE_UNBOUND = 0,
    X3D_BUF_ROLE_ELEMENT = 1,
    X3D_BUF_ROLE_OTHER   = 2
} X3dGlesBufRole;

typedef struct {
    bool      valid;
    size_t    byte_offset;
    size_t    elem_count;
    X3dGLenum type;
    uint32_t  max_index;
    bool      has_non_restart;
} X3dGlesIdxRangeCache;

typedef struct {
    bool                  alive;
    X3dGlesBufRole        role;
    X3dGLenum             usage;
    size_t                size;
    size_t                shadow_cap;
    uint8_t              *shadow;
    X3dBuffer            *rhi_buf;
    uint64_t              last_used_epoch;
    /* Whole-buffer O(1) index validation caches */
    bool                  valid_u8;
    bool                  valid_u16;
    bool                  valid_u32;
    uint32_t              max_u8;
    uint32_t              max_u16;
    uint32_t              max_u32;
    /* Sub-range O(1) index validation caches */
    uint32_t              range_cursor;
    X3dGlesIdxRangeCache  ranges[X3D_GLES_INDEX_CACHE_SLOTS];
} X3dGlesBuffer;

typedef struct {
    X3dGLenum wrap_s;
    X3dGLenum wrap_t;
    X3dGLenum wrap_r;
    X3dGLenum min_filter;
    X3dGLenum mag_filter;
    float     min_lod;
    float     max_lod;
    X3dGLint  base_level;
    X3dGLint  max_level;
    X3dGLenum compare_mode;
    X3dGLenum compare_func;
    float     max_anisotropy;
} X3dGlesSamplerParams;

typedef struct {
    bool             defined;
    uint32_t         width;
    uint32_t         height;
    uint32_t         depth;
    X3dGLenum        internal_format;
    X3dTextureFormat rhi_format;
    size_t           data_bytes;
    size_t           data_cap;
    uint8_t         *data;
} X3dGlesMipImage;

typedef struct {
    bool                 alive;
    X3dGLenum            target; /* 0 until first bind */
    bool                 immutable;
    uint32_t             immutable_levels;
    X3dGlesSamplerParams params;
    /* faces[0..5] for CUBE_MAP, faces[0] for 2D / 3D / 2D_ARRAY */
    X3dGlesMipImage      mips[6][X3D_GLES_MAX_MIP_LEVELS];
    X3dTexture          *rhi_tex;
    X3dTextureDim        rhi_dim;
    X3dTextureFormat     rhi_format;
    uint32_t             rhi_w;
    uint32_t             rhi_h;
    uint32_t             rhi_depth_layers;
    uint32_t             rhi_mip_count;
    bool                 gpu_modified;
    uint64_t             last_used_epoch;
} X3dGlesTexture;

typedef struct {
    bool                 alive;
    X3dGlesSamplerParams params;
} X3dGlesSamplerObj;

typedef struct {
    bool             alive;
    uint32_t         width;
    uint32_t         height;
    uint32_t         samples; /* 0 for single-sample, >0 for MSAA */
    uint32_t         rhi_samples;
    X3dGLenum        internal_format;
    X3dTextureFormat rhi_format;
    X3dTexture      *rhi_tex;
    uint64_t         last_used_epoch;
} X3dGlesRenderbuffer;

typedef enum {
    X3D_FBO_ATT_NONE = 0,
    X3D_FBO_ATT_TEXTURE = 1,
    X3D_FBO_ATT_RENDERBUFFER = 2
} X3dGlesAttKind;

typedef struct {
    X3dGlesAttKind kind;
    X3dGLuint      object_id;
    X3dGLenum      tex_target;
    int32_t        mip_level;
    int32_t        layer; /* cube face 0..5, 3D z-slice, or 2DArray layer */
} X3dGlesFboAttachment;

typedef struct {
    bool                 alive;
    X3dGlesFboAttachment color[X3D_GLES_MAX_COLOR_ATT];
    X3dGlesFboAttachment depth;
    X3dGlesFboAttachment stencil;
    bool                 depth_stencil_paired;
    X3dGLenum            draw_buffers[X3D_GLES_MAX_COLOR_ATT];
    uint32_t             draw_buffer_count;
    X3dGLenum            read_buffer;
} X3dGlesFramebuffer;

typedef struct {
    uint32_t         ref_count;
    uint32_t         serial;
    X3dShaderLang    lang;
    X3dShaderStage   stage;
    X3dShader       *rhi_shader;
    X3dCompileResult compiled;
} X3dGlesCompiledStage;

typedef struct {
    bool                  alive;
    bool                  delete_pending;
    uint32_t              attach_count;
    X3dGLenum             type;
    char                 *source;
    size_t                source_len;
    size_t                source_cap;
    bool                  compile_status;
    char                 *info_log;
    size_t                info_log_cap;
    X3dGlesCompiledStage *stage;
} X3dGlesShader;

typedef struct {
    char     *name;
    uint32_t  location;
} X3dGlesExplicitAttr;

typedef struct {
    char        name[128];
    X3dReflType refl_type;
    X3dGLenum   gl_type;
    uint32_t    array_size;
    int32_t     location;
} X3dGlesActiveAttrib;

typedef struct {
    char        base_name[128];
    char        active_name[132]; /* Append "[0]" for arrays */
    bool        is_array;
    X3dReflType refl_type;
    X3dGLenum   gl_type;
    uint32_t    array_size;
    int32_t     base_location;    /* -1 for UBO members */
    int32_t     ubo_index;        /* -1 for default block */
    uint32_t    cpu_offset;       /* Canonical offset in prog->cpu_uniform_buf */
    uint32_t    cpu_elem_bytes;
    int32_t     vs_byte_offset;   /* Offset in inline_uniform_buf for VS, or -1 */
    int32_t     fs_byte_offset;   /* Offset in inline_uniform_buf for FS, or -1 */
    uint32_t    block_offset;     /* Offset inside UBO when ubo_index >= 0 */
    uint32_t    array_stride;
    uint32_t    matrix_stride;
    bool        is_row_major;
    int32_t     vs_tex_slot;
    int32_t     vs_samp_slot;
    int32_t     fs_tex_slot;
    int32_t     fs_samp_slot;
    uint32_t    group;
    uint32_t    binding;
} X3dGlesProgramUniform;

typedef struct {
    uint32_t uniform_idx;
    uint32_t array_elem;
} X3dGlesUniformLocEntry;

typedef struct {
    char      name[128];
    uint32_t  byte_size;
    uint32_t  binding_point;  /* Mutable via glUniformBlockBinding */
    uint32_t  shader_group;
    uint32_t  shader_binding;
    bool      ref_by_vs;
    bool      ref_by_fs;
    uint32_t  member_count;
    uint32_t *member_indices;
    uint32_t  member_cap;
} X3dGlesUniformBlock;

typedef struct {
    char      name[128];
    X3dGLenum gl_type;
    uint32_t  array_size;
    uint32_t  byte_size;
} X3dGlesXfbVaryingInfo;

typedef struct {
    bool                   alive;
    bool                   delete_pending;
    X3dGLuint              attached_vs;
    X3dGLuint              attached_fs;
    bool                   link_status;
    bool                   validate_status;
    char                  *info_log;
    size_t                 info_log_cap;

    /* Pending pre-link overrides */
    X3dGlesExplicitAttr   *pending_attrs;
    uint32_t               pending_attr_count;
    uint32_t               pending_attr_cap;

    char                 **pending_xfb_names;
    uint32_t               pending_xfb_count;
    uint32_t               pending_xfb_cap;
    X3dGLenum              pending_xfb_mode;

    /* Linked executable state */
    X3dGlesCompiledStage  *vs_stage;
    X3dGlesCompiledStage  *vs_stage_yflip;
    X3dGlesCompiledStage  *fs_stage;
    char                  *linked_vs_src;
    size_t                 linked_vs_src_len;
    X3dShaderLang          linked_vs_lang;

    X3dGlesActiveAttrib   *attribs;
    uint32_t               attrib_count;
    uint32_t               attrib_cap;

    X3dGlesProgramUniform *uniforms;
    uint32_t               uniform_count;
    uint32_t               uniform_cap;

    X3dGlesUniformLocEntry *loc_table;
    uint32_t               loc_count;
    uint32_t               loc_cap;

    uint8_t               *cpu_uniform_buf;
    size_t                 cpu_uniform_cap;

    uint8_t               *inline_uniform_buf;
    size_t                 inline_uniform_bytes;
    size_t                 inline_uniform_cap;

    X3dGlesUniformBlock   *blocks;
    uint32_t               block_count;
    uint32_t               block_cap;

    X3dGlesXfbVaryingInfo *linked_xfb;
    uint32_t               linked_xfb_count;
    uint32_t               linked_xfb_cap;
    X3dGLenum              linked_xfb_mode;
    uint32_t               linked_xfb_stride;
} X3dGlesProgram;

typedef struct {
    bool        enabled;
    X3dGLint    size;       /* 1, 2, 3, 4 */
    X3dGLenum   type;       /* GL_FLOAT, GL_BYTE, ... */
    bool        normalized;
    bool        is_integer; /* glVertexAttribIPointer */
    X3dGLsizei  stride;     /* User-specified stride (0 = tightly packed) */
    X3dGLintptr offset;
    X3dGLuint   buffer;
    X3dGLuint   divisor;
} X3dGlesVertexAttribState;

typedef struct {
    bool                     alive;
    X3dGLuint                element_array_buffer;
    X3dGlesVertexAttribState attribs[X3D_GLES_MAX_VERTEX_ATTRIBS];
} X3dGlesVao;

typedef struct {
    X3dGLuint buffer;
    uint64_t  offset;
    uint64_t  size; /* 0 = whole buffer (bindBufferBase) */
    bool      is_range;
} X3dGlesIndexedBufBinding;

typedef struct {
    bool                     alive;
    bool                     active;
    bool                     paused;
    X3dGLenum                primitive_mode;
    uint64_t                 write_byte_cursor;
    uint64_t                 primitives_written;
    X3dGlesIndexedBufBinding bindings[X3D_GLES_MAX_XFB_BINDINGS];
} X3dGlesTransformFeedback;

typedef struct {
    bool         alive;
    X3dGLenum    target; /* 0 until first beginQuery */
    bool         active;
    bool         result_ready;
    uint64_t     result;
    X3dQuerySet *rhi_qs;
} X3dGlesQuery;

struct X3dGLsyncObj {
    X3dGLenum condition;
    uint32_t  flags;
    bool      signaled;
};

typedef struct {
    uint8_t kind; /* 0=float, 1=sint, 2=uint */
    union {
        float    f[4];
        int32_t  i[4];
        uint32_t u[4];
    } v;
} X3dGlesGenericAttrib;

typedef struct {
    int32_t   alignment;
    int32_t   row_length;
    int32_t   image_height;
    int32_t   skip_pixels;
    int32_t   skip_rows;
    int32_t   skip_images;
    bool      flip_y;
    bool      premultiply_alpha;
    X3dGLenum colorspace_conversion;
} X3dGlesUnpackState;

typedef struct {
    int32_t alignment;
    int32_t row_length;
    int32_t skip_pixels;
    int32_t skip_rows;
} X3dGlesPackState;

typedef struct {
    uint32_t              vs_serial;
    uint32_t              fs_serial;
    uint8_t               topology;
    uint8_t               cull_mode;
    uint8_t               front_face;
    uint8_t               sample_count;
    uint8_t               flags;
    uint8_t               depth_compare;
    uint8_t               depth_stencil_format;
    uint8_t               color_target_count;
    uint8_t               vertex_buffer_count;
    uint8_t               vertex_attr_count;
    uint8_t               pad0[2];
    float                 depth_bias_constant;
    float                 depth_bias_slope;
    X3dStencilFaceState   stencil_front;
    X3dStencilFaceState   stencil_back;
    uint32_t              stencil_read_mask;
    uint32_t              stencil_write_mask;
    X3dColorTargetState   color_targets[X3D_MAX_COLOR_ATTACHMENTS];
    X3dVertexBufferLayout vertex_buffers[X3D_MAX_VERTEX_BUFFERS];
    X3dVertexAttr         vertex_attrs[X3D_MAX_VERTEX_ATTRIBS];
} X3dGlesPsoKey;

typedef struct {
    bool               occupied;
    uint64_t           hash;
    uint64_t           last_used;
    X3dGlesPsoKey      key;
    X3dRenderPipeline *pipeline;
} X3dGlesPsoCacheEntry;

typedef struct {
    bool           occupied;
    X3dSamplerDesc desc;
    X3dSampler    *sampler;
} X3dGlesSamplerCacheEntry;

typedef struct {
    X3dGLuint tex_2d;
    X3dGLuint tex_cube;
    X3dGLuint tex_3d;
    X3dGLuint tex_2d_array;
    X3dGLuint sampler;
} X3dGlesTexUnit;

struct X3dGlContext {
    X3dAllocator alloc;
    X3dGlConfig  cfg;
    X3dDevice   *dev;
    bool         owns_device;
    X3dDeviceCaps caps;

    uint32_t     width;
    uint32_t     height;
    bool         context_lost;
    bool         context_lost_reported;
    X3dGLenum    last_error;

    /* Default framebuffer (fbo == 0) backing textures */
    X3dTexture      *default_color_tex;
    X3dTexture      *default_msaa_tex;
    X3dTexture      *default_ds_tex;
    X3dTextureFormat default_color_fmt;
    X3dTextureFormat default_ds_fmt;
    uint32_t         default_samples;
    bool             default_fb_needs_clear;
    bool             default_fb_initialized;
    X3dGLenum        default_draw_buffer;
    X3dGLenum        default_read_buffer;

    /* Lazy internal shaders for scissored/masked clears */
    X3dShader       *clear_vs;
    X3dShader       *clear_fs;
    uint32_t         clear_vs_serial;
    uint32_t         clear_fs_serial;

    /* 1x1 Opaque Black Dummy Textures (0,0,0,1) for Incomplete Texture Fallback */
    X3dTexture      *dummy_tex_2d;
    X3dTexture      *dummy_tex_cube;
    X3dTexture      *dummy_tex_3d;
    X3dTexture      *dummy_tex_2d_array;

    /* Dynamic Ring Buffers for Zero-Alloc Constant Attribs, Promoted VBOs & Indices */
    X3dBuffer       *const_attrib_ring;
    size_t           const_attrib_ring_cap;
    size_t           const_attrib_ring_cursor;
    bool             const_attrib_dirty;
    uint64_t         const_attrib_base_off;

    X3dBuffer       *dyn_vbo_ring;
    size_t           dyn_vbo_ring_cap;
    size_t           dyn_vbo_ring_cursor;

    X3dBuffer       *dyn_ibo_ring;
    size_t           dyn_ibo_ring_cap;
    size_t           dyn_ibo_ring_cursor;

    uint8_t         *scratch_buf;
    size_t           scratch_cap;

    /* Command & Render Pass Batching */
    bool               cmd_recording;
    bool               pass_open;
    X3dGLuint          pass_fbo;
    X3dRenderPipeline *bound_pso;
    uint64_t           cmd_epoch;
    uint64_t           pso_tick;
    uint32_t           next_shader_serial;

    /* Caches */
    X3dGlesPsoCacheEntry     pso_cache[X3D_GLES_PSO_CACHE_CAP];
    X3dGlesSamplerCacheEntry sampler_cache[X3D_GLES_SAMPLER_CACHE_CAP];

    /* Object Tables (1-indexed handles; slot 0 unused except default_vao / default_xfb) */
    X3dGlesBuffer            *buffers;
    uint32_t                  buffer_cap;
    X3dGlesTexture           *textures;
    uint32_t                  texture_cap;
    X3dGlesSamplerObj        *samplers;
    uint32_t                  sampler_cap;
    X3dGlesRenderbuffer      *renderbuffers;
    uint32_t                  renderbuffer_cap;
    X3dGlesFramebuffer       *framebuffers;
    uint32_t                  framebuffer_cap;
    X3dGlesShader            *shaders;
    uint32_t                  shader_cap;
    X3dGlesProgram           *programs;
    uint32_t                  program_cap;
    X3dGlesVao               *vaos;
    uint32_t                  vao_cap;
    X3dGlesVao                default_vao;
    X3dGlesTransformFeedback *xfbs;
    uint32_t                  xfb_cap;
    X3dGlesTransformFeedback  default_xfb;
    X3dGlesQuery             *queries;
    uint32_t                  query_cap;
    X3dGLsync                *syncs;
    uint32_t                  sync_count;
    uint32_t                  sync_cap;

    /* Core GL State Machine */
    int32_t      viewport[4];
    int32_t      scissor[4];
    float        depth_range[2];
    float        clear_color[4];
    float        clear_depth;
    int32_t      clear_stencil;
    float        blend_color[4];
    float        line_width;
    float        polygon_offset_factor;
    float        polygon_offset_units;
    float        sample_coverage_val;
    bool         sample_coverage_invert;

    bool         cull_face_enabled;
    X3dGLenum    cull_face_mode;
    X3dGLenum    front_face_mode;
    bool         depth_test_enabled;
    bool         depth_writemask;
    X3dGLenum    depth_func;
    bool         stencil_test_enabled;
    X3dGLenum    stencil_front_func;
    int32_t      stencil_front_ref;
    uint32_t     stencil_front_valuemask;
    uint32_t     stencil_front_writemask;
    X3dGLenum    stencil_front_fail;
    X3dGLenum    stencil_front_zfail;
    X3dGLenum    stencil_front_zpass;
    X3dGLenum    stencil_back_func;
    int32_t      stencil_back_ref;
    uint32_t     stencil_back_valuemask;
    uint32_t     stencil_back_writemask;
    X3dGLenum    stencil_back_fail;
    X3dGLenum    stencil_back_zfail;
    X3dGLenum    stencil_back_zpass;

    bool         blend_enabled;
    X3dGLenum    blend_src_rgb;
    X3dGLenum    blend_dst_rgb;
    X3dGLenum    blend_src_alpha;
    X3dGLenum    blend_dst_alpha;
    X3dGLenum    blend_eq_rgb;
    X3dGLenum    blend_eq_alpha;
    bool         color_mask[4];

    bool         dither_enabled;
    bool         scissor_test_enabled;
    bool         polygon_offset_fill_enabled;
    bool         sample_alpha_to_coverage_enabled;
    bool         sample_coverage_enabled;
    bool         rasterizer_discard_enabled;
    bool         prim_restart_enabled;

    X3dGLenum    generate_mipmap_hint;
    X3dGLenum    fragment_derivative_hint;

    /* Bindings */
    X3dGLuint    current_program;
    X3dGLuint    bound_vao;
    X3dGLuint    bound_draw_fbo;
    X3dGLuint    bound_read_fbo;
    X3dGLuint    bound_rbo;
    X3dGLuint    bound_xfb;

    X3dGLuint    bound_array_buffer;
    X3dGLuint    bound_copy_read_buffer;
    X3dGLuint    bound_copy_write_buffer;
    X3dGLuint    bound_pixel_pack_buffer;
    X3dGLuint    bound_pixel_unpack_buffer;
    X3dGLuint    bound_uniform_buffer;
    X3dGLuint    bound_xfb_buffer;

    X3dGlesIndexedBufBinding ubo_bindings[X3D_GLES_MAX_UBO_BINDINGS];

    uint32_t                 active_tex_unit;
    X3dGlesTexUnit           tex_units[X3D_GLES_MAX_TEX_UNITS];
    X3dGlesGenericAttrib     generic_attribs[X3D_GLES_MAX_VERTEX_ATTRIBS];

    X3dGlesUnpackState       unpack;
    X3dGlesPackState         pack;

    /* Active query IDs (0 if none) */
    X3dGLuint    active_query_any_samples;
    X3dGLuint    active_query_any_samples_conservative;
    X3dGLuint    active_query_xfb_primitives;
    X3dGLuint    active_query_time_elapsed;

    /* Cached version/vendor/extension strings */
    char         version_str[64];
    char         sl_version_str[64];
    char         extensions_str[512];
};

/* ==========================================================================
 * Internal Cross-TU Helpers (ctx.c / pixels.c / draw.c)
 * ========================================================================== */
static inline void x3d_gles_set_error(X3dGlContext *ctx, X3dGLenum err)
{
    if (!ctx || ctx->context_lost) return;
    if (ctx->last_error == GL_NO_ERROR) {
        ctx->last_error = err;
    }
}

static inline bool x3d_gles_is_pot(uint32_t v)
{
    return v != 0u && (v & (v - 1u)) == 0u;
}

uint8_t              *x3d_gles_scratch(X3dGlContext *ctx, size_t min_bytes);
X3dGlesVao           *x3d_gles_current_vao(X3dGlContext *ctx);
X3dGlesTransformFeedback *x3d_gles_current_xfb(X3dGlContext *ctx);
X3dGlesBuffer        *x3d_gles_get_buffer(X3dGlContext *ctx, X3dGLuint id);
X3dGlesTexture       *x3d_gles_get_texture(X3dGlContext *ctx, X3dGLuint id);
X3dGlesTexture       *x3d_gles_bound_texture(X3dGlContext *ctx, X3dGLenum target, X3dGLuint *out_id);
X3dGlesRenderbuffer  *x3d_gles_get_renderbuffer(X3dGlContext *ctx, X3dGLuint id);
X3dGlesFramebuffer   *x3d_gles_get_framebuffer(X3dGlContext *ctx, X3dGLuint id);
X3dGlesProgram       *x3d_gles_get_program(X3dGlContext *ctx, X3dGLuint id);
X3dGlesCompiledStage *x3d_gles_get_program_yflip_vs(X3dGlContext *ctx, X3dGlesProgram *p);
void                  x3d_gles_buffer_invalidate_index_cache(X3dGlesBuffer *buf);
bool                  x3d_gles_buffer_max_index(const X3dGlContext *ctx, X3dGlesBuffer *buf,
                                                size_t byte_offset, size_t count, X3dGLenum type,
                                                uint32_t *out_max_idx, bool *out_has_idx);

/* Command, Pass & Cache management (x3d_gles_draw.c) */
X3dStatus             x3d_gles_ensure_commands(X3dGlContext *ctx);
void                  x3d_gles_end_pass(X3dGlContext *ctx);
void                  x3d_gles_flush_commands(X3dGlContext *ctx, bool wait);
void                  x3d_gles_flush_if_in_flight(X3dGlContext *ctx, uint64_t obj_last_epoch);
void                  x3d_gles_ensure_default_fb_cleared(X3dGlContext *ctx);
void                  x3d_gles_invalidate_pso_for_shader(X3dGlContext *ctx, uint32_t shader_serial);
void                  x3d_gles_destroy_pso_cache(X3dGlContext *ctx);
void                  x3d_gles_destroy_sampler_cache(X3dGlContext *ctx);
X3dSampler           *x3d_gles_get_rhi_sampler(X3dGlContext *ctx, const X3dSamplerDesc *desc);
bool                  x3d_gles_texture_is_complete(const X3dGlContext *ctx, const X3dGlesTexture *tex,
                                                   const X3dGlesSamplerParams *sp, uint32_t *out_max_mip);

/* Format & FBO attachment resolution (x3d_gles_pixels.c & x3d_gles_ctx.c) */
bool                  x3d_gles_resolve_renderbuffer_format(const X3dGlContext *ctx, X3dGLenum internal_fmt,
                                                           X3dTextureFormat *out_rhi_fmt);
bool                  x3d_gles_resolve_fbo_attachment(X3dGlContext *ctx, const X3dGlesFboAttachment *att,
                                                      X3dTexture **out_tex, X3dTextureFormat *out_fmt,
                                                      uint32_t *out_w, uint32_t *out_h,
                                                      uint32_t *out_samples, uint32_t *out_mip,
                                                      uint32_t *out_slice, X3dGLenum *out_gl_intfmt);
X3dGLenum             x3d_gles_check_fbo_status_internal(X3dGlContext *ctx, X3dGLuint fbo_id,
                                                         uint32_t *out_w, uint32_t *out_h,
                                                         uint32_t *out_samples);

#endif /* XUPER3D_GLES_INTERNAL_H */
