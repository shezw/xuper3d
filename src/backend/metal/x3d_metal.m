/* xuper3d | Apple Metal + IOSurface Native RHI Backend | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <IOSurface/IOSurface.h>

#include "xuper3d/x3d_rhi.h"
#include <float.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

enum {
    X3D_MTL_RING_FRAMES       = 3u,
    X3D_MTL_RING_DEFAULT_SIZE = 4u * 1024u * 1024u,
    X3D_MTL_RING_ALIGN        = 256u,
    X3D_MTL_INLINE_MAX_BYTES  = 4096u,
    X3D_MTL_VBO_BASE_SLOT     = 16u,
    X3D_MTL_XFB_SLOT          = 28u,
    X3D_MTL_MAX_BUFFER_SLOTS  = 31u,
    X3D_MTL_BLIT_PSO_CAP      = 32u
};

/* =========================================================================
 * Built-in MSL Scaled & Flipped Blit Shaders (1x + MSAA resolve)
 * ========================================================================= */

static const char *const k_x3d_mtl_blit_msl =
    "#include <metal_stdlib>\n"
    "using namespace metal;\n"
    "struct X3dBlitParams {\n"
    "    float4 dst_ndc;\n"
    "    float4 src_uv;\n"
    "};\n"
    "struct X3dBlitVsOut {\n"
    "    float4 pos [[position]];\n"
    "    float2 uv;\n"
    "};\n"
    "vertex X3dBlitVsOut x3d_blit_vs(uint vid [[vertex_id]],\n"
    "                                constant X3dBlitParams &p [[buffer(0)]]) {\n"
    "    float2 t = float2(float(vid & 1u), float((vid >> 1u) & 1u));\n"
    "    X3dBlitVsOut o;\n"
    "    o.pos = float4(mix(p.dst_ndc.x, p.dst_ndc.z, t.x),\n"
    "                   mix(p.dst_ndc.y, p.dst_ndc.w, t.y),\n"
    "                   0.0, 1.0);\n"
    "    o.uv  = float2(mix(p.src_uv.x, p.src_uv.z, t.x),\n"
    "                   mix(p.src_uv.y, p.src_uv.w, t.y));\n"
    "    return o;\n"
    "}\n"
    "fragment float4 x3d_blit_fs(X3dBlitVsOut in [[stage_in]],\n"
    "                            texture2d<float> tex [[texture(0)]],\n"
    "                            sampler smp [[sampler(0)]]) {\n"
    "    return tex.sample(smp, in.uv, level(0.0));\n"
    "}\n"
    "fragment float4 x3d_blit_msaa_fs(X3dBlitVsOut in [[stage_in]],\n"
    "                                 texture2d_ms<float> tex [[texture(0)]]) {\n"
    "    uint2 dim = uint2(tex.get_width(), tex.get_height());\n"
    "    float2 fcoord = clamp(in.uv, 0.0, 1.0) * float2(dim);\n"
    "    uint2 coord = min(uint2(fcoord), dim - uint2(1u));\n"
    "    uint ns = tex.get_num_samples();\n"
    "    float4 acc = float4(0.0);\n"
    "    for (uint s = 0u; s < ns; ++s) {\n"
    "        acc += tex.read(coord, s);\n"
    "    }\n"
    "    return acc / float(max(ns, 1u));\n"
    "}\n";

typedef struct {
    float dst_ndc[4];
    float src_uv[4];
} X3dMtlBlitParams;

/* =========================================================================
 * RHI Resource & Cache Structs
 * ========================================================================= */

struct X3dBuffer {
    id<MTLBuffer> mtl_buf;
    uint8_t      *cpu_ptr;
    uint64_t      byte_size;
    uint64_t      alloc_size;
    uint32_t      usage;
};

struct X3dTexture {
    id<MTLTexture> mtl_tex;
    IOSurfaceRef   iosurface;
    X3dTextureDesc desc;
    MTLPixelFormat mtl_fmt;
    uint32_t       iosurface_stride;
    id<MTLTexture> cached_view;
    uint32_t       view_base_mip;
    uint32_t       view_mip_count;
    uint32_t       view_base_layer;
    uint32_t       view_layer_count;
};

struct X3dSampler {
    id<MTLSamplerState> mtl_smp;
    X3dSamplerDesc      desc;
};

struct X3dShader {
    X3dShaderStage  stage;
    id<MTLLibrary>  lib;
    id<MTLFunction> fn;
    uint64_t        fn_hash;
    uint32_t        workgroup_size[3];
};

typedef struct {
    uint8_t  depth_test;
    uint8_t  depth_write;
    uint8_t  depth_cmp;
    uint8_t  stencil_test;
    uint8_t  front_cmp;
    uint8_t  front_fail;
    uint8_t  front_dfail;
    uint8_t  front_pass;
    uint8_t  back_cmp;
    uint8_t  back_fail;
    uint8_t  back_dfail;
    uint8_t  back_pass;
    uint32_t read_mask;
    uint32_t write_mask;
} X3dMtlDssKey;

typedef struct {
    uint64_t vs_hash;
    uint64_t fs_hash;
    uint32_t vb_count;
    uint32_t va_count;
    uint32_t vb_strides[X3D_MAX_VERTEX_BUFFERS];
    uint32_t vb_step_rates[X3D_MAX_VERTEX_BUFFERS];
    uint8_t  vb_per_inst[X3D_MAX_VERTEX_BUFFERS];
    uint16_t va_loc[X3D_MAX_VERTEX_ATTRIBS];
    uint16_t va_slot[X3D_MAX_VERTEX_ATTRIBS];
    uint32_t va_offset[X3D_MAX_VERTEX_ATTRIBS];
    uint8_t  va_fmt[X3D_MAX_VERTEX_ATTRIBS];
    uint8_t  topo_class;
    uint8_t  sample_count;
    uint8_t  alpha_to_coverage;
    uint8_t  color_count;
    uint32_t depth_mtl_fmt;
    uint32_t stencil_mtl_fmt;
    uint32_t color_mtl_fmt[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  blend_en[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  c_src[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  c_dst[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  c_op[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  a_src[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  a_dst[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  a_op[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  wmask[X3D_MAX_COLOR_ATTACHMENTS];
} X3dMtlRenderPsoKey;

struct X3dRenderPipeline {
    id<MTLRenderPipelineState> pso;
    id<MTLDepthStencilState>   dss;
    MTLPrimitiveType           prim_type;
    MTLCullMode                cull_mode;
    MTLWinding                 winding;
    bool                       depth_bias_enable;
    float                      depth_bias_constant;
    float                      depth_bias_slope;
    bool                       uses_depth;
    bool                       uses_stencil;
};

struct X3dComputePipeline {
    id<MTLComputePipelineState> pso;
    uint32_t                    workgroup_size[3];
};

struct X3dQuerySet {
    X3dQueryType               type;
    uint32_t                   count;
    id<MTLBuffer>              vis_buf;
    uint64_t                  *vis_ptr;
    id<MTLCounterSampleBuffer> counter_buf;
    uint64_t                  *cpu_ts_fallback;
};

typedef struct {
    bool           occupied;
    uint64_t       h1;
    uint64_t       h2;
    id<MTLLibrary> lib;
} X3dMtlLibEntry;

typedef struct {
    bool                       occupied;
    uint64_t                   hash;
    X3dMtlRenderPsoKey         key;
    id<MTLRenderPipelineState> pso;
} X3dMtlRenderPsoEntry;

typedef struct {
    bool                        occupied;
    uint64_t                    fn_hash;
    id<MTLComputePipelineState> pso;
} X3dMtlComputePsoEntry;

typedef struct {
    bool                     occupied;
    uint64_t                 hash;
    X3dMtlDssKey             key;
    id<MTLDepthStencilState> dss;
} X3dMtlDssEntry;

typedef struct {
    bool                       occupied;
    MTLPixelFormat             dst_fmt;
    bool                       msaa_src;
    id<MTLRenderPipelineState> pso;
} X3dMtlBlitPsoEntry;

typedef struct {
    id<MTLBuffer> buf;
    uint8_t      *ptr;
    size_t        size;
} X3dMtlRingChunk;

typedef struct {
    id<MTLCommandBuffer> inflight_cmd;
    X3dMtlRingChunk     *chunks;
    uint32_t             chunk_count;
    uint32_t             chunk_cap;
    uint32_t             cur_chunk;
    size_t               cur_offset;
} X3dMtlRingSlot;

typedef struct {
    id<MTLDevice>                device;
    id<MTLCommandQueue>          queue;
    X3dDeviceCaps                caps;
    X3dDeviceStats               stats;
    bool                         enable_validation;

    /* Default samplers & depth-stencil states */
    id<MTLSamplerState>          smp_linear_clamp;
    id<MTLSamplerState>          smp_nearest_clamp;
    id<MTLDepthStencilState>     dss_noop;

    /* Hardware timestamp counter support */
    id<MTLCounterSet>            ts_counter_set;
    id<MTLBuffer>                ts_dummy_buf;
    bool                         ts_stage_boundary;
    bool                         ts_blit_boundary;
    bool                         ts_draw_boundary;
    bool                         ts_dispatch_boundary;

    /* Built-in scaled blit resources */
    id<MTLLibrary>               blit_lib;
    id<MTLFunction>              blit_vs;
    id<MTLFunction>              blit_fs;
    id<MTLFunction>              blit_msaa_fs;
    X3dMtlBlitPsoEntry           blit_psos[X3D_MTL_BLIT_PSO_CAP];

    /* Hash caches (all backed by dev->alloc) */
    X3dMtlLibEntry              *lib_cache;
    uint32_t                     lib_cache_count;
    uint32_t                     lib_cache_cap;

    X3dMtlRenderPsoEntry        *rpso_cache;
    uint32_t                     rpso_cache_count;
    uint32_t                     rpso_cache_cap;

    X3dMtlComputePsoEntry       *cpso_cache;
    uint32_t                     cpso_cache_count;
    uint32_t                     cpso_cache_cap;

    X3dMtlDssEntry              *dss_cache;
    uint32_t                     dss_cache_count;
    uint32_t                     dss_cache_cap;

    /* Triple-buffered auto-growing 4 MiB ring allocator */
    X3dMtlRingSlot               ring_slots[X3D_MTL_RING_FRAMES];
    uint32_t                     ring_frame;

    /* Command encoding state */
    id<MTLCommandBuffer>         cmd_buf;
    id<MTLCommandBuffer>         last_cmd_buf;
    id<MTLRenderCommandEncoder>  render_enc;
    id<MTLComputeCommandEncoder> compute_enc;
    id<MTLBlitCommandEncoder>    blit_enc;
    bool                         in_commands;
    bool                         cmd_has_work;

    /* Active pass tracking */
    X3dRenderPipeline           *bound_rpipe;
    X3dComputePipeline          *bound_cpipe;
    X3dBuffer                   *bound_ibuf;
    uint64_t                     bound_ibuf_offset;
    X3dIndexFormat               bound_ifmt;
    X3dQuerySet                 *active_occlusion_qs;
    uint32_t                     pass_w;
    uint32_t                     pass_h;
    bool                         pass_has_depth;
    bool                         pass_has_stencil;
    bool                         scissor_empty;
} X3dMetalImpl;

/* =========================================================================
 * Format, Enum & Geometry Helpers
 * ========================================================================= */

static uint32_t x3d_mtl_mip_dim(uint32_t base, uint32_t mip)
{
    uint32_t v = base >> (mip < 31u ? mip : 31u);
    return v ? v : 1u;
}

static bool x3d_mtl_fmt_is_compressed(X3dTextureFormat fmt, uint32_t *out_bw, uint32_t *out_bh, uint32_t *out_bbytes)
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

static MTLPixelFormat x3d_mtl_map_format(const X3dMetalImpl *m, X3dTextureFormat fmt)
{
    switch (fmt) {
        case X3D_FMT_UNDEFINED:             return MTLPixelFormatInvalid;
        case X3D_FMT_R8_UNORM:              return MTLPixelFormatR8Unorm;
        case X3D_FMT_R8_SNORM:              return MTLPixelFormatR8Snorm;
        case X3D_FMT_R8_UINT:               return MTLPixelFormatR8Uint;
        case X3D_FMT_R8_SINT:               return MTLPixelFormatR8Sint;
        case X3D_FMT_R16_UINT:              return MTLPixelFormatR16Uint;
        case X3D_FMT_R16_SINT:              return MTLPixelFormatR16Sint;
        case X3D_FMT_R16_FLOAT:             return MTLPixelFormatR16Float;
        case X3D_FMT_RG8_UNORM:             return MTLPixelFormatRG8Unorm;
        case X3D_FMT_RG8_SNORM:             return MTLPixelFormatRG8Snorm;
        case X3D_FMT_RG8_UINT:              return MTLPixelFormatRG8Uint;
        case X3D_FMT_RG8_SINT:              return MTLPixelFormatRG8Sint;
        case X3D_FMT_R32_FLOAT:             return MTLPixelFormatR32Float;
        case X3D_FMT_R32_UINT:              return MTLPixelFormatR32Uint;
        case X3D_FMT_R32_SINT:              return MTLPixelFormatR32Sint;
        case X3D_FMT_RG16_UINT:             return MTLPixelFormatRG16Uint;
        case X3D_FMT_RG16_SINT:             return MTLPixelFormatRG16Sint;
        case X3D_FMT_RG16_FLOAT:            return MTLPixelFormatRG16Float;
        case X3D_FMT_RGBA8_UNORM:           return MTLPixelFormatRGBA8Unorm;
        case X3D_FMT_RGBA8_UNORM_SRGB:      return MTLPixelFormatRGBA8Unorm_sRGB;
        case X3D_FMT_RGBA8_SNORM:           return MTLPixelFormatRGBA8Snorm;
        case X3D_FMT_RGBA8_UINT:            return MTLPixelFormatRGBA8Uint;
        case X3D_FMT_RGBA8_SINT:            return MTLPixelFormatRGBA8Sint;
        case X3D_FMT_BGRA8_UNORM:           return MTLPixelFormatBGRA8Unorm;
        case X3D_FMT_BGRA8_UNORM_SRGB:      return MTLPixelFormatBGRA8Unorm_sRGB;
        case X3D_FMT_RGB10A2_UNORM:         return MTLPixelFormatRGB10A2Unorm;
        case X3D_FMT_RGB10A2_UINT:          return MTLPixelFormatRGB10A2Uint;
        case X3D_FMT_RG11B10_UFLOAT:        return MTLPixelFormatRG11B10Float;
        case X3D_FMT_RGB9E5_UFLOAT:         return MTLPixelFormatRGB9E5Float;
        case X3D_FMT_RG32_FLOAT:            return MTLPixelFormatRG32Float;
        case X3D_FMT_RG32_UINT:             return MTLPixelFormatRG32Uint;
        case X3D_FMT_RG32_SINT:             return MTLPixelFormatRG32Sint;
        case X3D_FMT_RGBA16_UINT:           return MTLPixelFormatRGBA16Uint;
        case X3D_FMT_RGBA16_SINT:           return MTLPixelFormatRGBA16Sint;
        case X3D_FMT_RGBA16_FLOAT:          return MTLPixelFormatRGBA16Float;
        case X3D_FMT_RGBA32_FLOAT:          return MTLPixelFormatRGBA32Float;
        case X3D_FMT_RGBA32_UINT:           return MTLPixelFormatRGBA32Uint;
        case X3D_FMT_RGBA32_SINT:           return MTLPixelFormatRGBA32Sint;
        case X3D_FMT_DEPTH16_UNORM:         return MTLPixelFormatDepth16Unorm;
        case X3D_FMT_DEPTH24_PLUS:          return MTLPixelFormatDepth32Float;
        case X3D_FMT_DEPTH24_PLUS_STENCIL8: return MTLPixelFormatDepth32Float_Stencil8;
        case X3D_FMT_DEPTH32_FLOAT:         return MTLPixelFormatDepth32Float;
        case X3D_FMT_DEPTH32_FLOAT_STENCIL8:return MTLPixelFormatDepth32Float_Stencil8;
        case X3D_FMT_STENCIL8:              return MTLPixelFormatStencil8;
        case X3D_FMT_BC1_RGBA_UNORM:        return m->caps.supports_bc_compression ? MTLPixelFormatBC1_RGBA : MTLPixelFormatInvalid;
        case X3D_FMT_BC1_RGBA_UNORM_SRGB:   return m->caps.supports_bc_compression ? MTLPixelFormatBC1_RGBA_sRGB : MTLPixelFormatInvalid;
        case X3D_FMT_BC2_RGBA_UNORM:        return m->caps.supports_bc_compression ? MTLPixelFormatBC2_RGBA : MTLPixelFormatInvalid;
        case X3D_FMT_BC3_RGBA_UNORM:        return m->caps.supports_bc_compression ? MTLPixelFormatBC3_RGBA : MTLPixelFormatInvalid;
        case X3D_FMT_BC7_RGBA_UNORM:        return m->caps.supports_bc_compression ? MTLPixelFormatBC7_RGBAUnorm : MTLPixelFormatInvalid;
        case X3D_FMT_ETC2_RGB8_UNORM:       return m->caps.supports_etc2_compression ? MTLPixelFormatETC2_RGB8 : MTLPixelFormatInvalid;
        case X3D_FMT_ETC2_RGB8_UNORM_SRGB:  return m->caps.supports_etc2_compression ? MTLPixelFormatETC2_RGB8_sRGB : MTLPixelFormatInvalid;
        case X3D_FMT_ETC2_RGBA8_UNORM:      return m->caps.supports_etc2_compression ? MTLPixelFormatEAC_RGBA8 : MTLPixelFormatInvalid;
        case X3D_FMT_ETC2_RGBA8_UNORM_SRGB: return m->caps.supports_etc2_compression ? MTLPixelFormatEAC_RGBA8_sRGB : MTLPixelFormatInvalid;
        case X3D_FMT_ASTC_4X4_UNORM:        return m->caps.supports_astc_compression ? MTLPixelFormatASTC_4x4_LDR : MTLPixelFormatInvalid;
        case X3D_FMT_ASTC_4X4_UNORM_SRGB:   return m->caps.supports_astc_compression ? MTLPixelFormatASTC_4x4_sRGB : MTLPixelFormatInvalid;
        case X3D_FMT_COUNT:                 return MTLPixelFormatInvalid;
    }
    return MTLPixelFormatInvalid;
}

static X3dTextureFormat x3d_mtl_unmap_format(MTLPixelFormat fmt)
{
    switch (fmt) {
        case MTLPixelFormatR8Unorm:               return X3D_FMT_R8_UNORM;
        case MTLPixelFormatRG8Unorm:              return X3D_FMT_RG8_UNORM;
        case MTLPixelFormatRGBA8Unorm:            return X3D_FMT_RGBA8_UNORM;
        case MTLPixelFormatRGBA8Unorm_sRGB:       return X3D_FMT_RGBA8_UNORM_SRGB;
        case MTLPixelFormatBGRA8Unorm:            return X3D_FMT_BGRA8_UNORM;
        case MTLPixelFormatBGRA8Unorm_sRGB:       return X3D_FMT_BGRA8_UNORM_SRGB;
        case MTLPixelFormatRGBA16Float:           return X3D_FMT_RGBA16_FLOAT;
        case MTLPixelFormatRGBA32Float:           return X3D_FMT_RGBA32_FLOAT;
        case MTLPixelFormatR32Float:              return X3D_FMT_R32_FLOAT;
        case MTLPixelFormatDepth16Unorm:          return X3D_FMT_DEPTH16_UNORM;
        case MTLPixelFormatDepth32Float:          return X3D_FMT_DEPTH32_FLOAT;
        case MTLPixelFormatDepth32Float_Stencil8: return X3D_FMT_DEPTH32_FLOAT_STENCIL8;
        case MTLPixelFormatStencil8:              return X3D_FMT_STENCIL8;
        default:                                  return X3D_FMT_BGRA8_UNORM;
    }
}

static bool x3d_mtl_fmt_is_color_renderable(X3dTextureFormat fmt)
{
    if (x3d_format_is_depth_stencil(fmt)) return false;
    if (x3d_mtl_fmt_is_compressed(fmt, NULL, NULL, NULL)) return false;
    if (fmt == X3D_FMT_UNDEFINED || fmt == X3D_FMT_COUNT || fmt == X3D_FMT_RGB9E5_UFLOAT) return false;
    return true;
}

static bool x3d_mtl_fmt_iosurface_fourcc(X3dTextureFormat fmt, uint32_t *out_fourcc)
{
    switch (fmt) {
        case X3D_FMT_BGRA8_UNORM:
        case X3D_FMT_BGRA8_UNORM_SRGB:
            *out_fourcc = 0x42475241u; /* 'BGRA' */
            return true;
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_RGBA8_UNORM_SRGB:
            *out_fourcc = 0x52474241u; /* 'RGBA' */
            return true;
        case X3D_FMT_R8_UNORM:
            *out_fourcc = 0x4C303038u; /* 'L008' */
            return true;
        case X3D_FMT_RG8_UNORM:
            *out_fourcc = 0x32433038u; /* '2C08' */
            return true;
        case X3D_FMT_RGBA16_FLOAT:
            *out_fourcc = 0x52476841u; /* 'RGhA' */
            return true;
        default:
            return false;
    }
}

static MTLCompareFunction x3d_mtl_map_cmp(X3dCompareFunc c)
{
    switch (c) {
        case X3D_CMP_NEVER:         return MTLCompareFunctionNever;
        case X3D_CMP_LESS:          return MTLCompareFunctionLess;
        case X3D_CMP_EQUAL:         return MTLCompareFunctionEqual;
        case X3D_CMP_LESS_EQUAL:    return MTLCompareFunctionLessEqual;
        case X3D_CMP_GREATER:       return MTLCompareFunctionGreater;
        case X3D_CMP_NOT_EQUAL:     return MTLCompareFunctionNotEqual;
        case X3D_CMP_GREATER_EQUAL: return MTLCompareFunctionGreaterEqual;
        case X3D_CMP_ALWAYS:        return MTLCompareFunctionAlways;
    }
    return MTLCompareFunctionAlways;
}

static MTLStencilOperation x3d_mtl_map_stencil_op(X3dStencilOp op)
{
    switch (op) {
        case X3D_STENCIL_KEEP:       return MTLStencilOperationKeep;
        case X3D_STENCIL_ZERO:       return MTLStencilOperationZero;
        case X3D_STENCIL_REPLACE:    return MTLStencilOperationReplace;
        case X3D_STENCIL_INCR_CLAMP: return MTLStencilOperationIncrementClamp;
        case X3D_STENCIL_DECR_CLAMP: return MTLStencilOperationDecrementClamp;
        case X3D_STENCIL_INVERT:     return MTLStencilOperationInvert;
        case X3D_STENCIL_INCR_WRAP:  return MTLStencilOperationIncrementWrap;
        case X3D_STENCIL_DECR_WRAP:  return MTLStencilOperationDecrementWrap;
    }
    return MTLStencilOperationKeep;
}

static MTLBlendFactor x3d_mtl_map_blend_factor(X3dBlendFactor f)
{
    switch (f) {
        case X3D_BLEND_ZERO:                return MTLBlendFactorZero;
        case X3D_BLEND_ONE:                 return MTLBlendFactorOne;
        case X3D_BLEND_SRC:                 return MTLBlendFactorSourceColor;
        case X3D_BLEND_ONE_MINUS_SRC:       return MTLBlendFactorOneMinusSourceColor;
        case X3D_BLEND_SRC_ALPHA:           return MTLBlendFactorSourceAlpha;
        case X3D_BLEND_ONE_MINUS_SRC_ALPHA: return MTLBlendFactorOneMinusSourceAlpha;
        case X3D_BLEND_DST:                 return MTLBlendFactorDestinationColor;
        case X3D_BLEND_ONE_MINUS_DST:       return MTLBlendFactorOneMinusDestinationColor;
        case X3D_BLEND_DST_ALPHA:           return MTLBlendFactorDestinationAlpha;
        case X3D_BLEND_ONE_MINUS_DST_ALPHA: return MTLBlendFactorOneMinusDestinationAlpha;
        case X3D_BLEND_SRC_ALPHA_SATURATED: return MTLBlendFactorSourceAlphaSaturated;
        case X3D_BLEND_CONSTANT:            return MTLBlendFactorBlendColor;
        case X3D_BLEND_ONE_MINUS_CONSTANT:  return MTLBlendFactorOneMinusBlendColor;
    }
    return MTLBlendFactorOne;
}

static MTLBlendOperation x3d_mtl_map_blend_op(X3dBlendOp op)
{
    switch (op) {
        case X3D_BLEND_OP_ADD:              return MTLBlendOperationAdd;
        case X3D_BLEND_OP_SUBTRACT:         return MTLBlendOperationSubtract;
        case X3D_BLEND_OP_REVERSE_SUBTRACT: return MTLBlendOperationReverseSubtract;
        case X3D_BLEND_OP_MIN:              return MTLBlendOperationMin;
        case X3D_BLEND_OP_MAX:              return MTLBlendOperationMax;
    }
    return MTLBlendOperationAdd;
}

static MTLColorWriteMask x3d_mtl_map_write_mask(uint8_t mask)
{
    MTLColorWriteMask mm = MTLColorWriteMaskNone;
    if (mask & 1u) mm |= MTLColorWriteMaskRed;
    if (mask & 2u) mm |= MTLColorWriteMaskGreen;
    if (mask & 4u) mm |= MTLColorWriteMaskBlue;
    if (mask & 8u) mm |= MTLColorWriteMaskAlpha;
    return mm;
}

static MTLVertexFormat x3d_mtl_map_vert_fmt(X3dVertexFormat fmt, uint32_t *out_bytes)
{
    switch (fmt) {
        case X3D_VERT_FMT_FLOAT32:   *out_bytes = 4u;  return MTLVertexFormatFloat;
        case X3D_VERT_FMT_FLOAT32X2: *out_bytes = 8u;  return MTLVertexFormatFloat2;
        case X3D_VERT_FMT_FLOAT32X3: *out_bytes = 12u; return MTLVertexFormatFloat3;
        case X3D_VERT_FMT_FLOAT32X4: *out_bytes = 16u; return MTLVertexFormatFloat4;
        case X3D_VERT_FMT_SINT8X2:   *out_bytes = 2u;  return MTLVertexFormatChar2;
        case X3D_VERT_FMT_SINT8X4:   *out_bytes = 4u;  return MTLVertexFormatChar4;
        case X3D_VERT_FMT_UINT8X2:   *out_bytes = 2u;  return MTLVertexFormatUChar2;
        case X3D_VERT_FMT_UINT8X4:   *out_bytes = 4u;  return MTLVertexFormatUChar4;
        case X3D_VERT_FMT_SNORM8X2:  *out_bytes = 2u;  return MTLVertexFormatChar2Normalized;
        case X3D_VERT_FMT_SNORM8X4:  *out_bytes = 4u;  return MTLVertexFormatChar4Normalized;
        case X3D_VERT_FMT_UNORM8X2:  *out_bytes = 2u;  return MTLVertexFormatUChar2Normalized;
        case X3D_VERT_FMT_UNORM8X4:  *out_bytes = 4u;  return MTLVertexFormatUChar4Normalized;
        case X3D_VERT_FMT_SINT16X2:  *out_bytes = 4u;  return MTLVertexFormatShort2;
        case X3D_VERT_FMT_SINT16X4:  *out_bytes = 8u;  return MTLVertexFormatShort4;
        case X3D_VERT_FMT_UINT16X2:  *out_bytes = 4u;  return MTLVertexFormatUShort2;
        case X3D_VERT_FMT_UINT16X4:  *out_bytes = 8u;  return MTLVertexFormatUShort4;
        case X3D_VERT_FMT_SNORM16X2: *out_bytes = 4u;  return MTLVertexFormatShort2Normalized;
        case X3D_VERT_FMT_SNORM16X4: *out_bytes = 8u;  return MTLVertexFormatShort4Normalized;
        case X3D_VERT_FMT_UNORM16X2: *out_bytes = 4u;  return MTLVertexFormatUShort2Normalized;
        case X3D_VERT_FMT_UNORM16X4: *out_bytes = 8u;  return MTLVertexFormatUShort4Normalized;
        case X3D_VERT_FMT_SINT32:    *out_bytes = 4u;  return MTLVertexFormatInt;
        case X3D_VERT_FMT_SINT32X2:  *out_bytes = 8u;  return MTLVertexFormatInt2;
        case X3D_VERT_FMT_SINT32X3:  *out_bytes = 12u; return MTLVertexFormatInt3;
        case X3D_VERT_FMT_SINT32X4:  *out_bytes = 16u; return MTLVertexFormatInt4;
        case X3D_VERT_FMT_UINT32:    *out_bytes = 4u;  return MTLVertexFormatUInt;
        case X3D_VERT_FMT_UINT32X2:  *out_bytes = 8u;  return MTLVertexFormatUInt2;
        case X3D_VERT_FMT_UINT32X3:  *out_bytes = 12u; return MTLVertexFormatUInt3;
        case X3D_VERT_FMT_UINT32X4:  *out_bytes = 16u; return MTLVertexFormatUInt4;
        case X3D_VERT_FMT_FLOAT16X2: *out_bytes = 4u;  return MTLVertexFormatHalf2;
        case X3D_VERT_FMT_FLOAT16X4: *out_bytes = 8u;  return MTLVertexFormatHalf4;
    }
    *out_bytes = 4u;
    return MTLVertexFormatInvalid;
}

static MTLSamplerAddressMode x3d_mtl_map_addr(X3dAddressMode mode)
{
    switch (mode) {
        case X3D_ADDRESS_CLAMP_TO_EDGE: return MTLSamplerAddressModeClampToEdge;
        case X3D_ADDRESS_REPEAT:        return MTLSamplerAddressModeRepeat;
        case X3D_ADDRESS_MIRROR_REPEAT: return MTLSamplerAddressModeMirrorRepeat;
    }
    return MTLSamplerAddressModeClampToEdge;
}

/* =========================================================================
 * Encoder & Command Buffer Lifecycle Helpers
 * ========================================================================= */

static void x3d_mtl_end_blit(X3dMetalImpl *m)
{
    if (m->blit_enc) {
        [m->blit_enc endEncoding];
        m->blit_enc = nil;
    }
}

static id<MTLBlitCommandEncoder> x3d_mtl_ensure_blit(X3dMetalImpl *m)
{
    if (!m->cmd_buf || m->render_enc || m->compute_enc) return nil;
    if (!m->blit_enc) {
        m->blit_enc = [m->cmd_buf blitCommandEncoder];
    }
    if (m->blit_enc) m->cmd_has_work = true;
    return m->blit_enc;
}

static bool x3d_mtl_is_gpu_idle(const X3dMetalImpl *m)
{
    if (m->cmd_has_work) return false;
    if (m->last_cmd_buf && m->last_cmd_buf.status < MTLCommandBufferStatusCompleted) {
        return false;
    }
    return true;
}

static X3dStatus x3d_mtl_ring_push_chunk(X3dDevice *dev, X3dMtlRingSlot *slot, size_t min_bytes)
{
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    size_t sz = X3D_MTL_RING_DEFAULT_SIZE;
    if (slot->chunk_count > 0u) {
        size_t prev = slot->chunks[slot->chunk_count - 1u].size;
        if (prev * 2u > sz) sz = prev * 2u;
    }
    while (sz < min_bytes) {
        sz = (min_bytes + 4095u) & ~4095u;
    }
    if (slot->chunk_count == slot->chunk_cap) {
        uint32_t new_cap = slot->chunk_cap ? slot->chunk_cap * 2u : 4u;
        X3dMtlRingChunk *nc = (X3dMtlRingChunk *)x3d_calloc(&dev->alloc, new_cap, sizeof(X3dMtlRingChunk));
        if (!nc) return X3D_ERR_NOMEM;
        for (uint32_t i = 0u; i < slot->chunk_count; ++i) {
            nc[i].buf = slot->chunks[i].buf;
            nc[i].ptr = slot->chunks[i].ptr;
            nc[i].size = slot->chunks[i].size;
            slot->chunks[i].buf = nil;
        }
        if (slot->chunks) {
            x3d_free(&dev->alloc, slot->chunks, (size_t)slot->chunk_cap * sizeof(X3dMtlRingChunk));
        }
        slot->chunks = nc;
        slot->chunk_cap = new_cap;
    }
    id<MTLBuffer> buf = [m->device newBufferWithLength:(NSUInteger)sz options:MTLResourceStorageModeShared];
    if (!buf) return X3D_ERR_NOMEM;
    uint32_t idx = slot->chunk_count++;
    slot->chunks[idx].buf = buf;
    slot->chunks[idx].ptr = (uint8_t *)[buf contents];
    slot->chunks[idx].size = sz;
    return X3D_OK;
}

static X3dStatus x3d_mtl_ring_alloc(X3dDevice *dev, size_t bytes, size_t align,
                                    id<MTLBuffer> *out_buf, size_t *out_off, uint8_t **out_ptr)
{
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (align < X3D_MTL_RING_ALIGN) align = X3D_MTL_RING_ALIGN;
    if (bytes == 0u) bytes = 16u;

    X3dMtlRingSlot *slot = &m->ring_slots[m->ring_frame];
    if (slot->chunk_count == 0u) {
        X3dStatus st = x3d_mtl_ring_push_chunk(dev, slot, bytes);
        if (st != X3D_OK) return st;
    }

    while (slot->cur_chunk < slot->chunk_count) {
        X3dMtlRingChunk *c = &slot->chunks[slot->cur_chunk];
        size_t off = (slot->cur_offset + align - 1u) & ~(align - 1u);
        if (off <= c->size && bytes <= c->size - off) {
            slot->cur_offset = off + bytes;
            *out_buf = c->buf;
            *out_off = off;
            *out_ptr = c->ptr + off;
            return X3D_OK;
        }
        slot->cur_chunk++;
        slot->cur_offset = 0u;
    }

    X3dStatus st = x3d_mtl_ring_push_chunk(dev, slot, bytes);
    if (st != X3D_OK) return st;
    X3dMtlRingChunk *nc = &slot->chunks[slot->cur_chunk];
    slot->cur_offset = bytes;
    *out_buf = nc->buf;
    *out_off = 0u;
    *out_ptr = nc->ptr;
    return X3D_OK;
}

/* Flush any open/unsubmitted command buffer and wait for GPU idle so reads see all writes. */
static X3dStatus x3d_mtl_flush_and_wait(X3dDevice *dev)
{
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    @autoreleasepool {
        x3d_mtl_end_blit(m);
        if (m->render_enc) {
            [m->render_enc endEncoding];
            m->render_enc = nil;
            m->bound_rpipe = NULL;
            m->active_occlusion_qs = NULL;
        }
        if (m->compute_enc) {
            [m->compute_enc endEncoding];
            m->compute_enc = nil;
            m->bound_cpipe = NULL;
        }
        if (m->in_commands && m->cmd_buf) {
            if (m->cmd_has_work) {
                [m->cmd_buf commit];
                [m->cmd_buf waitUntilCompleted];
                m->last_cmd_buf = nil;
                X3dMtlRingSlot *slot = &m->ring_slots[m->ring_frame];
                slot->inflight_cmd = nil;
                slot->cur_chunk = 0u;
                slot->cur_offset = 0u;
                m->cmd_buf = [m->queue commandBuffer];
                m->cmd_has_work = false;
                if (!m->cmd_buf) return X3D_ERR_BACKEND;
            } else if (m->last_cmd_buf) {
                [m->last_cmd_buf waitUntilCompleted];
                m->last_cmd_buf = nil;
            }
        } else {
            if (m->last_cmd_buf) {
                [m->last_cmd_buf waitUntilCompleted];
                m->last_cmd_buf = nil;
            }
            for (uint32_t i = 0u; i < X3D_MTL_RING_FRAMES; ++i) {
                if (m->ring_slots[i].inflight_cmd) {
                    [m->ring_slots[i].inflight_cmd waitUntilCompleted];
                    m->ring_slots[i].inflight_cmd = nil;
                }
            }
        }
    }
    return X3D_OK;
}

/* =========================================================================
 * Hash Cache Helpers (Backed Strictly by dev->alloc)
 * ========================================================================= */

static id<MTLLibrary> x3d_mtl_lib_cache_find(const X3dMetalImpl *m, uint64_t h1, uint64_t h2)
{
    if (!m->lib_cache || m->lib_cache_cap == 0u) return nil;
    uint32_t mask = m->lib_cache_cap - 1u;
    uint32_t idx = (uint32_t)h1 & mask;
    for (uint32_t n = 0u; n < m->lib_cache_cap; ++n) {
        const X3dMtlLibEntry *e = &m->lib_cache[(idx + n) & mask];
        if (!e->occupied) return nil;
        if (e->h1 == h1 && e->h2 == h2) return e->lib;
    }
    return nil;
}

static void x3d_mtl_lib_cache_insert(X3dDevice *dev, uint64_t h1, uint64_t h2, id<MTLLibrary> lib)
{
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if ((m->lib_cache_count + 1u) * 10u >= m->lib_cache_cap * 7u) {
        uint32_t new_cap = m->lib_cache_cap ? m->lib_cache_cap * 2u : 32u;
        X3dMtlLibEntry *nt = (X3dMtlLibEntry *)x3d_calloc(&dev->alloc, new_cap, sizeof(X3dMtlLibEntry));
        if (!nt) return;
        uint32_t mask = new_cap - 1u;
        for (uint32_t i = 0u; i < m->lib_cache_cap; ++i) {
            if (m->lib_cache[i].occupied) {
                uint32_t idx = (uint32_t)m->lib_cache[i].h1 & mask;
                while (nt[idx].occupied) idx = (idx + 1u) & mask;
                nt[idx].occupied = true;
                nt[idx].h1 = m->lib_cache[i].h1;
                nt[idx].h2 = m->lib_cache[i].h2;
                nt[idx].lib = m->lib_cache[i].lib;
                m->lib_cache[i].lib = nil;
            }
        }
        if (m->lib_cache) {
            x3d_free(&dev->alloc, m->lib_cache, (size_t)m->lib_cache_cap * sizeof(X3dMtlLibEntry));
        }
        m->lib_cache = nt;
        m->lib_cache_cap = new_cap;
    }
    uint32_t mask = m->lib_cache_cap - 1u;
    uint32_t idx = (uint32_t)h1 & mask;
    while (m->lib_cache[idx].occupied) {
        if (m->lib_cache[idx].h1 == h1 && m->lib_cache[idx].h2 == h2) {
            m->lib_cache[idx].lib = lib;
            return;
        }
        idx = (idx + 1u) & mask;
    }
    m->lib_cache[idx].occupied = true;
    m->lib_cache[idx].h1 = h1;
    m->lib_cache[idx].h2 = h2;
    m->lib_cache[idx].lib = lib;
    m->lib_cache_count++;
}

static id<MTLDepthStencilState> x3d_mtl_dss_get(X3dDevice *dev, const X3dMtlDssKey *key)
{
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    uint64_t h = x3d_hash64(key, sizeof(*key), 0x4453535F4B455931ULL);
    if (m->dss_cache && m->dss_cache_cap > 0u) {
        uint32_t mask = m->dss_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        for (uint32_t n = 0u; n < m->dss_cache_cap; ++n) {
            const X3dMtlDssEntry *e = &m->dss_cache[(idx + n) & mask];
            if (!e->occupied) break;
            if (e->hash == h && memcmp(&e->key, key, sizeof(*key)) == 0) {
                return e->dss;
            }
        }
    }

    id<MTLDepthStencilState> dss = nil;
    @autoreleasepool {
        MTLDepthStencilDescriptor *dsd = [[MTLDepthStencilDescriptor alloc] init];
        if (key->depth_test) {
            dsd.depthCompareFunction = x3d_mtl_map_cmp((X3dCompareFunc)key->depth_cmp);
            dsd.depthWriteEnabled = key->depth_write ? YES : NO;
        } else {
            dsd.depthCompareFunction = MTLCompareFunctionAlways;
            dsd.depthWriteEnabled = NO;
        }
        if (key->stencil_test) {
            MTLStencilDescriptor *f = [[MTLStencilDescriptor alloc] init];
            f.stencilCompareFunction = x3d_mtl_map_cmp((X3dCompareFunc)key->front_cmp);
            f.stencilFailureOperation = x3d_mtl_map_stencil_op((X3dStencilOp)key->front_fail);
            f.depthFailureOperation = x3d_mtl_map_stencil_op((X3dStencilOp)key->front_dfail);
            f.depthStencilPassOperation = x3d_mtl_map_stencil_op((X3dStencilOp)key->front_pass);
            f.readMask = key->read_mask;
            f.writeMask = key->write_mask;
            dsd.frontFaceStencil = f;

            MTLStencilDescriptor *b = [[MTLStencilDescriptor alloc] init];
            b.stencilCompareFunction = x3d_mtl_map_cmp((X3dCompareFunc)key->back_cmp);
            b.stencilFailureOperation = x3d_mtl_map_stencil_op((X3dStencilOp)key->back_fail);
            b.depthFailureOperation = x3d_mtl_map_stencil_op((X3dStencilOp)key->back_dfail);
            b.depthStencilPassOperation = x3d_mtl_map_stencil_op((X3dStencilOp)key->back_pass);
            b.readMask = key->read_mask;
            b.writeMask = key->write_mask;
            dsd.backFaceStencil = b;
        }
        dss = [m->device newDepthStencilStateWithDescriptor:dsd];
    }
    if (!dss) return nil;

    if ((m->dss_cache_count + 1u) * 10u >= m->dss_cache_cap * 7u) {
        uint32_t new_cap = m->dss_cache_cap ? m->dss_cache_cap * 2u : 32u;
        X3dMtlDssEntry *nt = (X3dMtlDssEntry *)x3d_calloc(&dev->alloc, new_cap, sizeof(X3dMtlDssEntry));
        if (nt) {
            uint32_t mask = new_cap - 1u;
            for (uint32_t i = 0u; i < m->dss_cache_cap; ++i) {
                if (m->dss_cache[i].occupied) {
                    uint32_t idx = (uint32_t)m->dss_cache[i].hash & mask;
                    while (nt[idx].occupied) idx = (idx + 1u) & mask;
                    nt[idx].occupied = true;
                    nt[idx].hash = m->dss_cache[i].hash;
                    nt[idx].key = m->dss_cache[i].key;
                    nt[idx].dss = m->dss_cache[i].dss;
                    m->dss_cache[i].dss = nil;
                }
            }
            if (m->dss_cache) {
                x3d_free(&dev->alloc, m->dss_cache, (size_t)m->dss_cache_cap * sizeof(X3dMtlDssEntry));
            }
            m->dss_cache = nt;
            m->dss_cache_cap = new_cap;
        }
    }
    if (m->dss_cache && m->dss_cache_cap > 0u) {
        uint32_t mask = m->dss_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        while (m->dss_cache[idx].occupied) idx = (idx + 1u) & mask;
        m->dss_cache[idx].occupied = true;
        m->dss_cache[idx].hash = h;
        m->dss_cache[idx].key = *key;
        m->dss_cache[idx].dss = dss;
        m->dss_cache_count++;
    }
    return dss;
}

static id<MTLRenderPipelineState> x3d_mtl_rpso_find(const X3dMetalImpl *m, uint64_t h, const X3dMtlRenderPsoKey *key)
{
    if (!m->rpso_cache || m->rpso_cache_cap == 0u) return nil;
    uint32_t mask = m->rpso_cache_cap - 1u;
    uint32_t idx = (uint32_t)h & mask;
    for (uint32_t n = 0u; n < m->rpso_cache_cap; ++n) {
        const X3dMtlRenderPsoEntry *e = &m->rpso_cache[(idx + n) & mask];
        if (!e->occupied) return nil;
        if (e->hash == h && memcmp(&e->key, key, sizeof(*key)) == 0) return e->pso;
    }
    return nil;
}

static void x3d_mtl_rpso_insert(X3dDevice *dev, uint64_t h, const X3dMtlRenderPsoKey *key, id<MTLRenderPipelineState> pso)
{
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if ((m->rpso_cache_count + 1u) * 10u >= m->rpso_cache_cap * 7u) {
        uint32_t new_cap = m->rpso_cache_cap ? m->rpso_cache_cap * 2u : 64u;
        X3dMtlRenderPsoEntry *nt = (X3dMtlRenderPsoEntry *)x3d_calloc(&dev->alloc, new_cap, sizeof(X3dMtlRenderPsoEntry));
        if (!nt) return;
        uint32_t mask = new_cap - 1u;
        for (uint32_t i = 0u; i < m->rpso_cache_cap; ++i) {
            if (m->rpso_cache[i].occupied) {
                uint32_t idx = (uint32_t)m->rpso_cache[i].hash & mask;
                while (nt[idx].occupied) idx = (idx + 1u) & mask;
                nt[idx].occupied = true;
                nt[idx].hash = m->rpso_cache[i].hash;
                nt[idx].key = m->rpso_cache[i].key;
                nt[idx].pso = m->rpso_cache[i].pso;
                m->rpso_cache[i].pso = nil;
            }
        }
        if (m->rpso_cache) {
            x3d_free(&dev->alloc, m->rpso_cache, (size_t)m->rpso_cache_cap * sizeof(X3dMtlRenderPsoEntry));
        }
        m->rpso_cache = nt;
        m->rpso_cache_cap = new_cap;
    }
    uint32_t mask = m->rpso_cache_cap - 1u;
    uint32_t idx = (uint32_t)h & mask;
    while (m->rpso_cache[idx].occupied) idx = (idx + 1u) & mask;
    m->rpso_cache[idx].occupied = true;
    m->rpso_cache[idx].hash = h;
    m->rpso_cache[idx].key = *key;
    m->rpso_cache[idx].pso = pso;
    m->rpso_cache_count++;
}

static id<MTLComputePipelineState> x3d_mtl_cpso_find(const X3dMetalImpl *m, uint64_t fn_hash)
{
    if (!m->cpso_cache || m->cpso_cache_cap == 0u) return nil;
    uint32_t mask = m->cpso_cache_cap - 1u;
    uint32_t idx = (uint32_t)fn_hash & mask;
    for (uint32_t n = 0u; n < m->cpso_cache_cap; ++n) {
        const X3dMtlComputePsoEntry *e = &m->cpso_cache[(idx + n) & mask];
        if (!e->occupied) return nil;
        if (e->fn_hash == fn_hash) return e->pso;
    }
    return nil;
}

static void x3d_mtl_cpso_insert(X3dDevice *dev, uint64_t fn_hash, id<MTLComputePipelineState> pso)
{
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if ((m->cpso_cache_count + 1u) * 10u >= m->cpso_cache_cap * 7u) {
        uint32_t new_cap = m->cpso_cache_cap ? m->cpso_cache_cap * 2u : 32u;
        X3dMtlComputePsoEntry *nt = (X3dMtlComputePsoEntry *)x3d_calloc(&dev->alloc, new_cap, sizeof(X3dMtlComputePsoEntry));
        if (!nt) return;
        uint32_t mask = new_cap - 1u;
        for (uint32_t i = 0u; i < m->cpso_cache_cap; ++i) {
            if (m->cpso_cache[i].occupied) {
                uint32_t idx = (uint32_t)m->cpso_cache[i].fn_hash & mask;
                while (nt[idx].occupied) idx = (idx + 1u) & mask;
                nt[idx].occupied = true;
                nt[idx].fn_hash = m->cpso_cache[i].fn_hash;
                nt[idx].pso = m->cpso_cache[i].pso;
                m->cpso_cache[i].pso = nil;
            }
        }
        if (m->cpso_cache) {
            x3d_free(&dev->alloc, m->cpso_cache, (size_t)m->cpso_cache_cap * sizeof(X3dMtlComputePsoEntry));
        }
        m->cpso_cache = nt;
        m->cpso_cache_cap = new_cap;
    }
    uint32_t mask = m->cpso_cache_cap - 1u;
    uint32_t idx = (uint32_t)fn_hash & mask;
    while (m->cpso_cache[idx].occupied) idx = (idx + 1u) & mask;
    m->cpso_cache[idx].occupied = true;
    m->cpso_cache[idx].fn_hash = fn_hash;
    m->cpso_cache[idx].pso = pso;
    m->cpso_cache_count++;
}

/* =========================================================================
 * Device Lifecycle, Caps & Stats
 * ========================================================================= */

static void x3d_mtl_destroy(X3dDevice *dev)
{
    if (!dev) return;
    X3dAllocator alloc = dev->alloc;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (m) {
        @autoreleasepool {
            x3d_mtl_end_blit(m);
            if (m->render_enc) { [m->render_enc endEncoding]; m->render_enc = nil; }
            if (m->compute_enc) { [m->compute_enc endEncoding]; m->compute_enc = nil; }
            if (m->cmd_buf) {
                if (m->cmd_has_work) {
                    [m->cmd_buf commit];
                    [m->cmd_buf waitUntilCompleted];
                }
                m->cmd_buf = nil;
            }
            if (m->last_cmd_buf) {
                [m->last_cmd_buf waitUntilCompleted];
                m->last_cmd_buf = nil;
            }
            for (uint32_t f = 0u; f < X3D_MTL_RING_FRAMES; ++f) {
                X3dMtlRingSlot *slot = &m->ring_slots[f];
                if (slot->inflight_cmd) {
                    [slot->inflight_cmd waitUntilCompleted];
                    slot->inflight_cmd = nil;
                }
                for (uint32_t c = 0u; c < slot->chunk_count; ++c) {
                    slot->chunks[c].buf = nil;
                    slot->chunks[c].ptr = NULL;
                }
                if (slot->chunks) {
                    x3d_free(&alloc, slot->chunks, (size_t)slot->chunk_cap * sizeof(X3dMtlRingChunk));
                    slot->chunks = NULL;
                }
            }
            if (m->lib_cache) {
                for (uint32_t i = 0u; i < m->lib_cache_cap; ++i) m->lib_cache[i].lib = nil;
                x3d_free(&alloc, m->lib_cache, (size_t)m->lib_cache_cap * sizeof(X3dMtlLibEntry));
                m->lib_cache = NULL;
            }
            if (m->rpso_cache) {
                for (uint32_t i = 0u; i < m->rpso_cache_cap; ++i) m->rpso_cache[i].pso = nil;
                x3d_free(&alloc, m->rpso_cache, (size_t)m->rpso_cache_cap * sizeof(X3dMtlRenderPsoEntry));
                m->rpso_cache = NULL;
            }
            if (m->cpso_cache) {
                for (uint32_t i = 0u; i < m->cpso_cache_cap; ++i) m->cpso_cache[i].pso = nil;
                x3d_free(&alloc, m->cpso_cache, (size_t)m->cpso_cache_cap * sizeof(X3dMtlComputePsoEntry));
                m->cpso_cache = NULL;
            }
            if (m->dss_cache) {
                for (uint32_t i = 0u; i < m->dss_cache_cap; ++i) m->dss_cache[i].dss = nil;
                x3d_free(&alloc, m->dss_cache, (size_t)m->dss_cache_cap * sizeof(X3dMtlDssEntry));
                m->dss_cache = NULL;
            }
            for (uint32_t i = 0u; i < X3D_MTL_BLIT_PSO_CAP; ++i) {
                m->blit_psos[i].pso = nil;
            }
            m->blit_vs = nil;
            m->blit_fs = nil;
            m->blit_msaa_fs = nil;
            m->blit_lib = nil;
            m->ts_dummy_buf = nil;
            m->ts_counter_set = nil;
            m->dss_noop = nil;
            m->smp_linear_clamp = nil;
            m->smp_nearest_clamp = nil;
            m->queue = nil;
            m->device = nil;
        }
        x3d_free(&alloc, m, sizeof(X3dMetalImpl));
    }
    x3d_free(&alloc, dev, sizeof(X3dDevice));
}

static X3dStatus x3d_mtl_get_caps(X3dDevice *dev, X3dDeviceCaps *out_caps)
{
    if (!dev || !dev->impl || !out_caps) return X3D_ERR_INVALID_ARG;
    const X3dMetalImpl *m = (const X3dMetalImpl *)dev->impl;
    *out_caps = m->caps;
    return X3D_OK;
}

static void x3d_mtl_get_stats(X3dDevice *dev, X3dDeviceStats *out_stats)
{
    if (!dev || !dev->impl || !out_stats) return;
    const X3dMetalImpl *m = (const X3dMetalImpl *)dev->impl;
    *out_stats = m->stats;
}

static void x3d_mtl_reset_stats(X3dDevice *dev)
{
    if (!dev || !dev->impl) return;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    memset(&m->stats, 0, sizeof(m->stats));
}

/* =========================================================================
 * Buffers
 * ========================================================================= */

static X3dStatus x3d_mtl_create_buffer(X3dDevice *dev, uint64_t byte_size, uint32_t usage,
                                       const void *initial_data, X3dBuffer **out_buf)
{
    if (!dev || !dev->impl || !out_buf || byte_size == 0u) return X3D_ERR_INVALID_ARG;
    *out_buf = NULL;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (byte_size > (uint64_t)m->device.maxBufferLength) return X3D_ERR_LIMIT;

    uint64_t alloc_len = (byte_size + 15ULL) & ~15ULL;
    X3dBuffer *b = (X3dBuffer *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dBuffer));
    if (!b) return X3D_ERR_NOMEM;

    @autoreleasepool {
        id<MTLBuffer> mb = [m->device newBufferWithLength:(NSUInteger)alloc_len
                                                  options:MTLResourceStorageModeShared];
        if (!mb) {
            x3d_free(&dev->alloc, b, sizeof(X3dBuffer));
            return X3D_ERR_NOMEM;
        }
        b->mtl_buf = mb;
        b->cpu_ptr = (uint8_t *)[mb contents];
        b->byte_size = byte_size;
        b->alloc_size = alloc_len;
        b->usage = usage;
        if (initial_data && b->cpu_ptr) {
            memcpy(b->cpu_ptr, initial_data, (size_t)byte_size);
        }
    }
    *out_buf = b;
    return X3D_OK;
}

static void x3d_mtl_destroy_buffer(X3dDevice *dev, X3dBuffer *buf)
{
    if (!dev || !buf) return;
    @autoreleasepool {
        buf->mtl_buf = nil;
        buf->cpu_ptr = NULL;
    }
    x3d_free(&dev->alloc, buf, sizeof(X3dBuffer));
}

static X3dStatus x3d_mtl_write_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                                      const void *data, uint64_t bytes)
{
    if (!dev || !dev->impl || !buf || (!data && bytes > 0u)) return X3D_ERR_INVALID_ARG;
    if (offset > buf->byte_size || bytes > buf->byte_size - offset) return X3D_ERR_INVALID_ARG;
    if (bytes == 0u) return X3D_OK;

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (x3d_mtl_is_gpu_idle(m)) {
        memcpy(buf->cpu_ptr + offset, data, (size_t)bytes);
        return X3D_OK;
    }

    /* Mid-frame staging blit when outside render/compute passes so prior GPU reads stay ordered. */
    if (m->in_commands && m->cmd_buf && !m->render_enc && !m->compute_enc) {
        @autoreleasepool {
            id<MTLBuffer> rbuf = nil;
            size_t roff = 0u;
            uint8_t *rptr = NULL;
            X3dStatus st = x3d_mtl_ring_alloc(dev, (size_t)bytes, 16u, &rbuf, &roff, &rptr);
            if (st != X3D_OK) return st;
            memcpy(rptr, data, (size_t)bytes);
            m->stats.ring_bytes_uploaded += bytes;
            id<MTLBlitCommandEncoder> blit = x3d_mtl_ensure_blit(m);
            if (!blit) return X3D_ERR_BACKEND;
            [blit copyFromBuffer:rbuf
                    sourceOffset:(NSUInteger)roff
                        toBuffer:buf->mtl_buf
               destinationOffset:(NSUInteger)offset
                            size:(NSUInteger)bytes];
        }
        return X3D_OK;
    }

    /* Fallback if called while a submitted command buffer is running or inside a pass. */
    @autoreleasepool {
        if (!m->in_commands && m->last_cmd_buf) {
            [m->last_cmd_buf waitUntilCompleted];
            m->last_cmd_buf = nil;
        }
        memcpy(buf->cpu_ptr + offset, data, (size_t)bytes);
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_read_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                                     void *dst, uint64_t bytes)
{
    if (!dev || !dev->impl || !buf || (!dst && bytes > 0u)) return X3D_ERR_INVALID_ARG;
    if (offset > buf->byte_size || bytes > buf->byte_size - offset) return X3D_ERR_INVALID_ARG;
    if (bytes == 0u) return X3D_OK;

    X3dStatus st = x3d_mtl_flush_and_wait(dev);
    if (st != X3D_OK) return st;
    memcpy(dst, buf->cpu_ptr + offset, (size_t)bytes);
    return X3D_OK;
}

/* =========================================================================
 * Textures, Mipmaps & Zero-Copy IOSurface
 * ========================================================================= */

static X3dStatus x3d_mtl_create_texture(X3dDevice *dev, const X3dTextureDesc *desc, X3dTexture **out_tex)
{
    if (!dev || !dev->impl || !desc || !out_tex) return X3D_ERR_INVALID_ARG;
    *out_tex = NULL;
    if (desc->width == 0u || desc->height == 0u) return X3D_ERR_INVALID_ARG;

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    MTLPixelFormat mtl_fmt = x3d_mtl_map_format(m, desc->format);
    if (mtl_fmt == MTLPixelFormatInvalid) return X3D_ERR_UNSUPPORTED;

    uint32_t samples = desc->sample_count ? desc->sample_count : 1u;
    if (samples != 1u && samples != 4u) return X3D_ERR_UNSUPPORTED;
    uint32_t mips = desc->mip_level_count ? desc->mip_level_count : 1u;
    if (samples > 1u && (mips > 1u || desc->dim != X3D_TEX_DIM_RHI_2D)) return X3D_ERR_INVALID_ARG;

    uint32_t layers = desc->depth_or_array_layers ? desc->depth_or_array_layers : 1u;
    if (desc->dim == X3D_TEX_DIM_RHI_2D) {
        if (desc->width > m->caps.max_texture_2d || desc->height > m->caps.max_texture_2d) return X3D_ERR_LIMIT;
    } else if (desc->dim == X3D_TEX_DIM_RHI_3D) {
        if (desc->width > m->caps.max_texture_3d || desc->height > m->caps.max_texture_3d ||
            layers > m->caps.max_texture_3d) return X3D_ERR_LIMIT;
    } else if (desc->dim == X3D_TEX_DIM_RHI_CUBE) {
        if (desc->width != desc->height || desc->width > m->caps.max_texture_cube) return X3D_ERR_LIMIT;
        layers = 6u;
    } else if (desc->dim == X3D_TEX_DIM_RHI_2D_ARRAY) {
        if (desc->width > m->caps.max_texture_2d || desc->height > m->caps.max_texture_2d ||
            layers > m->caps.max_array_layers) return X3D_ERR_LIMIT;
    } else {
        return X3D_ERR_INVALID_ARG;
    }

    X3dTexture *t = (X3dTexture *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dTexture));
    if (!t) return X3D_ERR_NOMEM;

    t->desc = *desc;
    t->desc.mip_level_count = mips;
    t->desc.sample_count = samples;
    t->desc.depth_or_array_layers = layers;
    t->mtl_fmt = mtl_fmt;

    bool is_ds = x3d_format_is_depth_stencil(desc->format);
    bool is_comp = x3d_mtl_fmt_is_compressed(desc->format, NULL, NULL, NULL);

    @autoreleasepool {
        MTLTextureDescriptor *td = [[MTLTextureDescriptor alloc] init];
        td.pixelFormat = mtl_fmt;
        td.width = desc->width;
        td.height = desc->height;
        td.mipmapLevelCount = mips;
        td.sampleCount = samples;

        switch (desc->dim) {
            case X3D_TEX_DIM_RHI_2D:
                td.textureType = (samples > 1u) ? MTLTextureType2DMultisample : MTLTextureType2D;
                td.depth = 1u;
                td.arrayLength = 1u;
                break;
            case X3D_TEX_DIM_RHI_3D:
                td.textureType = MTLTextureType3D;
                td.depth = layers;
                td.arrayLength = 1u;
                break;
            case X3D_TEX_DIM_RHI_CUBE:
                td.textureType = MTLTextureTypeCube;
                td.depth = 1u;
                td.arrayLength = 1u;
                break;
            case X3D_TEX_DIM_RHI_2D_ARRAY:
                td.textureType = MTLTextureType2DArray;
                td.depth = 1u;
                td.arrayLength = layers;
                break;
        }

        MTLTextureUsage mu = MTLTextureUsageUnknown;
        if (desc->usage & (X3D_TEX_SAMPLED | X3D_TEX_COPY_SRC)) {
            mu |= MTLTextureUsageShaderRead;
        }
        if (desc->usage & X3D_TEX_STORAGE) {
            mu |= (MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite);
        }
        if (desc->usage & X3D_TEX_RENDER_ATTACHMENT) {
            mu |= MTLTextureUsageRenderTarget;
        } else if ((desc->usage & X3D_TEX_COPY_DST) && x3d_mtl_fmt_is_color_renderable(desc->format)) {
            mu |= MTLTextureUsageRenderTarget;
        }
        if (mu == MTLTextureUsageUnknown) mu = MTLTextureUsageShaderRead;
        td.usage = mu;

        if (is_ds || samples > 1u || (!m->device.hasUnifiedMemory && is_comp)) {
            td.storageMode = MTLStorageModePrivate;
        } else {
            td.storageMode = MTLStorageModeShared;
        }

        uint32_t fourcc = 0u;
        bool want_iosurface = ((desc->usage & X3D_TEX_SHAREABLE_SURFACE) != 0u) &&
                              (desc->dim == X3D_TEX_DIM_RHI_2D) &&
                              (mips == 1u) && (samples == 1u) &&
                              x3d_mtl_fmt_iosurface_fourcc(desc->format, &fourcc);

        if (want_iosurface) {
            uint32_t bpp = x3d_format_bytes_per_pixel(desc->format);
            NSUInteger align = [m->device minimumLinearTextureAlignmentForPixelFormat:mtl_fmt];
            if (align < 64u) align = 64u;
            uint32_t stride = (uint32_t)(((size_t)desc->width * bpp + align - 1u) & ~(align - 1u));
            size_t alloc_bytes = (size_t)stride * (size_t)desc->height;

            NSDictionary *props = @{
                (id)kIOSurfaceWidth:           @(desc->width),
                (id)kIOSurfaceHeight:          @(desc->height),
                (id)kIOSurfaceBytesPerElement: @(bpp),
                (id)kIOSurfaceBytesPerRow:     @(stride),
                (id)kIOSurfaceAllocSize:       @(alloc_bytes),
                (id)kIOSurfacePixelFormat:     @(fourcc)
            };
            IOSurfaceRef surf = IOSurfaceCreate((__bridge CFDictionaryRef)props);
            if (!surf) {
                x3d_free(&dev->alloc, t, sizeof(X3dTexture));
                return X3D_ERR_BACKEND;
            }
            td.storageMode = MTLStorageModeShared;
            id<MTLTexture> mt = [m->device newTextureWithDescriptor:td iosurface:surf plane:0];
            if (!mt) {
                CFRelease(surf);
                x3d_free(&dev->alloc, t, sizeof(X3dTexture));
                return X3D_ERR_BACKEND;
            }
            t->iosurface = surf;
            t->iosurface_stride = (uint32_t)IOSurfaceGetBytesPerRow(surf);
            t->mtl_tex = mt;
        } else {
            id<MTLTexture> mt = [m->device newTextureWithDescriptor:td];
            if (!mt) {
                x3d_free(&dev->alloc, t, sizeof(X3dTexture));
                return X3D_ERR_NOMEM;
            }
            t->mtl_tex = mt;
        }
    }

    *out_tex = t;
    return X3D_OK;
}

static void x3d_mtl_destroy_texture(X3dDevice *dev, X3dTexture *tex)
{
    if (!dev || !tex) return;
    @autoreleasepool {
        tex->cached_view = nil;
        tex->mtl_tex = nil;
        if (tex->iosurface) {
            CFRelease(tex->iosurface);
            tex->iosurface = NULL;
        }
    }
    x3d_free(&dev->alloc, tex, sizeof(X3dTexture));
}

static X3dStatus x3d_mtl_write_texture(X3dDevice *dev, X3dTexture *tex,
                                       uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                                       uint32_t width, uint32_t height, uint32_t depth_or_layers,
                                       const void *pixels, uint32_t bytes_per_row, uint32_t rows_per_image)
{
    if (!dev || !dev->impl || !tex || !tex->mtl_tex || !pixels) return X3D_ERR_INVALID_ARG;
    if (width == 0u || height == 0u || mip_level >= tex->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (tex->desc.sample_count > 1u) return X3D_ERR_UNSUPPORTED;

    uint32_t mip_w = x3d_mtl_mip_dim(tex->desc.width, mip_level);
    uint32_t mip_h = x3d_mtl_mip_dim(tex->desc.height, mip_level);
    if (x > mip_w || width > mip_w - x || y > mip_h || height > mip_h - y) return X3D_ERR_INVALID_ARG;

    uint32_t d_or_l = depth_or_layers ? depth_or_layers : 1u;
    if (tex->desc.dim == X3D_TEX_DIM_RHI_3D) {
        uint32_t mip_d = x3d_mtl_mip_dim(tex->desc.depth_or_array_layers, mip_level);
        if (z_or_slice > mip_d || d_or_l > mip_d - z_or_slice) return X3D_ERR_INVALID_ARG;
    } else {
        uint32_t max_slices = (tex->desc.dim == X3D_TEX_DIM_RHI_2D) ? 1u : tex->desc.depth_or_array_layers;
        if (z_or_slice > max_slices || d_or_l > max_slices - z_or_slice) return X3D_ERR_INVALID_ARG;
    }

    uint32_t bw = 1u, bh = 1u, bbytes = 0u;
    uint32_t bpr = bytes_per_row;
    uint32_t rpi = rows_per_image;
    if (x3d_mtl_fmt_is_compressed(tex->desc.format, &bw, &bh, &bbytes)) {
        uint32_t blocks_w = (width + bw - 1u) / bw;
        uint32_t blocks_h = (height + bh - 1u) / bh;
        if (!bpr) bpr = blocks_w * bbytes;
        if (!rpi) rpi = blocks_h;
    } else {
        uint32_t bpp = x3d_format_bytes_per_pixel(tex->desc.format);
        if (!bpp) return X3D_ERR_UNSUPPORTED;
        if (!bpr) bpr = width * bpp;
        if (!rpi) rpi = height;
    }
    size_t bpi = (size_t)bpr * (size_t)rpi;

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    bool is_shared = (tex->mtl_tex.storageMode == MTLStorageModeShared);

    if (is_shared && (x3d_mtl_is_gpu_idle(m) || m->render_enc || m->compute_enc)) {
        @autoreleasepool {
            if (!m->in_commands && m->last_cmd_buf) {
                [m->last_cmd_buf waitUntilCompleted];
                m->last_cmd_buf = nil;
            }
            if (tex->desc.dim == X3D_TEX_DIM_RHI_3D) {
                MTLRegion reg = MTLRegionMake3D(x, y, z_or_slice, width, height, d_or_l);
                [tex->mtl_tex replaceRegion:reg
                                mipmapLevel:mip_level
                                      slice:0
                                  withBytes:pixels
                                bytesPerRow:bpr
                              bytesPerImage:bpi];
            } else {
                const uint8_t *src_p = (const uint8_t *)pixels;
                MTLRegion reg = MTLRegionMake2D(x, y, width, height);
                for (uint32_t layer = 0u; layer < d_or_l; ++layer) {
                    uint32_t slice = (tex->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : (z_or_slice + layer);
                    [tex->mtl_tex replaceRegion:reg
                                    mipmapLevel:mip_level
                                          slice:slice
                                      withBytes:src_p + (size_t)layer * bpi
                                    bytesPerRow:bpr
                                  bytesPerImage:bpi];
                }
            }
        }
        return X3D_OK;
    }

    /* Private texture or mid-command-buffer ordered staging upload via MTLBlitCommandEncoder */
    if (m->render_enc || m->compute_enc) return X3D_ERR_VALIDATION;
    if (tex->mtl_fmt == MTLPixelFormatDepth32Float_Stencil8) return X3D_ERR_UNSUPPORTED;

    @autoreleasepool {
        size_t total_bytes = bpi * (size_t)d_or_l;
        id<MTLBuffer> stage_buf = nil;
        size_t stage_off = 0u;
        uint8_t *stage_ptr = NULL;

        if (m->in_commands && m->cmd_buf) {
            X3dStatus st = x3d_mtl_ring_alloc(dev, total_bytes, 256u, &stage_buf, &stage_off, &stage_ptr);
            if (st != X3D_OK) return st;
            memcpy(stage_ptr, pixels, total_bytes);
            m->stats.ring_bytes_uploaded += total_bytes;

            id<MTLBlitCommandEncoder> blit = x3d_mtl_ensure_blit(m);
            if (!blit) return X3D_ERR_BACKEND;
            if (tex->desc.dim == X3D_TEX_DIM_RHI_3D) {
                [blit copyFromBuffer:stage_buf
                        sourceOffset:stage_off
                   sourceBytesPerRow:bpr
                 sourceBytesPerImage:bpi
                          sourceSize:MTLSizeMake(width, height, d_or_l)
                           toTexture:tex->mtl_tex
                    destinationSlice:0
                    destinationLevel:mip_level
                   destinationOrigin:MTLOriginMake(x, y, z_or_slice)];
            } else {
                for (uint32_t layer = 0u; layer < d_or_l; ++layer) {
                    uint32_t slice = (tex->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : (z_or_slice + layer);
                    [blit copyFromBuffer:stage_buf
                            sourceOffset:stage_off + (size_t)layer * bpi
                       sourceBytesPerRow:bpr
                     sourceBytesPerImage:bpi
                              sourceSize:MTLSizeMake(width, height, 1)
                               toTexture:tex->mtl_tex
                        destinationSlice:slice
                        destinationLevel:mip_level
                       destinationOrigin:MTLOriginMake(x, y, 0)];
                }
            }
        } else {
            stage_buf = [m->device newBufferWithBytes:pixels
                                               length:total_bytes
                                              options:MTLResourceStorageModeShared];
            if (!stage_buf) return X3D_ERR_NOMEM;
            id<MTLCommandBuffer> cb = [m->queue commandBuffer];
            id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
            if (!cb || !blit) return X3D_ERR_BACKEND;
            if (tex->desc.dim == X3D_TEX_DIM_RHI_3D) {
                [blit copyFromBuffer:stage_buf
                        sourceOffset:0
                   sourceBytesPerRow:bpr
                 sourceBytesPerImage:bpi
                          sourceSize:MTLSizeMake(width, height, d_or_l)
                           toTexture:tex->mtl_tex
                    destinationSlice:0
                    destinationLevel:mip_level
                   destinationOrigin:MTLOriginMake(x, y, z_or_slice)];
            } else {
                for (uint32_t layer = 0u; layer < d_or_l; ++layer) {
                    uint32_t slice = (tex->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : (z_or_slice + layer);
                    [blit copyFromBuffer:stage_buf
                            sourceOffset:(size_t)layer * bpi
                       sourceBytesPerRow:bpr
                     sourceBytesPerImage:bpi
                              sourceSize:MTLSizeMake(width, height, 1)
                               toTexture:tex->mtl_tex
                        destinationSlice:slice
                        destinationLevel:mip_level
                       destinationOrigin:MTLOriginMake(x, y, 0)];
                }
            }
            [blit endEncoding];
            [cb commit];
            [cb waitUntilCompleted];
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_read_texture(X3dDevice *dev, X3dTexture *tex,
                                      uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                                      uint32_t width, uint32_t height,
                                      void *dst_pixels, uint32_t dst_bytes_per_row)
{
    if (!dev || !dev->impl || !tex || !tex->mtl_tex || !dst_pixels) return X3D_ERR_INVALID_ARG;
    if (width == 0u || height == 0u || mip_level >= tex->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (tex->desc.sample_count > 1u) return X3D_ERR_UNSUPPORTED;

    uint32_t mip_w = x3d_mtl_mip_dim(tex->desc.width, mip_level);
    uint32_t mip_h = x3d_mtl_mip_dim(tex->desc.height, mip_level);
    if (x > mip_w || width > mip_w - x || y > mip_h || height > mip_h - y) return X3D_ERR_INVALID_ARG;

    uint32_t bpp = x3d_format_bytes_per_pixel(tex->desc.format);
    if (!bpp) return X3D_ERR_UNSUPPORTED;
    uint32_t dst_bpr = dst_bytes_per_row ? dst_bytes_per_row : (width * bpp);
    if (dst_bpr < width * bpp) return X3D_ERR_INVALID_ARG;

    X3dStatus st = x3d_mtl_flush_and_wait(dev);
    if (st != X3D_OK) return st;

    /* Fast path 1: Zero-copy IOSurface CPU lock */
    if (tex->iosurface && mip_level == 0u && z_or_slice == 0u) {
        IOSurfaceLock(tex->iosurface, kIOSurfaceLockReadOnly, NULL);
        const uint8_t *base = (const uint8_t *)IOSurfaceGetBaseAddress(tex->iosurface);
        size_t src_bpr = IOSurfaceGetBytesPerRow(tex->iosurface);
        uint8_t *dst_p = (uint8_t *)dst_pixels;
        size_t row_bytes = (size_t)width * bpp;
        for (uint32_t r = 0u; r < height; ++r) {
            memcpy(dst_p + (size_t)r * dst_bpr,
                   base + (size_t)(y + r) * src_bpr + (size_t)x * bpp,
                   row_bytes);
        }
        IOSurfaceUnlock(tex->iosurface, kIOSurfaceLockReadOnly, NULL);
        return X3D_OK;
    }

    /* Fast path 2: Unified memory MTLStorageModeShared getBytes */
    if (tex->mtl_tex.storageMode == MTLStorageModeShared) {
        @autoreleasepool {
            if (tex->desc.dim == X3D_TEX_DIM_RHI_3D) {
                [tex->mtl_tex getBytes:dst_pixels
                           bytesPerRow:dst_bpr
                         bytesPerImage:(size_t)dst_bpr * height
                            fromRegion:MTLRegionMake3D(x, y, z_or_slice, width, height, 1)
                           mipmapLevel:mip_level
                                 slice:0];
            } else {
                uint32_t slice = (tex->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : z_or_slice;
                [tex->mtl_tex getBytes:dst_pixels
                           bytesPerRow:dst_bpr
                         bytesPerImage:(size_t)dst_bpr * height
                            fromRegion:MTLRegionMake2D(x, y, width, height)
                           mipmapLevel:mip_level
                                 slice:slice];
            }
        }
        return X3D_OK;
    }

    /* Path 3: Staging MTLBlitCommandEncoder readback for Private / Depth-Stencil textures */
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    @autoreleasepool {
        uint32_t slice = (tex->desc.dim == X3D_TEX_DIM_RHI_3D || tex->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : z_or_slice;
        uint32_t z_off = (tex->desc.dim == X3D_TEX_DIM_RHI_3D) ? z_or_slice : 0u;

        if (tex->mtl_fmt == MTLPixelFormatDepth32Float_Stencil8) {
            size_t d_bpr = (size_t)width * 4u;
            size_t s_bpr = (size_t)width * 1u;
            id<MTLBuffer> dbuf = [m->device newBufferWithLength:d_bpr * height options:MTLResourceStorageModeShared];
            id<MTLBuffer> sbuf = [m->device newBufferWithLength:s_bpr * height options:MTLResourceStorageModeShared];
            if (!dbuf || !sbuf) return X3D_ERR_NOMEM;
            id<MTLCommandBuffer> cb = [m->queue commandBuffer];
            id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
            [blit copyFromTexture:tex->mtl_tex
                      sourceSlice:slice
                      sourceLevel:mip_level
                     sourceOrigin:MTLOriginMake(x, y, z_off)
                       sourceSize:MTLSizeMake(width, height, 1)
                         toBuffer:dbuf
                destinationOffset:0
           destinationBytesPerRow:d_bpr
         destinationBytesPerImage:d_bpr * height
                          options:MTLBlitOptionDepthFromDepthStencil];
            [blit copyFromTexture:tex->mtl_tex
                      sourceSlice:slice
                      sourceLevel:mip_level
                     sourceOrigin:MTLOriginMake(x, y, z_off)
                       sourceSize:MTLSizeMake(width, height, 1)
                         toBuffer:sbuf
                destinationOffset:0
           destinationBytesPerRow:s_bpr
         destinationBytesPerImage:s_bpr * height
                          options:MTLBlitOptionStencilFromDepthStencil];
            [blit endEncoding];
            [cb commit];
            [cb waitUntilCompleted];

            const float *dp = (const float *)[dbuf contents];
            const uint8_t *sp = (const uint8_t *)[sbuf contents];
            uint8_t *out_p = (uint8_t *)dst_pixels;
            for (uint32_t r = 0u; r < height; ++r) {
                uint8_t *row_out = out_p + (size_t)r * dst_bpr;
                for (uint32_t c = 0u; c < width; ++c) {
                    float dv = dp[(size_t)r * width + c];
                    uint8_t sv = sp[(size_t)r * width + c];
                    if (bpp == 8u) {
                        memcpy(row_out + c * 8u, &dv, 4u);
                        row_out[c * 8u + 4u] = sv;
                        row_out[c * 8u + 5u] = 0u;
                        row_out[c * 8u + 6u] = 0u;
                        row_out[c * 8u + 7u] = 0u;
                    } else {
                        float clamped = dv < 0.0f ? 0.0f : (dv > 1.0f ? 1.0f : dv);
                        uint32_t d24 = (uint32_t)(clamped * 16777215.0f + 0.5f);
                        uint32_t packed = (d24 & 0xFFFFFFu) | ((uint32_t)sv << 24u);
                        memcpy(row_out + c * 4u, &packed, 4u);
                    }
                }
            }
            return X3D_OK;
        }

        size_t stage_bpr = (size_t)width * bpp;
        id<MTLBuffer> stage = [m->device newBufferWithLength:stage_bpr * height options:MTLResourceStorageModeShared];
        if (!stage) return X3D_ERR_NOMEM;
        id<MTLCommandBuffer> cb = [m->queue commandBuffer];
        id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
        if (!cb || !blit) return X3D_ERR_BACKEND;
        [blit copyFromTexture:tex->mtl_tex
                  sourceSlice:slice
                  sourceLevel:mip_level
                 sourceOrigin:MTLOriginMake(x, y, z_off)
                   sourceSize:MTLSizeMake(width, height, 1)
                     toBuffer:stage
            destinationOffset:0
       destinationBytesPerRow:stage_bpr
     destinationBytesPerImage:stage_bpr * height];
        [blit endEncoding];
        [cb commit];
        [cb waitUntilCompleted];

        const uint8_t *sp = (const uint8_t *)[stage contents];
        uint8_t *dp = (uint8_t *)dst_pixels;
        for (uint32_t r = 0u; r < height; ++r) {
            memcpy(dp + (size_t)r * dst_bpr, sp + (size_t)r * stage_bpr, stage_bpr);
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_generate_mipmaps(X3dDevice *dev, X3dTexture *tex)
{
    if (!dev || !dev->impl || !tex || !tex->mtl_tex) return X3D_ERR_INVALID_ARG;
    if (tex->desc.mip_level_count <= 1u) return X3D_OK;
    if (tex->desc.sample_count > 1u || x3d_format_is_depth_stencil(tex->desc.format) ||
        x3d_mtl_fmt_is_compressed(tex->desc.format, NULL, NULL, NULL)) {
        return X3D_ERR_UNSUPPORTED;
    }

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (m->render_enc || m->compute_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        if (m->in_commands && m->cmd_buf) {
            id<MTLBlitCommandEncoder> blit = x3d_mtl_ensure_blit(m);
            if (!blit) return X3D_ERR_BACKEND;
            [blit generateMipmapsForTexture:tex->mtl_tex];
        } else {
            id<MTLCommandBuffer> cb = [m->queue commandBuffer];
            id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
            if (!cb || !blit) return X3D_ERR_BACKEND;
            [blit generateMipmapsForTexture:tex->mtl_tex];
            [blit endEncoding];
            [cb commit];
            [cb waitUntilCompleted];
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_export_surface(X3dDevice *dev, X3dTexture *tex, X3dExternalSurfaceDesc *out_desc)
{
    if (!dev || !tex || !out_desc) return X3D_ERR_INVALID_ARG;
    memset(out_desc, 0, sizeof(*out_desc));
    if (!tex->iosurface) return X3D_ERR_UNSUPPORTED;

    out_desc->kind = X3D_EXT_SURFACE_IOSURFACE;
    out_desc->handle = (void *)tex->iosurface;
    out_desc->width = tex->desc.width;
    out_desc->height = tex->desc.height;
    out_desc->stride_bytes = tex->iosurface_stride ? tex->iosurface_stride : (uint32_t)IOSurfaceGetBytesPerRow(tex->iosurface);
    out_desc->drm_fourcc = 0u;
    out_desc->format = tex->desc.format;
    return X3D_OK;
}

static X3dStatus x3d_mtl_import_surface(X3dDevice *dev, const X3dExternalSurfaceDesc *desc, X3dTexture **out_tex)
{
    if (!dev || !dev->impl || !desc || !desc->handle || !out_tex) return X3D_ERR_INVALID_ARG;
    *out_tex = NULL;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;

    if (desc->kind != X3D_EXT_SURFACE_IOSURFACE && desc->kind != X3D_EXT_SURFACE_MTL_TEXTURE) {
        return X3D_ERR_UNSUPPORTED;
    }

    X3dTexture *t = (X3dTexture *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dTexture));
    if (!t) return X3D_ERR_NOMEM;

    @autoreleasepool {
        if (desc->kind == X3D_EXT_SURFACE_IOSURFACE) {
            IOSurfaceRef surf = (IOSurfaceRef)desc->handle;
            uint32_t w = desc->width ? desc->width : (uint32_t)IOSurfaceGetWidth(surf);
            uint32_t h = desc->height ? desc->height : (uint32_t)IOSurfaceGetHeight(surf);
            X3dTextureFormat fmt = (desc->format != X3D_FMT_UNDEFINED) ? desc->format : X3D_FMT_BGRA8_UNORM;
            MTLPixelFormat mtl_fmt = x3d_mtl_map_format(m, fmt);
            if (!w || !h || mtl_fmt == MTLPixelFormatInvalid) {
                x3d_free(&dev->alloc, t, sizeof(X3dTexture));
                return X3D_ERR_INVALID_ARG;
            }
            MTLTextureDescriptor *td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:mtl_fmt
                                                                                          width:w
                                                                                         height:h
                                                                                      mipmapped:NO];
            td.storageMode = MTLStorageModeShared;
            td.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
            id<MTLTexture> mt = [m->device newTextureWithDescriptor:td iosurface:surf plane:0];
            if (!mt) {
                x3d_free(&dev->alloc, t, sizeof(X3dTexture));
                return X3D_ERR_BACKEND;
            }
            CFRetain(surf);
            t->mtl_tex = mt;
            t->iosurface = surf;
            t->iosurface_stride = desc->stride_bytes ? desc->stride_bytes : (uint32_t)IOSurfaceGetBytesPerRow(surf);
            t->mtl_fmt = mtl_fmt;
            t->desc.dim = X3D_TEX_DIM_RHI_2D;
            t->desc.format = fmt;
            t->desc.width = w;
            t->desc.height = h;
            t->desc.depth_or_array_layers = 1u;
            t->desc.mip_level_count = 1u;
            t->desc.sample_count = 1u;
            t->desc.usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT |
                            X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST | X3D_TEX_SHAREABLE_SURFACE;
        } else {
            id<MTLTexture> mt = (__bridge id<MTLTexture>)desc->handle;
            uint32_t w = desc->width ? desc->width : (uint32_t)mt.width;
            uint32_t h = desc->height ? desc->height : (uint32_t)mt.height;
            X3dTextureFormat fmt = (desc->format != X3D_FMT_UNDEFINED) ? desc->format : x3d_mtl_unmap_format(mt.pixelFormat);
            t->mtl_tex = mt;
            t->mtl_fmt = mt.pixelFormat;
            if (mt.iosurface) {
                t->iosurface = mt.iosurface;
                CFRetain(t->iosurface);
                t->iosurface_stride = (uint32_t)IOSurfaceGetBytesPerRow(t->iosurface);
            }
            t->desc.dim = X3D_TEX_DIM_RHI_2D;
            t->desc.format = fmt;
            t->desc.width = w;
            t->desc.height = h;
            t->desc.depth_or_array_layers = (uint32_t)(mt.textureType == MTLTextureType3D ? mt.depth :
                                            (mt.textureType == MTLTextureTypeCube ? 6u : mt.arrayLength));
            t->desc.mip_level_count = (uint32_t)mt.mipmapLevelCount;
            t->desc.sample_count = (uint32_t)mt.sampleCount;
            t->desc.usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST;
        }
    }

    *out_tex = t;
    return X3D_OK;
}

/* =========================================================================
 * Samplers
 * ========================================================================= */

static X3dStatus x3d_mtl_create_sampler(X3dDevice *dev, const X3dSamplerDesc *desc, X3dSampler **out_samp)
{
    if (!dev || !dev->impl || !desc || !out_samp) return X3D_ERR_INVALID_ARG;
    *out_samp = NULL;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;

    X3dSampler *s = (X3dSampler *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dSampler));
    if (!s) return X3D_ERR_NOMEM;

    @autoreleasepool {
        MTLSamplerDescriptor *sd = [[MTLSamplerDescriptor alloc] init];
        sd.sAddressMode = x3d_mtl_map_addr(desc->address_u);
        sd.tAddressMode = x3d_mtl_map_addr(desc->address_v);
        sd.rAddressMode = x3d_mtl_map_addr(desc->address_w);
        sd.magFilter = (desc->mag_filter == X3D_FILTER_LINEAR) ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
        sd.minFilter = (desc->min_filter == X3D_FILTER_LINEAR) ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
        if (desc->use_mipmaps) {
            sd.mipFilter = (desc->mipmap_filter == X3D_FILTER_LINEAR) ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNearest;
            sd.lodMinClamp = desc->lod_min_clamp >= 0.0f ? desc->lod_min_clamp : 0.0f;
            float max_lod = (desc->lod_max_clamp > 0.0f) ? desc->lod_max_clamp :
                            (desc->lod_min_clamp > 0.0f ? desc->lod_min_clamp : FLT_MAX);
            if (max_lod < sd.lodMinClamp) max_lod = sd.lodMinClamp;
            sd.lodMaxClamp = max_lod;
            uint16_t aniso = desc->max_anisotropy < 1u ? 1u : (desc->max_anisotropy > 16u ? 16u : desc->max_anisotropy);
            if (sd.minFilter == MTLSamplerMinMagFilterLinear &&
                sd.magFilter == MTLSamplerMinMagFilterLinear &&
                sd.mipFilter == MTLSamplerMipFilterLinear) {
                sd.maxAnisotropy = aniso;
            } else {
                sd.maxAnisotropy = 1u;
            }
        } else {
            sd.mipFilter = MTLSamplerMipFilterNotMipmapped;
            sd.maxAnisotropy = 1u;
        }
        if (desc->compare_enable) {
            sd.compareFunction = x3d_mtl_map_cmp(desc->compare);
        } else {
            sd.compareFunction = MTLCompareFunctionNever;
        }

        id<MTLSamplerState> ms = [m->device newSamplerStateWithDescriptor:sd];
        if (!ms) {
            x3d_free(&dev->alloc, s, sizeof(X3dSampler));
            return X3D_ERR_BACKEND;
        }
        s->mtl_smp = ms;
        s->desc = *desc;
    }

    *out_samp = s;
    return X3D_OK;
}

static void x3d_mtl_destroy_sampler(X3dDevice *dev, X3dSampler *samp)
{
    if (!dev || !samp) return;
    @autoreleasepool { samp->mtl_smp = nil; }
    x3d_free(&dev->alloc, samp, sizeof(X3dSampler));
}

/* =========================================================================
 * Shaders & Hash-Cached Pipelines
 * ========================================================================= */

static X3dStatus x3d_mtl_create_shader_from_source(X3dDevice *dev, const char *src, size_t len,
                                                   const X3dCompileOptions *opts,
                                                   X3dCompileResult *out_compiled,
                                                   X3dShader **out_shader)
{
    if (out_shader) *out_shader = NULL;
    if (out_compiled) memset(out_compiled, 0, sizeof(*out_compiled));
    if (!dev || !dev->impl || !src || !opts || !out_shader) return X3D_ERR_INVALID_ARG;

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (len == 0u) len = strlen(src);

    X3dCompileOptions msl_opts = *opts;
    msl_opts.target_lang = X3D_TARGET_MSL;
    msl_opts.default_ubo_msl_slot = 0u;
    msl_opts.vbo_base_msl_slot = X3D_MTL_VBO_BASE_SLOT;
    msl_opts.xfb_buffer_msl_slot = X3D_MTL_XFB_SLOT;

    X3dCompileResult compiled;
    memset(&compiled, 0, sizeof(compiled));
    X3dStatus st = x3d_compile_shader(&dev->alloc, src, len, &msl_opts, &compiled);
    if (st != X3D_OK || !compiled.text_code) {
        if (out_compiled) {
            *out_compiled = compiled;
        } else {
            x3d_compile_result_free(&compiled);
        }
        return (st != X3D_OK) ? st : X3D_ERR_COMPILE;
    }

    size_t msl_len = compiled.text_len ? compiled.text_len : strlen(compiled.text_code);
    uint64_t h1 = x3d_hash64(compiled.text_code, msl_len, 0x4D534C5F4C494231ULL);
    uint64_t h2 = x3d_hash64(compiled.text_code, msl_len, 0x4D534C5F4C494232ULL);

    id<MTLLibrary> lib = nil;
    id<MTLFunction> fn = nil;

    @autoreleasepool {
        lib = x3d_mtl_lib_cache_find(m, h1, h2);
        if (!lib) {
            NSString *ns_src = [[NSString alloc] initWithBytes:compiled.text_code
                                                        length:msl_len
                                                      encoding:NSUTF8StringEncoding];
            MTLCompileOptions *mco = [[MTLCompileOptions alloc] init];
            NSError *err = nil;
            lib = [m->device newLibraryWithSource:ns_src options:mco error:&err];
            if (!lib) {
                if (m->enable_validation && err) {
                    fprintf(stderr, "[x3d_metal] MTLLibrary compile failed: %s\n",
                            [[err localizedDescription] UTF8String]);
                }
                if (out_compiled) {
                    *out_compiled = compiled;
                } else {
                    x3d_compile_result_free(&compiled);
                }
                return X3D_ERR_COMPILE;
            }
            x3d_mtl_lib_cache_insert(dev, h1, h2, lib);
        }

        const char *ename = compiled.entry_name[0] ? compiled.entry_name :
                            (msl_opts.entry_point ? msl_opts.entry_point : "main");
        NSString *ns_entry = [NSString stringWithUTF8String:ename];
        fn = [lib newFunctionWithName:ns_entry];
        if (!fn && lib.functionNames.count == 1u) {
            fn = [lib newFunctionWithName:lib.functionNames[0]];
        }
        if (!fn) {
            if (out_compiled) {
                *out_compiled = compiled;
            } else {
                x3d_compile_result_free(&compiled);
            }
            return X3D_ERR_LINK;
        }

        X3dShader *sh = (X3dShader *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dShader));
        if (!sh) {
            if (out_compiled) {
                *out_compiled = compiled;
            } else {
                x3d_compile_result_free(&compiled);
            }
            return X3D_ERR_NOMEM;
        }
        sh->stage = compiled.stage;
        sh->lib = lib;
        sh->fn = fn;
        sh->fn_hash = x3d_hash64(&h1, sizeof(h1), h2) ^ x3d_hash64(ename, strlen(ename), 0x46554E43ULL);
        sh->workgroup_size[0] = compiled.reflection.workgroup_size[0] ? compiled.reflection.workgroup_size[0] : 1u;
        sh->workgroup_size[1] = compiled.reflection.workgroup_size[1] ? compiled.reflection.workgroup_size[1] : 1u;
        sh->workgroup_size[2] = compiled.reflection.workgroup_size[2] ? compiled.reflection.workgroup_size[2] : 1u;
        *out_shader = sh;
    }

    if (out_compiled) {
        *out_compiled = compiled;
    } else {
        x3d_compile_result_free(&compiled);
    }
    return X3D_OK;
}

static void x3d_mtl_destroy_shader(X3dDevice *dev, X3dShader *sh)
{
    if (!dev || !sh) return;
    @autoreleasepool {
        sh->fn = nil;
        sh->lib = nil;
    }
    x3d_free(&dev->alloc, sh, sizeof(X3dShader));
}

static X3dStatus x3d_mtl_create_render_pipeline(X3dDevice *dev, const X3dRenderPipelineDesc *desc,
                                                X3dRenderPipeline **out_pipe)
{
    if (!dev || !dev->impl || !desc || !desc->vertex_shader || !out_pipe) return X3D_ERR_INVALID_ARG;
    *out_pipe = NULL;
    if (desc->vertex_buffer_count > X3D_MAX_VERTEX_BUFFERS ||
        desc->vertex_attr_count > X3D_MAX_VERTEX_ATTRIBS ||
        desc->color_target_count > X3D_MAX_COLOR_ATTACHMENTS) {
        return X3D_ERR_LIMIT;
    }

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    uint32_t samples = desc->sample_count ? desc->sample_count : 1u;
    if (samples != 1u && samples != 4u) return X3D_ERR_UNSUPPORTED;

    bool has_depth = (desc->depth_stencil_format == X3D_FMT_DEPTH16_UNORM ||
                      desc->depth_stencil_format == X3D_FMT_DEPTH24_PLUS ||
                      desc->depth_stencil_format == X3D_FMT_DEPTH24_PLUS_STENCIL8 ||
                      desc->depth_stencil_format == X3D_FMT_DEPTH32_FLOAT ||
                      desc->depth_stencil_format == X3D_FMT_DEPTH32_FLOAT_STENCIL8);
    bool has_stencil = (desc->depth_stencil_format == X3D_FMT_DEPTH24_PLUS_STENCIL8 ||
                        desc->depth_stencil_format == X3D_FMT_DEPTH32_FLOAT_STENCIL8 ||
                        desc->depth_stencil_format == X3D_FMT_STENCIL8);
    MTLPixelFormat ds_mtl_fmt = (desc->depth_stencil_format != X3D_FMT_UNDEFINED)
                                    ? x3d_mtl_map_format(m, desc->depth_stencil_format)
                                    : MTLPixelFormatInvalid;
    if (desc->depth_stencil_format != X3D_FMT_UNDEFINED && ds_mtl_fmt == MTLPixelFormatInvalid) {
        return X3D_ERR_UNSUPPORTED;
    }

    MTLPrimitiveTopologyClass topo_class = MTLPrimitiveTopologyClassTriangle;
    MTLPrimitiveType prim_type = MTLPrimitiveTypeTriangle;
    switch (desc->topology) {
        case X3D_TOPO_POINT_LIST:
            topo_class = MTLPrimitiveTopologyClassPoint;
            prim_type = MTLPrimitiveTypePoint;
            break;
        case X3D_TOPO_LINE_LIST:
            topo_class = MTLPrimitiveTopologyClassLine;
            prim_type = MTLPrimitiveTypeLine;
            break;
        case X3D_TOPO_LINE_STRIP:
            topo_class = MTLPrimitiveTopologyClassLine;
            prim_type = MTLPrimitiveTypeLineStrip;
            break;
        case X3D_TOPO_TRIANGLE_LIST:
            topo_class = MTLPrimitiveTopologyClassTriangle;
            prim_type = MTLPrimitiveTypeTriangle;
            break;
        case X3D_TOPO_TRIANGLE_STRIP:
            topo_class = MTLPrimitiveTopologyClassTriangle;
            prim_type = MTLPrimitiveTypeTriangleStrip;
            break;
    }

    X3dMtlRenderPsoKey key;
    memset(&key, 0, sizeof(key));
    key.vs_hash = desc->vertex_shader->fn_hash;
    key.fs_hash = desc->fragment_shader ? desc->fragment_shader->fn_hash : 0ULL;
    key.vb_count = desc->vertex_buffer_count;
    key.va_count = desc->vertex_attr_count;
    key.topo_class = (uint8_t)topo_class;
    key.sample_count = (uint8_t)samples;
    key.alpha_to_coverage = desc->alpha_to_coverage ? 1u : 0u;
    key.color_count = (uint8_t)desc->color_target_count;
    key.depth_mtl_fmt = has_depth ? (uint32_t)ds_mtl_fmt : 0u;
    key.stencil_mtl_fmt = has_stencil ? (uint32_t)ds_mtl_fmt : 0u;

    uint32_t min_stride_for_slot[X3D_MAX_VERTEX_BUFFERS];
    bool slot_used[X3D_MAX_VERTEX_BUFFERS];
    memset(min_stride_for_slot, 0, sizeof(min_stride_for_slot));
    memset(slot_used, 0, sizeof(slot_used));

    for (uint32_t i = 0u; i < desc->vertex_attr_count; ++i) {
        const X3dVertexAttr *va = &desc->vertex_attrs[i];
        if (va->shader_location >= X3D_MAX_VERTEX_ATTRIBS ||
            va->buffer_slot >= X3D_MAX_VERTEX_BUFFERS ||
            (X3D_MTL_VBO_BASE_SLOT + va->buffer_slot) >= X3D_MTL_MAX_BUFFER_SLOTS) {
            return X3D_ERR_LIMIT;
        }
        uint32_t attr_bytes = 0u;
        if (x3d_mtl_map_vert_fmt(va->format, &attr_bytes) == MTLVertexFormatInvalid) {
            return X3D_ERR_INVALID_ARG;
        }
        slot_used[va->buffer_slot] = true;
        if (va->offset + attr_bytes > min_stride_for_slot[va->buffer_slot]) {
            min_stride_for_slot[va->buffer_slot] = va->offset + attr_bytes;
        }
        key.va_loc[i] = (uint16_t)va->shader_location;
        key.va_slot[i] = (uint16_t)va->buffer_slot;
        key.va_offset[i] = va->offset;
        key.va_fmt[i] = (uint8_t)va->format;
    }
    for (uint32_t s = 0u; s < desc->vertex_buffer_count; ++s) {
        const X3dVertexBufferLayout *vb = &desc->vertex_buffers[s];
        key.vb_strides[s] = vb->array_stride;
        key.vb_per_inst[s] = vb->step_per_instance ? 1u : 0u;
        key.vb_step_rates[s] = vb->step_per_instance ? vb->instance_step_rate : 1u;
    }
    for (uint32_t i = 0u; i < desc->color_target_count; ++i) {
        const X3dColorTargetState *ct = &desc->color_targets[i];
        MTLPixelFormat cfmt = x3d_mtl_map_format(m, ct->format);
        if (cfmt == MTLPixelFormatInvalid) return X3D_ERR_UNSUPPORTED;
        key.color_mtl_fmt[i] = (uint32_t)cfmt;
        key.blend_en[i] = ct->blend_enable ? 1u : 0u;
        key.wmask[i] = ct->write_mask;
        if (ct->blend_enable) {
            key.c_src[i] = (uint8_t)ct->color_src;
            key.c_dst[i] = (uint8_t)ct->color_dst;
            key.c_op[i]  = (uint8_t)ct->color_op;
            key.a_src[i] = (uint8_t)ct->alpha_src;
            key.a_dst[i] = (uint8_t)ct->alpha_dst;
            key.a_op[i]  = (uint8_t)ct->alpha_op;
        }
    }

    uint64_t pso_hash = x3d_hash64(&key, sizeof(key), 0x5250534F5F4B4559ULL);
    id<MTLRenderPipelineState> pso = x3d_mtl_rpso_find(m, pso_hash, &key);
    if (pso) {
        m->stats.pso_cache_hits++;
    } else {
        m->stats.pso_cache_misses++;
        @autoreleasepool {
            MTLRenderPipelineDescriptor *rpd = [[MTLRenderPipelineDescriptor alloc] init];
            rpd.vertexFunction = desc->vertex_shader->fn;
            rpd.fragmentFunction = desc->fragment_shader ? desc->fragment_shader->fn : nil;
            rpd.inputPrimitiveTopology = topo_class;
            rpd.rasterSampleCount = samples;
            rpd.alphaToCoverageEnabled = desc->alpha_to_coverage ? YES : NO;

            if (!desc->fragment_shader && desc->color_target_count == 0u && !has_depth && !has_stencil) {
                rpd.rasterizationEnabled = NO;
            }

            if (desc->vertex_attr_count > 0u) {
                MTLVertexDescriptor *vd = [MTLVertexDescriptor vertexDescriptor];
                for (uint32_t i = 0u; i < desc->vertex_attr_count; ++i) {
                    const X3dVertexAttr *va = &desc->vertex_attrs[i];
                    uint32_t ab = 0u;
                    vd.attributes[va->shader_location].format = x3d_mtl_map_vert_fmt(va->format, &ab);
                    vd.attributes[va->shader_location].offset = va->offset;
                    vd.attributes[va->shader_location].bufferIndex = X3D_MTL_VBO_BASE_SLOT + va->buffer_slot;
                }
                for (uint32_t s = 0u; s < X3D_MAX_VERTEX_BUFFERS; ++s) {
                    if (!slot_used[s]) continue;
                    MTLVertexBufferLayoutDescriptor *ld = vd.layouts[X3D_MTL_VBO_BASE_SLOT + s];
                    if (s < desc->vertex_buffer_count) {
                        const X3dVertexBufferLayout *vb = &desc->vertex_buffers[s];
                        ld.stride = vb->array_stride ? vb->array_stride : ((min_stride_for_slot[s] + 3u) & ~3u);
                        if (vb->step_per_instance) {
                            if (vb->instance_step_rate == 0u) {
                                ld.stepFunction = MTLVertexStepFunctionConstant;
                                ld.stepRate = 0u;
                            } else {
                                ld.stepFunction = MTLVertexStepFunctionPerInstance;
                                ld.stepRate = vb->instance_step_rate;
                            }
                        } else {
                            ld.stepFunction = MTLVertexStepFunctionPerVertex;
                            ld.stepRate = 1u;
                        }
                    } else {
                        ld.stride = (min_stride_for_slot[s] + 3u) & ~3u;
                        ld.stepFunction = MTLVertexStepFunctionPerVertex;
                        ld.stepRate = 1u;
                    }
                }
                rpd.vertexDescriptor = vd;
            }

            for (uint32_t i = 0u; i < desc->color_target_count; ++i) {
                const X3dColorTargetState *ct = &desc->color_targets[i];
                MTLRenderPipelineColorAttachmentDescriptor *ca = rpd.colorAttachments[i];
                ca.pixelFormat = (MTLPixelFormat)key.color_mtl_fmt[i];
                ca.writeMask = x3d_mtl_map_write_mask(ct->write_mask);
                if (ct->blend_enable) {
                    ca.blendingEnabled = YES;
                    ca.sourceRGBBlendFactor = x3d_mtl_map_blend_factor(ct->color_src);
                    ca.destinationRGBBlendFactor = x3d_mtl_map_blend_factor(ct->color_dst);
                    ca.rgbBlendOperation = x3d_mtl_map_blend_op(ct->color_op);
                    ca.sourceAlphaBlendFactor = x3d_mtl_map_blend_factor(ct->alpha_src);
                    ca.destinationAlphaBlendFactor = x3d_mtl_map_blend_factor(ct->alpha_dst);
                    ca.alphaBlendOperation = x3d_mtl_map_blend_op(ct->alpha_op);
                } else {
                    ca.blendingEnabled = NO;
                }
            }
            if (has_depth) rpd.depthAttachmentPixelFormat = ds_mtl_fmt;
            if (has_stencil) rpd.stencilAttachmentPixelFormat = ds_mtl_fmt;

            NSError *err = nil;
            pso = [m->device newRenderPipelineStateWithDescriptor:rpd error:&err];
            if (!pso) {
                if (m->enable_validation && err) {
                    fprintf(stderr, "[x3d_metal] RenderPSO creation failed: %s\n",
                            [[err localizedDescription] UTF8String]);
                }
                return X3D_ERR_BACKEND;
            }
            x3d_mtl_rpso_insert(dev, pso_hash, &key, pso);
        }
    }

    X3dMtlDssKey dss_key;
    memset(&dss_key, 0, sizeof(dss_key));
    if (desc->depth_test_enable && has_depth) {
        dss_key.depth_test = 1u;
        dss_key.depth_write = desc->depth_write_enable ? 1u : 0u;
        dss_key.depth_cmp = (uint8_t)desc->depth_compare;
    }
    if (desc->stencil_test_enable && has_stencil) {
        dss_key.stencil_test = 1u;
        dss_key.front_cmp = (uint8_t)desc->stencil_front.compare;
        dss_key.front_fail = (uint8_t)desc->stencil_front.fail_op;
        dss_key.front_dfail = (uint8_t)desc->stencil_front.depth_fail_op;
        dss_key.front_pass = (uint8_t)desc->stencil_front.pass_op;
        dss_key.back_cmp = (uint8_t)desc->stencil_back.compare;
        dss_key.back_fail = (uint8_t)desc->stencil_back.fail_op;
        dss_key.back_dfail = (uint8_t)desc->stencil_back.depth_fail_op;
        dss_key.back_pass = (uint8_t)desc->stencil_back.pass_op;
        dss_key.read_mask = desc->stencil_read_mask;
        dss_key.write_mask = desc->stencil_write_mask;
    }
    id<MTLDepthStencilState> dss = x3d_mtl_dss_get(dev, &dss_key);
    if (!dss) return X3D_ERR_BACKEND;

    X3dRenderPipeline *rp = (X3dRenderPipeline *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dRenderPipeline));
    if (!rp) return X3D_ERR_NOMEM;
    rp->pso = pso;
    rp->dss = dss;
    rp->prim_type = prim_type;
    rp->cull_mode = (desc->cull_mode == X3D_CULL_FRONT) ? MTLCullModeFront :
                    ((desc->cull_mode == X3D_CULL_BACK) ? MTLCullModeBack : MTLCullModeNone);
    rp->winding = (desc->front_face == X3D_FRONT_CW) ? MTLWindingClockwise : MTLWindingCounterClockwise;
    rp->depth_bias_enable = desc->depth_bias_enable;
    rp->depth_bias_constant = desc->depth_bias_constant;
    rp->depth_bias_slope = desc->depth_bias_slope;
    rp->uses_depth = (dss_key.depth_test != 0u);
    rp->uses_stencil = (dss_key.stencil_test != 0u);

    *out_pipe = rp;
    return X3D_OK;
}

static void x3d_mtl_destroy_render_pipeline(X3dDevice *dev, X3dRenderPipeline *pipe)
{
    if (!dev || !pipe) return;
    @autoreleasepool {
        pipe->pso = nil;
        pipe->dss = nil;
    }
    x3d_free(&dev->alloc, pipe, sizeof(X3dRenderPipeline));
}

static X3dStatus x3d_mtl_create_compute_pipeline(X3dDevice *dev, const X3dComputePipelineDesc *desc,
                                                 X3dComputePipeline **out_pipe)
{
    if (!dev || !dev->impl || !desc || !desc->compute_shader || !out_pipe) return X3D_ERR_INVALID_ARG;
    *out_pipe = NULL;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;

    id<MTLComputePipelineState> pso = x3d_mtl_cpso_find(m, desc->compute_shader->fn_hash);
    if (pso) {
        m->stats.pso_cache_hits++;
    } else {
        m->stats.pso_cache_misses++;
        @autoreleasepool {
            NSError *err = nil;
            pso = [m->device newComputePipelineStateWithFunction:desc->compute_shader->fn error:&err];
            if (!pso) {
                if (m->enable_validation && err) {
                    fprintf(stderr, "[x3d_metal] ComputePSO creation failed: %s\n",
                            [[err localizedDescription] UTF8String]);
                }
                return X3D_ERR_BACKEND;
            }
            x3d_mtl_cpso_insert(dev, desc->compute_shader->fn_hash, pso);
        }
    }

    X3dComputePipeline *cp = (X3dComputePipeline *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dComputePipeline));
    if (!cp) return X3D_ERR_NOMEM;
    cp->pso = pso;
    cp->workgroup_size[0] = desc->compute_shader->workgroup_size[0];
    cp->workgroup_size[1] = desc->compute_shader->workgroup_size[1];
    cp->workgroup_size[2] = desc->compute_shader->workgroup_size[2];
    *out_pipe = cp;
    return X3D_OK;
}

static void x3d_mtl_destroy_compute_pipeline(X3dDevice *dev, X3dComputePipeline *pipe)
{
    if (!dev || !pipe) return;
    @autoreleasepool { pipe->pso = nil; }
    x3d_free(&dev->alloc, pipe, sizeof(X3dComputePipeline));
}

/* =========================================================================
 * Occlusion & Timestamp Queries
 * ========================================================================= */

static X3dStatus x3d_mtl_create_query_set(X3dDevice *dev, X3dQueryType type, uint32_t count, X3dQuerySet **out_qs)
{
    if (!dev || !dev->impl || count == 0u || !out_qs) return X3D_ERR_INVALID_ARG;
    *out_qs = NULL;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;

    if (type == X3D_QUERY_TIMESTAMP && !m->ts_counter_set) {
        return X3D_ERR_UNSUPPORTED;
    }

    X3dQuerySet *qs = (X3dQuerySet *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dQuerySet));
    if (!qs) return X3D_ERR_NOMEM;
    qs->type = type;
    qs->count = count;

    @autoreleasepool {
        if (type == X3D_QUERY_OCCLUSION) {
            size_t bytes = (size_t)count * sizeof(uint64_t);
            id<MTLBuffer> vb = [m->device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
            if (!vb) {
                x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
                return X3D_ERR_NOMEM;
            }
            qs->vis_buf = vb;
            qs->vis_ptr = (uint64_t *)[vb contents];
            memset(qs->vis_ptr, 0, bytes);
        } else {
            MTLCounterSampleBufferDescriptor *csd = [[MTLCounterSampleBufferDescriptor alloc] init];
            csd.counterSet = m->ts_counter_set;
            csd.storageMode = MTLStorageModeShared;
            csd.sampleCount = count;
            NSError *err = nil;
            id<MTLCounterSampleBuffer> csb = [m->device newCounterSampleBufferWithDescriptor:csd error:&err];
            if (!csb) {
                x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
                return X3D_ERR_UNSUPPORTED;
            }
            qs->counter_buf = csb;
            qs->cpu_ts_fallback = (uint64_t *)x3d_calloc(&dev->alloc, count, sizeof(uint64_t));
            if (!qs->cpu_ts_fallback) {
                qs->counter_buf = nil;
                x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
                return X3D_ERR_NOMEM;
            }
        }
    }

    *out_qs = qs;
    return X3D_OK;
}

static void x3d_mtl_destroy_query_set(X3dDevice *dev, X3dQuerySet *qs)
{
    if (!dev || !qs) return;
    @autoreleasepool {
        qs->vis_buf = nil;
        qs->vis_ptr = NULL;
        qs->counter_buf = nil;
    }
    if (qs->cpu_ts_fallback) {
        x3d_free(&dev->alloc, qs->cpu_ts_fallback, (size_t)qs->count * sizeof(uint64_t));
        qs->cpu_ts_fallback = NULL;
    }
    x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
}

static X3dStatus x3d_mtl_read_query_results(X3dDevice *dev, X3dQuerySet *qs,
                                            uint32_t first, uint32_t count, uint64_t *out_vals)
{
    if (!dev || !dev->impl || !qs || (!out_vals && count > 0u)) return X3D_ERR_INVALID_ARG;
    if (first > qs->count || count > qs->count - first) return X3D_ERR_INVALID_ARG;
    if (count == 0u) return X3D_OK;

    X3dStatus st = x3d_mtl_flush_and_wait(dev);
    if (st != X3D_OK) return st;

    if (qs->type == X3D_QUERY_OCCLUSION) {
        memcpy(out_vals, qs->vis_ptr + first, (size_t)count * sizeof(uint64_t));
        return X3D_OK;
    }

    @autoreleasepool {
        NSData *data = [qs->counter_buf resolveCounterRange:NSMakeRange(first, count)];
        if (data && data.length >= (size_t)count * sizeof(MTLCounterResultTimestamp)) {
            const MTLCounterResultTimestamp *ts = (const MTLCounterResultTimestamp *)data.bytes;
            for (uint32_t i = 0u; i < count; ++i) {
                uint64_t v = ts[i].timestamp;
                if (v == 0ULL || v == MTLCounterErrorValue) {
                    v = qs->cpu_ts_fallback ? qs->cpu_ts_fallback[first + i] : 0ULL;
                }
                out_vals[i] = v;
            }
        } else {
            for (uint32_t i = 0u; i < count; ++i) {
                out_vals[i] = qs->cpu_ts_fallback ? qs->cpu_ts_fallback[first + i] : 0ULL;
            }
        }
    }
    return X3D_OK;
}

/* =========================================================================
 * Command Encoding & Render Pass
 * ========================================================================= */

static X3dStatus x3d_mtl_begin_commands(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (m->in_commands) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        X3dMtlRingSlot *slot = &m->ring_slots[m->ring_frame];
        if (slot->inflight_cmd) {
            [slot->inflight_cmd waitUntilCompleted];
            slot->inflight_cmd = nil;
        }
        slot->cur_chunk = 0u;
        slot->cur_offset = 0u;

        m->cmd_buf = [m->queue commandBuffer];
        if (!m->cmd_buf) return X3D_ERR_BACKEND;
        m->in_commands = true;
        m->cmd_has_work = false;
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_begin_render_pass(X3dDevice *dev, const X3dRenderPassDesc *desc)
{
    if (!dev || !dev->impl || !desc) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->in_commands || !m->cmd_buf || m->render_enc || m->compute_enc) return X3D_ERR_VALIDATION;
    if (desc->color_attachment_count > X3D_MAX_COLOR_ATTACHMENTS) return X3D_ERR_LIMIT;

    @autoreleasepool {
        x3d_mtl_end_blit(m);

        MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
        uint32_t fb_w = 0u;
        uint32_t fb_h = 0u;

        for (uint32_t i = 0u; i < desc->color_attachment_count; ++i) {
            const X3dColorAttachment *src = &desc->color_attachments[i];
            if (!src->texture || !src->texture->mtl_tex) continue;
            MTLRenderPassColorAttachmentDescriptor *ca = rpd.colorAttachments[i];
            ca.texture = src->texture->mtl_tex;
            ca.level = src->mip_level;
            if (src->texture->desc.dim == X3D_TEX_DIM_RHI_3D) {
                ca.depthPlane = src->slice;
                ca.slice = 0u;
            } else {
                ca.slice = src->slice;
            }
            ca.loadAction = (src->load_op == X3D_LOAD_CLEAR) ? MTLLoadActionClear : MTLLoadActionLoad;
            ca.clearColor = MTLClearColorMake(src->clear_color[0], src->clear_color[1],
                                              src->clear_color[2], src->clear_color[3]);

            if (src->resolve_target && src->resolve_target->mtl_tex &&
                src->texture->mtl_tex.sampleCount > 1u) {
                ca.resolveTexture = src->resolve_target->mtl_tex;
                ca.resolveLevel = src->resolve_mip;
                if (src->resolve_target->desc.dim == X3D_TEX_DIM_RHI_3D) {
                    ca.resolveDepthPlane = src->resolve_slice;
                    ca.resolveSlice = 0u;
                } else {
                    ca.resolveSlice = src->resolve_slice;
                }
                ca.storeAction = (src->store_op == X3D_STORE_STORE)
                                     ? MTLStoreActionStoreAndMultisampleResolve
                                     : MTLStoreActionMultisampleResolve;
            } else {
                ca.storeAction = (src->store_op == X3D_STORE_DISCARD)
                                     ? MTLStoreActionDontCare
                                     : MTLStoreActionStore;
            }

            if (fb_w == 0u) {
                fb_w = x3d_mtl_mip_dim(src->texture->desc.width, src->mip_level);
                fb_h = x3d_mtl_mip_dim(src->texture->desc.height, src->mip_level);
            }
        }

        m->pass_has_depth = false;
        m->pass_has_stencil = false;
        if (desc->depth_stencil_attachment && desc->depth_stencil_attachment->texture &&
            desc->depth_stencil_attachment->texture->mtl_tex) {
            const X3dDepthStencilAttachment *dsa = desc->depth_stencil_attachment;
            X3dTextureFormat df = dsa->texture->desc.format;
            bool has_d = (df == X3D_FMT_DEPTH16_UNORM || df == X3D_FMT_DEPTH24_PLUS ||
                          df == X3D_FMT_DEPTH24_PLUS_STENCIL8 || df == X3D_FMT_DEPTH32_FLOAT ||
                          df == X3D_FMT_DEPTH32_FLOAT_STENCIL8);
            bool has_s = (df == X3D_FMT_DEPTH24_PLUS_STENCIL8 ||
                          df == X3D_FMT_DEPTH32_FLOAT_STENCIL8 ||
                          df == X3D_FMT_STENCIL8);
            if (has_d) {
                rpd.depthAttachment.texture = dsa->texture->mtl_tex;
                rpd.depthAttachment.level = dsa->mip_level;
                rpd.depthAttachment.slice = dsa->slice;
                rpd.depthAttachment.loadAction = (dsa->depth_load_op == X3D_LOAD_CLEAR)
                                                     ? MTLLoadActionClear : MTLLoadActionLoad;
                rpd.depthAttachment.storeAction = (dsa->depth_store_op == X3D_STORE_DISCARD)
                                                      ? MTLStoreActionDontCare : MTLStoreActionStore;
                rpd.depthAttachment.clearDepth = (double)dsa->clear_depth;
                m->pass_has_depth = true;
            }
            if (has_s) {
                rpd.stencilAttachment.texture = dsa->texture->mtl_tex;
                rpd.stencilAttachment.level = dsa->mip_level;
                rpd.stencilAttachment.slice = dsa->slice;
                rpd.stencilAttachment.loadAction = (dsa->stencil_load_op == X3D_LOAD_CLEAR)
                                                       ? MTLLoadActionClear : MTLLoadActionLoad;
                rpd.stencilAttachment.storeAction = (dsa->stencil_store_op == X3D_STORE_DISCARD)
                                                        ? MTLStoreActionDontCare : MTLStoreActionStore;
                rpd.stencilAttachment.clearStencil = dsa->clear_stencil;
                m->pass_has_stencil = true;
            }
            if (fb_w == 0u) {
                fb_w = x3d_mtl_mip_dim(dsa->texture->desc.width, dsa->mip_level);
                fb_h = x3d_mtl_mip_dim(dsa->texture->desc.height, dsa->mip_level);
            }
        }

        if (fb_w == 0u) {
            fb_w = 1u;
            fb_h = 1u;
            rpd.renderTargetWidth = 1u;
            rpd.renderTargetHeight = 1u;
        }

        m->active_occlusion_qs = NULL;
        if (desc->occlusion_query_set && desc->occlusion_query_set->type == X3D_QUERY_OCCLUSION &&
            desc->occlusion_query_set->vis_buf) {
            rpd.visibilityResultBuffer = desc->occlusion_query_set->vis_buf;
            m->active_occlusion_qs = desc->occlusion_query_set;
        }

        m->render_enc = [m->cmd_buf renderCommandEncoderWithDescriptor:rpd];
        if (!m->render_enc) return X3D_ERR_BACKEND;

        m->cmd_has_work = true;
        m->pass_w = fb_w;
        m->pass_h = fb_h;
        m->bound_rpipe = NULL;
        m->bound_ibuf = NULL;
        m->bound_ibuf_offset = 0u;
        m->scissor_empty = false;

        MTLViewport vp = { 0.0, 0.0, (double)fb_w, (double)fb_h, 0.0, 1.0 };
        [m->render_enc setViewport:vp];
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_render_pipeline(X3dDevice *dev, X3dRenderPipeline *pipe)
{
    if (!dev || !dev->impl || !pipe || !pipe->pso) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        [m->render_enc setRenderPipelineState:pipe->pso];
        [m->render_enc setCullMode:pipe->cull_mode];
        [m->render_enc setFrontFacingWinding:pipe->winding];
        if (pipe->depth_bias_enable) {
            [m->render_enc setDepthBias:pipe->depth_bias_constant slopeScale:pipe->depth_bias_slope clamp:0.0f];
        } else {
            [m->render_enc setDepthBias:0.0f slopeScale:0.0f clamp:0.0f];
        }
        bool dss_ok = (!pipe->uses_depth || m->pass_has_depth) &&
                      (!pipe->uses_stencil || m->pass_has_stencil);
        if (dss_ok && pipe->dss) {
            [m->render_enc setDepthStencilState:pipe->dss];
        } else if (m->dss_noop && (m->pass_has_depth || m->pass_has_stencil)) {
            [m->render_enc setDepthStencilState:m->dss_noop];
        }
        m->bound_rpipe = pipe;
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_viewport(X3dDevice *dev, float x, float y, float w, float h,
                                      float min_depth, float max_depth)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;
    if (w < 0.0f || h < 0.0f) return X3D_ERR_INVALID_ARG;

    MTLViewport vp = { (double)x, (double)y, (double)w, (double)h, (double)min_depth, (double)max_depth };
    [m->render_enc setViewport:vp];
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_scissor(X3dDevice *dev, int32_t x, int32_t y, uint32_t w, uint32_t h)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;

    int64_t x0 = x;
    int64_t y0 = y;
    int64_t x1 = x0 + (int64_t)w;
    int64_t y1 = y0 + (int64_t)h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int64_t)m->pass_w) x1 = (int64_t)m->pass_w;
    if (y1 > (int64_t)m->pass_h) y1 = (int64_t)m->pass_h;

    if (x1 <= x0 || y1 <= y0) {
        m->scissor_empty = true;
        return X3D_OK;
    }
    m->scissor_empty = false;
    MTLScissorRect sr = { (NSUInteger)x0, (NSUInteger)y0, (NSUInteger)(x1 - x0), (NSUInteger)(y1 - y0) };
    [m->render_enc setScissorRect:sr];
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_blend_constant(X3dDevice *dev, const float rgba[4])
{
    if (!dev || !dev->impl || !rgba) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;
    [m->render_enc setBlendColorRed:rgba[0] green:rgba[1] blue:rgba[2] alpha:rgba[3]];
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_stencil_reference(X3dDevice *dev, uint32_t front_ref, uint32_t back_ref)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;
    [m->render_enc setStencilFrontReferenceValue:front_ref backReferenceValue:back_ref];
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_vertex_buffer(X3dDevice *dev, uint32_t slot, X3dBuffer *buf, uint64_t offset)
{
    if (!dev || !dev->impl || !buf || !buf->mtl_buf) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;
    if ((X3D_MTL_VBO_BASE_SLOT + slot) >= X3D_MTL_MAX_BUFFER_SLOTS) return X3D_ERR_LIMIT;
    if (offset > buf->byte_size) return X3D_ERR_INVALID_ARG;

    [m->render_enc setVertexBuffer:buf->mtl_buf
                            offset:(NSUInteger)offset
                           atIndex:(NSUInteger)(X3D_MTL_VBO_BASE_SLOT + slot)];
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_index_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset, X3dIndexFormat fmt)
{
    if (!dev || !dev->impl || !buf || !buf->mtl_buf) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;
    if (offset > buf->byte_size) return X3D_ERR_INVALID_ARG;

    m->bound_ibuf = buf;
    m->bound_ibuf_offset = offset;
    m->bound_ifmt = fmt;
    return X3D_OK;
}

static id<MTLTexture> x3d_mtl_resolve_tex_view(X3dTexture *tex, uint32_t base_mip, uint32_t mip_count,
                                               uint32_t base_layer, uint32_t layer_count)
{
    if (!tex || !tex->mtl_tex) return nil;
    uint32_t total_mips = tex->desc.mip_level_count;
    uint32_t total_layers = (tex->desc.dim == X3D_TEX_DIM_RHI_CUBE) ? 6u :
                            ((tex->desc.dim == X3D_TEX_DIM_RHI_2D_ARRAY) ? tex->desc.depth_or_array_layers : 1u);

    if (base_mip >= total_mips) base_mip = total_mips - 1u;
    uint32_t eff_mips = mip_count ? mip_count : (total_mips - base_mip);
    if (base_mip + eff_mips > total_mips) eff_mips = total_mips - base_mip;

    if (base_layer >= total_layers) base_layer = total_layers - 1u;
    uint32_t eff_layers = layer_count ? layer_count : (total_layers - base_layer);
    if (base_layer + eff_layers > total_layers) eff_layers = total_layers - base_layer;

    bool full_range = (base_mip == 0u && eff_mips == total_mips &&
                       base_layer == 0u && eff_layers == total_layers);
    if (full_range) return tex->mtl_tex;

    if (tex->cached_view &&
        tex->view_base_mip == base_mip && tex->view_mip_count == eff_mips &&
        tex->view_base_layer == base_layer && tex->view_layer_count == eff_layers) {
        return tex->cached_view;
    }

    MTLTextureType vtype = tex->mtl_tex.textureType;
    if (vtype == MTLTextureTypeCube && eff_layers < 6u) {
        vtype = (eff_layers == 1u) ? MTLTextureType2D : MTLTextureType2DArray;
    }

    id<MTLTexture> view = nil;
    if (vtype == MTLTextureType3D) {
        view = [tex->mtl_tex newTextureViewWithPixelFormat:tex->mtl_fmt
                                               textureType:MTLTextureType3D
                                                    levels:NSMakeRange(base_mip, eff_mips)
                                                    slices:NSMakeRange(0, 1)];
    } else {
        view = [tex->mtl_tex newTextureViewWithPixelFormat:tex->mtl_fmt
                                               textureType:vtype
                                                    levels:NSMakeRange(base_mip, eff_mips)
                                                    slices:NSMakeRange(base_layer, eff_layers)];
    }
    if (view) {
        tex->cached_view = view;
        tex->view_base_mip = base_mip;
        tex->view_mip_count = eff_mips;
        tex->view_base_layer = base_layer;
        tex->view_layer_count = eff_layers;
        return view;
    }
    return tex->mtl_tex;
}

static X3dStatus x3d_mtl_set_render_resources(X3dDevice *dev, const X3dResourceBindings *bindings)
{
    if (!dev || !dev->impl || !bindings) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        if (bindings->inline_uniform_bytes > 0u && bindings->inline_uniform_data) {
            m->stats.ring_bytes_uploaded += bindings->inline_uniform_bytes;
            if (bindings->inline_uniform_bytes <= X3D_MTL_INLINE_MAX_BYTES) {
                [m->render_enc setVertexBytes:bindings->inline_uniform_data
                                       length:bindings->inline_uniform_bytes
                                      atIndex:0];
                [m->render_enc setFragmentBytes:bindings->inline_uniform_data
                                         length:bindings->inline_uniform_bytes
                                        atIndex:0];
            } else {
                id<MTLBuffer> rbuf = nil;
                size_t roff = 0u;
                uint8_t *rptr = NULL;
                X3dStatus st = x3d_mtl_ring_alloc(dev, bindings->inline_uniform_bytes, X3D_MTL_RING_ALIGN,
                                                  &rbuf, &roff, &rptr);
                if (st != X3D_OK) return st;
                memcpy(rptr, bindings->inline_uniform_data, bindings->inline_uniform_bytes);
                [m->render_enc setVertexBuffer:rbuf offset:roff atIndex:0];
                [m->render_enc setFragmentBuffer:rbuf offset:roff atIndex:0];
            }
        }

        for (uint32_t i = 0u; i < bindings->buffer_count; ++i) {
            const X3dBufferBinding *bb = &bindings->buffers[i];
            if (!bb->buffer || !bb->buffer->mtl_buf) continue;
            uint32_t mtl_idx = 1u + bb->group * 8u + bb->binding;
            if (mtl_idx >= X3D_MTL_MAX_BUFFER_SLOTS) return X3D_ERR_LIMIT;
            [m->render_enc setVertexBuffer:bb->buffer->mtl_buf offset:(NSUInteger)bb->offset atIndex:mtl_idx];
            [m->render_enc setFragmentBuffer:bb->buffer->mtl_buf offset:(NSUInteger)bb->offset atIndex:mtl_idx];
        }

        if (bindings->xfb_buffer && bindings->xfb_buffer->mtl_buf) {
            [m->render_enc setVertexBuffer:bindings->xfb_buffer->mtl_buf
                                    offset:(NSUInteger)bindings->xfb_offset
                                   atIndex:X3D_MTL_XFB_SLOT];
        }

        for (uint32_t i = 0u; i < bindings->texture_count; ++i) {
            const X3dTextureBinding *tb = &bindings->textures[i];
            if (tb->texture && tb->texture->mtl_tex) {
                id<MTLTexture> mt = x3d_mtl_resolve_tex_view(tb->texture, tb->base_mip, tb->mip_count,
                                                             tb->base_layer, tb->layer_count);
                [m->render_enc setVertexTexture:mt atIndex:tb->texture_slot];
                [m->render_enc setFragmentTexture:mt atIndex:tb->texture_slot];
            }
            id<MTLSamplerState> ms = (tb->sampler && tb->sampler->mtl_smp)
                                         ? tb->sampler->mtl_smp : m->smp_linear_clamp;
            if (ms && tb->sampler_slot < 16u) {
                [m->render_enc setVertexSamplerState:ms atIndex:tb->sampler_slot];
                [m->render_enc setFragmentSamplerState:ms atIndex:tb->sampler_slot];
            }
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_begin_query(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc || qs->type != X3D_QUERY_OCCLUSION || qs != m->active_occlusion_qs) {
        return X3D_ERR_VALIDATION;
    }
    if (index >= qs->count) return X3D_ERR_INVALID_ARG;

    [m->render_enc setVisibilityResultMode:MTLVisibilityResultModeCounting
                                    offset:(NSUInteger)index * sizeof(uint64_t)];
    return X3D_OK;
}

static X3dStatus x3d_mtl_end_query(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc || qs->type != X3D_QUERY_OCCLUSION || qs != m->active_occlusion_qs) {
        return X3D_ERR_VALIDATION;
    }
    if (index >= qs->count) return X3D_ERR_INVALID_ARG;

    [m->render_enc setVisibilityResultMode:MTLVisibilityResultModeDisabled offset:0];
    return X3D_OK;
}

static X3dStatus x3d_mtl_draw(X3dDevice *dev, uint32_t vertex_count, uint32_t instance_count,
                              uint32_t first_vertex, uint32_t first_instance)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc || !m->bound_rpipe) return X3D_ERR_VALIDATION;
    if (vertex_count == 0u || instance_count == 0u) return X3D_OK;

    m->stats.draw_calls++;
    if (m->scissor_empty) return X3D_OK;

    [m->render_enc drawPrimitives:m->bound_rpipe->prim_type
                      vertexStart:first_vertex
                      vertexCount:vertex_count
                    instanceCount:instance_count
                     baseInstance:first_instance];
    return X3D_OK;
}

static X3dStatus x3d_mtl_draw_indexed(X3dDevice *dev, uint32_t index_count, uint32_t instance_count,
                                      uint32_t first_index, int32_t base_vertex, uint32_t first_instance)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc || !m->bound_rpipe || !m->bound_ibuf) return X3D_ERR_VALIDATION;
    if (index_count == 0u || instance_count == 0u) return X3D_OK;

    uint64_t elem_bytes = (m->bound_ifmt == X3D_INDEX_UINT32) ? 4ULL : 2ULL;
    uint64_t byte_off = m->bound_ibuf_offset + (uint64_t)first_index * elem_bytes;
    if (byte_off + (uint64_t)index_count * elem_bytes > m->bound_ibuf->byte_size) {
        return X3D_ERR_INVALID_ARG;
    }

    m->stats.draw_calls++;
    if (m->scissor_empty) return X3D_OK;

    MTLIndexType idx_type = (m->bound_ifmt == X3D_INDEX_UINT32) ? MTLIndexTypeUInt32 : MTLIndexTypeUInt16;
    [m->render_enc drawIndexedPrimitives:m->bound_rpipe->prim_type
                              indexCount:index_count
                               indexType:idx_type
                             indexBuffer:m->bound_ibuf->mtl_buf
                       indexBufferOffset:(NSUInteger)byte_off
                           instanceCount:instance_count
                              baseVertex:base_vertex
                            baseInstance:first_instance];
    return X3D_OK;
}

static X3dStatus x3d_mtl_end_render_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->render_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        [m->render_enc endEncoding];
        m->render_enc = nil;
        m->bound_rpipe = NULL;
        m->bound_ibuf = NULL;
        m->active_occlusion_qs = NULL;
    }
    return X3D_OK;
}

/* =========================================================================
 * Compute Pass
 * ========================================================================= */

static X3dStatus x3d_mtl_begin_compute_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->in_commands || !m->cmd_buf || m->render_enc || m->compute_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        x3d_mtl_end_blit(m);
        m->compute_enc = [m->cmd_buf computeCommandEncoder];
        if (!m->compute_enc) return X3D_ERR_BACKEND;
        m->cmd_has_work = true;
        m->bound_cpipe = NULL;
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_compute_pipeline(X3dDevice *dev, X3dComputePipeline *pipe)
{
    if (!dev || !dev->impl || !pipe || !pipe->pso) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->compute_enc) return X3D_ERR_VALIDATION;

    [m->compute_enc setComputePipelineState:pipe->pso];
    m->bound_cpipe = pipe;
    return X3D_OK;
}

static X3dStatus x3d_mtl_set_compute_resources(X3dDevice *dev, const X3dResourceBindings *bindings)
{
    if (!dev || !dev->impl || !bindings) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->compute_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        if (bindings->inline_uniform_bytes > 0u && bindings->inline_uniform_data) {
            m->stats.ring_bytes_uploaded += bindings->inline_uniform_bytes;
            if (bindings->inline_uniform_bytes <= X3D_MTL_INLINE_MAX_BYTES) {
                [m->compute_enc setBytes:bindings->inline_uniform_data
                                  length:bindings->inline_uniform_bytes
                                 atIndex:0];
            } else {
                id<MTLBuffer> rbuf = nil;
                size_t roff = 0u;
                uint8_t *rptr = NULL;
                X3dStatus st = x3d_mtl_ring_alloc(dev, bindings->inline_uniform_bytes, X3D_MTL_RING_ALIGN,
                                                  &rbuf, &roff, &rptr);
                if (st != X3D_OK) return st;
                memcpy(rptr, bindings->inline_uniform_data, bindings->inline_uniform_bytes);
                [m->compute_enc setBuffer:rbuf offset:roff atIndex:0];
            }
        }

        for (uint32_t i = 0u; i < bindings->buffer_count; ++i) {
            const X3dBufferBinding *bb = &bindings->buffers[i];
            if (!bb->buffer || !bb->buffer->mtl_buf) continue;
            uint32_t mtl_idx = 1u + bb->group * 8u + bb->binding;
            if (mtl_idx >= X3D_MTL_MAX_BUFFER_SLOTS) return X3D_ERR_LIMIT;
            [m->compute_enc setBuffer:bb->buffer->mtl_buf offset:(NSUInteger)bb->offset atIndex:mtl_idx];
        }

        for (uint32_t i = 0u; i < bindings->texture_count; ++i) {
            const X3dTextureBinding *tb = &bindings->textures[i];
            if (tb->texture && tb->texture->mtl_tex) {
                id<MTLTexture> mt = x3d_mtl_resolve_tex_view(tb->texture, tb->base_mip, tb->mip_count,
                                                             tb->base_layer, tb->layer_count);
                [m->compute_enc setTexture:mt atIndex:tb->texture_slot];
            }
            id<MTLSamplerState> ms = (tb->sampler && tb->sampler->mtl_smp)
                                         ? tb->sampler->mtl_smp : m->smp_linear_clamp;
            if (ms && tb->sampler_slot < 16u) {
                [m->compute_enc setSamplerState:ms atIndex:tb->sampler_slot];
            }
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_dispatch_workgroups(X3dDevice *dev, uint32_t x, uint32_t y, uint32_t z)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->compute_enc || !m->bound_cpipe) return X3D_ERR_VALIDATION;
    if (x == 0u || y == 0u || z == 0u) return X3D_OK;

    NSUInteger wx = m->bound_cpipe->workgroup_size[0] ? m->bound_cpipe->workgroup_size[0] : 1u;
    NSUInteger wy = m->bound_cpipe->workgroup_size[1] ? m->bound_cpipe->workgroup_size[1] : 1u;
    NSUInteger wz = m->bound_cpipe->workgroup_size[2] ? m->bound_cpipe->workgroup_size[2] : 1u;
    NSUInteger max_threads = m->bound_cpipe->pso.maxTotalThreadsPerThreadgroup;
    if (wx * wy * wz > max_threads && max_threads > 0u) {
        if (wx > max_threads) wx = max_threads;
        while (wx * wy > max_threads && wy > 1u) wy >>= 1u;
        while (wx * wy * wz > max_threads && wz > 1u) wz >>= 1u;
    }

    m->stats.compute_dispatches++;
    [m->compute_enc dispatchThreadgroups:MTLSizeMake(x, y, z)
                   threadsPerThreadgroup:MTLSizeMake(wx, wy, wz)];
    return X3D_OK;
}

static X3dStatus x3d_mtl_end_compute_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->compute_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        [m->compute_enc endEncoding];
        m->compute_enc = nil;
        m->bound_cpipe = NULL;
    }
    return X3D_OK;
}

/* =========================================================================
 * Transfers, Scaled/Flipped Blit, Timestamps & Submission
 * ========================================================================= */

static X3dStatus x3d_mtl_copy_buffer_to_buffer(X3dDevice *dev, X3dBuffer *src, uint64_t src_off,
                                               X3dBuffer *dst, uint64_t dst_off, uint64_t bytes)
{
    if (!dev || !dev->impl || !src || !dst || !src->mtl_buf || !dst->mtl_buf) return X3D_ERR_INVALID_ARG;
    if (src_off > src->byte_size || bytes > src->byte_size - src_off) return X3D_ERR_INVALID_ARG;
    if (dst_off > dst->byte_size || bytes > dst->byte_size - dst_off) return X3D_ERR_INVALID_ARG;
    if (bytes == 0u) return X3D_OK;

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (m->render_enc || m->compute_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        if (m->in_commands && m->cmd_buf) {
            id<MTLBlitCommandEncoder> blit = x3d_mtl_ensure_blit(m);
            if (!blit) return X3D_ERR_BACKEND;
            [blit copyFromBuffer:src->mtl_buf
                    sourceOffset:(NSUInteger)src_off
                        toBuffer:dst->mtl_buf
               destinationOffset:(NSUInteger)dst_off
                            size:(NSUInteger)bytes];
        } else {
            id<MTLCommandBuffer> cb = [m->queue commandBuffer];
            id<MTLBlitCommandEncoder> blit = [cb blitCommandEncoder];
            if (!cb || !blit) return X3D_ERR_BACKEND;
            [blit copyFromBuffer:src->mtl_buf
                    sourceOffset:(NSUInteger)src_off
                        toBuffer:dst->mtl_buf
               destinationOffset:(NSUInteger)dst_off
                            size:(NSUInteger)bytes];
            [blit endEncoding];
            [cb commit];
            [cb waitUntilCompleted];
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_copy_texture_to_texture(X3dDevice *dev,
                                                 X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                                                 uint32_t sx, uint32_t sy, uint32_t sz,
                                                 X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                                                 uint32_t dx, uint32_t dy, uint32_t dz,
                                                 uint32_t w, uint32_t h, uint32_t d)
{
    if (!dev || !dev->impl || !src || !dst || !src->mtl_tex || !dst->mtl_tex) return X3D_ERR_INVALID_ARG;
    if (src_mip >= src->desc.mip_level_count || dst_mip >= dst->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (w == 0u || h == 0u || d == 0u) return X3D_OK;

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (m->render_enc || m->compute_enc) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        id<MTLCommandBuffer> transient_cb = nil;
        id<MTLBlitCommandEncoder> blit = nil;
        if (m->in_commands && m->cmd_buf) {
            blit = x3d_mtl_ensure_blit(m);
        } else {
            transient_cb = [m->queue commandBuffer];
            blit = [transient_cb blitCommandEncoder];
        }
        if (!blit) return X3D_ERR_BACKEND;

        if (src->desc.dim == X3D_TEX_DIM_RHI_3D && dst->desc.dim == X3D_TEX_DIM_RHI_3D) {
            [blit copyFromTexture:src->mtl_tex
                      sourceSlice:0
                      sourceLevel:src_mip
                     sourceOrigin:MTLOriginMake(sx, sy, sz + src_slice)
                       sourceSize:MTLSizeMake(w, h, d)
                        toTexture:dst->mtl_tex
                 destinationSlice:0
                 destinationLevel:dst_mip
                destinationOrigin:MTLOriginMake(dx, dy, dz + dst_slice)];
        } else {
            for (uint32_t layer = 0u; layer < d; ++layer) {
                uint32_t s_sl = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? 0u : (src_slice + sz + layer);
                uint32_t s_z  = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? (src_slice + sz + layer) : 0u;
                uint32_t d_sl = (dst->desc.dim == X3D_TEX_DIM_RHI_3D) ? 0u : (dst_slice + dz + layer);
                uint32_t d_z  = (dst->desc.dim == X3D_TEX_DIM_RHI_3D) ? (dst_slice + dz + layer) : 0u;
                [blit copyFromTexture:src->mtl_tex
                          sourceSlice:s_sl
                          sourceLevel:src_mip
                         sourceOrigin:MTLOriginMake(sx, sy, s_z)
                           sourceSize:MTLSizeMake(w, h, 1)
                            toTexture:dst->mtl_tex
                     destinationSlice:d_sl
                     destinationLevel:dst_mip
                    destinationOrigin:MTLOriginMake(dx, dy, d_z)];
            }
        }

        if (transient_cb) {
            [blit endEncoding];
            [transient_cb commit];
            [transient_cb waitUntilCompleted];
        }
    }
    return X3D_OK;
}

static id<MTLRenderPipelineState> x3d_mtl_get_blit_pso(X3dMetalImpl *m, MTLPixelFormat dst_fmt, bool msaa_src)
{
    for (uint32_t i = 0u; i < X3D_MTL_BLIT_PSO_CAP; ++i) {
        if (m->blit_psos[i].occupied &&
            m->blit_psos[i].dst_fmt == dst_fmt &&
            m->blit_psos[i].msaa_src == msaa_src) {
            return m->blit_psos[i].pso;
        }
    }

    if (!m->blit_lib) {
        NSString *ns_src = [NSString stringWithUTF8String:k_x3d_mtl_blit_msl];
        NSError *err = nil;
        m->blit_lib = [m->device newLibraryWithSource:ns_src options:nil error:&err];
        if (!m->blit_lib) return nil;
        m->blit_vs = [m->blit_lib newFunctionWithName:@"x3d_blit_vs"];
        m->blit_fs = [m->blit_lib newFunctionWithName:@"x3d_blit_fs"];
        m->blit_msaa_fs = [m->blit_lib newFunctionWithName:@"x3d_blit_msaa_fs"];
    }
    id<MTLFunction> fs = msaa_src ? m->blit_msaa_fs : m->blit_fs;
    if (!m->blit_vs || !fs) return nil;

    MTLRenderPipelineDescriptor *rpd = [[MTLRenderPipelineDescriptor alloc] init];
    rpd.vertexFunction = m->blit_vs;
    rpd.fragmentFunction = fs;
    rpd.colorAttachments[0].pixelFormat = dst_fmt;
    NSError *err = nil;
    id<MTLRenderPipelineState> pso = [m->device newRenderPipelineStateWithDescriptor:rpd error:&err];
    if (!pso) return nil;

    for (uint32_t i = 0u; i < X3D_MTL_BLIT_PSO_CAP; ++i) {
        if (!m->blit_psos[i].occupied) {
            m->blit_psos[i].occupied = true;
            m->blit_psos[i].dst_fmt = dst_fmt;
            m->blit_psos[i].msaa_src = msaa_src;
            m->blit_psos[i].pso = pso;
            break;
        }
    }
    return pso;
}

static X3dStatus x3d_mtl_blit_texture(X3dDevice *dev,
                                      X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                                      int32_t sx0, int32_t sy0, int32_t sx1, int32_t sy1,
                                      X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                                      int32_t dx0, int32_t dy0, int32_t dx1, int32_t dy1,
                                      X3dFilterMode filter)
{
    if (!dev || !dev->impl || !src || !dst || !src->mtl_tex || !dst->mtl_tex) return X3D_ERR_INVALID_ARG;
    if (src_mip >= src->desc.mip_level_count || dst_mip >= dst->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (dst->desc.sample_count > 1u) return X3D_ERR_UNSUPPORTED;

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (m->render_enc || m->compute_enc) return X3D_ERR_VALIDATION;

    if (dx0 == dx1 || dy0 == dy1 || sx0 == sx1 || sy0 == sy1) return X3D_OK;

    /* Normalize destination min/max while preserving exact mirror correspondence with source. */
    if (dx0 > dx1) {
        int32_t td = dx0; dx0 = dx1; dx1 = td;
        int32_t ts = sx0; sx0 = sx1; sx1 = ts;
    }
    if (dy0 > dy1) {
        int32_t td = dy0; dy0 = dy1; dy1 = td;
        int32_t ts = sy0; sy0 = sy1; sy1 = ts;
    }

    uint32_t src_w = x3d_mtl_mip_dim(src->desc.width, src_mip);
    uint32_t src_h = x3d_mtl_mip_dim(src->desc.height, src_mip);
    uint32_t dst_w = x3d_mtl_mip_dim(dst->desc.width, dst_mip);
    uint32_t dst_h = x3d_mtl_mip_dim(dst->desc.height, dst_mip);

    /* Fast path: 1:1 unflipped same-format single-sample DMA copy via MTLBlitCommandEncoder */
    if (sx0 >= 0 && sy0 >= 0 && dx0 >= 0 && dy0 >= 0 &&
        sx1 > sx0 && sy1 > sy0 &&
        (sx1 - sx0) == (dx1 - dx0) && (sy1 - sy0) == (dy1 - dy0) &&
        (uint32_t)sx1 <= src_w && (uint32_t)sy1 <= src_h &&
        (uint32_t)dx1 <= dst_w && (uint32_t)dy1 <= dst_h &&
        src->mtl_fmt == dst->mtl_fmt &&
        src->desc.sample_count == 1u && dst->desc.sample_count == 1u) {
        return x3d_mtl_copy_texture_to_texture(dev,
                                               src, src_mip, src_slice, (uint32_t)sx0, (uint32_t)sy0, 0u,
                                               dst, dst_mip, dst_slice, (uint32_t)dx0, (uint32_t)dy0, 0u,
                                               (uint32_t)(dx1 - dx0), (uint32_t)(dy1 - dy0), 1u);
    }

    if (!x3d_mtl_fmt_is_color_renderable(dst->desc.format)) {
        return X3D_ERR_UNSUPPORTED;
    }

    @autoreleasepool {
        x3d_mtl_end_blit(m);

        bool msaa_src = (src->desc.sample_count > 1u);
        id<MTLRenderPipelineState> pso = x3d_mtl_get_blit_pso(m, dst->mtl_fmt, msaa_src);
        if (!pso) return X3D_ERR_BACKEND;

        id<MTLTexture> src_view = src->mtl_tex;
        if (!msaa_src && (src->desc.mip_level_count > 1u ||
                          src->desc.dim == X3D_TEX_DIM_RHI_CUBE ||
                          src->desc.dim == X3D_TEX_DIM_RHI_2D_ARRAY)) {
            src_view = [src->mtl_tex newTextureViewWithPixelFormat:src->mtl_fmt
                                                       textureType:MTLTextureType2D
                                                            levels:NSMakeRange(src_mip, 1)
                                                            slices:NSMakeRange(src_slice, 1)];
            if (!src_view) return X3D_ERR_BACKEND;
        }

        id<MTLCommandBuffer> transient_cb = nil;
        id<MTLCommandBuffer> cb = m->in_commands ? m->cmd_buf : nil;
        if (!cb) {
            transient_cb = [m->queue commandBuffer];
            cb = transient_cb;
        }
        if (!cb) return X3D_ERR_BACKEND;

        bool full_dst = (dx0 <= 0 && dy0 <= 0 && dx1 >= (int32_t)dst_w && dy1 >= (int32_t)dst_h);
        MTLRenderPassDescriptor *rpd = [MTLRenderPassDescriptor renderPassDescriptor];
        MTLRenderPassColorAttachmentDescriptor *ca = rpd.colorAttachments[0];
        ca.texture = dst->mtl_tex;
        ca.level = dst_mip;
        if (dst->desc.dim == X3D_TEX_DIM_RHI_3D) {
            ca.depthPlane = dst_slice;
            ca.slice = 0u;
        } else {
            ca.slice = dst_slice;
        }
        ca.loadAction = full_dst ? MTLLoadActionDontCare : MTLLoadActionLoad;
        ca.storeAction = MTLStoreActionStore;

        id<MTLRenderCommandEncoder> enc = [cb renderCommandEncoderWithDescriptor:rpd];
        if (!enc) return X3D_ERR_BACKEND;
        if (m->in_commands) m->cmd_has_work = true;

        MTLViewport vp = { 0.0, 0.0, (double)dst_w, (double)dst_h, 0.0, 1.0 };
        [enc setViewport:vp];

        X3dMtlBlitParams bp;
        bp.dst_ndc[0] = ((float)dx0 / (float)dst_w) * 2.0f - 1.0f;
        bp.dst_ndc[1] = 1.0f - ((float)dy0 / (float)dst_h) * 2.0f;
        bp.dst_ndc[2] = ((float)dx1 / (float)dst_w) * 2.0f - 1.0f;
        bp.dst_ndc[3] = 1.0f - ((float)dy1 / (float)dst_h) * 2.0f;
        bp.src_uv[0]  = (float)sx0 / (float)src_w;
        bp.src_uv[1]  = (float)sy0 / (float)src_h;
        bp.src_uv[2]  = (float)sx1 / (float)src_w;
        bp.src_uv[3]  = (float)sy1 / (float)src_h;

        [enc setRenderPipelineState:pso];
        [enc setVertexBytes:&bp length:sizeof(bp) atIndex:0];
        [enc setFragmentTexture:src_view atIndex:0];
        if (!msaa_src) {
            id<MTLSamplerState> smp = (filter == X3D_FILTER_LINEAR) ? m->smp_linear_clamp : m->smp_nearest_clamp;
            [enc setFragmentSamplerState:smp atIndex:0];
        }
        [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
        [enc endEncoding];

        if (transient_cb) {
            [transient_cb commit];
            [transient_cb waitUntilCompleted];
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_write_timestamp(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    if (qs->type != X3D_QUERY_TIMESTAMP || index >= qs->count || !qs->counter_buf) return X3D_ERR_INVALID_ARG;

    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->in_commands || !m->cmd_buf) return X3D_ERR_VALIDATION;

    if (qs->cpu_ts_fallback) {
        qs->cpu_ts_fallback[index] = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    }

    @autoreleasepool {
        if (m->render_enc) {
            if (m->ts_draw_boundary) {
                [m->render_enc sampleCountersInBuffer:qs->counter_buf
                                        atSampleIndex:index
                                          withBarrier:YES];
            }
            return X3D_OK;
        }
        if (m->compute_enc) {
            if (m->ts_dispatch_boundary) {
                [m->compute_enc sampleCountersInBuffer:qs->counter_buf
                                         atSampleIndex:index
                                           withBarrier:YES];
            }
            return X3D_OK;
        }

        if (m->ts_blit_boundary) {
            id<MTLBlitCommandEncoder> blit = x3d_mtl_ensure_blit(m);
            if (blit) {
                [blit sampleCountersInBuffer:qs->counter_buf atSampleIndex:index withBarrier:YES];
            }
            return X3D_OK;
        }

        if (m->ts_stage_boundary && m->ts_dummy_buf) {
            x3d_mtl_end_blit(m);
            MTLBlitPassDescriptor *bpd = [MTLBlitPassDescriptor blitPassDescriptor];
            bpd.sampleBufferAttachments[0].sampleBuffer = qs->counter_buf;
            bpd.sampleBufferAttachments[0].startOfEncoderSampleIndex = index;
            bpd.sampleBufferAttachments[0].endOfEncoderSampleIndex = MTLCounterDontSample;
            id<MTLBlitCommandEncoder> enc = [m->cmd_buf blitCommandEncoderWithDescriptor:bpd];
            if (enc) {
                [enc fillBuffer:m->ts_dummy_buf range:NSMakeRange(0, 4) value:0];
                [enc endEncoding];
                m->cmd_has_work = true;
            }
        }
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_submit_commands(X3dDevice *dev, bool wait_for_completion)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;
    if (!m->in_commands || !m->cmd_buf) return X3D_ERR_VALIDATION;

    @autoreleasepool {
        x3d_mtl_end_blit(m);
        if (m->render_enc) {
            [m->render_enc endEncoding];
            m->render_enc = nil;
            m->bound_rpipe = NULL;
            m->active_occlusion_qs = NULL;
        }
        if (m->compute_enc) {
            [m->compute_enc endEncoding];
            m->compute_enc = nil;
            m->bound_cpipe = NULL;
        }

        id<MTLCommandBuffer> cb = m->cmd_buf;
        m->cmd_buf = nil;
        m->in_commands = false;
        m->cmd_has_work = false;

        [cb commit];
        X3dMtlRingSlot *slot = &m->ring_slots[m->ring_frame];
        if (wait_for_completion) {
            [cb waitUntilCompleted];
            slot->inflight_cmd = nil;
            m->last_cmd_buf = nil;
        } else {
            slot->inflight_cmd = cb;
            m->last_cmd_buf = cb;
        }
        m->ring_frame = (m->ring_frame + 1u) % X3D_MTL_RING_FRAMES;
    }
    return X3D_OK;
}

static X3dStatus x3d_mtl_wait_idle(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dMetalImpl *m = (X3dMetalImpl *)dev->impl;

    @autoreleasepool {
        if (m->last_cmd_buf) {
            [m->last_cmd_buf waitUntilCompleted];
            m->last_cmd_buf = nil;
        }
        for (uint32_t i = 0u; i < X3D_MTL_RING_FRAMES; ++i) {
            if (m->ring_slots[i].inflight_cmd) {
                [m->ring_slots[i].inflight_cmd waitUntilCompleted];
                m->ring_slots[i].inflight_cmd = nil;
            }
        }
    }
    return X3D_OK;
}

/* =========================================================================
 * Vtable & Public Device Constructor
 * ========================================================================= */

static const X3dDeviceOps k_x3d_metal_ops = {
    .destroy                   = x3d_mtl_destroy,
    .get_caps                  = x3d_mtl_get_caps,
    .get_stats                 = x3d_mtl_get_stats,
    .reset_stats               = x3d_mtl_reset_stats,
    .create_buffer             = x3d_mtl_create_buffer,
    .destroy_buffer            = x3d_mtl_destroy_buffer,
    .write_buffer              = x3d_mtl_write_buffer,
    .read_buffer               = x3d_mtl_read_buffer,
    .create_texture            = x3d_mtl_create_texture,
    .destroy_texture           = x3d_mtl_destroy_texture,
    .write_texture             = x3d_mtl_write_texture,
    .read_texture              = x3d_mtl_read_texture,
    .generate_mipmaps          = x3d_mtl_generate_mipmaps,
    .export_surface            = x3d_mtl_export_surface,
    .import_surface            = x3d_mtl_import_surface,
    .create_sampler            = x3d_mtl_create_sampler,
    .destroy_sampler           = x3d_mtl_destroy_sampler,
    .create_shader_from_source = x3d_mtl_create_shader_from_source,
    .destroy_shader            = x3d_mtl_destroy_shader,
    .create_render_pipeline    = x3d_mtl_create_render_pipeline,
    .destroy_render_pipeline   = x3d_mtl_destroy_render_pipeline,
    .create_compute_pipeline   = x3d_mtl_create_compute_pipeline,
    .destroy_compute_pipeline  = x3d_mtl_destroy_compute_pipeline,
    .create_query_set          = x3d_mtl_create_query_set,
    .destroy_query_set         = x3d_mtl_destroy_query_set,
    .read_query_results        = x3d_mtl_read_query_results,
    .begin_commands            = x3d_mtl_begin_commands,
    .begin_render_pass         = x3d_mtl_begin_render_pass,
    .set_render_pipeline       = x3d_mtl_set_render_pipeline,
    .set_viewport              = x3d_mtl_set_viewport,
    .set_scissor               = x3d_mtl_set_scissor,
    .set_blend_constant        = x3d_mtl_set_blend_constant,
    .set_stencil_reference     = x3d_mtl_set_stencil_reference,
    .set_vertex_buffer         = x3d_mtl_set_vertex_buffer,
    .set_index_buffer          = x3d_mtl_set_index_buffer,
    .set_render_resources      = x3d_mtl_set_render_resources,
    .begin_query               = x3d_mtl_begin_query,
    .end_query                 = x3d_mtl_end_query,
    .draw                      = x3d_mtl_draw,
    .draw_indexed              = x3d_mtl_draw_indexed,
    .end_render_pass           = x3d_mtl_end_render_pass,
    .begin_compute_pass        = x3d_mtl_begin_compute_pass,
    .set_compute_pipeline      = x3d_mtl_set_compute_pipeline,
    .set_compute_resources     = x3d_mtl_set_compute_resources,
    .dispatch_workgroups       = x3d_mtl_dispatch_workgroups,
    .end_compute_pass          = x3d_mtl_end_compute_pass,
    .copy_buffer_to_buffer     = x3d_mtl_copy_buffer_to_buffer,
    .copy_texture_to_texture   = x3d_mtl_copy_texture_to_texture,
    .blit_texture              = x3d_mtl_blit_texture,
    .write_timestamp           = x3d_mtl_write_timestamp,
    .submit_commands           = x3d_mtl_submit_commands,
    .wait_idle                 = x3d_mtl_wait_idle
};

X3dStatus x3d_metal_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    if (!out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;

    X3dAllocator alloc = (cfg && cfg->allocator.alloc && cfg->allocator.free_fn)
                             ? cfg->allocator
                             : x3d_default_allocator();

    X3dDevice *dev = (X3dDevice *)x3d_calloc(&alloc, 1u, sizeof(X3dDevice));
    if (!dev) return X3D_ERR_NOMEM;

    X3dMetalImpl *m = (X3dMetalImpl *)x3d_calloc(&alloc, 1u, sizeof(X3dMetalImpl));
    if (!m) {
        x3d_free(&alloc, dev, sizeof(X3dDevice));
        return X3D_ERR_NOMEM;
    }

    dev->abi_version = X3D_ABI_VERSION;
    dev->kind = X3D_BACKEND_METAL;
    dev->alloc = alloc;
    dev->ops = &k_x3d_metal_ops;
    dev->impl = m;
    m->enable_validation = (cfg && cfg->enable_validation);

    @autoreleasepool {
        if (cfg && cfg->native_device) {
            m->device = (__bridge id<MTLDevice>)cfg->native_device;
        } else {
            m->device = MTLCreateSystemDefaultDevice();
        }
        if (!m->device) {
            x3d_mtl_destroy(dev);
            return X3D_ERR_UNSUPPORTED;
        }

        m->queue = [m->device newCommandQueue];
        if (!m->queue) {
            x3d_mtl_destroy(dev);
            return X3D_ERR_BACKEND;
        }

        MTLSamplerDescriptor *sd = [[MTLSamplerDescriptor alloc] init];
        sd.sAddressMode = MTLSamplerAddressModeClampToEdge;
        sd.tAddressMode = MTLSamplerAddressModeClampToEdge;
        sd.rAddressMode = MTLSamplerAddressModeClampToEdge;
        sd.minFilter = MTLSamplerMinMagFilterLinear;
        sd.magFilter = MTLSamplerMinMagFilterLinear;
        sd.mipFilter = MTLSamplerMipFilterNotMipmapped;
        m->smp_linear_clamp = [m->device newSamplerStateWithDescriptor:sd];

        sd.minFilter = MTLSamplerMinMagFilterNearest;
        sd.magFilter = MTLSamplerMinMagFilterNearest;
        m->smp_nearest_clamp = [m->device newSamplerStateWithDescriptor:sd];

        MTLDepthStencilDescriptor *dsd = [[MTLDepthStencilDescriptor alloc] init];
        dsd.depthCompareFunction = MTLCompareFunctionAlways;
        dsd.depthWriteEnabled = NO;
        m->dss_noop = [m->device newDepthStencilStateWithDescriptor:dsd];

        if (!m->smp_linear_clamp || !m->smp_nearest_clamp || !m->dss_noop) {
            x3d_mtl_destroy(dev);
            return X3D_ERR_BACKEND;
        }

        /* Pre-allocate initial 4 MiB ring buffer chunk in slot 0 */
        X3dStatus rst = x3d_mtl_ring_push_chunk(dev, &m->ring_slots[0], X3D_MTL_RING_DEFAULT_SIZE);
        if (rst != X3D_OK) {
            x3d_mtl_destroy(dev);
            return rst;
        }

        /* Detect hardware timestamp counter support */
        m->ts_stage_boundary = [m->device supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary] ? true : false;
        m->ts_draw_boundary = [m->device supportsCounterSampling:MTLCounterSamplingPointAtDrawBoundary] ? true : false;
        m->ts_dispatch_boundary = [m->device supportsCounterSampling:MTLCounterSamplingPointAtDispatchBoundary] ? true : false;
        m->ts_blit_boundary = [m->device supportsCounterSampling:MTLCounterSamplingPointAtBlitBoundary] ? true : false;
        if (m->ts_stage_boundary || m->ts_blit_boundary || m->ts_draw_boundary || m->ts_dispatch_boundary) {
            for (id<MTLCounterSet> cs in m->device.counterSets) {
                if ([cs.name isEqualToString:MTLCommonCounterSetTimestamp]) {
                    m->ts_counter_set = cs;
                    break;
                }
            }
            if (m->ts_counter_set) {
                m->ts_dummy_buf = [m->device newBufferWithLength:16 options:MTLResourceStorageModeShared];
            }
        }

        /* Populate X3dDeviceCaps */
        X3dDeviceCaps *c = &m->caps;
        c->backend = X3D_BACKEND_METAL;
        snprintf(c->vendor_name, sizeof(c->vendor_name), "%s", "Apple");
        const char *dname = m->device.name ? [m->device.name UTF8String] : NULL;
        snprintf(c->renderer_name, sizeof(c->renderer_name), "%s", dname ? dname : "Apple Metal GPU");
        bool has_mtl3 = false;
        if (@available(macOS 13.0, *)) {
            has_mtl3 = [m->device supportsFamily:MTLGPUFamilyMetal3] ? true : false;
        }
        snprintf(c->api_version, sizeof(c->api_version), "%s", has_mtl3 ? "Metal 3.0" : "Metal 2.4");

        c->max_texture_2d = 16384u;
        c->max_texture_3d = 2048u;
        c->max_texture_cube = 16384u;
        c->max_array_layers = 2048u;
        c->max_color_attachments = 8u;
        c->max_vertex_attribs = 16u;
        c->max_vertex_buffers = 16u;
        c->max_uniform_block_bytes = 65536u;
        c->max_storage_buffer_bytes = 128ULL * 1024ULL * 1024ULL;
        c->max_compute_workgroup_size[0] = 1024u;
        c->max_compute_workgroup_size[1] = 1024u;
        c->max_compute_workgroup_size[2] = 64u;
        c->max_compute_invocations = 1024u;
        c->max_compute_shared_bytes = 32768u;
        c->max_anisotropy = 16.0f;
        c->supports_compute = true;
        c->supports_float32_filterable = true;
        c->supports_float_color_attachment = true;
        c->supports_depth24_stencil8 = true;
        c->supports_depth32f_stencil8 = true;
        c->supports_msaa_4x = [m->device supportsTextureSampleCount:4] ? true : false;
        c->supports_timestamp_query = (m->ts_counter_set != nil);
        c->supports_bc_compression = m->device.supportsBCTextureCompression ? true : false;
        c->supports_etc2_compression = [m->device supportsFamily:MTLGPUFamilyApple1] ? true : false;
        c->supports_astc_compression = [m->device supportsFamily:MTLGPUFamilyApple2] ? true : false;
        c->supports_iosurface = true;
        c->supports_dmabuf = false;
    }

    *out_dev = dev;
    return X3D_OK;
}
