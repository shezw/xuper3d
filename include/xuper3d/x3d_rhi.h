/* xuper3d | Explicit Low-Overhead Native Hardware RHI (Metal / Vulkan / GLES3 / GL Core) | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_RHI_H
#define XUPER3D_RHI_H

#include "x3d_common.h"
#include "x3d_compiler.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    X3D_BACKEND_AUTO   = 0,
    X3D_BACKEND_METAL  = 1,
    X3D_BACKEND_VULKAN = 2,
    X3D_BACKEND_GLES   = 3,
    X3D_BACKEND_GL     = 4
} X3dBackendKind;

typedef enum {
    X3D_FMT_UNDEFINED = 0,
    X3D_FMT_R8_UNORM,
    X3D_FMT_R8_SNORM,
    X3D_FMT_R8_UINT,
    X3D_FMT_R8_SINT,
    X3D_FMT_R16_UINT,
    X3D_FMT_R16_SINT,
    X3D_FMT_R16_FLOAT,
    X3D_FMT_RG8_UNORM,
    X3D_FMT_RG8_SNORM,
    X3D_FMT_RG8_UINT,
    X3D_FMT_RG8_SINT,
    X3D_FMT_R32_FLOAT,
    X3D_FMT_R32_UINT,
    X3D_FMT_R32_SINT,
    X3D_FMT_RG16_UINT,
    X3D_FMT_RG16_SINT,
    X3D_FMT_RG16_FLOAT,
    X3D_FMT_RGBA8_UNORM,
    X3D_FMT_RGBA8_UNORM_SRGB,
    X3D_FMT_RGBA8_SNORM,
    X3D_FMT_RGBA8_UINT,
    X3D_FMT_RGBA8_SINT,
    X3D_FMT_BGRA8_UNORM,
    X3D_FMT_BGRA8_UNORM_SRGB,
    X3D_FMT_RGB10A2_UNORM,
    X3D_FMT_RGB10A2_UINT,
    X3D_FMT_RG11B10_UFLOAT,
    X3D_FMT_RGB9E5_UFLOAT,
    X3D_FMT_RG32_FLOAT,
    X3D_FMT_RG32_UINT,
    X3D_FMT_RG32_SINT,
    X3D_FMT_RGBA16_UINT,
    X3D_FMT_RGBA16_SINT,
    X3D_FMT_RGBA16_FLOAT,
    X3D_FMT_RGBA32_FLOAT,
    X3D_FMT_RGBA32_UINT,
    X3D_FMT_RGBA32_SINT,
    X3D_FMT_DEPTH16_UNORM,
    X3D_FMT_DEPTH24_PLUS,
    X3D_FMT_DEPTH24_PLUS_STENCIL8,
    X3D_FMT_DEPTH32_FLOAT,
    X3D_FMT_DEPTH32_FLOAT_STENCIL8,
    X3D_FMT_STENCIL8,
    /* Hardware compressed formats */
    X3D_FMT_BC1_RGBA_UNORM,
    X3D_FMT_BC1_RGBA_UNORM_SRGB,
    X3D_FMT_BC2_RGBA_UNORM,
    X3D_FMT_BC3_RGBA_UNORM,
    X3D_FMT_BC7_RGBA_UNORM,
    X3D_FMT_ETC2_RGB8_UNORM,
    X3D_FMT_ETC2_RGB8_UNORM_SRGB,
    X3D_FMT_ETC2_RGBA8_UNORM,
    X3D_FMT_ETC2_RGBA8_UNORM_SRGB,
    X3D_FMT_ASTC_4X4_UNORM,
    X3D_FMT_ASTC_4X4_UNORM_SRGB,
    X3D_FMT_COUNT
} X3dTextureFormat;

uint32_t x3d_format_bytes_per_pixel(X3dTextureFormat fmt);
bool     x3d_format_is_depth_stencil(X3dTextureFormat fmt);

typedef enum {
    X3D_BUF_VERTEX        = 1u << 0,
    X3D_BUF_INDEX         = 1u << 1,
    X3D_BUF_UNIFORM       = 1u << 2,
    X3D_BUF_STORAGE       = 1u << 3,
    X3D_BUF_COPY_SRC      = 1u << 4,
    X3D_BUF_COPY_DST      = 1u << 5,
    X3D_BUF_MAP_READ      = 1u << 6,
    X3D_BUF_MAP_WRITE     = 1u << 7,
    X3D_BUF_QUERY_RESOLVE = 1u << 8
} X3dBufferUsage;

typedef enum {
    X3D_TEX_DIM_RHI_2D = 0,
    X3D_TEX_DIM_RHI_3D = 1,
    X3D_TEX_DIM_RHI_CUBE = 2,
    X3D_TEX_DIM_RHI_2D_ARRAY = 3
} X3dTextureDim;

typedef enum {
    X3D_TEX_SAMPLED           = 1u << 0,
    X3D_TEX_STORAGE           = 1u << 1,
    X3D_TEX_RENDER_ATTACHMENT = 1u << 2,
    X3D_TEX_COPY_SRC          = 1u << 3,
    X3D_TEX_COPY_DST          = 1u << 4,
    X3D_TEX_SHAREABLE_SURFACE = 1u << 5 /* Backed by IOSurface on macOS or DMA-BUF on Linux */
} X3dTextureUsage;

typedef enum {
    X3D_EXT_SURFACE_NONE        = 0,
    X3D_EXT_SURFACE_IOSURFACE   = 1, /* macOS IOSurfaceRef */
    X3D_EXT_SURFACE_DMABUF_FD   = 2, /* Linux DMA-BUF intptr_t fd */
    X3D_EXT_SURFACE_MTL_TEXTURE = 3, /* id<MTLTexture> */
    X3D_EXT_SURFACE_VK_IMAGE    = 4, /* VkImage */
    X3D_EXT_SURFACE_GL_TEXTURE  = 5  /* GLuint texture name (uintptr_t) */
} X3dExternalSurfaceKind;

typedef struct {
    X3dExternalSurfaceKind kind;
    void                  *handle;
    uint32_t               width;
    uint32_t               height;
    uint32_t               stride_bytes;
    uint32_t               drm_fourcc;
    X3dTextureFormat       format;
} X3dExternalSurfaceDesc;

typedef enum {
    X3D_FILTER_NEAREST = 0,
    X3D_FILTER_LINEAR  = 1
} X3dFilterMode;

typedef enum {
    X3D_ADDRESS_CLAMP_TO_EDGE = 0,
    X3D_ADDRESS_REPEAT        = 1,
    X3D_ADDRESS_MIRROR_REPEAT = 2
} X3dAddressMode;

typedef enum {
    X3D_CMP_NEVER = 0,
    X3D_CMP_LESS,
    X3D_CMP_EQUAL,
    X3D_CMP_LESS_EQUAL,
    X3D_CMP_GREATER,
    X3D_CMP_NOT_EQUAL,
    X3D_CMP_GREATER_EQUAL,
    X3D_CMP_ALWAYS
} X3dCompareFunc;

typedef struct {
    X3dAddressMode address_u;
    X3dAddressMode address_v;
    X3dAddressMode address_w;
    X3dFilterMode  mag_filter;
    X3dFilterMode  min_filter;
    X3dFilterMode  mipmap_filter;
    bool           use_mipmaps;
    float          lod_min_clamp;
    float          lod_max_clamp;
    bool           compare_enable;
    X3dCompareFunc compare;
    uint16_t       max_anisotropy;
} X3dSamplerDesc;

typedef enum {
    X3D_VERT_FMT_FLOAT32 = 0,
    X3D_VERT_FMT_FLOAT32X2,
    X3D_VERT_FMT_FLOAT32X3,
    X3D_VERT_FMT_FLOAT32X4,
    X3D_VERT_FMT_SINT8X2,
    X3D_VERT_FMT_SINT8X4,
    X3D_VERT_FMT_UINT8X2,
    X3D_VERT_FMT_UINT8X4,
    X3D_VERT_FMT_SNORM8X2,
    X3D_VERT_FMT_SNORM8X4,
    X3D_VERT_FMT_UNORM8X2,
    X3D_VERT_FMT_UNORM8X4,
    X3D_VERT_FMT_SINT16X2,
    X3D_VERT_FMT_SINT16X4,
    X3D_VERT_FMT_UINT16X2,
    X3D_VERT_FMT_UINT16X4,
    X3D_VERT_FMT_SNORM16X2,
    X3D_VERT_FMT_SNORM16X4,
    X3D_VERT_FMT_UNORM16X2,
    X3D_VERT_FMT_UNORM16X4,
    X3D_VERT_FMT_SINT32,
    X3D_VERT_FMT_SINT32X2,
    X3D_VERT_FMT_SINT32X3,
    X3D_VERT_FMT_SINT32X4,
    X3D_VERT_FMT_UINT32,
    X3D_VERT_FMT_UINT32X2,
    X3D_VERT_FMT_UINT32X3,
    X3D_VERT_FMT_UINT32X4,
    X3D_VERT_FMT_FLOAT16X2,
    X3D_VERT_FMT_FLOAT16X4
} X3dVertexFormat;

typedef struct {
    uint32_t        shader_location;
    uint32_t        buffer_slot;
    uint32_t        offset;
    X3dVertexFormat format;
} X3dVertexAttr;

typedef struct {
    uint32_t array_stride;
    bool     step_per_instance;
    uint32_t instance_step_rate; /* 1 default for instanced */
} X3dVertexBufferLayout;

typedef enum {
    X3D_TOPO_POINT_LIST = 0,
    X3D_TOPO_LINE_LIST,
    X3D_TOPO_LINE_STRIP,
    X3D_TOPO_TRIANGLE_LIST,
    X3D_TOPO_TRIANGLE_STRIP
} X3dTopology;

typedef enum {
    X3D_CULL_NONE = 0,
    X3D_CULL_FRONT,
    X3D_CULL_BACK
} X3dCullMode;

typedef enum {
    X3D_FRONT_CCW = 0,
    X3D_FRONT_CW  = 1
} X3dFrontFace;

typedef enum {
    X3D_STENCIL_KEEP = 0,
    X3D_STENCIL_ZERO,
    X3D_STENCIL_REPLACE,
    X3D_STENCIL_INCR_CLAMP,
    X3D_STENCIL_DECR_CLAMP,
    X3D_STENCIL_INVERT,
    X3D_STENCIL_INCR_WRAP,
    X3D_STENCIL_DECR_WRAP
} X3dStencilOp;

typedef struct {
    X3dCompareFunc compare;
    X3dStencilOp   fail_op;
    X3dStencilOp   depth_fail_op;
    X3dStencilOp   pass_op;
} X3dStencilFaceState;

typedef enum {
    X3D_BLEND_ZERO = 0,
    X3D_BLEND_ONE,
    X3D_BLEND_SRC,
    X3D_BLEND_ONE_MINUS_SRC,
    X3D_BLEND_SRC_ALPHA,
    X3D_BLEND_ONE_MINUS_SRC_ALPHA,
    X3D_BLEND_DST,
    X3D_BLEND_ONE_MINUS_DST,
    X3D_BLEND_DST_ALPHA,
    X3D_BLEND_ONE_MINUS_DST_ALPHA,
    X3D_BLEND_SRC_ALPHA_SATURATED,
    X3D_BLEND_CONSTANT,
    X3D_BLEND_ONE_MINUS_CONSTANT
} X3dBlendFactor;

typedef enum {
    X3D_BLEND_OP_ADD = 0,
    X3D_BLEND_OP_SUBTRACT,
    X3D_BLEND_OP_REVERSE_SUBTRACT,
    X3D_BLEND_OP_MIN,
    X3D_BLEND_OP_MAX
} X3dBlendOp;

typedef struct {
    X3dTextureFormat format;
    bool             blend_enable;
    X3dBlendFactor   color_src;
    X3dBlendFactor   color_dst;
    X3dBlendOp       color_op;
    X3dBlendFactor   alpha_src;
    X3dBlendFactor   alpha_dst;
    X3dBlendOp       alpha_op;
    uint8_t          write_mask; /* R=1, G=2, B=4, A=8, ALL=0xF */
} X3dColorTargetState;

typedef struct X3dDevice          X3dDevice;
typedef struct X3dBuffer          X3dBuffer;
typedef struct X3dTexture         X3dTexture;
typedef struct X3dSampler         X3dSampler;
typedef struct X3dShader          X3dShader;
typedef struct X3dRenderPipeline  X3dRenderPipeline;
typedef struct X3dComputePipeline X3dComputePipeline;
typedef struct X3dQuerySet        X3dQuerySet;

enum {
    X3D_MAX_COLOR_ATTACHMENTS = 8,
    X3D_MAX_VERTEX_BUFFERS    = 16,
    X3D_MAX_VERTEX_ATTRIBS    = 16,
    X3D_MAX_BIND_BUFFERS      = 16,
    X3D_MAX_BIND_TEXTURES     = 16
};

typedef struct {
    X3dShader                  *vertex_shader;
    X3dShader                  *fragment_shader;
    uint32_t                    vertex_buffer_count;
    const X3dVertexBufferLayout *vertex_buffers;
    uint32_t                    vertex_attr_count;
    const X3dVertexAttr        *vertex_attrs;
    X3dTopology                 topology;
    X3dCullMode                 cull_mode;
    X3dFrontFace                front_face;
    bool                        depth_bias_enable;
    float                       depth_bias_constant;
    float                       depth_bias_slope;
    X3dTextureFormat            depth_stencil_format;
    bool                        depth_write_enable;
    bool                        depth_test_enable;
    X3dCompareFunc              depth_compare;
    bool                        stencil_test_enable;
    X3dStencilFaceState         stencil_front;
    X3dStencilFaceState         stencil_back;
    uint32_t                    stencil_read_mask;
    uint32_t                    stencil_write_mask;
    uint32_t                    sample_count; /* 1 or 4 */
    bool                        alpha_to_coverage;
    uint32_t                    color_target_count;
    const X3dColorTargetState  *color_targets;
} X3dRenderPipelineDesc;

typedef struct {
    X3dShader *compute_shader;
} X3dComputePipelineDesc;

typedef struct {
    X3dTextureDim    dim;
    X3dTextureFormat format;
    uint32_t         width;
    uint32_t         height;
    uint32_t         depth_or_array_layers;
    uint32_t         mip_level_count;
    uint32_t         sample_count; /* 1 or 4 */
    uint32_t         usage;        /* Bitmask of X3dTextureUsage */
} X3dTextureDesc;

typedef enum {
    X3D_LOAD_LOAD  = 0,
    X3D_LOAD_CLEAR = 1
} X3dLoadOp;

typedef enum {
    X3D_STORE_STORE   = 0,
    X3D_STORE_DISCARD = 1
} X3dStoreOp;

typedef struct {
    X3dTexture *texture;
    uint32_t    mip_level;
    uint32_t    slice;          /* Cube face 0..5, 3D z-slice, or 2DArray layer */
    X3dTexture *resolve_target; /* Optional MSAA resolve target (1x sample texture) */
    uint32_t    resolve_mip;
    uint32_t    resolve_slice;
    X3dLoadOp   load_op;
    X3dStoreOp  store_op;
    float       clear_color[4];
} X3dColorAttachment;

typedef struct {
    X3dTexture *texture;
    uint32_t    mip_level;
    uint32_t    slice;
    X3dLoadOp   depth_load_op;
    X3dStoreOp  depth_store_op;
    float       clear_depth;
    X3dLoadOp   stencil_load_op;
    X3dStoreOp  stencil_store_op;
    uint32_t    clear_stencil;
} X3dDepthStencilAttachment;

typedef struct {
    uint32_t                         color_attachment_count;
    const X3dColorAttachment        *color_attachments;
    const X3dDepthStencilAttachment *depth_stencil_attachment; /* NULL if none */
    X3dQuerySet                     *occlusion_query_set;
} X3dRenderPassDesc;

typedef struct {
    uint32_t   group;
    uint32_t   binding;
    X3dBuffer *buffer;
    uint64_t   offset;
    uint64_t   size;
    bool       is_storage;
    bool       read_only;
} X3dBufferBinding;

typedef struct {
    uint32_t    texture_slot;
    uint32_t    sampler_slot;
    uint32_t    group;
    uint32_t    texture_binding;
    uint32_t    sampler_binding;
    X3dTexture *texture;
    uint32_t    base_mip;
    uint32_t    mip_count;    /* 0 = all */
    uint32_t    base_layer;
    uint32_t    layer_count;  /* 0 = all */
    X3dSampler *sampler;
} X3dTextureBinding;

typedef struct {
    const void              *inline_uniform_data;  /* Optional default uniform block bytes */
    uint32_t                 inline_uniform_bytes;
    uint32_t                 buffer_count;
    const X3dBufferBinding  *buffers;
    uint32_t                 texture_count;
    const X3dTextureBinding *textures;
    X3dBuffer               *xfb_buffer;           /* Optional Transform Feedback output buffer */
    uint64_t                 xfb_offset;
    uint64_t                 xfb_size;
} X3dResourceBindings;

typedef enum {
    X3D_INDEX_UINT16 = 0,
    X3D_INDEX_UINT32 = 1
} X3dIndexFormat;

typedef enum {
    X3D_QUERY_OCCLUSION = 0,
    X3D_QUERY_TIMESTAMP = 1
} X3dQueryType;

typedef struct {
    X3dBackendKind backend;
    char           vendor_name[64];
    char           renderer_name[128];
    char           api_version[64];
    uint32_t       max_texture_2d;
    uint32_t       max_texture_3d;
    uint32_t       max_texture_cube;
    uint32_t       max_array_layers;
    uint32_t       max_color_attachments;
    uint32_t       max_vertex_attribs;
    uint32_t       max_vertex_buffers;
    uint32_t       max_uniform_block_bytes;
    uint64_t       max_storage_buffer_bytes;
    uint32_t       max_compute_workgroup_size[3];
    uint32_t       max_compute_invocations;
    uint32_t       max_compute_shared_bytes;
    float          max_anisotropy;
    bool           supports_compute;
    bool           supports_float32_filterable;
    bool           supports_float_color_attachment;
    bool           supports_depth24_stencil8;
    bool           supports_depth32f_stencil8;
    bool           supports_msaa_4x;
    bool           supports_timestamp_query;
    bool           supports_bc_compression;
    bool           supports_etc2_compression;
    bool           supports_astc_compression;
    bool           supports_iosurface;
    bool           supports_dmabuf;
} X3dDeviceCaps;

typedef struct {
    X3dBackendKind preferred_backend; /* X3D_BACKEND_AUTO picks Metal -> Vulkan -> GLES -> GL */
    X3dAllocator   allocator;
    void          *native_display;
    void          *native_window;
    void          *native_device;
    bool           enable_validation;
} X3dDeviceConfig;

typedef struct {
    uint64_t pso_cache_hits;
    uint64_t pso_cache_misses;
    uint64_t draw_calls;
    uint64_t compute_dispatches;
    uint64_t ring_bytes_uploaded;
} X3dDeviceStats;

typedef struct {
    void      (*destroy)(X3dDevice *dev);
    X3dStatus (*get_caps)(X3dDevice *dev, X3dDeviceCaps *out_caps);
    void      (*get_stats)(X3dDevice *dev, X3dDeviceStats *out_stats);
    void      (*reset_stats)(X3dDevice *dev);

    /* Buffers */
    X3dStatus (*create_buffer)(X3dDevice *dev, uint64_t byte_size, uint32_t usage,
                               const void *initial_data, X3dBuffer **out_buf);
    void      (*destroy_buffer)(X3dDevice *dev, X3dBuffer *buf);
    X3dStatus (*write_buffer)(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                              const void *data, uint64_t bytes);
    X3dStatus (*read_buffer)(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                             void *dst, uint64_t bytes);

    /* Textures & External Zero-Copy Surfaces */
    X3dStatus (*create_texture)(X3dDevice *dev, const X3dTextureDesc *desc, X3dTexture **out_tex);
    void      (*destroy_texture)(X3dDevice *dev, X3dTexture *tex);
    X3dStatus (*write_texture)(X3dDevice *dev, X3dTexture *tex,
                               uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                               uint32_t width, uint32_t height, uint32_t depth_or_layers,
                               const void *pixels, uint32_t bytes_per_row, uint32_t rows_per_image);
    X3dStatus (*read_texture)(X3dDevice *dev, X3dTexture *tex,
                              uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                              uint32_t width, uint32_t height,
                              void *dst_pixels, uint32_t dst_bytes_per_row);
    X3dStatus (*generate_mipmaps)(X3dDevice *dev, X3dTexture *tex);
    X3dStatus (*export_surface)(X3dDevice *dev, X3dTexture *tex, X3dExternalSurfaceDesc *out_desc);
    X3dStatus (*import_surface)(X3dDevice *dev, const X3dExternalSurfaceDesc *desc, X3dTexture **out_tex);

    /* Samplers */
    X3dStatus (*create_sampler)(X3dDevice *dev, const X3dSamplerDesc *desc, X3dSampler **out_samp);
    void      (*destroy_sampler)(X3dDevice *dev, X3dSampler *samp);

    /* Shaders & Pipelines */
    X3dStatus (*create_shader_from_source)(X3dDevice *dev, const char *src, size_t len,
                                           const X3dCompileOptions *opts,
                                           X3dCompileResult *out_compiled,
                                           X3dShader **out_shader);
    void      (*destroy_shader)(X3dDevice *dev, X3dShader *sh);
    X3dStatus (*create_render_pipeline)(X3dDevice *dev, const X3dRenderPipelineDesc *desc,
                                        X3dRenderPipeline **out_pipe);
    void      (*destroy_render_pipeline)(X3dDevice *dev, X3dRenderPipeline *pipe);
    X3dStatus (*create_compute_pipeline)(X3dDevice *dev, const X3dComputePipelineDesc *desc,
                                         X3dComputePipeline **out_pipe);
    void      (*destroy_compute_pipeline)(X3dDevice *dev, X3dComputePipeline *pipe);

    /* Queries */
    X3dStatus (*create_query_set)(X3dDevice *dev, X3dQueryType type, uint32_t count, X3dQuerySet **out_qs);
    void      (*destroy_query_set)(X3dDevice *dev, X3dQuerySet *qs);
    X3dStatus (*read_query_results)(X3dDevice *dev, X3dQuerySet *qs, uint32_t first, uint32_t count, uint64_t *out_vals);

    /* Command Encoding & Submission */
    X3dStatus (*begin_commands)(X3dDevice *dev);
    X3dStatus (*begin_render_pass)(X3dDevice *dev, const X3dRenderPassDesc *desc);
    X3dStatus (*set_render_pipeline)(X3dDevice *dev, X3dRenderPipeline *pipe);
    X3dStatus (*set_viewport)(X3dDevice *dev, float x, float y, float w, float h, float min_depth, float max_depth);
    X3dStatus (*set_scissor)(X3dDevice *dev, int32_t x, int32_t y, uint32_t w, uint32_t h);
    X3dStatus (*set_blend_constant)(X3dDevice *dev, const float rgba[4]);
    X3dStatus (*set_stencil_reference)(X3dDevice *dev, uint32_t front_ref, uint32_t back_ref);
    X3dStatus (*set_vertex_buffer)(X3dDevice *dev, uint32_t slot, X3dBuffer *buf, uint64_t offset);
    X3dStatus (*set_index_buffer)(X3dDevice *dev, X3dBuffer *buf, uint64_t offset, X3dIndexFormat fmt);
    X3dStatus (*set_render_resources)(X3dDevice *dev, const X3dResourceBindings *bindings);
    X3dStatus (*begin_query)(X3dDevice *dev, X3dQuerySet *qs, uint32_t index);
    X3dStatus (*end_query)(X3dDevice *dev, X3dQuerySet *qs, uint32_t index);
    X3dStatus (*draw)(X3dDevice *dev, uint32_t vertex_count, uint32_t instance_count,
                      uint32_t first_vertex, uint32_t first_instance);
    X3dStatus (*draw_indexed)(X3dDevice *dev, uint32_t index_count, uint32_t instance_count,
                              uint32_t first_index, int32_t base_vertex, uint32_t first_instance);
    X3dStatus (*end_render_pass)(X3dDevice *dev);

    /* Compute Pass */
    X3dStatus (*begin_compute_pass)(X3dDevice *dev);
    X3dStatus (*set_compute_pipeline)(X3dDevice *dev, X3dComputePipeline *pipe);
    X3dStatus (*set_compute_resources)(X3dDevice *dev, const X3dResourceBindings *bindings);
    X3dStatus (*dispatch_workgroups)(X3dDevice *dev, uint32_t x, uint32_t y, uint32_t z);
    X3dStatus (*end_compute_pass)(X3dDevice *dev);

    /* Transfers & Scaled Blits */
    X3dStatus (*copy_buffer_to_buffer)(X3dDevice *dev, X3dBuffer *src, uint64_t src_off,
                                       X3dBuffer *dst, uint64_t dst_off, uint64_t bytes);
    X3dStatus (*copy_texture_to_texture)(X3dDevice *dev,
                                         X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                                         uint32_t sx, uint32_t sy, uint32_t sz,
                                         X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                                         uint32_t dx, uint32_t dy, uint32_t dz,
                                         uint32_t w, uint32_t h, uint32_t d);
    X3dStatus (*blit_texture)(X3dDevice *dev,
                              X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                              int32_t sx0, int32_t sy0, int32_t sx1, int32_t sy1,
                              X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                              int32_t dx0, int32_t dy0, int32_t dx1, int32_t dy1,
                              X3dFilterMode filter);
    X3dStatus (*write_timestamp)(X3dDevice *dev, X3dQuerySet *qs, uint32_t index);
    X3dStatus (*submit_commands)(X3dDevice *dev, bool wait_for_completion);
    X3dStatus (*wait_idle)(X3dDevice *dev);
} X3dDeviceOps;

struct X3dDevice {
    uint32_t            abi_version;
    X3dBackendKind      kind;
    X3dAllocator        alloc;
    const X3dDeviceOps *ops;
    void               *impl;
    void               *active_cmd_owner;
    void              (*flush_cmd_owner)(void *owner);
};

bool      x3d_backend_compiled(X3dBackendKind kind);
X3dStatus x3d_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev);
void      x3d_device_destroy(X3dDevice *dev);

/* Backend constructors (compiled conditionally per platform options) */
X3dStatus x3d_metal_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev);
X3dStatus x3d_vulkan_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev);
X3dStatus x3d_gles_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev);
X3dStatus x3d_gl_core_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev);

#ifdef __cplusplus
}
#endif

#endif /* XUPER3D_RHI_H */
