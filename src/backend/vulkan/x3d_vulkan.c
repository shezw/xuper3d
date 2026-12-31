/* xuper3d | Vulkan 1.1+ Zero-SDK Dynamic Native RHI Backend | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */

#include "xuper3d/x3d_rhi.h"
#include "backend/vulkan/x3d_vulkan_defs.h"

#include <float.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif

/* Magic tag in X3dDeviceConfig::native_device ("VKMO") selecting direct
 * PFN_vkGetInstanceProcAddr injection via X3dDeviceConfig::native_display. */
#define X3D_VK_MOCK_DEVICE_MAGIC 0x564B4D4FULL

enum {
    X3D_VK_RING_FRAMES        = 3u,
    X3D_VK_RING_DEFAULT_BYTES = 4u * 1024u * 1024u,
    X3D_VK_SLAB_DEFAULT_BYTES = 8u * 1024u * 1024u,
    X3D_VK_DESC_POOL_MAX_SETS = 256u,
    X3D_VK_MAX_BINDING_SLOTS  = 64u,
    X3D_VK_XFB_BINDING_SLOT   = 28u,
    X3D_VK_INLINE_SUBRES_CAP  = 16u
};

/* =========================================================================
 * Suballocator, Resource, Cache & Per-Frame Ring Structures
 * ========================================================================= */

typedef struct {
    VkDeviceSize offset;
    VkDeviceSize size;
} X3dVkMemRange;

typedef struct {
    VkDeviceMemory memory;
    VkDeviceSize   size;
    uint32_t       mem_type;
    bool           is_linear;
    uint8_t       *mapped;
    X3dVkMemRange *free_list;
    uint32_t       free_count;
    uint32_t       free_cap;
} X3dVkMemBlock;

typedef struct {
    VkDeviceMemory memory;
    VkDeviceSize   offset;
    VkDeviceSize   size;
    uint8_t       *mapped;
    uint32_t       block_idx;
    uint32_t       mem_type;
    bool           dedicated;
} X3dVkAlloc;

struct X3dBuffer {
    VkBuffer   buffer;
    X3dVkAlloc alloc;
    uint64_t   byte_size;
    uint32_t   usage;
};

typedef struct {
    VkImageView     view;
    VkImageViewType view_type;
    VkFlags         aspect;
    uint32_t        base_mip;
    uint32_t        mip_count;
    uint32_t        base_layer;
    uint32_t        layer_count;
} X3dVkTexView;

struct X3dTexture {
    uint64_t       uid;
    VkImage        image;
    VkImageView    default_view;
    X3dVkAlloc     alloc;
    X3dTextureDesc desc;
    VkFormat       vk_fmt;
    VkFlags        full_aspect;
    VkFlags        sample_aspect;
    uint32_t       array_layers;
    uint32_t       total_subres;
    VkImageLayout  inline_layouts[X3D_VK_INLINE_SUBRES_CAP];
    VkImageLayout *subres_layouts;
    X3dVkTexView  *extra_views;
    uint32_t       extra_view_count;
    uint32_t       extra_view_cap;
    uint32_t       stride_bytes;
    bool           owns_image;
    bool           is_exportable;
    bool           pending_init;
};

struct X3dSampler {
    VkSampler      sampler;
    X3dSamplerDesc desc;
};

typedef struct {
    uint32_t       ref_count;
    VkShaderModule module;
    uint64_t       hash;
    char           entry_name[64];
    uint32_t       workgroup_size[3];
    uint64_t       declared_mask;
    uint8_t        binding_types[X3D_VK_MAX_BINDING_SLOTS]; /* 0 or (VkDescriptorType + 1) */
} X3dVkShaderMod;

struct X3dShader {
    X3dShaderStage  stage;
    X3dVkShaderMod *mod;
};

typedef struct {
    uint8_t slot_types[X3D_VK_MAX_BINDING_SLOTS]; /* 0 = absent, else (VkDescriptorType + 1) */
} X3dVkLayoutKey;

typedef struct {
    bool                  occupied;
    uint64_t              hash;
    X3dVkLayoutKey        key;
    VkDescriptorSetLayout set_layout;
    VkPipelineLayout      pipe_layout;
} X3dVkLayoutEntry;

typedef struct {
    uint8_t  color_count;
    uint8_t  samples;
    uint8_t  resolve_mask;
    uint8_t  has_ds;
    uint32_t color_fmts[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  color_load[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  color_store[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t ds_fmt;
    uint8_t  depth_load;
    uint8_t  depth_store;
    uint8_t  stencil_load;
    uint8_t  stencil_store;
} X3dVkRpKey;

typedef struct {
    bool         occupied;
    uint64_t     hash;
    X3dVkRpKey   key;
    VkRenderPass render_pass;
} X3dVkRpEntry;

enum {
    X3D_VK_MAX_FBO_ATTS = X3D_MAX_COLOR_ATTACHMENTS * 2 + 1
};

typedef struct {
    uint32_t    width;
    uint32_t    height;
    uint32_t    att_count;
    uint8_t     color_count;
    uint8_t     samples;
    uint8_t     resolve_mask;
    uint8_t     has_ds;
    uint32_t    att_fmts[X3D_VK_MAX_FBO_ATTS];
    VkImageView views[X3D_VK_MAX_FBO_ATTS];
    uint64_t    tex_uids[X3D_VK_MAX_FBO_ATTS];
} X3dVkFboKey;

typedef struct {
    bool          occupied;
    uint64_t      hash;
    X3dVkFboKey   key;
    VkFramebuffer framebuffer;
} X3dVkFboEntry;

typedef struct {
    uint64_t vs_hash;
    uint64_t fs_hash;
    uint64_t layout_hash;
    uint32_t vb_count;
    uint32_t va_count;
    uint32_t vb_strides[X3D_MAX_VERTEX_BUFFERS];
    uint8_t  vb_per_inst[X3D_MAX_VERTEX_BUFFERS];
    uint16_t va_loc[X3D_MAX_VERTEX_ATTRIBS];
    uint16_t va_slot[X3D_MAX_VERTEX_ATTRIBS];
    uint32_t va_offset[X3D_MAX_VERTEX_ATTRIBS];
    uint8_t  va_fmt[X3D_MAX_VERTEX_ATTRIBS];
    uint8_t  topology;
    uint8_t  cull_mode;
    uint8_t  front_face;
    uint8_t  depth_bias_en;
    float    depth_bias_const;
    float    depth_bias_slope;
    uint32_t ds_vk_fmt;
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
    uint32_t stencil_rmask;
    uint32_t stencil_wmask;
    uint8_t  samples;
    uint8_t  alpha_to_cov;
    uint8_t  resolve_mask;
    uint8_t  color_count;
    uint32_t color_vk_fmt[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  blend_en[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  c_src[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  c_dst[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  c_op[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  a_src[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  a_dst[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  a_op[X3D_MAX_COLOR_ATTACHMENTS];
    uint8_t  wmask[X3D_MAX_COLOR_ATTACHMENTS];
} X3dVkRpsoKey;

typedef struct {
    bool         occupied;
    uint64_t     hash;
    X3dVkRpsoKey key;
    VkPipeline   pipeline;
} X3dVkRpsoEntry;

typedef struct {
    bool       occupied;
    uint64_t   cs_hash;
    uint64_t   layout_hash;
    VkPipeline pipeline;
} X3dVkCpsoEntry;

struct X3dRenderPipeline {
    X3dVkShaderMod        *vs_mod;
    X3dVkShaderMod        *fs_mod;
    X3dVkRpsoKey           base_key;
    X3dVkLayoutKey         layout_key;
    uint64_t               layout_hash;
    VkDescriptorSetLayout  set_layout;
    VkPipelineLayout       pipe_layout;
    uint64_t               declared_mask;
    VkPipeline             default_pso;
};

struct X3dComputePipeline {
    X3dVkShaderMod        *cs_mod;
    X3dVkLayoutKey         layout_key;
    uint64_t               layout_hash;
    VkDescriptorSetLayout  set_layout;
    VkPipelineLayout       pipe_layout;
    uint64_t               declared_mask;
    VkPipeline             pso;
    uint32_t               workgroup_size[3];
};

enum {
    X3D_VK_QSTATE_UNINIT  = 0u,
    X3D_VK_QSTATE_RESET   = 1u,
    X3D_VK_QSTATE_WRITTEN = 2u
};

struct X3dQuerySet {
    X3dQueryType type;
    uint32_t     count;
    VkQueryPool  pool;
    uint8_t     *states;
    int32_t      active_idx;
    bool         needs_pass_reset;
};

typedef struct {
    VkBuffer       buffer;
    VkDeviceMemory memory;
    uint8_t       *ptr;
    VkDeviceSize   size;
} X3dVkRingChunk;

typedef struct {
    VkCommandPool     cmd_pool;
    VkCommandBuffer   cmd_buf;
    VkFence           fence;
    bool              fence_pending;
    X3dVkRingChunk   *ring_chunks;
    uint32_t          ring_count;
    uint32_t          ring_cap;
    uint32_t          cur_ring;
    VkDeviceSize      cur_offset;
    VkDescriptorPool *desc_pools;
    uint32_t          desc_pool_count;
    uint32_t          desc_pool_cap;
    uint32_t          cur_desc_pool;
} X3dVkFrameSlot;

typedef struct {
    bool              valid;
    VkBuffer          inline_ubo_buf;
    VkDeviceSize      inline_ubo_off;
    VkDeviceSize      inline_ubo_size;
    uint32_t          buffer_count;
    X3dBufferBinding  buffers[X3D_MAX_BIND_BUFFERS];
    uint32_t          texture_count;
    X3dTextureBinding textures[X3D_MAX_BIND_TEXTURES];
    X3dBuffer        *xfb_buffer;
    uint64_t          xfb_offset;
    uint64_t          xfb_size;
} X3dVkStagedBindings;

typedef struct {
    void                            *dl_handle;
    X3dVkProcs                       procs;
    VkInstance                       instance;
    VkPhysicalDevice                 phys_dev;
    VkDevice                         device;
    VkQueue                          queue;
    uint32_t                         queue_family;
    VkFlags                          queue_flags;
    uint32_t                         queue_ts_bits;
    uint32_t                         instance_api_version;
    VkPhysicalDeviceProperties       phys_props;
    VkPhysicalDeviceFeatures         phys_features;
    VkPhysicalDeviceFeatures         enabled_features;
    VkPhysicalDeviceMemoryProperties mem_props;
    X3dDeviceCaps                    caps;
    X3dDeviceStats                   stats;
    bool                             enable_validation;
    bool                             neg_viewport_y;
    bool                             has_ext_mem_fd;
    VkFlags                          ext_handle_type;
    VkFormat                         fmt_d24;
    VkFormat                         fmt_d24_s8;
    VkFormat                         fmt_s8;

    /* Device-local & host-visible slab suballocator */
    X3dVkMemBlock                   *mem_blocks;
    uint32_t                         mem_block_count;
    uint32_t                         mem_block_cap;

    /* Auxiliary one-shot transfer pool/cmd/fence when outside begin_commands */
    VkCommandPool                    aux_cmd_pool;
    VkCommandBuffer                  aux_cmd_buf;
    VkFence                          aux_fence;

    /* Driver pipeline cache + dummy fallback descriptors */
    VkPipelineCache                  pipeline_cache;
    X3dBuffer                       *dummy_buf;
    X3dTexture                      *dummy_tex;
    VkSampler                        smp_linear_clamp;
    VkSampler                        smp_nearest_clamp;

    /* Newly created textures awaiting initial UNDEFINED -> SHADER_READ transition */
    X3dTexture                     **pending_tex;
    uint32_t                         pending_tex_count;
    uint32_t                         pending_tex_cap;
    uint64_t                         next_tex_uid;

    /* Hash caches (all allocated strictly through dev->alloc) */
    X3dVkLayoutEntry                *layout_cache;
    uint32_t                         layout_cache_count;
    uint32_t                         layout_cache_cap;

    X3dVkRpEntry                    *rp_cache;
    uint32_t                         rp_cache_count;
    uint32_t                         rp_cache_cap;

    X3dVkFboEntry                   *fbo_cache;
    uint32_t                         fbo_cache_count;
    uint32_t                         fbo_cache_cap;

    X3dVkRpsoEntry                  *rpso_cache;
    uint32_t                         rpso_cache_count;
    uint32_t                         rpso_cache_cap;

    X3dVkCpsoEntry                  *cpso_cache;
    uint32_t                         cpso_cache_count;
    uint32_t                         cpso_cache_cap;

    /* Triple-buffered per-frame command, coherent ring & descriptor pool ring */
    X3dVkFrameSlot                   frames[X3D_VK_RING_FRAMES];
    uint32_t                         frame_idx;

    /* Active command encoding state */
    VkCommandBuffer                  active_cmd;
    bool                             in_commands;
    bool                             cmd_has_work;
    bool                             in_render_pass;
    bool                             in_compute_pass;
    bool                             scissor_empty;

    uint32_t                         pass_w;
    uint32_t                         pass_h;
    uint8_t                          pass_resolve_mask;
    uint32_t                         pass_color_count;
    X3dTexture                      *pass_color_tex[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t                         pass_color_mip[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t                         pass_color_layer[X3D_MAX_COLOR_ATTACHMENTS];
    X3dTexture                      *pass_resolve_tex[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t                         pass_resolve_mip[X3D_MAX_COLOR_ATTACHMENTS];
    uint32_t                         pass_resolve_layer[X3D_MAX_COLOR_ATTACHMENTS];
    X3dTexture                      *pass_ds_tex;
    uint32_t                         pass_ds_mip;
    uint32_t                         pass_ds_layer;
    X3dQuerySet                     *active_occlusion_qs;

    X3dRenderPipeline               *bound_rpipe;
    VkPipeline                       bound_vk_rpso;
    X3dComputePipeline              *bound_cpipe;
    X3dBuffer                       *bound_ibuf;
    uint64_t                         bound_ibuf_offset;
    X3dIndexFormat                   bound_ifmt;
    X3dVkStagedBindings              staged_gfx;
    uint64_t                         bound_gfx_layout_hash;
    X3dVkStagedBindings              staged_comp;
    uint64_t                         bound_comp_layout_hash;
} X3dVkImpl;
/* =========================================================================
 * Format, Aspect, Enum & Geometry Helpers
 * ========================================================================= */

_Static_assert(sizeof(void *) == sizeof(PFN_vkVoidFunction), "pointer size match");

#define X3D_VK_COPY_FN(dst, src_fn) do { \
    PFN_vkVoidFunction _fn = (src_fn);   \
    memcpy(&(dst), &_fn, sizeof(dst));   \
} while (0)

static uint32_t x3d_vk_mip_dim(uint32_t base, uint32_t mip)
{
    uint32_t v = base >> (mip < 31u ? mip : 31u);
    return v ? v : 1u;
}

static uint64_t x3d_vk_align_up(uint64_t val, uint64_t align)
{
    if (align <= 1ULL) return val;
    return (val + align - 1ULL) & ~(align - 1ULL);
}

static bool x3d_vk_fmt_is_compressed(X3dTextureFormat fmt, uint32_t *out_bw,
                                     uint32_t *out_bh, uint32_t *out_bbytes)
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

static VkFormat x3d_vk_map_format(const X3dVkImpl *vk, X3dTextureFormat fmt)
{
    switch (fmt) {
        case X3D_FMT_UNDEFINED:              return VK_FORMAT_UNDEFINED;
        case X3D_FMT_R8_UNORM:               return VK_FORMAT_R8_UNORM;
        case X3D_FMT_R8_SNORM:               return VK_FORMAT_R8_SNORM;
        case X3D_FMT_R8_UINT:                return VK_FORMAT_R8_UINT;
        case X3D_FMT_R8_SINT:                return VK_FORMAT_R8_SINT;
        case X3D_FMT_R16_UINT:               return VK_FORMAT_R16_UINT;
        case X3D_FMT_R16_SINT:               return VK_FORMAT_R16_SINT;
        case X3D_FMT_R16_FLOAT:              return VK_FORMAT_R16_SFLOAT;
        case X3D_FMT_RG8_UNORM:              return VK_FORMAT_R8G8_UNORM;
        case X3D_FMT_RG8_SNORM:              return VK_FORMAT_R8G8_SNORM;
        case X3D_FMT_RG8_UINT:               return VK_FORMAT_R8G8_UINT;
        case X3D_FMT_RG8_SINT:               return VK_FORMAT_R8G8_SINT;
        case X3D_FMT_R32_FLOAT:              return VK_FORMAT_R32_SFLOAT;
        case X3D_FMT_R32_UINT:               return VK_FORMAT_R32_UINT;
        case X3D_FMT_R32_SINT:               return VK_FORMAT_R32_SINT;
        case X3D_FMT_RG16_UINT:              return VK_FORMAT_R16G16_UINT;
        case X3D_FMT_RG16_SINT:              return VK_FORMAT_R16G16_SINT;
        case X3D_FMT_RG16_FLOAT:             return VK_FORMAT_R16G16_SFLOAT;
        case X3D_FMT_RGBA8_UNORM:            return VK_FORMAT_R8G8B8A8_UNORM;
        case X3D_FMT_RGBA8_UNORM_SRGB:       return VK_FORMAT_R8G8B8A8_SRGB;
        case X3D_FMT_RGBA8_SNORM:            return VK_FORMAT_R8G8B8A8_SNORM;
        case X3D_FMT_RGBA8_UINT:             return VK_FORMAT_R8G8B8A8_UINT;
        case X3D_FMT_RGBA8_SINT:             return VK_FORMAT_R8G8B8A8_SINT;
        case X3D_FMT_BGRA8_UNORM:            return VK_FORMAT_B8G8R8A8_UNORM;
        case X3D_FMT_BGRA8_UNORM_SRGB:       return VK_FORMAT_B8G8R8A8_SRGB;
        case X3D_FMT_RGB10A2_UNORM:          return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
        case X3D_FMT_RGB10A2_UINT:           return VK_FORMAT_A2B10G10R10_UINT_PACK32;
        case X3D_FMT_RG11B10_UFLOAT:         return VK_FORMAT_B10G11R11_UFLOAT_PACK32;
        case X3D_FMT_RGB9E5_UFLOAT:          return VK_FORMAT_E5B9G9R9_UFLOAT_PACK32;
        case X3D_FMT_RG32_FLOAT:             return VK_FORMAT_R32G32_SFLOAT;
        case X3D_FMT_RG32_UINT:              return VK_FORMAT_R32G32_UINT;
        case X3D_FMT_RG32_SINT:              return VK_FORMAT_R32G32_SINT;
        case X3D_FMT_RGBA16_UINT:            return VK_FORMAT_R16G16B16A16_UINT;
        case X3D_FMT_RGBA16_SINT:            return VK_FORMAT_R16G16B16A16_SINT;
        case X3D_FMT_RGBA16_FLOAT:           return VK_FORMAT_R16G16B16A16_SFLOAT;
        case X3D_FMT_RGBA32_FLOAT:           return VK_FORMAT_R32G32B32A32_SFLOAT;
        case X3D_FMT_RGBA32_UINT:            return VK_FORMAT_R32G32B32A32_UINT;
        case X3D_FMT_RGBA32_SINT:            return VK_FORMAT_R32G32B32A32_SINT;
        case X3D_FMT_DEPTH16_UNORM:          return VK_FORMAT_D16_UNORM;
        case X3D_FMT_DEPTH24_PLUS:           return vk->fmt_d24;
        case X3D_FMT_DEPTH24_PLUS_STENCIL8:  return vk->fmt_d24_s8;
        case X3D_FMT_DEPTH32_FLOAT:          return VK_FORMAT_D32_SFLOAT;
        case X3D_FMT_DEPTH32_FLOAT_STENCIL8: return VK_FORMAT_D32_SFLOAT_S8_UINT;
        case X3D_FMT_STENCIL8:               return vk->fmt_s8;
        case X3D_FMT_BC1_RGBA_UNORM:         return vk->caps.supports_bc_compression ? VK_FORMAT_BC1_RGBA_UNORM_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_BC1_RGBA_UNORM_SRGB:    return vk->caps.supports_bc_compression ? VK_FORMAT_BC1_RGBA_SRGB_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_BC2_RGBA_UNORM:         return vk->caps.supports_bc_compression ? VK_FORMAT_BC2_UNORM_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_BC3_RGBA_UNORM:         return vk->caps.supports_bc_compression ? VK_FORMAT_BC3_UNORM_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_BC7_RGBA_UNORM:         return vk->caps.supports_bc_compression ? VK_FORMAT_BC7_UNORM_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_ETC2_RGB8_UNORM:        return vk->caps.supports_etc2_compression ? VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_ETC2_RGB8_UNORM_SRGB:   return vk->caps.supports_etc2_compression ? VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_ETC2_RGBA8_UNORM:       return vk->caps.supports_etc2_compression ? VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_ETC2_RGBA8_UNORM_SRGB:  return vk->caps.supports_etc2_compression ? VK_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_ASTC_4X4_UNORM:         return vk->caps.supports_astc_compression ? VK_FORMAT_ASTC_4x4_UNORM_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_ASTC_4X4_UNORM_SRGB:    return vk->caps.supports_astc_compression ? VK_FORMAT_ASTC_4x4_SRGB_BLOCK : VK_FORMAT_UNDEFINED;
        case X3D_FMT_COUNT:                  return VK_FORMAT_UNDEFINED;
    }
    return VK_FORMAT_UNDEFINED;
}

static void x3d_vk_fmt_aspects(VkFormat fmt, VkFlags *out_full, VkFlags *out_sample)
{
    switch (fmt) {
        case VK_FORMAT_D16_UNORM:
        case VK_FORMAT_X8_D24_UNORM_PACK32:
        case VK_FORMAT_D32_SFLOAT:
            *out_full = VK_IMAGE_ASPECT_DEPTH_BIT;
            *out_sample = VK_IMAGE_ASPECT_DEPTH_BIT;
            break;
        case VK_FORMAT_S8_UINT:
            *out_full = VK_IMAGE_ASPECT_STENCIL_BIT;
            *out_sample = VK_IMAGE_ASPECT_STENCIL_BIT;
            break;
        case VK_FORMAT_D24_UNORM_S8_UINT:
        case VK_FORMAT_D32_SFLOAT_S8_UINT:
            *out_full = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
            *out_sample = VK_IMAGE_ASPECT_DEPTH_BIT;
            break;
        default:
            *out_full = VK_IMAGE_ASPECT_COLOR_BIT;
            *out_sample = VK_IMAGE_ASPECT_COLOR_BIT;
            break;
    }
}

static uint32_t x3d_vk_drm_fourcc(X3dTextureFormat fmt)
{
    switch (fmt) {
        case X3D_FMT_BGRA8_UNORM:
        case X3D_FMT_BGRA8_UNORM_SRGB: return 0x34325241u; /* AR24 */
        case X3D_FMT_RGBA8_UNORM:
        case X3D_FMT_RGBA8_UNORM_SRGB: return 0x34324241u; /* AB24 */
        case X3D_FMT_R8_UNORM:         return 0x20203852u; /* R8   */
        case X3D_FMT_RG8_UNORM:        return 0x38385247u; /* GR88 */
        case X3D_FMT_RGBA16_FLOAT:     return 0x48344241u; /* AB4H */
        default:                       return 0u;
    }
}

static X3dTextureFormat x3d_vk_fourcc_to_format(uint32_t fourcc, X3dTextureFormat hint)
{
    if (hint != X3D_FMT_UNDEFINED) return hint;
    switch (fourcc) {
        case 0x34325241u: return X3D_FMT_BGRA8_UNORM;
        case 0x34324241u: return X3D_FMT_RGBA8_UNORM;
        case 0x20203852u: return X3D_FMT_R8_UNORM;
        case 0x38385247u: return X3D_FMT_RG8_UNORM;
        case 0x48344241u: return X3D_FMT_RGBA16_FLOAT;
        default:          return X3D_FMT_RGBA8_UNORM;
    }
}

static VkFormat x3d_vk_map_vert_fmt(X3dVertexFormat fmt, uint32_t *out_bytes)
{
    switch (fmt) {
        case X3D_VERT_FMT_FLOAT32:   *out_bytes = 4u;  return VK_FORMAT_R32_SFLOAT;
        case X3D_VERT_FMT_FLOAT32X2: *out_bytes = 8u;  return VK_FORMAT_R32G32_SFLOAT;
        case X3D_VERT_FMT_FLOAT32X3: *out_bytes = 12u; return VK_FORMAT_R32G32B32_SFLOAT;
        case X3D_VERT_FMT_FLOAT32X4: *out_bytes = 16u; return VK_FORMAT_R32G32B32A32_SFLOAT;
        case X3D_VERT_FMT_SINT8X2:   *out_bytes = 2u;  return VK_FORMAT_R8G8_SINT;
        case X3D_VERT_FMT_SINT8X4:   *out_bytes = 4u;  return VK_FORMAT_R8G8B8A8_SINT;
        case X3D_VERT_FMT_UINT8X2:   *out_bytes = 2u;  return VK_FORMAT_R8G8_UINT;
        case X3D_VERT_FMT_UINT8X4:   *out_bytes = 4u;  return VK_FORMAT_R8G8B8A8_UINT;
        case X3D_VERT_FMT_SNORM8X2:  *out_bytes = 2u;  return VK_FORMAT_R8G8_SNORM;
        case X3D_VERT_FMT_SNORM8X4:  *out_bytes = 4u;  return VK_FORMAT_R8G8B8A8_SNORM;
        case X3D_VERT_FMT_UNORM8X2:  *out_bytes = 2u;  return VK_FORMAT_R8G8_UNORM;
        case X3D_VERT_FMT_UNORM8X4:  *out_bytes = 4u;  return VK_FORMAT_R8G8B8A8_UNORM;
        case X3D_VERT_FMT_SINT16X2:  *out_bytes = 4u;  return VK_FORMAT_R16G16_SINT;
        case X3D_VERT_FMT_SINT16X4:  *out_bytes = 8u;  return VK_FORMAT_R16G16B16A16_SINT;
        case X3D_VERT_FMT_UINT16X2:  *out_bytes = 4u;  return VK_FORMAT_R16G16_UINT;
        case X3D_VERT_FMT_UINT16X4:  *out_bytes = 8u;  return VK_FORMAT_R16G16B16A16_UINT;
        case X3D_VERT_FMT_SNORM16X2: *out_bytes = 4u;  return VK_FORMAT_R16G16_SNORM;
        case X3D_VERT_FMT_SNORM16X4: *out_bytes = 8u;  return VK_FORMAT_R16G16B16A16_SNORM;
        case X3D_VERT_FMT_UNORM16X2: *out_bytes = 4u;  return VK_FORMAT_R16G16_UNORM;
        case X3D_VERT_FMT_UNORM16X4: *out_bytes = 8u;  return VK_FORMAT_R16G16B16A16_UNORM;
        case X3D_VERT_FMT_SINT32:    *out_bytes = 4u;  return VK_FORMAT_R32_SINT;
        case X3D_VERT_FMT_SINT32X2:  *out_bytes = 8u;  return VK_FORMAT_R32G32_SINT;
        case X3D_VERT_FMT_SINT32X3:  *out_bytes = 12u; return VK_FORMAT_R32G32B32_SINT;
        case X3D_VERT_FMT_SINT32X4:  *out_bytes = 16u; return VK_FORMAT_R32G32B32A32_SINT;
        case X3D_VERT_FMT_UINT32:    *out_bytes = 4u;  return VK_FORMAT_R32_UINT;
        case X3D_VERT_FMT_UINT32X2:  *out_bytes = 8u;  return VK_FORMAT_R32G32_UINT;
        case X3D_VERT_FMT_UINT32X3:  *out_bytes = 12u; return VK_FORMAT_R32G32B32_UINT;
        case X3D_VERT_FMT_UINT32X4:  *out_bytes = 16u; return VK_FORMAT_R32G32B32A32_UINT;
        case X3D_VERT_FMT_FLOAT16X2: *out_bytes = 4u;  return VK_FORMAT_R16G16_SFLOAT;
        case X3D_VERT_FMT_FLOAT16X4: *out_bytes = 8u;  return VK_FORMAT_R16G16B16A16_SFLOAT;
    }
    *out_bytes = 4u;
    return VK_FORMAT_UNDEFINED;
}

static VkCompareOp x3d_vk_map_cmp(X3dCompareFunc c)
{
    switch (c) {
        case X3D_CMP_NEVER:         return VK_COMPARE_OP_NEVER;
        case X3D_CMP_LESS:          return VK_COMPARE_OP_LESS;
        case X3D_CMP_EQUAL:         return VK_COMPARE_OP_EQUAL;
        case X3D_CMP_LESS_EQUAL:    return VK_COMPARE_OP_LESS_OR_EQUAL;
        case X3D_CMP_GREATER:       return VK_COMPARE_OP_GREATER;
        case X3D_CMP_NOT_EQUAL:     return VK_COMPARE_OP_NOT_EQUAL;
        case X3D_CMP_GREATER_EQUAL: return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case X3D_CMP_ALWAYS:        return VK_COMPARE_OP_ALWAYS;
    }
    return VK_COMPARE_OP_ALWAYS;
}

static VkStencilOp x3d_vk_map_stencil_op(X3dStencilOp op)
{
    switch (op) {
        case X3D_STENCIL_KEEP:       return VK_STENCIL_OP_KEEP;
        case X3D_STENCIL_ZERO:       return VK_STENCIL_OP_ZERO;
        case X3D_STENCIL_REPLACE:    return VK_STENCIL_OP_REPLACE;
        case X3D_STENCIL_INCR_CLAMP: return VK_STENCIL_OP_INCREMENT_AND_CLAMP;
        case X3D_STENCIL_DECR_CLAMP: return VK_STENCIL_OP_DECREMENT_AND_CLAMP;
        case X3D_STENCIL_INVERT:     return VK_STENCIL_OP_INVERT;
        case X3D_STENCIL_INCR_WRAP:  return VK_STENCIL_OP_INCREMENT_AND_WRAP;
        case X3D_STENCIL_DECR_WRAP:  return VK_STENCIL_OP_DECREMENT_AND_WRAP;
    }
    return VK_STENCIL_OP_KEEP;
}

static VkBlendFactor x3d_vk_map_blend_factor(X3dBlendFactor f, bool is_alpha)
{
    switch (f) {
        case X3D_BLEND_ZERO:                return VK_BLEND_FACTOR_ZERO;
        case X3D_BLEND_ONE:                 return VK_BLEND_FACTOR_ONE;
        case X3D_BLEND_SRC:                 return is_alpha ? VK_BLEND_FACTOR_SRC_ALPHA : VK_BLEND_FACTOR_SRC_COLOR;
        case X3D_BLEND_ONE_MINUS_SRC:       return is_alpha ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
        case X3D_BLEND_SRC_ALPHA:           return VK_BLEND_FACTOR_SRC_ALPHA;
        case X3D_BLEND_ONE_MINUS_SRC_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        case X3D_BLEND_DST:                 return is_alpha ? VK_BLEND_FACTOR_DST_ALPHA : VK_BLEND_FACTOR_DST_COLOR;
        case X3D_BLEND_ONE_MINUS_DST:       return is_alpha ? VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        case X3D_BLEND_DST_ALPHA:           return VK_BLEND_FACTOR_DST_ALPHA;
        case X3D_BLEND_ONE_MINUS_DST_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
        case X3D_BLEND_SRC_ALPHA_SATURATED: return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
        case X3D_BLEND_CONSTANT:            return is_alpha ? VK_BLEND_FACTOR_CONSTANT_ALPHA : VK_BLEND_FACTOR_CONSTANT_COLOR;
        case X3D_BLEND_ONE_MINUS_CONSTANT:  return is_alpha ? VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA : VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR;
    }
    return VK_BLEND_FACTOR_ONE;
}

static VkBlendOp x3d_vk_map_blend_op(X3dBlendOp op)
{
    switch (op) {
        case X3D_BLEND_OP_ADD:              return VK_BLEND_OP_ADD;
        case X3D_BLEND_OP_SUBTRACT:         return VK_BLEND_OP_SUBTRACT;
        case X3D_BLEND_OP_REVERSE_SUBTRACT: return VK_BLEND_OP_REVERSE_SUBTRACT;
        case X3D_BLEND_OP_MIN:              return VK_BLEND_OP_MIN;
        case X3D_BLEND_OP_MAX:              return VK_BLEND_OP_MAX;
    }
    return VK_BLEND_OP_ADD;
}

static VkSamplerAddressMode x3d_vk_map_addr(X3dAddressMode mode)
{
    switch (mode) {
        case X3D_ADDRESS_CLAMP_TO_EDGE: return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        case X3D_ADDRESS_REPEAT:        return VK_SAMPLER_ADDRESS_MODE_REPEAT;
        case X3D_ADDRESS_MIRROR_REPEAT: return VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT;
    }
    return VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
}

static VkPrimitiveTopology x3d_vk_map_topology(X3dTopology topo)
{
    switch (topo) {
        case X3D_TOPO_POINT_LIST:     return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;
        case X3D_TOPO_LINE_LIST:      return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;
        case X3D_TOPO_LINE_STRIP:     return VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;
        case X3D_TOPO_TRIANGLE_LIST:  return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        case X3D_TOPO_TRIANGLE_STRIP: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
    }
    return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
}

/* =========================================================================
 * Dynamic Vulkan Loader & Proc Resolution
 * ========================================================================= */

static void x3d_vk_close_loader(X3dVkImpl *vk)
{
    if (!vk || !vk->dl_handle) return;
#if defined(_WIN32)
    FreeLibrary((HMODULE)vk->dl_handle);
#else
    dlclose(vk->dl_handle);
#endif
    vk->dl_handle = NULL;
}

static void *x3d_vk_dlopen_one(const char *path, PFN_vkGetInstanceProcAddr *out_gipa)
{
    *out_gipa = NULL;
    if (!path) return NULL;
#if defined(_WIN32)
    HMODULE h = LoadLibraryA(path);
    if (!h) return NULL;
    FARPROC sym = GetProcAddress(h, "vkGetInstanceProcAddr");
    if (!sym) {
        FreeLibrary(h);
        return NULL;
    }
    memcpy(out_gipa, &sym, sizeof(*out_gipa));
    return (void *)h;
#else
    void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!h) return NULL;
    void *sym = dlsym(h, "vkGetInstanceProcAddr");
    if (!sym) {
        dlclose(h);
        return NULL;
    }
    memcpy(out_gipa, &sym, sizeof(*out_gipa));
    return h;
#endif
}

static X3dStatus x3d_vk_open_loader(X3dVkImpl *vk, const X3dDeviceConfig *cfg)
{
    PFN_vkGetInstanceProcAddr gipa = NULL;

    /* Hook 1: Direct PFN_vkGetInstanceProcAddr via native_display when native_device == "VKMO" */
    if (cfg && (uintptr_t)cfg->native_device == (uintptr_t)X3D_VK_MOCK_DEVICE_MAGIC) {
        if (!cfg->native_display) return X3D_ERR_UNSUPPORTED;
        memcpy(&gipa, &cfg->native_display, sizeof(gipa));
        if (!gipa) return X3D_ERR_UNSUPPORTED;
        vk->procs.GetInstanceProcAddr = gipa;
        return X3D_OK;
    }

    /* Hook 2: X3dVulkanInjectedLoader struct in native_display */
    if (cfg && cfg->native_display && (((uintptr_t)cfg->native_display & 7u) == 0u)) {
        uint64_t magic = 0ULL;
        memcpy(&magic, cfg->native_display, sizeof(magic));
        if (magic == X3D_VULKAN_INJECT_MAGIC) {
            const X3dVulkanInjectedLoader *inj = (const X3dVulkanInjectedLoader *)cfg->native_display;
            if (inj->get_instance_proc_addr) {
                vk->procs.GetInstanceProcAddr = inj->get_instance_proc_addr;
                return X3D_OK;
            }
            if (inj->library_path) {
                vk->dl_handle = x3d_vk_dlopen_one(inj->library_path, &gipa);
                if (!vk->dl_handle || !gipa) return X3D_ERR_UNSUPPORTED;
                vk->procs.GetInstanceProcAddr = gipa;
                return X3D_OK;
            }
            return X3D_ERR_UNSUPPORTED;
        }
    }

    /* Hook 3: Platform dynamic loader search */
#if defined(_WIN32)
    static const char *const k_candidates[] = { "vulkan-1.dll" };
#else
    static const char *const k_candidates[] = {
        "libvulkan.so.1",
        "libvulkan.so",
        "libvulkan.1.dylib",
        "libMoltenVK.dylib",
        "/opt/homebrew/lib/libvulkan.1.dylib",
        "/opt/homebrew/lib/libMoltenVK.dylib",
        "/usr/local/lib/libvulkan.1.dylib",
        "/usr/local/lib/libMoltenVK.dylib"
    };
#endif
    for (size_t i = 0u; i < sizeof(k_candidates) / sizeof(k_candidates[0]); ++i) {
        vk->dl_handle = x3d_vk_dlopen_one(k_candidates[i], &gipa);
        if (vk->dl_handle && gipa) {
            vk->procs.GetInstanceProcAddr = gipa;
            return X3D_OK;
        }
    }
    return X3D_ERR_UNSUPPORTED;
}

static bool x3d_vk_load_global_procs(X3dVkImpl *vk)
{
    PFN_vkGetInstanceProcAddr gipa = vk->procs.GetInstanceProcAddr;
    if (!gipa) return false;
    X3D_VK_COPY_FN(vk->procs.EnumerateInstanceExtensionProperties, gipa(NULL, "vkEnumerateInstanceExtensionProperties"));
    X3D_VK_COPY_FN(vk->procs.EnumerateInstanceLayerProperties, gipa(NULL, "vkEnumerateInstanceLayerProperties"));
    X3D_VK_COPY_FN(vk->procs.CreateInstance, gipa(NULL, "vkCreateInstance"));
    return vk->procs.CreateInstance != NULL;
}

static bool x3d_vk_load_instance_procs(X3dVkImpl *vk)
{
    PFN_vkGetInstanceProcAddr gipa = vk->procs.GetInstanceProcAddr;
    VkInstance inst = vk->instance;
#define LOAD_INST(field, sym) X3D_VK_COPY_FN(vk->procs.field, gipa(inst, sym))
    LOAD_INST(GetDeviceProcAddr,                      "vkGetDeviceProcAddr");
    LOAD_INST(DestroyInstance,                        "vkDestroyInstance");
    LOAD_INST(EnumeratePhysicalDevices,               "vkEnumeratePhysicalDevices");
    LOAD_INST(GetPhysicalDeviceProperties,            "vkGetPhysicalDeviceProperties");
    LOAD_INST(GetPhysicalDeviceFeatures,              "vkGetPhysicalDeviceFeatures");
    LOAD_INST(GetPhysicalDeviceFormatProperties,      "vkGetPhysicalDeviceFormatProperties");
    LOAD_INST(GetPhysicalDeviceQueueFamilyProperties, "vkGetPhysicalDeviceQueueFamilyProperties");
    LOAD_INST(GetPhysicalDeviceMemoryProperties,      "vkGetPhysicalDeviceMemoryProperties");
    LOAD_INST(EnumerateDeviceExtensionProperties,     "vkEnumerateDeviceExtensionProperties");
    LOAD_INST(CreateDevice,                           "vkCreateDevice");
#undef LOAD_INST
    return vk->procs.DestroyInstance &&
           vk->procs.EnumeratePhysicalDevices &&
           vk->procs.GetPhysicalDeviceProperties &&
           vk->procs.GetPhysicalDeviceFeatures &&
           vk->procs.GetPhysicalDeviceFormatProperties &&
           vk->procs.GetPhysicalDeviceQueueFamilyProperties &&
           vk->procs.GetPhysicalDeviceMemoryProperties &&
           vk->procs.CreateDevice;
}

static PFN_vkVoidFunction x3d_vk_resolve_dev(X3dVkImpl *vk, const char *sym)
{
    PFN_vkVoidFunction fn = NULL;
    if (vk->procs.GetDeviceProcAddr) {
        fn = vk->procs.GetDeviceProcAddr(vk->device, sym);
    }
    if (!fn && vk->procs.GetInstanceProcAddr) {
        fn = vk->procs.GetInstanceProcAddr(vk->instance, sym);
    }
    return fn;
}

static bool x3d_vk_load_device_procs(X3dVkImpl *vk)
{
#define LOAD_DEV(field, sym) X3D_VK_COPY_FN(vk->procs.field, x3d_vk_resolve_dev(vk, sym))
    LOAD_DEV(DestroyDevice,                "vkDestroyDevice");
    LOAD_DEV(GetDeviceQueue,               "vkGetDeviceQueue");
    LOAD_DEV(DeviceWaitIdle,               "vkDeviceWaitIdle");
    LOAD_DEV(AllocateMemory,               "vkAllocateMemory");
    LOAD_DEV(FreeMemory,                   "vkFreeMemory");
    LOAD_DEV(MapMemory,                    "vkMapMemory");
    LOAD_DEV(UnmapMemory,                  "vkUnmapMemory");
    LOAD_DEV(GetMemoryFdKHR,               "vkGetMemoryFdKHR");
    LOAD_DEV(CreateBuffer,                 "vkCreateBuffer");
    LOAD_DEV(DestroyBuffer,                "vkDestroyBuffer");
    LOAD_DEV(GetBufferMemoryRequirements,  "vkGetBufferMemoryRequirements");
    LOAD_DEV(BindBufferMemory,             "vkBindBufferMemory");
    LOAD_DEV(CreateImage,                  "vkCreateImage");
    LOAD_DEV(DestroyImage,                 "vkDestroyImage");
    LOAD_DEV(GetImageMemoryRequirements,   "vkGetImageMemoryRequirements");
    LOAD_DEV(BindImageMemory,              "vkBindImageMemory");
    LOAD_DEV(CreateImageView,              "vkCreateImageView");
    LOAD_DEV(DestroyImageView,             "vkDestroyImageView");
    LOAD_DEV(CreateSampler,                "vkCreateSampler");
    LOAD_DEV(DestroySampler,               "vkDestroySampler");
    LOAD_DEV(CreateShaderModule,           "vkCreateShaderModule");
    LOAD_DEV(DestroyShaderModule,          "vkDestroyShaderModule");
    LOAD_DEV(CreatePipelineCache,          "vkCreatePipelineCache");
    LOAD_DEV(DestroyPipelineCache,         "vkDestroyPipelineCache");
    LOAD_DEV(CreateRenderPass,             "vkCreateRenderPass");
    LOAD_DEV(DestroyRenderPass,            "vkDestroyRenderPass");
    LOAD_DEV(CreateFramebuffer,            "vkCreateFramebuffer");
    LOAD_DEV(DestroyFramebuffer,           "vkDestroyFramebuffer");
    LOAD_DEV(CreateDescriptorSetLayout,    "vkCreateDescriptorSetLayout");
    LOAD_DEV(DestroyDescriptorSetLayout,   "vkDestroyDescriptorSetLayout");
    LOAD_DEV(CreatePipelineLayout,         "vkCreatePipelineLayout");
    LOAD_DEV(DestroyPipelineLayout,        "vkDestroyPipelineLayout");
    LOAD_DEV(CreateGraphicsPipelines,      "vkCreateGraphicsPipelines");
    LOAD_DEV(CreateComputePipelines,       "vkCreateComputePipelines");
    LOAD_DEV(DestroyPipeline,              "vkDestroyPipeline");
    LOAD_DEV(CreateDescriptorPool,         "vkCreateDescriptorPool");
    LOAD_DEV(DestroyDescriptorPool,        "vkDestroyDescriptorPool");
    LOAD_DEV(AllocateDescriptorSets,       "vkAllocateDescriptorSets");
    LOAD_DEV(UpdateDescriptorSets,         "vkUpdateDescriptorSets");
    LOAD_DEV(ResetDescriptorPool,          "vkResetDescriptorPool");
    LOAD_DEV(CreateCommandPool,            "vkCreateCommandPool");
    LOAD_DEV(DestroyCommandPool,           "vkDestroyCommandPool");
    LOAD_DEV(AllocateCommandBuffers,       "vkAllocateCommandBuffers");
    LOAD_DEV(BeginCommandBuffer,           "vkBeginCommandBuffer");
    LOAD_DEV(EndCommandBuffer,             "vkEndCommandBuffer");
    LOAD_DEV(ResetCommandBuffer,           "vkResetCommandBuffer");
    LOAD_DEV(CreateFence,                  "vkCreateFence");
    LOAD_DEV(DestroyFence,                 "vkDestroyFence");
    LOAD_DEV(WaitForFences,                "vkWaitForFences");
    LOAD_DEV(ResetFences,                  "vkResetFences");
    LOAD_DEV(QueueSubmit,                  "vkQueueSubmit");
    LOAD_DEV(QueueWaitIdle,                "vkQueueWaitIdle");
    LOAD_DEV(CreateQueryPool,              "vkCreateQueryPool");
    LOAD_DEV(DestroyQueryPool,             "vkDestroyQueryPool");
    LOAD_DEV(GetQueryPoolResults,          "vkGetQueryPoolResults");

    LOAD_DEV(CmdPipelineBarrier,           "vkCmdPipelineBarrier");
    LOAD_DEV(CmdCopyBuffer,                "vkCmdCopyBuffer");
    LOAD_DEV(CmdCopyImage,                 "vkCmdCopyImage");
    LOAD_DEV(CmdBlitImage,                 "vkCmdBlitImage");
    LOAD_DEV(CmdCopyBufferToImage,         "vkCmdCopyBufferToImage");
    LOAD_DEV(CmdCopyImageToBuffer,         "vkCmdCopyImageToBuffer");
    LOAD_DEV(CmdBeginRenderPass,           "vkCmdBeginRenderPass");
    LOAD_DEV(CmdEndRenderPass,             "vkCmdEndRenderPass");
    LOAD_DEV(CmdBindPipeline,              "vkCmdBindPipeline");
    LOAD_DEV(CmdSetViewport,               "vkCmdSetViewport");
    LOAD_DEV(CmdSetScissor,                "vkCmdSetScissor");
    LOAD_DEV(CmdSetBlendConstants,         "vkCmdSetBlendConstants");
    LOAD_DEV(CmdSetStencilReference,       "vkCmdSetStencilReference");
    LOAD_DEV(CmdBindVertexBuffers,         "vkCmdBindVertexBuffers");
    LOAD_DEV(CmdBindIndexBuffer,           "vkCmdBindIndexBuffer");
    LOAD_DEV(CmdBindDescriptorSets,        "vkCmdBindDescriptorSets");
    LOAD_DEV(CmdDraw,                      "vkCmdDraw");
    LOAD_DEV(CmdDrawIndexed,               "vkCmdDrawIndexed");
    LOAD_DEV(CmdDispatch,                  "vkCmdDispatch");
    LOAD_DEV(CmdResetQueryPool,            "vkCmdResetQueryPool");
    LOAD_DEV(CmdBeginQuery,                "vkCmdBeginQuery");
    LOAD_DEV(CmdEndQuery,                  "vkCmdEndQuery");
    LOAD_DEV(CmdWriteTimestamp,            "vkCmdWriteTimestamp");
#undef LOAD_DEV

    return vk->procs.DestroyDevice && vk->procs.GetDeviceQueue && vk->procs.DeviceWaitIdle &&
           vk->procs.AllocateMemory && vk->procs.FreeMemory && vk->procs.MapMemory && vk->procs.UnmapMemory &&
           vk->procs.CreateBuffer && vk->procs.DestroyBuffer &&
           vk->procs.GetBufferMemoryRequirements && vk->procs.BindBufferMemory &&
           vk->procs.CreateImage && vk->procs.DestroyImage &&
           vk->procs.GetImageMemoryRequirements && vk->procs.BindImageMemory &&
           vk->procs.CreateImageView && vk->procs.DestroyImageView &&
           vk->procs.CreateSampler && vk->procs.DestroySampler &&
           vk->procs.CreateShaderModule && vk->procs.DestroyShaderModule &&
           vk->procs.CreateRenderPass && vk->procs.DestroyRenderPass &&
           vk->procs.CreateFramebuffer && vk->procs.DestroyFramebuffer &&
           vk->procs.CreateDescriptorSetLayout && vk->procs.DestroyDescriptorSetLayout &&
           vk->procs.CreatePipelineLayout && vk->procs.DestroyPipelineLayout &&
           vk->procs.CreateGraphicsPipelines && vk->procs.CreateComputePipelines &&
           vk->procs.DestroyPipeline && vk->procs.CreateDescriptorPool &&
           vk->procs.DestroyDescriptorPool && vk->procs.AllocateDescriptorSets &&
           vk->procs.UpdateDescriptorSets && vk->procs.ResetDescriptorPool &&
           vk->procs.CreateCommandPool && vk->procs.DestroyCommandPool &&
           vk->procs.AllocateCommandBuffers && vk->procs.BeginCommandBuffer &&
           vk->procs.EndCommandBuffer && vk->procs.CreateFence &&
           vk->procs.DestroyFence && vk->procs.WaitForFences &&
           vk->procs.ResetFences && vk->procs.QueueSubmit && vk->procs.QueueWaitIdle &&
           vk->procs.CmdPipelineBarrier && vk->procs.CmdCopyBuffer &&
           vk->procs.CmdCopyImage && vk->procs.CmdBlitImage &&
           vk->procs.CmdCopyBufferToImage && vk->procs.CmdCopyImageToBuffer &&
           vk->procs.CmdBeginRenderPass && vk->procs.CmdEndRenderPass &&
           vk->procs.CmdBindPipeline && vk->procs.CmdSetViewport &&
           vk->procs.CmdSetScissor && vk->procs.CmdSetBlendConstants &&
           vk->procs.CmdSetStencilReference && vk->procs.CmdBindVertexBuffers &&
           vk->procs.CmdBindIndexBuffer && vk->procs.CmdBindDescriptorSets &&
           vk->procs.CmdDraw && vk->procs.CmdDrawIndexed && vk->procs.CmdDispatch;
}
/* =========================================================================
 * Device-Local Slab Suballocator & Coherent Ring Buffer
 * ========================================================================= */

static uint32_t x3d_vk_find_mem_type(const X3dVkImpl *vk, uint32_t type_bits,
                                     VkFlags req_flags, VkFlags pref_flags)
{
    for (uint32_t i = 0u; i < vk->mem_props.memoryTypeCount; ++i) {
        if ((type_bits & (1u << i)) == 0u) continue;
        VkFlags pf = vk->mem_props.memoryTypes[i].propertyFlags;
        if ((pf & (req_flags | pref_flags)) == (req_flags | pref_flags)) return i;
    }
    for (uint32_t i = 0u; i < vk->mem_props.memoryTypeCount; ++i) {
        if ((type_bits & (1u << i)) == 0u) continue;
        VkFlags pf = vk->mem_props.memoryTypes[i].propertyFlags;
        if ((pf & req_flags) == req_flags) return i;
    }
    return UINT32_MAX;
}

static X3dStatus x3d_vk_mem_alloc(X3dDevice *dev, const VkMemoryRequirements *req,
                                  VkFlags req_props, VkFlags pref_props,
                                  bool is_linear, bool force_dedicated,
                                  const void *alloc_pnext, X3dVkAlloc *out_alloc)
{
    memset(out_alloc, 0, sizeof(*out_alloc));
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    uint32_t mem_type = x3d_vk_find_mem_type(vk, req->memoryTypeBits, req_props, pref_props);
    if (mem_type == UINT32_MAX && req_props == VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) {
        mem_type = x3d_vk_find_mem_type(vk, req->memoryTypeBits, 0u, 0u);
    }
    if (mem_type == UINT32_MAX) return X3D_ERR_NOMEM;

    VkDeviceSize align = req->alignment ? req->alignment : 16ULL;
    VkDeviceSize sz = req->size ? req->size : 16ULL;
    bool host_vis = (vk->mem_props.memoryTypes[mem_type].propertyFlags &
                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0u;

    if (force_dedicated || alloc_pnext != NULL || sz > (X3D_VK_SLAB_DEFAULT_BYTES / 2ULL)) {
        VkMemoryAllocateInfo mai;
        memset(&mai, 0, sizeof(mai));
        mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
        mai.pNext = alloc_pnext;
        mai.allocationSize = sz;
        mai.memoryTypeIndex = mem_type;
        VkDeviceMemory mem = VK_NULL_HANDLE;
        if (vk->procs.AllocateMemory(vk->device, &mai, NULL, &mem) != VK_SUCCESS) {
            return X3D_ERR_NOMEM;
        }
        void *mapped = NULL;
        if (host_vis) {
            if (vk->procs.MapMemory(vk->device, mem, 0ULL, sz, 0u, &mapped) != VK_SUCCESS) {
                mapped = NULL;
            }
        }
        out_alloc->memory = mem;
        out_alloc->offset = 0ULL;
        out_alloc->size = sz;
        out_alloc->mapped = (uint8_t *)mapped;
        out_alloc->block_idx = UINT32_MAX;
        out_alloc->mem_type = mem_type;
        out_alloc->dedicated = true;
        return X3D_OK;
    }

    /* Suballocate from matching memory-type & linearity slab */
    for (uint32_t b = 0u; b < vk->mem_block_count; ++b) {
        X3dVkMemBlock *blk = &vk->mem_blocks[b];
        if (blk->mem_type != mem_type || blk->is_linear != is_linear) continue;
        for (uint32_t r = 0u; r < blk->free_count; ++r) {
            VkDeviceSize r_start = blk->free_list[r].offset;
            VkDeviceSize r_end   = r_start + blk->free_list[r].size;
            VkDeviceSize aligned = x3d_vk_align_up(r_start, align);
            if (aligned < r_end && (r_end - aligned) >= sz) {
                VkDeviceSize lead = aligned - r_start;
                VkDeviceSize tail = r_end - (aligned + sz);
                if (lead == 0ULL && tail == 0ULL) {
                    for (uint32_t k = r; k + 1u < blk->free_count; ++k) {
                        blk->free_list[k] = blk->free_list[k + 1u];
                    }
                    blk->free_count--;
                } else if (lead == 0ULL) {
                    blk->free_list[r].offset = aligned + sz;
                    blk->free_list[r].size   = tail;
                } else if (tail == 0ULL) {
                    blk->free_list[r].size = lead;
                } else {
                    if (blk->free_count == blk->free_cap) {
                        uint32_t ncap = blk->free_cap ? blk->free_cap * 2u : 16u;
                        X3dVkMemRange *nl = (X3dVkMemRange *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkMemRange));
                        if (!nl) return X3D_ERR_NOMEM;
                        memcpy(nl, blk->free_list, (size_t)blk->free_count * sizeof(X3dVkMemRange));
                        x3d_free(&dev->alloc, blk->free_list, (size_t)blk->free_cap * sizeof(X3dVkMemRange));
                        blk->free_list = nl;
                        blk->free_cap = ncap;
                    }
                    for (uint32_t k = blk->free_count; k > r + 1u; --k) {
                        blk->free_list[k] = blk->free_list[k - 1u];
                    }
                    blk->free_list[r].size = lead;
                    blk->free_list[r + 1u].offset = aligned + sz;
                    blk->free_list[r + 1u].size   = tail;
                    blk->free_count++;
                }
                out_alloc->memory = blk->memory;
                out_alloc->offset = aligned;
                out_alloc->size   = sz;
                out_alloc->mapped = blk->mapped ? (blk->mapped + aligned) : NULL;
                out_alloc->block_idx = b;
                out_alloc->mem_type  = mem_type;
                out_alloc->dedicated = false;
                return X3D_OK;
            }
        }
    }

    /* Allocate new slab block */
    if (vk->mem_block_count == vk->mem_block_cap) {
        uint32_t ncap = vk->mem_block_cap ? vk->mem_block_cap * 2u : 16u;
        X3dVkMemBlock *nb = (X3dVkMemBlock *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkMemBlock));
        if (!nb) return X3D_ERR_NOMEM;
        if (vk->mem_blocks) {
            memcpy(nb, vk->mem_blocks, (size_t)vk->mem_block_count * sizeof(X3dVkMemBlock));
            x3d_free(&dev->alloc, vk->mem_blocks, (size_t)vk->mem_block_cap * sizeof(X3dVkMemBlock));
        }
        vk->mem_blocks = nb;
        vk->mem_block_cap = ncap;
    }

    X3dVkMemRange *fl = (X3dVkMemRange *)x3d_calloc(&dev->alloc, 16u, sizeof(X3dVkMemRange));
    if (!fl) return X3D_ERR_NOMEM;

    VkDeviceSize slab_sz = X3D_VK_SLAB_DEFAULT_BYTES;
    if (sz + align > slab_sz) slab_sz = x3d_vk_align_up(sz + align, 4096ULL);

    VkMemoryAllocateInfo mai;
    memset(&mai, 0, sizeof(mai));
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = slab_sz;
    mai.memoryTypeIndex = mem_type;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    if (vk->procs.AllocateMemory(vk->device, &mai, NULL, &mem) != VK_SUCCESS) {
        x3d_free(&dev->alloc, fl, 16u * sizeof(X3dVkMemRange));
        return X3D_ERR_NOMEM;
    }
    void *mapped = NULL;
    if (host_vis) {
        if (vk->procs.MapMemory(vk->device, mem, 0ULL, slab_sz, 0u, &mapped) != VK_SUCCESS) {
            mapped = NULL;
        }
    }

    uint32_t bidx = vk->mem_block_count++;
    X3dVkMemBlock *blk = &vk->mem_blocks[bidx];
    blk->memory = mem;
    blk->size = slab_sz;
    blk->mem_type = mem_type;
    blk->is_linear = is_linear;
    blk->mapped = (uint8_t *)mapped;
    blk->free_list = fl;
    blk->free_cap = 16u;
    if (slab_sz > sz) {
        blk->free_list[0].offset = sz;
        blk->free_list[0].size   = slab_sz - sz;
        blk->free_count = 1u;
    } else {
        blk->free_count = 0u;
    }

    out_alloc->memory = mem;
    out_alloc->offset = 0ULL;
    out_alloc->size   = sz;
    out_alloc->mapped = blk->mapped;
    out_alloc->block_idx = bidx;
    out_alloc->mem_type  = mem_type;
    out_alloc->dedicated = false;
    return X3D_OK;
}

static void x3d_vk_mem_free(X3dDevice *dev, X3dVkAlloc *a)
{
    if (!a || !a->memory) return;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (a->dedicated) {
        if (a->mapped) vk->procs.UnmapMemory(vk->device, a->memory);
        vk->procs.FreeMemory(vk->device, a->memory, NULL);
        memset(a, 0, sizeof(*a));
        return;
    }
    if (a->block_idx < vk->mem_block_count) {
        X3dVkMemBlock *blk = &vk->mem_blocks[a->block_idx];
        uint32_t pos = 0u;
        while (pos < blk->free_count && blk->free_list[pos].offset < a->offset) {
            pos++;
        }
        bool merged_prev = (pos > 0u &&
            (blk->free_list[pos - 1u].offset + blk->free_list[pos - 1u].size == a->offset));
        bool merged_next = (pos < blk->free_count &&
            (a->offset + a->size == blk->free_list[pos].offset));

        if (merged_prev && merged_next) {
            blk->free_list[pos - 1u].size += a->size + blk->free_list[pos].size;
            for (uint32_t k = pos; k + 1u < blk->free_count; ++k) {
                blk->free_list[k] = blk->free_list[k + 1u];
            }
            blk->free_count--;
        } else if (merged_prev) {
            blk->free_list[pos - 1u].size += a->size;
        } else if (merged_next) {
            blk->free_list[pos].offset = a->offset;
            blk->free_list[pos].size  += a->size;
        } else {
            if (blk->free_count == blk->free_cap) {
                uint32_t ncap = blk->free_cap ? blk->free_cap * 2u : 16u;
                X3dVkMemRange *nl = (X3dVkMemRange *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkMemRange));
                if (nl) {
                    memcpy(nl, blk->free_list, (size_t)blk->free_count * sizeof(X3dVkMemRange));
                    x3d_free(&dev->alloc, blk->free_list, (size_t)blk->free_cap * sizeof(X3dVkMemRange));
                    blk->free_list = nl;
                    blk->free_cap = ncap;
                }
            }
            if (blk->free_count < blk->free_cap) {
                for (uint32_t k = blk->free_count; k > pos; --k) {
                    blk->free_list[k] = blk->free_list[k - 1u];
                }
                blk->free_list[pos].offset = a->offset;
                blk->free_list[pos].size   = a->size;
                blk->free_count++;
            }
        }
    }
    memset(a, 0, sizeof(*a));
}

static void x3d_vk_mem_destroy_all(X3dDevice *dev)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->mem_blocks) return;
    for (uint32_t i = 0u; i < vk->mem_block_count; ++i) {
        X3dVkMemBlock *blk = &vk->mem_blocks[i];
        if (blk->mapped) vk->procs.UnmapMemory(vk->device, blk->memory);
        if (blk->memory) vk->procs.FreeMemory(vk->device, blk->memory, NULL);
        if (blk->free_list) {
            x3d_free(&dev->alloc, blk->free_list, (size_t)blk->free_cap * sizeof(X3dVkMemRange));
        }
    }
    x3d_free(&dev->alloc, vk->mem_blocks, (size_t)vk->mem_block_cap * sizeof(X3dVkMemBlock));
    vk->mem_blocks = NULL;
    vk->mem_block_count = 0u;
    vk->mem_block_cap = 0u;
}

static X3dStatus x3d_vk_prepare_frame_slot(X3dVkImpl *vk, X3dVkFrameSlot *slot)
{
    if (slot->fence_pending) {
        if (vk->procs.WaitForFences(vk->device, 1u, &slot->fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
            return X3D_ERR_DEVICE_LOST;
        }
        vk->procs.ResetFences(vk->device, 1u, &slot->fence);
        slot->fence_pending = false;
    }
    slot->cur_ring = 0u;
    slot->cur_offset = 0ULL;
    for (uint32_t i = 0u; i < slot->desc_pool_count; ++i) {
        vk->procs.ResetDescriptorPool(vk->device, slot->desc_pools[i], 0u);
    }
    slot->cur_desc_pool = 0u;
    return X3D_OK;
}

static X3dStatus x3d_vk_ring_push_chunk(X3dDevice *dev, X3dVkFrameSlot *slot, VkDeviceSize min_bytes)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    VkDeviceSize sz = X3D_VK_RING_DEFAULT_BYTES;
    if (slot->ring_count > 0u) {
        VkDeviceSize prev = slot->ring_chunks[slot->ring_count - 1u].size;
        if (prev * 2ULL > sz) sz = prev * 2ULL;
    }
    if (sz < min_bytes) sz = x3d_vk_align_up(min_bytes, 4096ULL);

    if (slot->ring_count == slot->ring_cap) {
        uint32_t ncap = slot->ring_cap ? slot->ring_cap * 2u : 4u;
        X3dVkRingChunk *nc = (X3dVkRingChunk *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkRingChunk));
        if (!nc) return X3D_ERR_NOMEM;
        if (slot->ring_chunks) {
            memcpy(nc, slot->ring_chunks, (size_t)slot->ring_count * sizeof(X3dVkRingChunk));
            x3d_free(&dev->alloc, slot->ring_chunks, (size_t)slot->ring_cap * sizeof(X3dVkRingChunk));
        }
        slot->ring_chunks = nc;
        slot->ring_cap = ncap;
    }

    VkBufferCreateInfo bci;
    memset(&bci, 0, sizeof(bci));
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size  = sz;
    bci.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkBuffer buf = VK_NULL_HANDLE;
    if (vk->procs.CreateBuffer(vk->device, &bci, NULL, &buf) != VK_SUCCESS) {
        return X3D_ERR_NOMEM;
    }

    VkMemoryRequirements req;
    memset(&req, 0, sizeof(req));
    vk->procs.GetBufferMemoryRequirements(vk->device, buf, &req);
    if (req.size < sz) req.size = sz;

    uint32_t mt = x3d_vk_find_mem_type(vk, req.memoryTypeBits,
        VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mt == UINT32_MAX) {
        mt = x3d_vk_find_mem_type(vk, req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, 0u);
    }
    if (mt == UINT32_MAX) {
        vk->procs.DestroyBuffer(vk->device, buf, NULL);
        return X3D_ERR_NOMEM;
    }

    VkMemoryAllocateInfo mai;
    memset(&mai, 0, sizeof(mai));
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = mt;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    if (vk->procs.AllocateMemory(vk->device, &mai, NULL, &mem) != VK_SUCCESS) {
        vk->procs.DestroyBuffer(vk->device, buf, NULL);
        return X3D_ERR_NOMEM;
    }
    if (vk->procs.BindBufferMemory(vk->device, buf, mem, 0ULL) != VK_SUCCESS) {
        vk->procs.FreeMemory(vk->device, mem, NULL);
        vk->procs.DestroyBuffer(vk->device, buf, NULL);
        return X3D_ERR_BACKEND;
    }
    void *ptr = NULL;
    if (vk->procs.MapMemory(vk->device, mem, 0ULL, sz, 0u, &ptr) != VK_SUCCESS || !ptr) {
        vk->procs.FreeMemory(vk->device, mem, NULL);
        vk->procs.DestroyBuffer(vk->device, buf, NULL);
        return X3D_ERR_BACKEND;
    }

    uint32_t idx = slot->ring_count++;
    slot->ring_chunks[idx].buffer = buf;
    slot->ring_chunks[idx].memory = mem;
    slot->ring_chunks[idx].ptr    = (uint8_t *)ptr;
    slot->ring_chunks[idx].size   = sz;
    return X3D_OK;
}

static X3dStatus x3d_vk_ring_alloc(X3dDevice *dev, VkDeviceSize bytes, VkDeviceSize align,
                                   VkBuffer *out_buf, VkDeviceSize *out_off, uint8_t **out_ptr)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    VkDeviceSize min_align = vk->phys_props.limits.minUniformBufferOffsetAlignment;
    if (min_align < 16ULL) min_align = 16ULL;
    if (align < min_align) align = min_align;
    if (bytes == 0ULL) bytes = 16ULL;

    X3dVkFrameSlot *slot = &vk->frames[vk->frame_idx];
    if (!vk->in_commands && slot->fence_pending) {
        X3dStatus pst = x3d_vk_prepare_frame_slot(vk, slot);
        if (pst != X3D_OK) return pst;
    }
    if (slot->ring_count == 0u) {
        X3dStatus st = x3d_vk_ring_push_chunk(dev, slot, bytes);
        if (st != X3D_OK) return st;
    }
    while (slot->cur_ring < slot->ring_count) {
        X3dVkRingChunk *c = &slot->ring_chunks[slot->cur_ring];
        VkDeviceSize off = x3d_vk_align_up(slot->cur_offset, align);
        if (off <= c->size && bytes <= c->size - off) {
            slot->cur_offset = off + bytes;
            *out_buf = c->buffer;
            *out_off = off;
            *out_ptr = c->ptr + off;
            return X3D_OK;
        }
        slot->cur_ring++;
        slot->cur_offset = 0ULL;
    }
    X3dStatus st = x3d_vk_ring_push_chunk(dev, slot, bytes);
    if (st != X3D_OK) return st;
    X3dVkRingChunk *nc = &slot->ring_chunks[slot->cur_ring];
    slot->cur_offset = bytes;
    *out_buf = nc->buffer;
    *out_off = 0ULL;
    *out_ptr = nc->ptr;
    return X3D_OK;
}

/* =========================================================================
 * One-Shot Command Helpers, Barriers & Subresource Layout Tracking
 * ========================================================================= */

static X3dStatus x3d_vk_aux_begin(X3dVkImpl *vk, VkCommandBuffer *out_cmd)
{
    if (vk->procs.ResetCommandBuffer) {
        vk->procs.ResetCommandBuffer(vk->aux_cmd_buf, 0u);
    }
    VkCommandBufferBeginInfo bi;
    memset(&bi, 0, sizeof(bi));
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vk->procs.BeginCommandBuffer(vk->aux_cmd_buf, &bi) != VK_SUCCESS) {
        return X3D_ERR_BACKEND;
    }
    *out_cmd = vk->aux_cmd_buf;
    return X3D_OK;
}

static X3dStatus x3d_vk_aux_submit_wait(X3dVkImpl *vk)
{
    if (vk->procs.EndCommandBuffer(vk->aux_cmd_buf) != VK_SUCCESS) return X3D_ERR_BACKEND;
    vk->procs.ResetFences(vk->device, 1u, &vk->aux_fence);
    VkSubmitInfo si;
    memset(&si, 0, sizeof(si));
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &vk->aux_cmd_buf;
    if (vk->procs.QueueSubmit(vk->queue, 1u, &si, vk->aux_fence) != VK_SUCCESS) {
        return X3D_ERR_BACKEND;
    }
    if (vk->procs.WaitForFences(vk->device, 1u, &vk->aux_fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
        return X3D_ERR_DEVICE_LOST;
    }
    return X3D_OK;
}

static void x3d_vk_layout_stage_access(VkImageLayout layout, VkFlags *out_stage, VkFlags *out_access)
{
    switch (layout) {
        case VK_IMAGE_LAYOUT_UNDEFINED:
            *out_stage  = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
            *out_access = 0u;
            break;
        case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
            *out_stage  = VK_PIPELINE_STAGE_TRANSFER_BIT;
            *out_access = VK_ACCESS_TRANSFER_WRITE_BIT;
            break;
        case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
            *out_stage  = VK_PIPELINE_STAGE_TRANSFER_BIT;
            *out_access = VK_ACCESS_TRANSFER_READ_BIT;
            break;
        case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
            *out_stage  = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            *out_access = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            break;
        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
            *out_stage  = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
            *out_access = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
            break;
        case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
            *out_stage  = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
            *out_access = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
            break;
        case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
            *out_stage  = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
            *out_access = VK_ACCESS_SHADER_READ_BIT;
            break;
        case VK_IMAGE_LAYOUT_GENERAL:
        default:
            *out_stage  = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                          VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT;
            *out_access = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT |
                          VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
            break;
    }
}

static void x3d_vk_pending_tex_remove(X3dVkImpl *vk, X3dTexture *tex)
{
    if (!tex->pending_init) return;
    for (uint32_t i = 0u; i < vk->pending_tex_count; ++i) {
        if (vk->pending_tex[i] == tex) {
            vk->pending_tex[i] = vk->pending_tex[vk->pending_tex_count - 1u];
            vk->pending_tex_count--;
            break;
        }
    }
    tex->pending_init = false;
}

static void x3d_vk_pending_tex_add(X3dDevice *dev, X3dTexture *tex)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (tex->pending_init) return;
    if (vk->pending_tex_count == vk->pending_tex_cap) {
        uint32_t ncap = vk->pending_tex_cap ? vk->pending_tex_cap * 2u : 32u;
        X3dTexture **nt = (X3dTexture **)x3d_calloc(&dev->alloc, ncap, sizeof(X3dTexture *));
        if (!nt) return;
        if (vk->pending_tex) {
            memcpy(nt, vk->pending_tex, (size_t)vk->pending_tex_count * sizeof(X3dTexture *));
            x3d_free(&dev->alloc, vk->pending_tex, (size_t)vk->pending_tex_cap * sizeof(X3dTexture *));
        }
        vk->pending_tex = nt;
        vk->pending_tex_cap = ncap;
    }
    vk->pending_tex[vk->pending_tex_count++] = tex;
    tex->pending_init = true;
}

static void x3d_vk_transition_image(X3dVkImpl *vk, VkCommandBuffer cmd, X3dTexture *tex,
                                    uint32_t base_mip, uint32_t mip_count,
                                    uint32_t base_layer, uint32_t layer_count,
                                    VkImageLayout new_layout)
{
    if (!tex || !tex->image) return;
    x3d_vk_pending_tex_remove(vk, tex);

    if (tex->desc.dim == X3D_TEX_DIM_RHI_3D) {
        base_layer = 0u;
        layer_count = 1u;
    }
    if (base_mip >= tex->desc.mip_level_count) return;
    if (mip_count == 0u || base_mip + mip_count > tex->desc.mip_level_count) {
        mip_count = tex->desc.mip_level_count - base_mip;
    }
    if (base_layer >= tex->array_layers) return;
    if (layer_count == 0u || base_layer + layer_count > tex->array_layers) {
        layer_count = tex->array_layers - base_layer;
    }

    VkImageLayout first_old = tex->subres_layouts[base_mip * tex->array_layers + base_layer];
    bool uniform_old = true;
    for (uint32_t m = base_mip; m < base_mip + mip_count; ++m) {
        for (uint32_t l = base_layer; l < base_layer + layer_count; ++l) {
            if (tex->subres_layouts[m * tex->array_layers + l] != first_old) {
                uniform_old = false;
                break;
            }
        }
        if (!uniform_old) break;
    }

    VkFlags dst_stage = 0u, dst_access = 0u;
    x3d_vk_layout_stage_access(new_layout, &dst_stage, &dst_access);
    if (dst_stage == VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT) {
        dst_stage = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
    }

    if (uniform_old) {
        if (first_old == new_layout) {
            if (new_layout == VK_IMAGE_LAYOUT_GENERAL) {
                VkMemoryBarrier mb = {
                    VK_STRUCTURE_TYPE_MEMORY_BARRIER, NULL,
                    VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT,
                    VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT
                };
                vk->procs.CmdPipelineBarrier(cmd,
                    VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT,
                    dst_stage, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
            }
            return;
        }
        VkFlags src_stage = 0u, src_access = 0u;
        x3d_vk_layout_stage_access(first_old, &src_stage, &src_access);
        VkImageMemoryBarrier imb;
        memset(&imb, 0, sizeof(imb));
        imb.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        imb.srcAccessMask = src_access;
        imb.dstAccessMask = dst_access;
        imb.oldLayout = first_old;
        imb.newLayout = new_layout;
        imb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        imb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        imb.image = tex->image;
        imb.subresourceRange.aspectMask = tex->full_aspect;
        imb.subresourceRange.baseMipLevel = base_mip;
        imb.subresourceRange.levelCount = mip_count;
        imb.subresourceRange.baseArrayLayer = base_layer;
        imb.subresourceRange.layerCount = layer_count;
        vk->procs.CmdPipelineBarrier(cmd, src_stage, dst_stage, 0u, 0u, NULL, 0u, NULL, 1u, &imb);
        for (uint32_t m = base_mip; m < base_mip + mip_count; ++m) {
            for (uint32_t l = base_layer; l < base_layer + layer_count; ++l) {
                tex->subres_layouts[m * tex->array_layers + l] = new_layout;
            }
        }
        return;
    }

    for (uint32_t m = base_mip; m < base_mip + mip_count; ++m) {
        for (uint32_t l = base_layer; l < base_layer + layer_count; ++l) {
            VkImageLayout old_l = tex->subres_layouts[m * tex->array_layers + l];
            if (old_l == new_layout) continue;
            VkFlags src_stage = 0u, src_access = 0u;
            x3d_vk_layout_stage_access(old_l, &src_stage, &src_access);
            VkImageMemoryBarrier imb;
            memset(&imb, 0, sizeof(imb));
            imb.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            imb.srcAccessMask = src_access;
            imb.dstAccessMask = dst_access;
            imb.oldLayout = old_l;
            imb.newLayout = new_layout;
            imb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            imb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            imb.image = tex->image;
            imb.subresourceRange.aspectMask = tex->full_aspect;
            imb.subresourceRange.baseMipLevel = m;
            imb.subresourceRange.levelCount = 1u;
            imb.subresourceRange.baseArrayLayer = l;
            imb.subresourceRange.layerCount = 1u;
            vk->procs.CmdPipelineBarrier(cmd, src_stage, dst_stage, 0u, 0u, NULL, 0u, NULL, 1u, &imb);
            tex->subres_layouts[m * tex->array_layers + l] = new_layout;
        }
    }
}
static bool x3d_vk_is_gpu_idle(const X3dVkImpl *vk)
{
    if (vk->cmd_has_work) return false;
    for (uint32_t i = 0u; i < X3D_VK_RING_FRAMES; ++i) {
        if (vk->frames[i].fence_pending) return false;
    }
    return true;
}

static X3dStatus x3d_vk_flush_and_wait(X3dDevice *dev)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (vk->in_render_pass) {
        vk->procs.CmdEndRenderPass(vk->active_cmd);
        vk->in_render_pass = false;
        vk->bound_rpipe = NULL;
        vk->bound_vk_rpso = VK_NULL_HANDLE;
        vk->active_occlusion_qs = NULL;
    }
    if (vk->in_compute_pass) {
        vk->in_compute_pass = false;
        vk->bound_cpipe = NULL;
    }
    if (vk->in_commands && vk->active_cmd) {
        if (vk->cmd_has_work) {
            X3dVkFrameSlot *slot = &vk->frames[vk->frame_idx];
            if (vk->procs.EndCommandBuffer(vk->active_cmd) != VK_SUCCESS) return X3D_ERR_BACKEND;
            vk->procs.ResetFences(vk->device, 1u, &slot->fence);
            VkSubmitInfo si;
            memset(&si, 0, sizeof(si));
            si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            si.commandBufferCount = 1u;
            si.pCommandBuffers = &vk->active_cmd;
            if (vk->procs.QueueSubmit(vk->queue, 1u, &si, slot->fence) != VK_SUCCESS) {
                return X3D_ERR_BACKEND;
            }
            if (vk->procs.WaitForFences(vk->device, 1u, &slot->fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
                return X3D_ERR_DEVICE_LOST;
            }
            vk->procs.ResetFences(vk->device, 1u, &slot->fence);
            slot->fence_pending = false;
            X3dStatus pst = x3d_vk_prepare_frame_slot(vk, slot);
            if (pst != X3D_OK) return pst;
            if (vk->procs.ResetCommandBuffer) {
                vk->procs.ResetCommandBuffer(slot->cmd_buf, 0u);
            }
            VkCommandBufferBeginInfo bi;
            memset(&bi, 0, sizeof(bi));
            bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            if (vk->procs.BeginCommandBuffer(slot->cmd_buf, &bi) != VK_SUCCESS) {
                return X3D_ERR_BACKEND;
            }
            vk->active_cmd = slot->cmd_buf;
            vk->cmd_has_work = false;
        }
    }
    for (uint32_t i = 0u; i < X3D_VK_RING_FRAMES; ++i) {
        if (vk->frames[i].fence_pending) {
            if (vk->procs.WaitForFences(vk->device, 1u, &vk->frames[i].fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
                return X3D_ERR_DEVICE_LOST;
            }
            vk->procs.ResetFences(vk->device, 1u, &vk->frames[i].fence);
            vk->frames[i].fence_pending = false;
        }
    }
    return X3D_OK;
}

/* =========================================================================
 * Buffers
 * ========================================================================= */

static X3dStatus x3d_vk_write_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                                     const void *data, uint64_t bytes);

static X3dStatus x3d_vk_create_buffer(X3dDevice *dev, uint64_t byte_size, uint32_t usage,
                                      const void *initial_data, X3dBuffer **out_buf)
{
    if (!dev || !dev->impl || !out_buf || byte_size == 0ULL) return X3D_ERR_INVALID_ARG;
    *out_buf = NULL;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;

    VkFlags vk_usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (usage & X3D_BUF_VERTEX)  vk_usage |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    if (usage & X3D_BUF_INDEX)   vk_usage |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    if (usage & X3D_BUF_UNIFORM) vk_usage |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    if (usage & X3D_BUF_STORAGE) vk_usage |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    if ((usage & (X3D_BUF_VERTEX | X3D_BUF_INDEX | X3D_BUF_UNIFORM | X3D_BUF_STORAGE)) == 0u) {
        vk_usage |= VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    }

    VkBufferCreateInfo bci;
    memset(&bci, 0, sizeof(bci));
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size  = x3d_vk_align_up(byte_size, 16ULL);
    bci.usage = vk_usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    VkBuffer vbuf = VK_NULL_HANDLE;
    if (vk->procs.CreateBuffer(vk->device, &bci, NULL, &vbuf) != VK_SUCCESS) {
        return X3D_ERR_NOMEM;
    }

    VkMemoryRequirements req;
    memset(&req, 0, sizeof(req));
    vk->procs.GetBufferMemoryRequirements(vk->device, vbuf, &req);
    if (req.size < bci.size) req.size = bci.size;

    VkFlags req_props = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    VkFlags pref_props = 0u;
    if (usage & (X3D_BUF_MAP_READ | X3D_BUF_MAP_WRITE)) {
        req_props = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        pref_props = (usage & X3D_BUF_MAP_READ) ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT
                                                : VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    }

    X3dBuffer *b = (X3dBuffer *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dBuffer));
    if (!b) {
        vk->procs.DestroyBuffer(vk->device, vbuf, NULL);
        return X3D_ERR_NOMEM;
    }

    X3dStatus st = x3d_vk_mem_alloc(dev, &req, req_props, pref_props, true, false, NULL, &b->alloc);
    if (st != X3D_OK) {
        vk->procs.DestroyBuffer(vk->device, vbuf, NULL);
        x3d_free(&dev->alloc, b, sizeof(X3dBuffer));
        return st;
    }
    if (vk->procs.BindBufferMemory(vk->device, vbuf, b->alloc.memory, b->alloc.offset) != VK_SUCCESS) {
        x3d_vk_mem_free(dev, &b->alloc);
        vk->procs.DestroyBuffer(vk->device, vbuf, NULL);
        x3d_free(&dev->alloc, b, sizeof(X3dBuffer));
        return X3D_ERR_BACKEND;
    }

    b->buffer = vbuf;
    b->byte_size = byte_size;
    b->usage = usage;

    if (initial_data) {
        if (b->alloc.mapped) {
            memcpy(b->alloc.mapped, initial_data, (size_t)byte_size);
        } else {
            st = x3d_vk_write_buffer(dev, b, 0ULL, initial_data, byte_size);
            if (st != X3D_OK) {
                vk->procs.DestroyBuffer(vk->device, b->buffer, NULL);
                x3d_vk_mem_free(dev, &b->alloc);
                x3d_free(&dev->alloc, b, sizeof(X3dBuffer));
                return st;
            }
        }
    }

    *out_buf = b;
    return X3D_OK;
}

static void x3d_vk_destroy_buffer(X3dDevice *dev, X3dBuffer *buf)
{
    if (!dev || !dev->impl || !buf) return;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (buf->buffer) vk->procs.DestroyBuffer(vk->device, buf->buffer, NULL);
    x3d_vk_mem_free(dev, &buf->alloc);
    x3d_free(&dev->alloc, buf, sizeof(X3dBuffer));
}

static X3dStatus x3d_vk_write_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                                     const void *data, uint64_t bytes)
{
    if (!dev || !dev->impl || !buf || (!data && bytes > 0ULL)) return X3D_ERR_INVALID_ARG;
    if (offset > buf->byte_size || bytes > buf->byte_size - offset) return X3D_ERR_INVALID_ARG;
    if (bytes == 0ULL) return X3D_OK;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (buf->alloc.mapped && x3d_vk_is_gpu_idle(vk)) {
        memcpy(buf->alloc.mapped + offset, data, (size_t)bytes);
        return X3D_OK;
    }

    if (vk->in_commands && vk->active_cmd && !vk->in_render_pass) {
        VkBuffer rbuf = VK_NULL_HANDLE;
        VkDeviceSize roff = 0ULL;
        uint8_t *rptr = NULL;
        X3dStatus st = x3d_vk_ring_alloc(dev, bytes, 16ULL, &rbuf, &roff, &rptr);
        if (st != X3D_OK) return st;
        memcpy(rptr, data, (size_t)bytes);
        vk->stats.ring_bytes_uploaded += bytes;

        VkBufferCopy bc = { roff, offset, bytes };
        vk->procs.CmdCopyBuffer(vk->active_cmd, rbuf, buf->buffer, 1u, &bc);
        vk->cmd_has_work = true;

        VkBufferMemoryBarrier bmb;
        memset(&bmb, 0, sizeof(bmb));
        bmb.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
        bmb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        bmb.dstAccessMask = VK_ACCESS_INDEX_READ_BIT | VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT |
                            VK_ACCESS_UNIFORM_READ_BIT | VK_ACCESS_SHADER_READ_BIT |
                            VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT;
        bmb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        bmb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        bmb.buffer = buf->buffer;
        bmb.offset = offset;
        bmb.size   = bytes;
        vk->procs.CmdPipelineBarrier(vk->active_cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
            VK_PIPELINE_STAGE_TRANSFER_BIT,
            0u, 0u, NULL, 1u, &bmb, 0u, NULL);
        return X3D_OK;
    }

    if (buf->alloc.mapped) {
        if (!vk->in_commands) {
            X3dStatus wst = x3d_vk_flush_and_wait(dev);
            if (wst != X3D_OK) return wst;
        }
        memcpy(buf->alloc.mapped + offset, data, (size_t)bytes);
        return X3D_OK;
    }

    if (vk->in_render_pass) return X3D_ERR_VALIDATION;

    VkBuffer rbuf = VK_NULL_HANDLE;
    VkDeviceSize roff = 0ULL;
    uint8_t *rptr = NULL;
    X3dStatus st = x3d_vk_ring_alloc(dev, bytes, 16ULL, &rbuf, &roff, &rptr);
    if (st != X3D_OK) return st;
    memcpy(rptr, data, (size_t)bytes);
    vk->stats.ring_bytes_uploaded += bytes;

    VkCommandBuffer cmd = VK_NULL_HANDLE;
    st = x3d_vk_aux_begin(vk, &cmd);
    if (st != X3D_OK) return st;
    VkBufferCopy bc = { roff, offset, bytes };
    vk->procs.CmdCopyBuffer(cmd, rbuf, buf->buffer, 1u, &bc);
    st = x3d_vk_aux_submit_wait(vk);
    if (!vk->in_commands) {
        vk->frames[vk->frame_idx].cur_ring = 0u;
        vk->frames[vk->frame_idx].cur_offset = 0ULL;
    }
    return st;
}

static X3dStatus x3d_vk_read_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset,
                                    void *dst, uint64_t bytes)
{
    if (!dev || !dev->impl || !buf || (!dst && bytes > 0ULL)) return X3D_ERR_INVALID_ARG;
    if (offset > buf->byte_size || bytes > buf->byte_size - offset) return X3D_ERR_INVALID_ARG;
    if (bytes == 0ULL) return X3D_OK;

    X3dStatus st = x3d_vk_flush_and_wait(dev);
    if (st != X3D_OK) return st;

    if (buf->alloc.mapped) {
        memcpy(dst, buf->alloc.mapped + offset, (size_t)bytes);
        return X3D_OK;
    }

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    VkBuffer rbuf = VK_NULL_HANDLE;
    VkDeviceSize roff = 0ULL;
    uint8_t *rptr = NULL;
    st = x3d_vk_ring_alloc(dev, bytes, 16ULL, &rbuf, &roff, &rptr);
    if (st != X3D_OK) return st;

    VkCommandBuffer cmd = VK_NULL_HANDLE;
    st = x3d_vk_aux_begin(vk, &cmd);
    if (st != X3D_OK) return st;
    VkBufferCopy bc = { offset, roff, bytes };
    vk->procs.CmdCopyBuffer(cmd, buf->buffer, rbuf, 1u, &bc);
    VkMemoryBarrier mb = {
        VK_STRUCTURE_TYPE_MEMORY_BARRIER, NULL,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT
    };
    vk->procs.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_HOST_BIT, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
    st = x3d_vk_aux_submit_wait(vk);
    if (st == X3D_OK) {
        memcpy(dst, rptr, (size_t)bytes);
    }
    if (!vk->in_commands) {
        vk->frames[vk->frame_idx].cur_ring = 0u;
        vk->frames[vk->frame_idx].cur_offset = 0ULL;
    }
    return st;
}

/* =========================================================================
 * Textures, Views, Mipmaps & External DMA-BUF Surfaces
 * ========================================================================= */

static void x3d_vk_evict_fbo_for_tex(X3dVkImpl *vk, uint64_t tex_uid)
{
    if (!vk->fbo_cache || tex_uid == 0ULL) return;
    for (uint32_t i = 0u; i < vk->fbo_cache_cap; ++i) {
        X3dVkFboEntry *e = &vk->fbo_cache[i];
        if (!e->occupied) continue;
        bool match = false;
        for (uint32_t a = 0u; a < e->key.att_count; ++a) {
            if (e->key.tex_uids[a] == tex_uid) {
                match = true;
                break;
            }
        }
        if (match) {
            if (e->framebuffer) {
                vk->procs.DestroyFramebuffer(vk->device, e->framebuffer, NULL);
                e->framebuffer = VK_NULL_HANDLE;
            }
            memset(&e->key, 0, sizeof(e->key));
            e->hash = 0ULL;
        }
    }
}

static VkImageViewType x3d_vk_default_view_type(X3dTextureDim dim)
{
    switch (dim) {
        case X3D_TEX_DIM_RHI_2D:       return VK_IMAGE_VIEW_TYPE_2D;
        case X3D_TEX_DIM_RHI_3D:       return VK_IMAGE_VIEW_TYPE_3D;
        case X3D_TEX_DIM_RHI_CUBE:     return VK_IMAGE_VIEW_TYPE_CUBE;
        case X3D_TEX_DIM_RHI_2D_ARRAY: return VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    }
    return VK_IMAGE_VIEW_TYPE_2D;
}

static X3dStatus x3d_vk_init_tex_layouts(X3dDevice *dev, X3dTexture *t, VkImageLayout init_layout)
{
    uint32_t sub = t->desc.mip_level_count * t->array_layers;
    if (sub == 0u) sub = 1u;
    t->total_subres = sub;
    if (sub <= X3D_VK_INLINE_SUBRES_CAP) {
        t->subres_layouts = t->inline_layouts;
    } else {
        t->subres_layouts = (VkImageLayout *)x3d_calloc(&dev->alloc, sub, sizeof(VkImageLayout));
        if (!t->subres_layouts) return X3D_ERR_NOMEM;
    }
    for (uint32_t i = 0u; i < sub; ++i) {
        t->subres_layouts[i] = init_layout;
    }
    return X3D_OK;
}

static VkImageView x3d_vk_get_tex_view(X3dDevice *dev, X3dTexture *tex,
                                       VkImageViewType view_type, VkFlags aspect,
                                       uint32_t base_mip, uint32_t mip_count,
                                       uint32_t base_layer, uint32_t layer_count)
{
    if (!tex || !tex->image) return VK_NULL_HANDLE;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;

    uint32_t total_mips = tex->desc.mip_level_count;
    uint32_t total_layers = tex->array_layers;
    if (base_mip >= total_mips) base_mip = total_mips - 1u;
    if (mip_count == 0u || base_mip + mip_count > total_mips) mip_count = total_mips - base_mip;
    if (tex->desc.dim != X3D_TEX_DIM_RHI_3D) {
        if (base_layer >= total_layers) base_layer = total_layers - 1u;
        if (layer_count == 0u || base_layer + layer_count > total_layers) {
            layer_count = total_layers - base_layer;
        }
    }

    if (view_type == x3d_vk_default_view_type(tex->desc.dim) &&
        aspect == tex->sample_aspect &&
        base_mip == 0u && mip_count == total_mips &&
        base_layer == 0u && layer_count == total_layers &&
        tex->default_view != VK_NULL_HANDLE) {
        return tex->default_view;
    }

    for (uint32_t i = 0u; i < tex->extra_view_count; ++i) {
        const X3dVkTexView *ev = &tex->extra_views[i];
        if (ev->view_type == view_type && ev->aspect == aspect &&
            ev->base_mip == base_mip && ev->mip_count == mip_count &&
            ev->base_layer == base_layer && ev->layer_count == layer_count) {
            return ev->view;
        }
    }

    VkImageViewCreateInfo ivci;
    memset(&ivci, 0, sizeof(ivci));
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = tex->image;
    ivci.viewType = view_type;
    ivci.format = tex->vk_fmt;
    ivci.subresourceRange.aspectMask = aspect;
    ivci.subresourceRange.baseMipLevel = base_mip;
    ivci.subresourceRange.levelCount = mip_count;
    ivci.subresourceRange.baseArrayLayer = base_layer;
    ivci.subresourceRange.layerCount = layer_count;

    VkImageView view = VK_NULL_HANDLE;
    if (vk->procs.CreateImageView(vk->device, &ivci, NULL, &view) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }

    if (tex->extra_view_count == tex->extra_view_cap) {
        uint32_t ncap = tex->extra_view_cap ? tex->extra_view_cap * 2u : 4u;
        X3dVkTexView *nv = (X3dVkTexView *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkTexView));
        if (!nv) {
            vk->procs.DestroyImageView(vk->device, view, NULL);
            return VK_NULL_HANDLE;
        }
        if (tex->extra_views) {
            memcpy(nv, tex->extra_views, (size_t)tex->extra_view_count * sizeof(X3dVkTexView));
            x3d_free(&dev->alloc, tex->extra_views, (size_t)tex->extra_view_cap * sizeof(X3dVkTexView));
        }
        tex->extra_views = nv;
        tex->extra_view_cap = ncap;
    }
    X3dVkTexView *dst = &tex->extra_views[tex->extra_view_count++];
    dst->view = view;
    dst->view_type = view_type;
    dst->aspect = aspect;
    dst->base_mip = base_mip;
    dst->mip_count = mip_count;
    dst->base_layer = base_layer;
    dst->layer_count = layer_count;
    return view;
}
static X3dStatus x3d_vk_create_texture(X3dDevice *dev, const X3dTextureDesc *desc, X3dTexture **out_tex)
{
    if (!dev || !dev->impl || !desc || !out_tex) return X3D_ERR_INVALID_ARG;
    *out_tex = NULL;
    if (desc->width == 0u || desc->height == 0u) return X3D_ERR_INVALID_ARG;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    VkFormat vfmt = x3d_vk_map_format(vk, desc->format);
    if (vfmt == VK_FORMAT_UNDEFINED) return X3D_ERR_UNSUPPORTED;

    uint32_t samples = desc->sample_count ? desc->sample_count : 1u;
    if (samples != 1u && samples != 4u) return X3D_ERR_UNSUPPORTED;
    if (samples == 4u && !vk->caps.supports_msaa_4x) return X3D_ERR_UNSUPPORTED;

    uint32_t mips = desc->mip_level_count ? desc->mip_level_count : 1u;
    if (samples > 1u && (mips > 1u || desc->dim != X3D_TEX_DIM_RHI_2D)) return X3D_ERR_INVALID_ARG;

    uint32_t d_or_l = desc->depth_or_array_layers ? desc->depth_or_array_layers : 1u;
    uint32_t extent_depth = 1u;
    uint32_t array_layers = 1u;
    VkImageType img_type = VK_IMAGE_TYPE_2D;
    VkFlags img_flags = 0u;

    switch (desc->dim) {
        case X3D_TEX_DIM_RHI_2D:
            if (desc->width > vk->caps.max_texture_2d || desc->height > vk->caps.max_texture_2d) return X3D_ERR_LIMIT;
            break;
        case X3D_TEX_DIM_RHI_3D:
            if (desc->width > vk->caps.max_texture_3d || desc->height > vk->caps.max_texture_3d ||
                d_or_l > vk->caps.max_texture_3d) return X3D_ERR_LIMIT;
            img_type = VK_IMAGE_TYPE_3D;
            extent_depth = d_or_l;
            if (desc->usage & X3D_TEX_RENDER_ATTACHMENT) {
                img_flags |= VK_IMAGE_CREATE_2D_ARRAY_COMPATIBLE_BIT;
            }
            break;
        case X3D_TEX_DIM_RHI_CUBE:
            if (desc->width != desc->height || desc->width > vk->caps.max_texture_cube) return X3D_ERR_LIMIT;
            d_or_l = 6u;
            array_layers = 6u;
            img_flags |= VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
            break;
        case X3D_TEX_DIM_RHI_2D_ARRAY:
            if (desc->width > vk->caps.max_texture_2d || desc->height > vk->caps.max_texture_2d ||
                d_or_l > vk->caps.max_array_layers) return X3D_ERR_LIMIT;
            array_layers = d_or_l;
            break;
        default:
            return X3D_ERR_INVALID_ARG;
    }

    bool is_ds = x3d_format_is_depth_stencil(desc->format);
    VkFlags vusage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (desc->usage & X3D_TEX_SAMPLED) vusage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    if (desc->usage & X3D_TEX_STORAGE) vusage |= VK_IMAGE_USAGE_STORAGE_BIT;
    if (desc->usage & X3D_TEX_RENDER_ATTACHMENT) {
        vusage |= is_ds ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    }
    if (desc->usage == 0u) vusage |= VK_IMAGE_USAGE_SAMPLED_BIT;

    X3dTexture *t = (X3dTexture *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dTexture));
    if (!t) return X3D_ERR_NOMEM;
    t->uid = ++vk->next_tex_uid;
    t->desc = *desc;
    t->desc.mip_level_count = mips;
    t->desc.sample_count = samples;
    t->desc.depth_or_array_layers = d_or_l;
    t->vk_fmt = vfmt;
    t->array_layers = array_layers;
    t->owns_image = true;
    x3d_vk_fmt_aspects(vfmt, &t->full_aspect, &t->sample_aspect);

    if (x3d_vk_init_tex_layouts(dev, t, VK_IMAGE_LAYOUT_UNDEFINED) != X3D_OK) {
        x3d_free(&dev->alloc, t, sizeof(X3dTexture));
        return X3D_ERR_NOMEM;
    }

    bool want_ext = ((desc->usage & X3D_TEX_SHAREABLE_SURFACE) != 0u) &&
                    vk->has_ext_mem_fd && (desc->dim == X3D_TEX_DIM_RHI_2D) &&
                    (mips == 1u) && (samples == 1u) && !is_ds;

    VkExternalMemoryImageCreateInfo ext_img_ci = {
        VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, NULL, vk->ext_handle_type
    };
    VkExportMemoryAllocateInfo exp_mem_ai = {
        VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO, NULL, vk->ext_handle_type
    };

    VkImageCreateInfo ici;
    memset(&ici, 0, sizeof(ici));
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.pNext = want_ext ? &ext_img_ci : NULL;
    ici.flags = img_flags;
    ici.imageType = img_type;
    ici.format = vfmt;
    ici.extent.width = desc->width;
    ici.extent.height = desc->height;
    ici.extent.depth = extent_depth;
    ici.mipLevels = mips;
    ici.arrayLayers = array_layers;
    ici.samples = (samples == 4u) ? VK_SAMPLE_COUNT_4_BIT : VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = vusage;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    VkImage img = VK_NULL_HANDLE;
    if (vk->procs.CreateImage(vk->device, &ici, NULL, &img) != VK_SUCCESS && want_ext) {
        want_ext = false;
        ici.pNext = NULL;
    }
    if (img == VK_NULL_HANDLE && vk->procs.CreateImage(vk->device, &ici, NULL, &img) != VK_SUCCESS) {
        if (t->subres_layouts != t->inline_layouts) {
            x3d_free(&dev->alloc, t->subres_layouts, (size_t)t->total_subres * sizeof(VkImageLayout));
        }
        x3d_free(&dev->alloc, t, sizeof(X3dTexture));
        return X3D_ERR_NOMEM;
    }

    VkMemoryRequirements req;
    memset(&req, 0, sizeof(req));
    vk->procs.GetImageMemoryRequirements(vk->device, img, &req);
    if (req.size == 0ULL) req.size = 4096ULL;

    X3dStatus st = x3d_vk_mem_alloc(dev, &req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0u,
                                    false, want_ext, want_ext ? &exp_mem_ai : NULL, &t->alloc);
    if (st != X3D_OK && want_ext) {
        vk->procs.DestroyImage(vk->device, img, NULL);
        want_ext = false;
        ici.pNext = NULL;
        if (vk->procs.CreateImage(vk->device, &ici, NULL, &img) != VK_SUCCESS) {
            if (t->subres_layouts != t->inline_layouts) {
                x3d_free(&dev->alloc, t->subres_layouts, (size_t)t->total_subres * sizeof(VkImageLayout));
            }
            x3d_free(&dev->alloc, t, sizeof(X3dTexture));
            return X3D_ERR_NOMEM;
        }
        vk->procs.GetImageMemoryRequirements(vk->device, img, &req);
        if (req.size == 0ULL) req.size = 4096ULL;
        st = x3d_vk_mem_alloc(dev, &req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0u,
                              false, false, NULL, &t->alloc);
    }
    if (st != X3D_OK || vk->procs.BindImageMemory(vk->device, img, t->alloc.memory, t->alloc.offset) != VK_SUCCESS) {
        x3d_vk_mem_free(dev, &t->alloc);
        vk->procs.DestroyImage(vk->device, img, NULL);
        if (t->subres_layouts != t->inline_layouts) {
            x3d_free(&dev->alloc, t->subres_layouts, (size_t)t->total_subres * sizeof(VkImageLayout));
        }
        x3d_free(&dev->alloc, t, sizeof(X3dTexture));
        return (st != X3D_OK) ? st : X3D_ERR_BACKEND;
    }

    t->image = img;
    t->is_exportable = want_ext;
    t->stride_bytes = desc->width * x3d_format_bytes_per_pixel(desc->format);

    VkImageViewCreateInfo ivci;
    memset(&ivci, 0, sizeof(ivci));
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = img;
    ivci.viewType = x3d_vk_default_view_type(desc->dim);
    ivci.format = vfmt;
    ivci.subresourceRange.aspectMask = t->sample_aspect;
    ivci.subresourceRange.baseMipLevel = 0u;
    ivci.subresourceRange.levelCount = mips;
    ivci.subresourceRange.baseArrayLayer = 0u;
    ivci.subresourceRange.layerCount = array_layers;
    if (vk->procs.CreateImageView(vk->device, &ivci, NULL, &t->default_view) != VK_SUCCESS) {
        vk->procs.DestroyImage(vk->device, img, NULL);
        x3d_vk_mem_free(dev, &t->alloc);
        if (t->subres_layouts != t->inline_layouts) {
            x3d_free(&dev->alloc, t->subres_layouts, (size_t)t->total_subres * sizeof(VkImageLayout));
        }
        x3d_free(&dev->alloc, t, sizeof(X3dTexture));
        return X3D_ERR_BACKEND;
    }

    if (desc->usage & (X3D_TEX_SAMPLED | X3D_TEX_STORAGE)) {
        x3d_vk_pending_tex_add(dev, t);
    }

    *out_tex = t;
    return X3D_OK;
}

static void x3d_vk_destroy_texture(X3dDevice *dev, X3dTexture *tex)
{
    if (!dev || !dev->impl || !tex) return;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    x3d_vk_pending_tex_remove(vk, tex);
    x3d_vk_evict_fbo_for_tex(vk, tex->uid);

    if (tex->extra_views) {
        for (uint32_t i = 0u; i < tex->extra_view_count; ++i) {
            if (tex->extra_views[i].view) {
                vk->procs.DestroyImageView(vk->device, tex->extra_views[i].view, NULL);
            }
        }
        x3d_free(&dev->alloc, tex->extra_views, (size_t)tex->extra_view_cap * sizeof(X3dVkTexView));
    }
    if (tex->default_view) {
        vk->procs.DestroyImageView(vk->device, tex->default_view, NULL);
    }
    if (tex->owns_image && tex->image) {
        vk->procs.DestroyImage(vk->device, tex->image, NULL);
    }
    x3d_vk_mem_free(dev, &tex->alloc);
    if (tex->subres_layouts && tex->subres_layouts != tex->inline_layouts) {
        x3d_free(&dev->alloc, tex->subres_layouts, (size_t)tex->total_subres * sizeof(VkImageLayout));
    }
    x3d_free(&dev->alloc, tex, sizeof(X3dTexture));
}

static X3dStatus x3d_vk_write_texture(X3dDevice *dev, X3dTexture *tex,
                                      uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                                      uint32_t width, uint32_t height, uint32_t depth_or_layers,
                                      const void *pixels, uint32_t bytes_per_row, uint32_t rows_per_image)
{
    if (!dev || !dev->impl || !tex || !tex->image || !pixels) return X3D_ERR_INVALID_ARG;
    if (width == 0u || height == 0u || mip_level >= tex->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (tex->desc.sample_count > 1u) return X3D_ERR_UNSUPPORTED;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (vk->in_render_pass || vk->in_compute_pass) return X3D_ERR_VALIDATION;
    if (tex->full_aspect == (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)) {
        return X3D_ERR_UNSUPPORTED;
    }

    uint32_t mip_w = x3d_vk_mip_dim(tex->desc.width, mip_level);
    uint32_t mip_h = x3d_vk_mip_dim(tex->desc.height, mip_level);
    if (x > mip_w || width > mip_w - x || y > mip_h || height > mip_h - y) return X3D_ERR_INVALID_ARG;

    uint32_t d_or_l = depth_or_layers ? depth_or_layers : 1u;
    if (tex->desc.dim == X3D_TEX_DIM_RHI_3D) {
        uint32_t mip_d = x3d_vk_mip_dim(tex->desc.depth_or_array_layers, mip_level);
        if (z_or_slice > mip_d || d_or_l > mip_d - z_or_slice) return X3D_ERR_INVALID_ARG;
    } else {
        if (z_or_slice > tex->array_layers || d_or_l > tex->array_layers - z_or_slice) {
            return X3D_ERR_INVALID_ARG;
        }
    }

    uint32_t bw = 1u, bh = 1u, bbytes = 0u;
    uint32_t tight_bpr = 0u, tight_rows = 0u;
    if (x3d_vk_fmt_is_compressed(tex->desc.format, &bw, &bh, &bbytes)) {
        tight_bpr  = ((width + bw - 1u) / bw) * bbytes;
        tight_rows = (height + bh - 1u) / bh;
    } else {
        uint32_t bpp = x3d_format_bytes_per_pixel(tex->desc.format);
        if (!bpp) return X3D_ERR_UNSUPPORTED;
        tight_bpr  = width * bpp;
        tight_rows = height;
    }
    uint32_t src_bpr = bytes_per_row ? bytes_per_row : tight_bpr;
    uint32_t src_rpi = rows_per_image ? rows_per_image : tight_rows;
    if (src_bpr < tight_bpr || src_rpi < tight_rows) return X3D_ERR_INVALID_ARG;

    size_t dst_slice_bytes = (size_t)tight_bpr * (size_t)tight_rows;
    size_t total_bytes     = dst_slice_bytes * (size_t)d_or_l;
    size_t src_slice_bytes = (size_t)src_bpr * (size_t)src_rpi;

    VkBuffer stage_buf = VK_NULL_HANDLE;
    VkDeviceSize stage_off = 0ULL;
    uint8_t *stage_ptr = NULL;
    X3dStatus st = x3d_vk_ring_alloc(dev, (VkDeviceSize)total_bytes, 256ULL,
                                     &stage_buf, &stage_off, &stage_ptr);
    if (st != X3D_OK) return st;

    if (src_bpr == tight_bpr && src_rpi == tight_rows) {
        memcpy(stage_ptr, pixels, total_bytes);
    } else {
        const uint8_t *sp = (const uint8_t *)pixels;
        for (uint32_t s = 0u; s < d_or_l; ++s) {
            for (uint32_t r = 0u; r < tight_rows; ++r) {
                memcpy(stage_ptr + (size_t)s * dst_slice_bytes + (size_t)r * tight_bpr,
                       sp + (size_t)s * src_slice_bytes + (size_t)r * src_bpr,
                       tight_bpr);
            }
        }
    }
    vk->stats.ring_bytes_uploaded += total_bytes;

    bool use_aux = !vk->in_commands;
    VkCommandBuffer cmd = vk->active_cmd;
    if (use_aux) {
        st = x3d_vk_aux_begin(vk, &cmd);
        if (st != X3D_OK) return st;
    } else {
        vk->cmd_has_work = true;
    }

    uint32_t base_layer  = (tex->desc.dim == X3D_TEX_DIM_RHI_3D) ? 0u : z_or_slice;
    uint32_t layer_count = (tex->desc.dim == X3D_TEX_DIM_RHI_3D) ? 1u : d_or_l;
    x3d_vk_transition_image(vk, cmd, tex, mip_level, 1u, base_layer, layer_count,
                            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    VkBufferImageCopy bic;
    memset(&bic, 0, sizeof(bic));
    bic.bufferOffset = stage_off;
    bic.bufferRowLength = 0u;
    bic.bufferImageHeight = 0u;
    bic.imageSubresource.aspectMask = tex->full_aspect;
    bic.imageSubresource.mipLevel = mip_level;
    bic.imageSubresource.baseArrayLayer = base_layer;
    bic.imageSubresource.layerCount = layer_count;
    bic.imageOffset.x = (int32_t)x;
    bic.imageOffset.y = (int32_t)y;
    bic.imageOffset.z = (tex->desc.dim == X3D_TEX_DIM_RHI_3D) ? (int32_t)z_or_slice : 0;
    bic.imageExtent.width = width;
    bic.imageExtent.height = height;
    bic.imageExtent.depth = (tex->desc.dim == X3D_TEX_DIM_RHI_3D) ? d_or_l : 1u;
    vk->procs.CmdCopyBufferToImage(cmd, stage_buf, tex->image,
                                   VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &bic);

    if (tex->desc.usage & X3D_TEX_STORAGE) {
        x3d_vk_transition_image(vk, cmd, tex, mip_level, 1u, base_layer, layer_count,
                                VK_IMAGE_LAYOUT_GENERAL);
    } else if (tex->desc.usage & X3D_TEX_SAMPLED) {
        x3d_vk_transition_image(vk, cmd, tex, mip_level, 1u, base_layer, layer_count,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    if (use_aux) {
        st = x3d_vk_aux_submit_wait(vk);
        vk->frames[vk->frame_idx].cur_ring = 0u;
        vk->frames[vk->frame_idx].cur_offset = 0ULL;
    }
    return st;
}

static X3dStatus x3d_vk_read_texture(X3dDevice *dev, X3dTexture *tex,
                                     uint32_t mip_level, uint32_t x, uint32_t y, uint32_t z_or_slice,
                                     uint32_t width, uint32_t height,
                                     void *dst_pixels, uint32_t dst_bytes_per_row)
{
    if (!dev || !dev->impl || !tex || !tex->image || !dst_pixels) return X3D_ERR_INVALID_ARG;
    if (width == 0u || height == 0u || mip_level >= tex->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
    if (tex->desc.sample_count > 1u) return X3D_ERR_UNSUPPORTED;

    uint32_t mip_w = x3d_vk_mip_dim(tex->desc.width, mip_level);
    uint32_t mip_h = x3d_vk_mip_dim(tex->desc.height, mip_level);
    if (x > mip_w || width > mip_w - x || y > mip_h || height > mip_h - y) return X3D_ERR_INVALID_ARG;

    uint32_t bpp = x3d_format_bytes_per_pixel(tex->desc.format);
    if (!bpp) return X3D_ERR_UNSUPPORTED;
    uint32_t dst_bpr = dst_bytes_per_row ? dst_bytes_per_row : (width * bpp);
    if (dst_bpr < width * bpp) return X3D_ERR_INVALID_ARG;

    X3dStatus st = x3d_vk_flush_and_wait(dev);
    if (st != X3D_OK) return st;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    uint32_t base_layer = (tex->desc.dim == X3D_TEX_DIM_RHI_3D || tex->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : z_or_slice;
    int32_t  z_off      = (tex->desc.dim == X3D_TEX_DIM_RHI_3D) ? (int32_t)z_or_slice : 0;

    if (tex->full_aspect == (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)) {
        size_t d_bytes = (size_t)width * height * 4u;
        size_t s_bytes = (size_t)width * height * 1u;
        VkBuffer dbuf = VK_NULL_HANDLE, sbuf = VK_NULL_HANDLE;
        VkDeviceSize doff = 0ULL, soff = 0ULL;
        uint8_t *dptr = NULL, *sptr = NULL;
        st = x3d_vk_ring_alloc(dev, (VkDeviceSize)d_bytes, 256ULL, &dbuf, &doff, &dptr);
        if (st != X3D_OK) return st;
        st = x3d_vk_ring_alloc(dev, (VkDeviceSize)s_bytes, 256ULL, &sbuf, &soff, &sptr);
        if (st != X3D_OK) return st;

        VkCommandBuffer cmd = VK_NULL_HANDLE;
        st = x3d_vk_aux_begin(vk, &cmd);
        if (st != X3D_OK) return st;
        x3d_vk_transition_image(vk, cmd, tex, mip_level, 1u, base_layer, 1u,
                                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

        VkBufferImageCopy bic_d;
        memset(&bic_d, 0, sizeof(bic_d));
        bic_d.bufferOffset = doff;
        bic_d.imageSubresource.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
        bic_d.imageSubresource.mipLevel = mip_level;
        bic_d.imageSubresource.baseArrayLayer = base_layer;
        bic_d.imageSubresource.layerCount = 1u;
        bic_d.imageOffset.x = (int32_t)x;
        bic_d.imageOffset.y = (int32_t)y;
        bic_d.imageOffset.z = z_off;
        bic_d.imageExtent.width = width;
        bic_d.imageExtent.height = height;
        bic_d.imageExtent.depth = 1u;
        vk->procs.CmdCopyImageToBuffer(cmd, tex->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                       dbuf, 1u, &bic_d);

        VkBufferImageCopy bic_s = bic_d;
        bic_s.bufferOffset = soff;
        bic_s.imageSubresource.aspectMask = VK_IMAGE_ASPECT_STENCIL_BIT;
        vk->procs.CmdCopyImageToBuffer(cmd, tex->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                       sbuf, 1u, &bic_s);

        VkMemoryBarrier mb = {
            VK_STRUCTURE_TYPE_MEMORY_BARRIER, NULL,
            VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT
        };
        vk->procs.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                     VK_PIPELINE_STAGE_HOST_BIT, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
        if (tex->desc.usage & X3D_TEX_SAMPLED) {
            x3d_vk_transition_image(vk, cmd, tex, mip_level, 1u, base_layer, 1u,
                                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        st = x3d_vk_aux_submit_wait(vk);
        if (st == X3D_OK) {
            uint8_t *out_p = (uint8_t *)dst_pixels;
            bool is_f32_d = (tex->vk_fmt == VK_FORMAT_D32_SFLOAT_S8_UINT);
            for (uint32_t r = 0u; r < height; ++r) {
                uint8_t *row_out = out_p + (size_t)r * dst_bpr;
                for (uint32_t c = 0u; c < width; ++c) {
                    size_t idx = (size_t)r * width + c;
                    uint8_t sv = sptr[idx];
                    if (bpp == 8u) {
                        memcpy(row_out + c * 8u, dptr + idx * 4u, 4u);
                        row_out[c * 8u + 4u] = sv;
                        row_out[c * 8u + 5u] = 0u;
                        row_out[c * 8u + 6u] = 0u;
                        row_out[c * 8u + 7u] = 0u;
                    } else if (is_f32_d) {
                        float dv = 0.0f;
                        memcpy(&dv, dptr + idx * 4u, 4u);
                        if (dv < 0.0f) dv = 0.0f;
                        if (dv > 1.0f) dv = 1.0f;
                        uint32_t packed = ((uint32_t)(dv * 16777215.0f + 0.5f) & 0xFFFFFFu) | ((uint32_t)sv << 24u);
                        memcpy(row_out + c * 4u, &packed, 4u);
                    } else {
                        uint32_t d24 = 0u;
                        memcpy(&d24, dptr + idx * 4u, 4u);
                        uint32_t packed = (d24 & 0xFFFFFFu) | ((uint32_t)sv << 24u);
                        memcpy(row_out + c * 4u, &packed, 4u);
                    }
                }
            }
        }
        if (!vk->in_commands) {
            vk->frames[vk->frame_idx].cur_ring = 0u;
            vk->frames[vk->frame_idx].cur_offset = 0ULL;
        }
        return st;
    }

    size_t stage_bpr   = (size_t)width * bpp;
    size_t total_bytes = stage_bpr * height;
    VkBuffer rbuf = VK_NULL_HANDLE;
    VkDeviceSize roff = 0ULL;
    uint8_t *rptr = NULL;
    st = x3d_vk_ring_alloc(dev, (VkDeviceSize)total_bytes, 256ULL, &rbuf, &roff, &rptr);
    if (st != X3D_OK) return st;

    VkCommandBuffer cmd = VK_NULL_HANDLE;
    st = x3d_vk_aux_begin(vk, &cmd);
    if (st != X3D_OK) return st;
    x3d_vk_transition_image(vk, cmd, tex, mip_level, 1u, base_layer, 1u,
                            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

    VkBufferImageCopy bic;
    memset(&bic, 0, sizeof(bic));
    bic.bufferOffset = roff;
    bic.imageSubresource.aspectMask = tex->full_aspect;
    bic.imageSubresource.mipLevel = mip_level;
    bic.imageSubresource.baseArrayLayer = base_layer;
    bic.imageSubresource.layerCount = 1u;
    bic.imageOffset.x = (int32_t)x;
    bic.imageOffset.y = (int32_t)y;
    bic.imageOffset.z = z_off;
    bic.imageExtent.width = width;
    bic.imageExtent.height = height;
    bic.imageExtent.depth = 1u;
    vk->procs.CmdCopyImageToBuffer(cmd, tex->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                   rbuf, 1u, &bic);

    VkMemoryBarrier mb = {
        VK_STRUCTURE_TYPE_MEMORY_BARRIER, NULL,
        VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_HOST_READ_BIT
    };
    vk->procs.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_HOST_BIT, 0u, 1u, &mb, 0u, NULL, 0u, NULL);
    if (tex->desc.usage & X3D_TEX_STORAGE) {
        x3d_vk_transition_image(vk, cmd, tex, mip_level, 1u, base_layer, 1u, VK_IMAGE_LAYOUT_GENERAL);
    } else if (tex->desc.usage & X3D_TEX_SAMPLED) {
        x3d_vk_transition_image(vk, cmd, tex, mip_level, 1u, base_layer, 1u,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    st = x3d_vk_aux_submit_wait(vk);
    if (st == X3D_OK) {
        uint8_t *dp = (uint8_t *)dst_pixels;
        for (uint32_t r = 0u; r < height; ++r) {
            memcpy(dp + (size_t)r * dst_bpr, rptr + (size_t)r * stage_bpr, stage_bpr);
        }
    }
    if (!vk->in_commands) {
        vk->frames[vk->frame_idx].cur_ring = 0u;
        vk->frames[vk->frame_idx].cur_offset = 0ULL;
    }
    return st;
}
static X3dStatus x3d_vk_generate_mipmaps(X3dDevice *dev, X3dTexture *tex)
{
    if (!dev || !dev->impl || !tex || !tex->image) return X3D_ERR_INVALID_ARG;
    if (tex->desc.mip_level_count <= 1u) return X3D_OK;
    if (tex->desc.sample_count > 1u || x3d_format_is_depth_stencil(tex->desc.format) ||
        x3d_vk_fmt_is_compressed(tex->desc.format, NULL, NULL, NULL)) {
        return X3D_ERR_UNSUPPORTED;
    }

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (vk->in_render_pass || vk->in_compute_pass) return X3D_ERR_VALIDATION;

    VkFormatProperties fp;
    memset(&fp, 0, sizeof(fp));
    vk->procs.GetPhysicalDeviceFormatProperties(vk->phys_dev, tex->vk_fmt, &fp);
    VkFilter filter = (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)
                          ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;

    bool use_aux = !vk->in_commands;
    VkCommandBuffer cmd = vk->active_cmd;
    X3dStatus st = X3D_OK;
    if (use_aux) {
        st = x3d_vk_aux_begin(vk, &cmd);
        if (st != X3D_OK) return st;
    } else {
        vk->cmd_has_work = true;
    }

    for (uint32_t mip = 1u; mip < tex->desc.mip_level_count; ++mip) {
        x3d_vk_transition_image(vk, cmd, tex, mip - 1u, 1u, 0u, tex->array_layers,
                                VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        x3d_vk_transition_image(vk, cmd, tex, mip, 1u, 0u, tex->array_layers,
                                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

        uint32_t sw = x3d_vk_mip_dim(tex->desc.width, mip - 1u);
        uint32_t sh = x3d_vk_mip_dim(tex->desc.height, mip - 1u);
        uint32_t sd = (tex->desc.dim == X3D_TEX_DIM_RHI_3D)
                          ? x3d_vk_mip_dim(tex->desc.depth_or_array_layers, mip - 1u) : 1u;
        uint32_t dw = x3d_vk_mip_dim(tex->desc.width, mip);
        uint32_t dh = x3d_vk_mip_dim(tex->desc.height, mip);
        uint32_t dd = (tex->desc.dim == X3D_TEX_DIM_RHI_3D)
                          ? x3d_vk_mip_dim(tex->desc.depth_or_array_layers, mip) : 1u;

        VkImageBlit blit;
        memset(&blit, 0, sizeof(blit));
        blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        blit.srcSubresource.mipLevel = mip - 1u;
        blit.srcSubresource.baseArrayLayer = 0u;
        blit.srcSubresource.layerCount = tex->array_layers;
        blit.srcOffsets[1].x = (int32_t)sw;
        blit.srcOffsets[1].y = (int32_t)sh;
        blit.srcOffsets[1].z = (int32_t)sd;

        blit.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        blit.dstSubresource.mipLevel = mip;
        blit.dstSubresource.baseArrayLayer = 0u;
        blit.dstSubresource.layerCount = tex->array_layers;
        blit.dstOffsets[1].x = (int32_t)dw;
        blit.dstOffsets[1].y = (int32_t)dh;
        blit.dstOffsets[1].z = (int32_t)dd;

        vk->procs.CmdBlitImage(cmd,
                               tex->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               tex->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                               1u, &blit, filter);
    }

    if (tex->desc.usage & X3D_TEX_STORAGE) {
        x3d_vk_transition_image(vk, cmd, tex, 0u, tex->desc.mip_level_count,
                                0u, tex->array_layers, VK_IMAGE_LAYOUT_GENERAL);
    } else if (tex->desc.usage & X3D_TEX_SAMPLED) {
        x3d_vk_transition_image(vk, cmd, tex, 0u, tex->desc.mip_level_count,
                                0u, tex->array_layers, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    if (use_aux) {
        st = x3d_vk_aux_submit_wait(vk);
    }
    return st;
}

static X3dStatus x3d_vk_export_surface(X3dDevice *dev, X3dTexture *tex,
                                       X3dExternalSurfaceDesc *out_desc)
{
    if (!dev || !dev->impl || !tex || !out_desc) return X3D_ERR_INVALID_ARG;
    memset(out_desc, 0, sizeof(*out_desc));
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!tex->is_exportable || !vk->has_ext_mem_fd || !vk->procs.GetMemoryFdKHR) {
        return X3D_ERR_UNSUPPORTED;
    }

    VkMemoryGetFdInfoKHR gfi;
    memset(&gfi, 0, sizeof(gfi));
    gfi.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR;
    gfi.memory = tex->alloc.memory;
    gfi.handleType = vk->ext_handle_type;

    int fd = -1;
    if (vk->procs.GetMemoryFdKHR(vk->device, &gfi, &fd) != VK_SUCCESS || fd < 0) {
        return X3D_ERR_BACKEND;
    }

    out_desc->kind = X3D_EXT_SURFACE_DMABUF_FD;
    out_desc->handle = (void *)(intptr_t)fd;
    out_desc->width = tex->desc.width;
    out_desc->height = tex->desc.height;
    out_desc->stride_bytes = tex->stride_bytes
                                 ? tex->stride_bytes
                                 : (tex->desc.width * x3d_format_bytes_per_pixel(tex->desc.format));
    out_desc->drm_fourcc = x3d_vk_drm_fourcc(tex->desc.format);
    out_desc->format = tex->desc.format;
    return X3D_OK;
}

static X3dStatus x3d_vk_import_surface(X3dDevice *dev, const X3dExternalSurfaceDesc *desc,
                                       X3dTexture **out_tex)
{
    if (!dev || !dev->impl || !desc || !out_tex) return X3D_ERR_INVALID_ARG;
    *out_tex = NULL;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;

    if (desc->kind != X3D_EXT_SURFACE_DMABUF_FD && desc->kind != X3D_EXT_SURFACE_VK_IMAGE) {
        return X3D_ERR_UNSUPPORTED;
    }
    if (desc->width == 0u || desc->height == 0u) return X3D_ERR_INVALID_ARG;

    X3dTextureFormat fmt = x3d_vk_fourcc_to_format(desc->drm_fourcc, desc->format);
    VkFormat vfmt = x3d_vk_map_format(vk, fmt);
    if (vfmt == VK_FORMAT_UNDEFINED) return X3D_ERR_UNSUPPORTED;

    if (desc->kind == X3D_EXT_SURFACE_DMABUF_FD) {
        if (!vk->has_ext_mem_fd) return X3D_ERR_UNSUPPORTED;
        int raw_fd = (int)(intptr_t)desc->handle;
        if (raw_fd < 0) return X3D_ERR_INVALID_ARG;

        int import_fd = raw_fd;
        bool duped = false;
#if !defined(_WIN32)
        int dfd = dup(raw_fd);
        if (dfd >= 0) {
            import_fd = dfd;
            duped = true;
        }
#endif

        X3dTexture *t = (X3dTexture *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dTexture));
        if (!t) {
#if !defined(_WIN32)
            if (duped) close(import_fd);
#endif
            return X3D_ERR_NOMEM;
        }

        t->uid = ++vk->next_tex_uid;
        t->desc.dim = X3D_TEX_DIM_RHI_2D;
        t->desc.format = fmt;
        t->desc.width = desc->width;
        t->desc.height = desc->height;
        t->desc.depth_or_array_layers = 1u;
        t->desc.mip_level_count = 1u;
        t->desc.sample_count = 1u;
        t->desc.usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT |
                        X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST | X3D_TEX_SHAREABLE_SURFACE;
        t->vk_fmt = vfmt;
        t->array_layers = 1u;
        t->owns_image = true;
        t->is_exportable = true;
        t->stride_bytes = desc->stride_bytes
                              ? desc->stride_bytes
                              : (desc->width * x3d_format_bytes_per_pixel(fmt));
        x3d_vk_fmt_aspects(vfmt, &t->full_aspect, &t->sample_aspect);
        x3d_vk_init_tex_layouts(dev, t, VK_IMAGE_LAYOUT_UNDEFINED);

        VkExternalMemoryImageCreateInfo ext_img_ci = {
            VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO, NULL, vk->ext_handle_type
        };
        VkImageCreateInfo ici;
        memset(&ici, 0, sizeof(ici));
        ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
        ici.pNext = &ext_img_ci;
        ici.imageType = VK_IMAGE_TYPE_2D;
        ici.format = vfmt;
        ici.extent.width = desc->width;
        ici.extent.height = desc->height;
        ici.extent.depth = 1u;
        ici.mipLevels = 1u;
        ici.arrayLayers = 1u;
        ici.samples = VK_SAMPLE_COUNT_1_BIT;
        ici.tiling = VK_IMAGE_TILING_OPTIMAL;
        ici.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                    VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

        if (vk->procs.CreateImage(vk->device, &ici, NULL, &t->image) != VK_SUCCESS) {
#if !defined(_WIN32)
            if (duped) close(import_fd);
#endif
            x3d_free(&dev->alloc, t, sizeof(X3dTexture));
            return X3D_ERR_BACKEND;
        }

        VkMemoryRequirements req;
        memset(&req, 0, sizeof(req));
        vk->procs.GetImageMemoryRequirements(vk->device, t->image, &req);
        if (req.size == 0ULL) req.size = (VkDeviceSize)t->stride_bytes * desc->height;

        VkImportMemoryFdInfoKHR imp_fd;
        memset(&imp_fd, 0, sizeof(imp_fd));
        imp_fd.sType = VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR;
        imp_fd.handleType = vk->ext_handle_type;
        imp_fd.fd = import_fd;

        X3dStatus st = x3d_vk_mem_alloc(dev, &req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0u,
                                        false, true, &imp_fd, &t->alloc);
        if (st != X3D_OK) {
#if !defined(_WIN32)
            if (duped) close(import_fd);
#endif
            vk->procs.DestroyImage(vk->device, t->image, NULL);
            x3d_free(&dev->alloc, t, sizeof(X3dTexture));
            return st;
        }
        /* Note: Vulkan takes ownership of import_fd once AllocateMemory succeeds. */
        (void)duped;

        if (vk->procs.BindImageMemory(vk->device, t->image, t->alloc.memory, 0ULL) != VK_SUCCESS) {
            x3d_vk_mem_free(dev, &t->alloc);
            vk->procs.DestroyImage(vk->device, t->image, NULL);
            x3d_free(&dev->alloc, t, sizeof(X3dTexture));
            return X3D_ERR_BACKEND;
        }

        VkImageViewCreateInfo ivci;
        memset(&ivci, 0, sizeof(ivci));
        ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
        ivci.image = t->image;
        ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
        ivci.format = vfmt;
        ivci.subresourceRange.aspectMask = t->sample_aspect;
        ivci.subresourceRange.levelCount = 1u;
        ivci.subresourceRange.layerCount = 1u;
        if (vk->procs.CreateImageView(vk->device, &ivci, NULL, &t->default_view) != VK_SUCCESS) {
            x3d_vk_mem_free(dev, &t->alloc);
            vk->procs.DestroyImage(vk->device, t->image, NULL);
            x3d_free(&dev->alloc, t, sizeof(X3dTexture));
            return X3D_ERR_BACKEND;
        }
        *out_tex = t;
        return X3D_OK;
    }

    /* X3D_EXT_SURFACE_VK_IMAGE: wrap externally owned VkImage */
    if (!desc->handle) return X3D_ERR_INVALID_ARG;
    X3dTexture *t = (X3dTexture *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dTexture));
    if (!t) return X3D_ERR_NOMEM;
    t->uid = ++vk->next_tex_uid;
    t->image = (VkImage)(uintptr_t)desc->handle;
    t->owns_image = false;
    t->desc.dim = X3D_TEX_DIM_RHI_2D;
    t->desc.format = fmt;
    t->desc.width = desc->width;
    t->desc.height = desc->height;
    t->desc.depth_or_array_layers = 1u;
    t->desc.mip_level_count = 1u;
    t->desc.sample_count = 1u;
    t->desc.usage = X3D_TEX_SAMPLED | X3D_TEX_RENDER_ATTACHMENT | X3D_TEX_COPY_SRC | X3D_TEX_COPY_DST;
    t->vk_fmt = vfmt;
    t->array_layers = 1u;
    x3d_vk_fmt_aspects(vfmt, &t->full_aspect, &t->sample_aspect);
    x3d_vk_init_tex_layouts(dev, t, VK_IMAGE_LAYOUT_GENERAL);

    VkImageViewCreateInfo ivci;
    memset(&ivci, 0, sizeof(ivci));
    ivci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ivci.image = t->image;
    ivci.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ivci.format = vfmt;
    ivci.subresourceRange.aspectMask = t->sample_aspect;
    ivci.subresourceRange.levelCount = 1u;
    ivci.subresourceRange.layerCount = 1u;
    if (vk->procs.CreateImageView(vk->device, &ivci, NULL, &t->default_view) != VK_SUCCESS) {
        x3d_free(&dev->alloc, t, sizeof(X3dTexture));
        return X3D_ERR_BACKEND;
    }
    *out_tex = t;
    return X3D_OK;
}

/* =========================================================================
 * Samplers
 * ========================================================================= */

static X3dStatus x3d_vk_create_sampler(X3dDevice *dev, const X3dSamplerDesc *desc,
                                       X3dSampler **out_samp)
{
    if (!dev || !dev->impl || !desc || !out_samp) return X3D_ERR_INVALID_ARG;
    *out_samp = NULL;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;

    VkSamplerCreateInfo sci;
    memset(&sci, 0, sizeof(sci));
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = (desc->mag_filter == X3D_FILTER_LINEAR) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    sci.minFilter = (desc->min_filter == X3D_FILTER_LINEAR) ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
    sci.addressModeU = x3d_vk_map_addr(desc->address_u);
    sci.addressModeV = x3d_vk_map_addr(desc->address_v);
    sci.addressModeW = x3d_vk_map_addr(desc->address_w);
    if (desc->use_mipmaps) {
        sci.mipmapMode = (desc->mipmap_filter == X3D_FILTER_LINEAR)
                             ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sci.minLod = desc->lod_min_clamp >= 0.0f ? desc->lod_min_clamp : 0.0f;
        float max_lod = (desc->lod_max_clamp > 0.0f) ? desc->lod_max_clamp
                      : (desc->lod_min_clamp > 0.0f ? desc->lod_min_clamp : 1000.0f);
        if (max_lod < sci.minLod) max_lod = sci.minLod;
        sci.maxLod = max_lod;
        if (desc->max_anisotropy > 1u && vk->enabled_features.samplerAnisotropy) {
            float max_a = (float)desc->max_anisotropy;
            if (max_a > vk->caps.max_anisotropy) max_a = vk->caps.max_anisotropy;
            sci.anisotropyEnable = VK_TRUE;
            sci.maxAnisotropy = max_a;
        }
    } else {
        sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        sci.minLod = 0.0f;
        sci.maxLod = 0.25f;
    }
    if (desc->compare_enable) {
        sci.compareEnable = VK_TRUE;
        sci.compareOp = x3d_vk_map_cmp(desc->compare);
    }
    sci.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;

    VkSampler vs = VK_NULL_HANDLE;
    if (vk->procs.CreateSampler(vk->device, &sci, NULL, &vs) != VK_SUCCESS) {
        return X3D_ERR_BACKEND;
    }

    X3dSampler *s = (X3dSampler *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dSampler));
    if (!s) {
        vk->procs.DestroySampler(vk->device, vs, NULL);
        return X3D_ERR_NOMEM;
    }
    s->sampler = vs;
    s->desc = *desc;
    *out_samp = s;
    return X3D_OK;
}

static void x3d_vk_destroy_sampler(X3dDevice *dev, X3dSampler *samp)
{
    if (!dev || !dev->impl || !samp) return;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (samp->sampler) vk->procs.DestroySampler(vk->device, samp->sampler, NULL);
    x3d_free(&dev->alloc, samp, sizeof(X3dSampler));
}

/* =========================================================================
 * SPIR-V Set-0 Binding Scanner & Shaders
 * ========================================================================= */

typedef struct {
    uint32_t dec_set;
    uint32_t dec_bind;
    uint32_t sub_id;
    uint8_t  kind;
    uint8_t  flags;
} X3dVkSpvIdInfo;

enum {
    X3D_SPV_K_NONE = 0u,
    X3D_SPV_K_PTR  = 1u,
    X3D_SPV_K_ARR  = 2u,
    X3D_SPV_K_IMG  = 3u,
    X3D_SPV_K_SMP  = 4u,
    X3D_SPV_K_SIMG = 5u
};

static void x3d_vk_scan_spirv_bindings(const X3dAllocator *alloc, const uint32_t *words,
                                       size_t word_count, X3dVkShaderMod *mod)
{
    if (!words || word_count < 5u || words[0] != 0x07230203u) return;
    uint32_t bound = words[3];
    if (bound == 0u || bound > 65536u) return;

    X3dVkSpvIdInfo *tab = (X3dVkSpvIdInfo *)x3d_calloc(alloc, bound, sizeof(X3dVkSpvIdInfo));
    if (!tab) return;
    for (uint32_t i = 0u; i < bound; ++i) {
        tab[i].dec_set  = UINT32_MAX;
        tab[i].dec_bind = UINT32_MAX;
    }

    size_t pc = 5u;
    while (pc < word_count) {
        uint32_t wc = words[pc] >> 16;
        uint32_t op = words[pc] & 0xFFFFu;
        if (wc == 0u || pc + wc > word_count) break;
        const uint32_t *w = &words[pc];

        if (op == 71u && wc >= 3u && w[1] < bound) { /* OpDecorate */
            uint32_t id = w[1], dec = w[2];
            if (dec == 2u) tab[id].flags |= 1u;                              /* Block */
            else if (dec == 3u) tab[id].flags |= 2u;                         /* BufferBlock */
            else if (dec == 34u && wc >= 4u) tab[id].dec_set  = w[3];        /* DescriptorSet */
            else if (dec == 33u && wc >= 4u) tab[id].dec_bind = w[3];        /* Binding */
        } else if (op == 25u && wc >= 8u && w[1] < bound) {                  /* OpTypeImage */
            tab[w[1]].kind = X3D_SPV_K_IMG;
            tab[w[1]].sub_id = w[7]; /* 1 = Sampled, 2 = Storage */
        } else if (op == 26u && wc >= 2u && w[1] < bound) {                  /* OpTypeSampler */
            tab[w[1]].kind = X3D_SPV_K_SMP;
        } else if (op == 27u && wc >= 3u && w[1] < bound) {                  /* OpTypeSampledImage */
            tab[w[1]].kind = X3D_SPV_K_SIMG;
        } else if ((op == 28u && wc >= 4u && w[1] < bound) ||                /* OpTypeArray */
                   (op == 29u && wc >= 3u && w[1] < bound)) {                /* OpTypeRuntimeArray */
            tab[w[1]].kind = X3D_SPV_K_ARR;
            tab[w[1]].sub_id = w[2];
        } else if (op == 32u && wc >= 4u && w[1] < bound) {                  /* OpTypePointer */
            tab[w[1]].kind = X3D_SPV_K_PTR;
            tab[w[1]].sub_id = w[3];
        } else if (op == 59u && wc >= 4u && w[1] < bound && w[2] < bound) {  /* OpVariable */
            uint32_t ptr_ty = w[1], var_id = w[2], sc = w[3];
            if (sc == 0u || sc == 2u || sc == 12u) {
                uint32_t dset  = (tab[var_id].dec_set == UINT32_MAX) ? 0u : tab[var_id].dec_set;
                uint32_t dbind = tab[var_id].dec_bind;
                if (dset == 0u && dbind < X3D_VK_MAX_BINDING_SLOTS) {
                    uint32_t base = (tab[ptr_ty].kind == X3D_SPV_K_PTR) ? tab[ptr_ty].sub_id : ptr_ty;
                    uint32_t guard = 0u;
                    while (base < bound && tab[base].kind == X3D_SPV_K_ARR && guard++ < 8u) {
                        base = tab[base].sub_id;
                    }
                    VkDescriptorType dt = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                    if (sc == 12u || (sc == 2u && base < bound && (tab[base].flags & 2u))) {
                        dt = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
                    } else if (sc == 2u) {
                        dt = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
                    } else if (base < bound && tab[base].kind == X3D_SPV_K_SMP) {
                        dt = VK_DESCRIPTOR_TYPE_SAMPLER;
                    } else if (base < bound && tab[base].kind == X3D_SPV_K_SIMG) {
                        dt = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                    } else if (base < bound && tab[base].kind == X3D_SPV_K_IMG) {
                        dt = (tab[base].sub_id == 2u) ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE
                                                      : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
                    }
                    mod->binding_types[dbind] = (uint8_t)((uint32_t)dt + 1u);
                    mod->declared_mask |= (1ULL << dbind);
                }
            }
        }
        pc += wc;
    }

    x3d_free(alloc, tab, (size_t)bound * sizeof(X3dVkSpvIdInfo));
}
static void x3d_vk_shader_mod_release(X3dDevice *dev, X3dVkShaderMod *mod)
{
    if (!mod) return;
    if (mod->ref_count > 1u) {
        mod->ref_count--;
        return;
    }
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (mod->module) vk->procs.DestroyShaderModule(vk->device, mod->module, NULL);
    x3d_free(&dev->alloc, mod, sizeof(X3dVkShaderMod));
}

static X3dStatus x3d_vk_create_shader_from_source(X3dDevice *dev, const char *src, size_t len,
                                                  const X3dCompileOptions *opts,
                                                  X3dCompileResult *out_compiled,
                                                  X3dShader **out_shader)
{
    if (out_shader) *out_shader = NULL;
    if (out_compiled) memset(out_compiled, 0, sizeof(*out_compiled));
    if (!dev || !dev->impl || !src || !opts || !out_shader) return X3D_ERR_INVALID_ARG;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (len == 0u) len = strlen(src);

    X3dCompileOptions spv_opts = *opts;
    spv_opts.target_lang = X3D_TARGET_SPIRV;
    if (!vk->neg_viewport_y && spv_opts.stage == X3D_STAGE_VERTEX) {
        spv_opts.flip_ndc_y = !spv_opts.flip_ndc_y;
    }

    X3dCompileResult compiled;
    memset(&compiled, 0, sizeof(compiled));
    X3dStatus st = x3d_compile_shader(&dev->alloc, src, len, &spv_opts, &compiled);
    if (st != X3D_OK || !compiled.spirv_words || compiled.spirv_word_count == 0u) {
        if (out_compiled) {
            *out_compiled = compiled;
        } else {
            x3d_compile_result_free(&compiled);
        }
        return (st != X3D_OK) ? st : X3D_ERR_COMPILE;
    }

    VkShaderModuleCreateInfo smci;
    memset(&smci, 0, sizeof(smci));
    smci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    smci.codeSize = compiled.spirv_word_count * sizeof(uint32_t);
    smci.pCode = compiled.spirv_words;

    VkShaderModule vmod = VK_NULL_HANDLE;
    if (vk->procs.CreateShaderModule(vk->device, &smci, NULL, &vmod) != VK_SUCCESS) {
        if (out_compiled) {
            *out_compiled = compiled;
        } else {
            x3d_compile_result_free(&compiled);
        }
        return X3D_ERR_COMPILE;
    }

    X3dVkShaderMod *smod = (X3dVkShaderMod *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dVkShaderMod));
    X3dShader *sh = (X3dShader *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dShader));
    if (!smod || !sh) {
        if (smod) x3d_free(&dev->alloc, smod, sizeof(X3dVkShaderMod));
        if (sh) x3d_free(&dev->alloc, sh, sizeof(X3dShader));
        vk->procs.DestroyShaderModule(vk->device, vmod, NULL);
        if (out_compiled) {
            *out_compiled = compiled;
        } else {
            x3d_compile_result_free(&compiled);
        }
        return X3D_ERR_NOMEM;
    }

    smod->ref_count = 1u;
    smod->module = vmod;
    const char *ename = compiled.entry_name[0] ? compiled.entry_name
                      : (spv_opts.entry_point ? spv_opts.entry_point : "main");
    snprintf(smod->entry_name, sizeof(smod->entry_name), "%s", ename);

    smod->workgroup_size[0] = compiled.reflection.workgroup_size[0] ? compiled.reflection.workgroup_size[0] : 1u;
    smod->workgroup_size[1] = compiled.reflection.workgroup_size[1] ? compiled.reflection.workgroup_size[1] : 1u;
    smod->workgroup_size[2] = compiled.reflection.workgroup_size[2] ? compiled.reflection.workgroup_size[2] : 1u;

    /* Seed Set-0 binding types from reflection first, then refine from binary SPIR-V */
    if (compiled.reflection.default_uniform_bytes > 0u) {
        smod->binding_types[0] = (uint8_t)((uint32_t)VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER + 1u);
        smod->declared_mask |= 1ULL;
    }
    for (uint32_t i = 0u; i < compiled.reflection.block_count; ++i) {
        const X3dReflBlock *blk = &compiled.reflection.blocks[i];
        uint32_t b = 1u + blk->group * 8u + blk->binding;
        if (b >= 1u && b < 32u) {
            VkDescriptorType dt = blk->is_storage ? VK_DESCRIPTOR_TYPE_STORAGE_BUFFER
                                                  : VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            smod->binding_types[b] = (uint8_t)((uint32_t)dt + 1u);
            smod->declared_mask |= (1ULL << b);
        }
    }
    x3d_vk_scan_spirv_bindings(&dev->alloc, compiled.spirv_words, compiled.spirv_word_count, smod);

    uint64_t h1 = x3d_hash64(compiled.spirv_words, smci.codeSize, 0x5350565F4D4F4431ULL);
    smod->hash = h1 ^ x3d_hash64(smod->entry_name, strlen(smod->entry_name), 0x454E54525931ULL);

    sh->stage = compiled.stage;
    sh->mod = smod;
    *out_shader = sh;

    if (out_compiled) {
        *out_compiled = compiled;
    } else {
        x3d_compile_result_free(&compiled);
    }
    return X3D_OK;
}

static void x3d_vk_destroy_shader(X3dDevice *dev, X3dShader *sh)
{
    if (!dev || !dev->impl || !sh) return;
    x3d_vk_shader_mod_release(dev, sh->mod);
    x3d_free(&dev->alloc, sh, sizeof(X3dShader));
}

/* =========================================================================
 * Hash-Cached DescriptorSetLayout, RenderPass, Framebuffer & Pipelines
 * ========================================================================= */

static void x3d_vk_build_layout_key(const X3dVkShaderMod *m0, const X3dVkShaderMod *m1,
                                    X3dVkLayoutKey *out_key)
{
    memset(out_key, 0, sizeof(*out_key));
    /* Canonical Set 0 baseline:
     *   Binding 0      : Default UBO
     *   Binding 1..15  : 1 + group*8 + binding (UBO/SSBO)
     *   Binding 28     : Optional Transform Feedback SSBO
     *   Binding 32..47 : 32 + texture_slot (Sampled / Storage image)
     *   Binding 48..63 : 48 + sampler_slot (Sampler) */
    out_key->slot_types[0] = (uint8_t)((uint32_t)VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER + 1u);
    for (uint32_t b = 1u; b <= 15u; ++b) {
        out_key->slot_types[b] = (uint8_t)((uint32_t)VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER + 1u);
    }
    out_key->slot_types[X3D_VK_XFB_BINDING_SLOT] = (uint8_t)((uint32_t)VK_DESCRIPTOR_TYPE_STORAGE_BUFFER + 1u);
    for (uint32_t b = 32u; b <= 47u; ++b) {
        out_key->slot_types[b] = (uint8_t)((uint32_t)VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE + 1u);
    }
    for (uint32_t b = 48u; b <= 63u; ++b) {
        out_key->slot_types[b] = (uint8_t)((uint32_t)VK_DESCRIPTOR_TYPE_SAMPLER + 1u);
    }

    const X3dVkShaderMod *mods[2] = { m0, m1 };
    for (uint32_t k = 0u; k < 2u; ++k) {
        if (!mods[k]) continue;
        for (uint32_t b = 0u; b < X3D_VK_MAX_BINDING_SLOTS; ++b) {
            if (mods[k]->binding_types[b] != 0u) {
                out_key->slot_types[b] = mods[k]->binding_types[b];
            }
        }
    }
}

static X3dStatus x3d_vk_get_layout(X3dDevice *dev, const X3dVkLayoutKey *key,
                                   uint64_t *out_hash, VkDescriptorSetLayout *out_dsl,
                                   VkPipelineLayout *out_pl)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    uint64_t h = x3d_hash64(key, sizeof(*key), 0x44534C5F53455430ULL);
    if (vk->layout_cache && vk->layout_cache_cap > 0u) {
        uint32_t mask = vk->layout_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        for (uint32_t n = 0u; n < vk->layout_cache_cap; ++n) {
            const X3dVkLayoutEntry *e = &vk->layout_cache[(idx + n) & mask];
            if (!e->occupied) break;
            if (e->hash == h && memcmp(&e->key, key, sizeof(*key)) == 0) {
                *out_hash = h;
                *out_dsl  = e->set_layout;
                *out_pl   = e->pipe_layout;
                return X3D_OK;
            }
        }
    }

    VkDescriptorSetLayoutBinding bindings[X3D_VK_MAX_BINDING_SLOTS];
    uint32_t bcount = 0u;
    for (uint32_t b = 0u; b < X3D_VK_MAX_BINDING_SLOTS; ++b) {
        if (key->slot_types[b] == 0u) continue;
        VkDescriptorSetLayoutBinding *lb = &bindings[bcount++];
        lb->binding = b;
        lb->descriptorType = (VkDescriptorType)(key->slot_types[b] - 1u);
        lb->descriptorCount = 1u;
        lb->stageFlags = VK_SHADER_STAGE_ALL_STAGES_X3D;
        lb->pImmutableSamplers = NULL;
    }

    VkDescriptorSetLayoutCreateInfo dslci;
    memset(&dslci, 0, sizeof(dslci));
    dslci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    dslci.bindingCount = bcount;
    dslci.pBindings = bindings;

    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    if (vk->procs.CreateDescriptorSetLayout(vk->device, &dslci, NULL, &dsl) != VK_SUCCESS) {
        return X3D_ERR_BACKEND;
    }

    VkPipelineLayoutCreateInfo plci;
    memset(&plci, 0, sizeof(plci));
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 1u;
    plci.pSetLayouts = &dsl;

    VkPipelineLayout pl = VK_NULL_HANDLE;
    if (vk->procs.CreatePipelineLayout(vk->device, &plci, NULL, &pl) != VK_SUCCESS) {
        vk->procs.DestroyDescriptorSetLayout(vk->device, dsl, NULL);
        return X3D_ERR_BACKEND;
    }

    if ((vk->layout_cache_count + 1u) * 10u >= vk->layout_cache_cap * 7u) {
        uint32_t ncap = vk->layout_cache_cap ? vk->layout_cache_cap * 2u : 16u;
        X3dVkLayoutEntry *nt = (X3dVkLayoutEntry *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkLayoutEntry));
        if (nt) {
            uint32_t mask = ncap - 1u;
            for (uint32_t i = 0u; i < vk->layout_cache_cap; ++i) {
                if (vk->layout_cache[i].occupied) {
                    uint32_t idx = (uint32_t)vk->layout_cache[i].hash & mask;
                    while (nt[idx].occupied) idx = (idx + 1u) & mask;
                    nt[idx] = vk->layout_cache[i];
                }
            }
            if (vk->layout_cache) {
                x3d_free(&dev->alloc, vk->layout_cache, (size_t)vk->layout_cache_cap * sizeof(X3dVkLayoutEntry));
            }
            vk->layout_cache = nt;
            vk->layout_cache_cap = ncap;
        }
    }
    if (vk->layout_cache && vk->layout_cache_cap > 0u) {
        uint32_t mask = vk->layout_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        while (vk->layout_cache[idx].occupied) idx = (idx + 1u) & mask;
        vk->layout_cache[idx].occupied = true;
        vk->layout_cache[idx].hash = h;
        vk->layout_cache[idx].key = *key;
        vk->layout_cache[idx].set_layout = dsl;
        vk->layout_cache[idx].pipe_layout = pl;
        vk->layout_cache_count++;
    }

    *out_hash = h;
    *out_dsl  = dsl;
    *out_pl   = pl;
    return X3D_OK;
}

static VkRenderPass x3d_vk_get_render_pass(X3dDevice *dev, const X3dVkRpKey *key)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    uint64_t h = x3d_hash64(key, sizeof(*key), 0x564B5F52505F4B45ULL);
    if (vk->rp_cache && vk->rp_cache_cap > 0u) {
        uint32_t mask = vk->rp_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        for (uint32_t n = 0u; n < vk->rp_cache_cap; ++n) {
            const X3dVkRpEntry *e = &vk->rp_cache[(idx + n) & mask];
            if (!e->occupied) break;
            if (e->hash == h && memcmp(&e->key, key, sizeof(*key)) == 0) {
                return e->render_pass;
            }
        }
    }

    VkAttachmentDescription atts[X3D_VK_MAX_FBO_ATTS];
    VkAttachmentReference color_refs[X3D_MAX_COLOR_ATTACHMENTS];
    VkAttachmentReference resolve_refs[X3D_MAX_COLOR_ATTACHMENTS];
    VkAttachmentReference ds_ref;
    memset(atts, 0, sizeof(atts));
    memset(color_refs, 0, sizeof(color_refs));
    memset(resolve_refs, 0, sizeof(resolve_refs));
    memset(&ds_ref, 0, sizeof(ds_ref));

    uint32_t att_count = 0u;
    VkSampleCountFlagBits vk_samples = (key->samples == 4u) ? VK_SAMPLE_COUNT_4_BIT : VK_SAMPLE_COUNT_1_BIT;

    for (uint32_t i = 0u; i < key->color_count; ++i) {
        VkAttachmentDescription *ad = &atts[att_count];
        ad->format = (VkFormat)key->color_fmts[i];
        ad->samples = vk_samples;
        ad->loadOp = (VkAttachmentLoadOp)key->color_load[i];
        ad->storeOp = (VkAttachmentStoreOp)key->color_store[i];
        ad->stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        ad->stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        ad->initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        ad->finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        color_refs[i].attachment = att_count++;
        color_refs[i].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }

    bool any_resolve = (key->samples > 1u && key->resolve_mask != 0u);
    if (any_resolve) {
        for (uint32_t i = 0u; i < key->color_count; ++i) {
            if (key->resolve_mask & (1u << i)) {
                VkAttachmentDescription *rd = &atts[att_count];
                rd->format = (VkFormat)key->color_fmts[i];
                rd->samples = VK_SAMPLE_COUNT_1_BIT;
                rd->loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                rd->storeOp = VK_ATTACHMENT_STORE_OP_STORE;
                rd->stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
                rd->stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
                rd->initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                rd->finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
                resolve_refs[i].attachment = att_count++;
                resolve_refs[i].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            } else {
                resolve_refs[i].attachment = VK_ATTACHMENT_UNUSED;
                resolve_refs[i].layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            }
        }
    }

    if (key->has_ds) {
        VkAttachmentDescription *dd = &atts[att_count];
        dd->format = (VkFormat)key->ds_fmt;
        dd->samples = vk_samples;
        dd->loadOp = (VkAttachmentLoadOp)key->depth_load;
        dd->storeOp = (VkAttachmentStoreOp)key->depth_store;
        dd->stencilLoadOp = (VkAttachmentLoadOp)key->stencil_load;
        dd->stencilStoreOp = (VkAttachmentStoreOp)key->stencil_store;
        dd->initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        dd->finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        ds_ref.attachment = att_count++;
        ds_ref.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    }

    VkSubpassDescription subpass;
    memset(&subpass, 0, sizeof(subpass));
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = key->color_count;
    subpass.pColorAttachments = key->color_count ? color_refs : NULL;
    subpass.pResolveAttachments = any_resolve ? resolve_refs : NULL;
    subpass.pDepthStencilAttachment = key->has_ds ? &ds_ref : NULL;

    VkSubpassDependency deps[2];
    memset(deps, 0, sizeof(deps));
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0u;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                           VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                           VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT |
                           VK_PIPELINE_STAGE_TRANSFER_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                           VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
                           VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    deps[0].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT |
                            VK_ACCESS_TRANSFER_WRITE_BIT;
    deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                            VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    deps[1].srcSubpass = 0u;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                           VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT |
                           VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
                           VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
                           VK_PIPELINE_STAGE_TRANSFER_BIT;
    deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                            VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;

    VkRenderPassCreateInfo rpci;
    memset(&rpci, 0, sizeof(rpci));
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = att_count;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1u;
    rpci.pSubpasses = &subpass;
    rpci.dependencyCount = 2u;
    rpci.pDependencies = deps;

    VkRenderPass rp = VK_NULL_HANDLE;
    if (vk->procs.CreateRenderPass(vk->device, &rpci, NULL, &rp) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }

    if ((vk->rp_cache_count + 1u) * 10u >= vk->rp_cache_cap * 7u) {
        uint32_t ncap = vk->rp_cache_cap ? vk->rp_cache_cap * 2u : 32u;
        X3dVkRpEntry *nt = (X3dVkRpEntry *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkRpEntry));
        if (nt) {
            uint32_t mask = ncap - 1u;
            for (uint32_t i = 0u; i < vk->rp_cache_cap; ++i) {
                if (vk->rp_cache[i].occupied) {
                    uint32_t idx = (uint32_t)vk->rp_cache[i].hash & mask;
                    while (nt[idx].occupied) idx = (idx + 1u) & mask;
                    nt[idx] = vk->rp_cache[i];
                }
            }
            if (vk->rp_cache) {
                x3d_free(&dev->alloc, vk->rp_cache, (size_t)vk->rp_cache_cap * sizeof(X3dVkRpEntry));
            }
            vk->rp_cache = nt;
            vk->rp_cache_cap = ncap;
        }
    }
    if (vk->rp_cache && vk->rp_cache_cap > 0u) {
        uint32_t mask = vk->rp_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        while (vk->rp_cache[idx].occupied) idx = (idx + 1u) & mask;
        vk->rp_cache[idx].occupied = true;
        vk->rp_cache[idx].hash = h;
        vk->rp_cache[idx].key = *key;
        vk->rp_cache[idx].render_pass = rp;
        vk->rp_cache_count++;
    }
    return rp;
}

static VkFramebuffer x3d_vk_get_framebuffer(X3dDevice *dev, VkRenderPass compat_rp,
                                            const X3dVkFboKey *key)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    uint64_t h = x3d_hash64(key, sizeof(*key), 0x564B5F46424F5F31ULL);
    if (vk->fbo_cache && vk->fbo_cache_cap > 0u) {
        uint32_t mask = vk->fbo_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        for (uint32_t n = 0u; n < vk->fbo_cache_cap; ++n) {
            const X3dVkFboEntry *e = &vk->fbo_cache[(idx + n) & mask];
            if (!e->occupied) break;
            if (e->framebuffer != VK_NULL_HANDLE && e->hash == h &&
                memcmp(&e->key, key, sizeof(*key)) == 0) {
                return e->framebuffer;
            }
        }
    }

    VkFramebufferCreateInfo fbci;
    memset(&fbci, 0, sizeof(fbci));
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = compat_rp;
    fbci.attachmentCount = key->att_count;
    fbci.pAttachments = key->att_count ? key->views : NULL;
    fbci.width = key->width;
    fbci.height = key->height;
    fbci.layers = 1u;

    VkFramebuffer fbo = VK_NULL_HANDLE;
    if (vk->procs.CreateFramebuffer(vk->device, &fbci, NULL, &fbo) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }

    if ((vk->fbo_cache_count + 1u) * 10u >= vk->fbo_cache_cap * 7u) {
        uint32_t ncap = vk->fbo_cache_cap ? vk->fbo_cache_cap * 2u : 32u;
        X3dVkFboEntry *nt = (X3dVkFboEntry *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkFboEntry));
        if (nt) {
            uint32_t mask = ncap - 1u;
            uint32_t live = 0u;
            for (uint32_t i = 0u; i < vk->fbo_cache_cap; ++i) {
                if (vk->fbo_cache[i].occupied && vk->fbo_cache[i].framebuffer != VK_NULL_HANDLE) {
                    uint32_t idx = (uint32_t)vk->fbo_cache[i].hash & mask;
                    while (nt[idx].occupied) idx = (idx + 1u) & mask;
                    nt[idx] = vk->fbo_cache[i];
                    live++;
                }
            }
            if (vk->fbo_cache) {
                x3d_free(&dev->alloc, vk->fbo_cache, (size_t)vk->fbo_cache_cap * sizeof(X3dVkFboEntry));
            }
            vk->fbo_cache = nt;
            vk->fbo_cache_cap = ncap;
            vk->fbo_cache_count = live;
        }
    }
    if (vk->fbo_cache && vk->fbo_cache_cap > 0u) {
        uint32_t mask = vk->fbo_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        while (vk->fbo_cache[idx].occupied && vk->fbo_cache[idx].framebuffer != VK_NULL_HANDLE) {
            idx = (idx + 1u) & mask;
        }
        if (!vk->fbo_cache[idx].occupied) vk->fbo_cache_count++;
        vk->fbo_cache[idx].occupied = true;
        vk->fbo_cache[idx].hash = h;
        vk->fbo_cache[idx].key = *key;
        vk->fbo_cache[idx].framebuffer = fbo;
    }
    return fbo;
}
static VkPipeline x3d_vk_get_or_create_rpso(X3dDevice *dev, const X3dVkShaderMod *vs_mod,
                                            const X3dVkShaderMod *fs_mod,
                                            VkPipelineLayout pipe_layout,
                                            const X3dVkRpsoKey *key, bool count_stats)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    uint64_t h = x3d_hash64(key, sizeof(*key), 0x564B5F5250534F31ULL);
    if (vk->rpso_cache && vk->rpso_cache_cap > 0u) {
        uint32_t mask = vk->rpso_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        for (uint32_t n = 0u; n < vk->rpso_cache_cap; ++n) {
            const X3dVkRpsoEntry *e = &vk->rpso_cache[(idx + n) & mask];
            if (!e->occupied) break;
            if (e->hash == h && memcmp(&e->key, key, sizeof(*key)) == 0) {
                if (count_stats) vk->stats.pso_cache_hits++;
                return e->pipeline;
            }
        }
    }
    if (count_stats) vk->stats.pso_cache_misses++;

    X3dVkRpKey rp_key;
    memset(&rp_key, 0, sizeof(rp_key));
    rp_key.color_count  = key->color_count;
    rp_key.samples      = key->samples;
    rp_key.resolve_mask = key->resolve_mask;
    rp_key.has_ds       = (key->ds_vk_fmt != 0u) ? 1u : 0u;
    rp_key.ds_fmt       = key->ds_vk_fmt;
    for (uint32_t i = 0u; i < key->color_count; ++i) {
        rp_key.color_fmts[i]  = key->color_vk_fmt[i];
        rp_key.color_load[i]  = (uint8_t)VK_ATTACHMENT_LOAD_OP_LOAD;
        rp_key.color_store[i] = (uint8_t)VK_ATTACHMENT_STORE_OP_STORE;
    }
    rp_key.depth_load    = (uint8_t)VK_ATTACHMENT_LOAD_OP_LOAD;
    rp_key.depth_store   = (uint8_t)VK_ATTACHMENT_STORE_OP_STORE;
    rp_key.stencil_load  = (uint8_t)VK_ATTACHMENT_LOAD_OP_LOAD;
    rp_key.stencil_store = (uint8_t)VK_ATTACHMENT_STORE_OP_STORE;

    VkRenderPass compat_rp = x3d_vk_get_render_pass(dev, &rp_key);
    if (compat_rp == VK_NULL_HANDLE) return VK_NULL_HANDLE;

    VkPipelineShaderStageCreateInfo stages[2];
    memset(stages, 0, sizeof(stages));
    uint32_t stage_count = 1u;
    stages[0].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage  = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vs_mod->module;
    stages[0].pName  = vs_mod->entry_name;
    if (fs_mod) {
        stages[1].sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        stages[1].stage  = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = fs_mod->module;
        stages[1].pName  = fs_mod->entry_name;
        stage_count = 2u;
    }

    VkVertexInputBindingDescription vbinds[X3D_MAX_VERTEX_BUFFERS];
    VkVertexInputAttributeDescription vattrs[X3D_MAX_VERTEX_ATTRIBS];
    uint32_t min_stride[X3D_MAX_VERTEX_BUFFERS];
    bool slot_used[X3D_MAX_VERTEX_BUFFERS];
    memset(min_stride, 0, sizeof(min_stride));
    memset(slot_used, 0, sizeof(slot_used));

    for (uint32_t i = 0u; i < key->va_count; ++i) {
        uint32_t abytes = 0u;
        VkFormat afmt = x3d_vk_map_vert_fmt((X3dVertexFormat)key->va_fmt[i], &abytes);
        uint32_t slot = key->va_slot[i];
        slot_used[slot] = true;
        if (key->va_offset[i] + abytes > min_stride[slot]) {
            min_stride[slot] = key->va_offset[i] + abytes;
        }
        vattrs[i].location = key->va_loc[i];
        vattrs[i].binding  = slot;
        vattrs[i].format   = afmt;
        vattrs[i].offset   = key->va_offset[i];
    }

    uint32_t vbind_count = 0u;
    for (uint32_t s = 0u; s < X3D_MAX_VERTEX_BUFFERS; ++s) {
        if (!slot_used[s] && s >= key->vb_count) continue;
        if (!slot_used[s] && key->vb_strides[s] == 0u) continue;
        VkVertexInputBindingDescription *bd = &vbinds[vbind_count++];
        bd->binding = s;
        if (s < key->vb_count) {
            bd->stride = key->vb_strides[s] ? key->vb_strides[s] : ((min_stride[s] + 3u) & ~3u);
            bd->inputRate = key->vb_per_inst[s] ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX;
        } else {
            bd->stride = (min_stride[s] + 3u) & ~3u;
            bd->inputRate = VK_VERTEX_INPUT_RATE_VERTEX;
        }
    }

    VkPipelineVertexInputStateCreateInfo vis;
    memset(&vis, 0, sizeof(vis));
    vis.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vis.vertexBindingDescriptionCount = vbind_count;
    vis.pVertexBindingDescriptions = vbind_count ? vbinds : NULL;
    vis.vertexAttributeDescriptionCount = key->va_count;
    vis.pVertexAttributeDescriptions = key->va_count ? vattrs : NULL;

    VkPipelineInputAssemblyStateCreateInfo ias;
    memset(&ias, 0, sizeof(ias));
    ias.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ias.topology = x3d_vk_map_topology((X3dTopology)key->topology);
    ias.primitiveRestartEnable = VK_FALSE;

    VkPipelineViewportStateCreateInfo vps;
    memset(&vps, 0, sizeof(vps));
    vps.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vps.viewportCount = 1u;
    vps.scissorCount = 1u;

    VkPipelineRasterizationStateCreateInfo rs;
    memset(&rs, 0, sizeof(rs));
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.rasterizerDiscardEnable = (!fs_mod && key->color_count == 0u && key->ds_vk_fmt == 0u) ? VK_TRUE : VK_FALSE;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = (key->cull_mode == (uint8_t)X3D_CULL_FRONT) ? VK_CULL_MODE_FRONT_BIT
                : ((key->cull_mode == (uint8_t)X3D_CULL_BACK) ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
    rs.frontFace = (key->front_face == (uint8_t)X3D_FRONT_CW)
                       ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.depthBiasEnable = key->depth_bias_en ? VK_TRUE : VK_FALSE;
    rs.depthBiasConstantFactor = key->depth_bias_const;
    rs.depthBiasSlopeFactor = key->depth_bias_slope;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms;
    memset(&ms, 0, sizeof(ms));
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = (key->samples == 4u) ? VK_SAMPLE_COUNT_4_BIT : VK_SAMPLE_COUNT_1_BIT;
    ms.alphaToCoverageEnable = key->alpha_to_cov ? VK_TRUE : VK_FALSE;

    VkPipelineDepthStencilStateCreateInfo dss;
    memset(&dss, 0, sizeof(dss));
    dss.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    dss.depthTestEnable = key->depth_test ? VK_TRUE : VK_FALSE;
    dss.depthWriteEnable = key->depth_write ? VK_TRUE : VK_FALSE;
    dss.depthCompareOp = x3d_vk_map_cmp((X3dCompareFunc)key->depth_cmp);
    dss.stencilTestEnable = key->stencil_test ? VK_TRUE : VK_FALSE;
    dss.front.compareOp   = x3d_vk_map_cmp((X3dCompareFunc)key->front_cmp);
    dss.front.failOp      = x3d_vk_map_stencil_op((X3dStencilOp)key->front_fail);
    dss.front.depthFailOp = x3d_vk_map_stencil_op((X3dStencilOp)key->front_dfail);
    dss.front.passOp      = x3d_vk_map_stencil_op((X3dStencilOp)key->front_pass);
    dss.front.compareMask = key->stencil_rmask;
    dss.front.writeMask   = key->stencil_wmask;
    dss.back.compareOp    = x3d_vk_map_cmp((X3dCompareFunc)key->back_cmp);
    dss.back.failOp       = x3d_vk_map_stencil_op((X3dStencilOp)key->back_fail);
    dss.back.depthFailOp  = x3d_vk_map_stencil_op((X3dStencilOp)key->back_dfail);
    dss.back.passOp       = x3d_vk_map_stencil_op((X3dStencilOp)key->back_pass);
    dss.back.compareMask  = key->stencil_rmask;
    dss.back.writeMask    = key->stencil_wmask;

    VkPipelineColorBlendAttachmentState cba[X3D_MAX_COLOR_ATTACHMENTS];
    memset(cba, 0, sizeof(cba));
    for (uint32_t i = 0u; i < key->color_count; ++i) {
        cba[i].colorWriteMask = (VkFlags)(key->wmask[i] & 0xFu);
        if (key->blend_en[i]) {
            cba[i].blendEnable         = VK_TRUE;
            cba[i].srcColorBlendFactor = x3d_vk_map_blend_factor((X3dBlendFactor)key->c_src[i], false);
            cba[i].dstColorBlendFactor = x3d_vk_map_blend_factor((X3dBlendFactor)key->c_dst[i], false);
            cba[i].colorBlendOp        = x3d_vk_map_blend_op((X3dBlendOp)key->c_op[i]);
            cba[i].srcAlphaBlendFactor = x3d_vk_map_blend_factor((X3dBlendFactor)key->a_src[i], true);
            cba[i].dstAlphaBlendFactor = x3d_vk_map_blend_factor((X3dBlendFactor)key->a_dst[i], true);
            cba[i].alphaBlendOp        = x3d_vk_map_blend_op((X3dBlendOp)key->a_op[i]);
        }
        if (i > 0u && !vk->enabled_features.independentBlend) {
            cba[i] = cba[0];
        }
    }

    VkPipelineColorBlendStateCreateInfo cbs;
    memset(&cbs, 0, sizeof(cbs));
    cbs.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cbs.attachmentCount = key->color_count;
    cbs.pAttachments = key->color_count ? cba : NULL;

    static const VkDynamicState k_dyn_states[4] = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
        VK_DYNAMIC_STATE_BLEND_CONSTANTS,
        VK_DYNAMIC_STATE_STENCIL_REFERENCE
    };
    VkPipelineDynamicStateCreateInfo ds_ci;
    memset(&ds_ci, 0, sizeof(ds_ci));
    ds_ci.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    ds_ci.dynamicStateCount = 4u;
    ds_ci.pDynamicStates = k_dyn_states;

    VkGraphicsPipelineCreateInfo gpci;
    memset(&gpci, 0, sizeof(gpci));
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = stage_count;
    gpci.pStages = stages;
    gpci.pVertexInputState = &vis;
    gpci.pInputAssemblyState = &ias;
    gpci.pViewportState = &vps;
    gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms;
    gpci.pDepthStencilState = (key->ds_vk_fmt != 0u) ? &dss : NULL;
    gpci.pColorBlendState = &cbs;
    gpci.pDynamicState = &ds_ci;
    gpci.layout = pipe_layout;
    gpci.renderPass = compat_rp;
    gpci.subpass = 0u;
    gpci.basePipelineIndex = -1;

    VkPipeline pso = VK_NULL_HANDLE;
    if (vk->procs.CreateGraphicsPipelines(vk->device, vk->pipeline_cache, 1u, &gpci, NULL, &pso) != VK_SUCCESS) {
        return VK_NULL_HANDLE;
    }

    if ((vk->rpso_cache_count + 1u) * 10u >= vk->rpso_cache_cap * 7u) {
        uint32_t ncap = vk->rpso_cache_cap ? vk->rpso_cache_cap * 2u : 64u;
        X3dVkRpsoEntry *nt = (X3dVkRpsoEntry *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkRpsoEntry));
        if (nt) {
            uint32_t mask = ncap - 1u;
            for (uint32_t i = 0u; i < vk->rpso_cache_cap; ++i) {
                if (vk->rpso_cache[i].occupied) {
                    uint32_t idx = (uint32_t)vk->rpso_cache[i].hash & mask;
                    while (nt[idx].occupied) idx = (idx + 1u) & mask;
                    nt[idx] = vk->rpso_cache[i];
                }
            }
            if (vk->rpso_cache) {
                x3d_free(&dev->alloc, vk->rpso_cache, (size_t)vk->rpso_cache_cap * sizeof(X3dVkRpsoEntry));
            }
            vk->rpso_cache = nt;
            vk->rpso_cache_cap = ncap;
        }
    }
    if (vk->rpso_cache && vk->rpso_cache_cap > 0u) {
        uint32_t mask = vk->rpso_cache_cap - 1u;
        uint32_t idx = (uint32_t)h & mask;
        while (vk->rpso_cache[idx].occupied) idx = (idx + 1u) & mask;
        vk->rpso_cache[idx].occupied = true;
        vk->rpso_cache[idx].hash = h;
        vk->rpso_cache[idx].key = *key;
        vk->rpso_cache[idx].pipeline = pso;
        vk->rpso_cache_count++;
    }
    return pso;
}

static X3dStatus x3d_vk_create_render_pipeline(X3dDevice *dev, const X3dRenderPipelineDesc *desc,
                                               X3dRenderPipeline **out_pipe)
{
    if (!dev || !dev->impl || !desc || !desc->vertex_shader || !desc->vertex_shader->mod || !out_pipe) {
        return X3D_ERR_INVALID_ARG;
    }
    *out_pipe = NULL;
    if (desc->vertex_buffer_count > X3D_MAX_VERTEX_BUFFERS ||
        desc->vertex_attr_count > X3D_MAX_VERTEX_ATTRIBS ||
        desc->color_target_count > X3D_MAX_COLOR_ATTACHMENTS) {
        return X3D_ERR_LIMIT;
    }

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    uint32_t samples = desc->sample_count ? desc->sample_count : 1u;
    if (samples != 1u && samples != 4u) return X3D_ERR_UNSUPPORTED;
    if (samples == 4u && !vk->caps.supports_msaa_4x) return X3D_ERR_UNSUPPORTED;

    VkFormat ds_fmt = VK_FORMAT_UNDEFINED;
    if (desc->depth_stencil_format != X3D_FMT_UNDEFINED) {
        ds_fmt = x3d_vk_map_format(vk, desc->depth_stencil_format);
        if (ds_fmt == VK_FORMAT_UNDEFINED) return X3D_ERR_UNSUPPORTED;
    }

    bool has_depth = (desc->depth_stencil_format == X3D_FMT_DEPTH16_UNORM ||
                      desc->depth_stencil_format == X3D_FMT_DEPTH24_PLUS ||
                      desc->depth_stencil_format == X3D_FMT_DEPTH24_PLUS_STENCIL8 ||
                      desc->depth_stencil_format == X3D_FMT_DEPTH32_FLOAT ||
                      desc->depth_stencil_format == X3D_FMT_DEPTH32_FLOAT_STENCIL8);
    bool has_stencil = (desc->depth_stencil_format == X3D_FMT_DEPTH24_PLUS_STENCIL8 ||
                        desc->depth_stencil_format == X3D_FMT_DEPTH32_FLOAT_STENCIL8 ||
                        desc->depth_stencil_format == X3D_FMT_STENCIL8);

    X3dVkShaderMod *vs_mod = desc->vertex_shader->mod;
    X3dVkShaderMod *fs_mod = desc->fragment_shader ? desc->fragment_shader->mod : NULL;

    X3dVkLayoutKey lkey;
    x3d_vk_build_layout_key(vs_mod, fs_mod, &lkey);
    uint64_t lhash = 0ULL;
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    VkPipelineLayout pl = VK_NULL_HANDLE;
    X3dStatus lst = x3d_vk_get_layout(dev, &lkey, &lhash, &dsl, &pl);
    if (lst != X3D_OK) return lst;

    X3dVkRpsoKey key;
    memset(&key, 0, sizeof(key));
    key.vs_hash = vs_mod->hash;
    key.fs_hash = fs_mod ? fs_mod->hash : 0ULL;
    key.layout_hash = lhash;
    key.vb_count = desc->vertex_buffer_count;
    key.va_count = desc->vertex_attr_count;
    for (uint32_t i = 0u; i < desc->vertex_attr_count; ++i) {
        const X3dVertexAttr *va = &desc->vertex_attrs[i];
        if (va->shader_location >= X3D_MAX_VERTEX_ATTRIBS || va->buffer_slot >= X3D_MAX_VERTEX_BUFFERS) {
            return X3D_ERR_LIMIT;
        }
        uint32_t abytes = 0u;
        if (x3d_vk_map_vert_fmt(va->format, &abytes) == VK_FORMAT_UNDEFINED) return X3D_ERR_INVALID_ARG;
        key.va_loc[i]    = (uint16_t)va->shader_location;
        key.va_slot[i]   = (uint16_t)va->buffer_slot;
        key.va_offset[i] = va->offset;
        key.va_fmt[i]    = (uint8_t)va->format;
    }
    for (uint32_t s = 0u; s < desc->vertex_buffer_count; ++s) {
        key.vb_strides[s]  = desc->vertex_buffers[s].array_stride;
        key.vb_per_inst[s] = desc->vertex_buffers[s].step_per_instance ? 1u : 0u;
    }
    key.topology         = (uint8_t)desc->topology;
    key.cull_mode        = (uint8_t)desc->cull_mode;
    key.front_face       = (uint8_t)desc->front_face;
    key.depth_bias_en    = desc->depth_bias_enable ? 1u : 0u;
    key.depth_bias_const = desc->depth_bias_enable ? desc->depth_bias_constant : 0.0f;
    key.depth_bias_slope = desc->depth_bias_enable ? desc->depth_bias_slope : 0.0f;
    key.ds_vk_fmt        = (uint32_t)ds_fmt;
    if (desc->depth_test_enable && has_depth) {
        key.depth_test  = 1u;
        key.depth_write = desc->depth_write_enable ? 1u : 0u;
        key.depth_cmp   = (uint8_t)desc->depth_compare;
    } else {
        key.depth_cmp = (uint8_t)X3D_CMP_ALWAYS;
    }
    if (desc->stencil_test_enable && has_stencil) {
        key.stencil_test  = 1u;
        key.front_cmp     = (uint8_t)desc->stencil_front.compare;
        key.front_fail    = (uint8_t)desc->stencil_front.fail_op;
        key.front_dfail   = (uint8_t)desc->stencil_front.depth_fail_op;
        key.front_pass    = (uint8_t)desc->stencil_front.pass_op;
        key.back_cmp      = (uint8_t)desc->stencil_back.compare;
        key.back_fail     = (uint8_t)desc->stencil_back.fail_op;
        key.back_dfail    = (uint8_t)desc->stencil_back.depth_fail_op;
        key.back_pass     = (uint8_t)desc->stencil_back.pass_op;
        key.stencil_rmask = desc->stencil_read_mask;
        key.stencil_wmask = desc->stencil_write_mask;
    }
    key.samples      = (uint8_t)samples;
    key.alpha_to_cov = desc->alpha_to_coverage ? 1u : 0u;
    key.resolve_mask = 0u;
    key.color_count  = (uint8_t)desc->color_target_count;
    for (uint32_t i = 0u; i < desc->color_target_count; ++i) {
        const X3dColorTargetState *ct = &desc->color_targets[i];
        VkFormat cfmt = x3d_vk_map_format(vk, ct->format);
        if (cfmt == VK_FORMAT_UNDEFINED) return X3D_ERR_UNSUPPORTED;
        key.color_vk_fmt[i] = (uint32_t)cfmt;
        key.blend_en[i]     = ct->blend_enable ? 1u : 0u;
        key.wmask[i]        = ct->write_mask;
        if (ct->blend_enable) {
            key.c_src[i] = (uint8_t)ct->color_src;
            key.c_dst[i] = (uint8_t)ct->color_dst;
            key.c_op[i]  = (uint8_t)ct->color_op;
            key.a_src[i] = (uint8_t)ct->alpha_src;
            key.a_dst[i] = (uint8_t)ct->alpha_dst;
            key.a_op[i]  = (uint8_t)ct->alpha_op;
        }
    }

    VkPipeline pso = x3d_vk_get_or_create_rpso(dev, vs_mod, fs_mod, pl, &key, true);
    if (pso == VK_NULL_HANDLE) return X3D_ERR_BACKEND;

    X3dRenderPipeline *rp = (X3dRenderPipeline *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dRenderPipeline));
    if (!rp) return X3D_ERR_NOMEM;
    vs_mod->ref_count++;
    if (fs_mod) fs_mod->ref_count++;
    rp->vs_mod        = vs_mod;
    rp->fs_mod        = fs_mod;
    rp->base_key      = key;
    rp->layout_key    = lkey;
    rp->layout_hash   = lhash;
    rp->set_layout    = dsl;
    rp->pipe_layout   = pl;
    rp->declared_mask = vs_mod->declared_mask | (fs_mod ? fs_mod->declared_mask : 0ULL);
    rp->default_pso   = pso;
    *out_pipe = rp;
    return X3D_OK;
}

static void x3d_vk_destroy_render_pipeline(X3dDevice *dev, X3dRenderPipeline *pipe)
{
    if (!dev || !dev->impl || !pipe) return;
    x3d_vk_shader_mod_release(dev, pipe->vs_mod);
    x3d_vk_shader_mod_release(dev, pipe->fs_mod);
    x3d_free(&dev->alloc, pipe, sizeof(X3dRenderPipeline));
}

static X3dStatus x3d_vk_create_compute_pipeline(X3dDevice *dev, const X3dComputePipelineDesc *desc,
                                                X3dComputePipeline **out_pipe)
{
    if (!dev || !dev->impl || !desc || !desc->compute_shader || !desc->compute_shader->mod || !out_pipe) {
        return X3D_ERR_INVALID_ARG;
    }
    *out_pipe = NULL;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->caps.supports_compute) return X3D_ERR_UNSUPPORTED;

    X3dVkShaderMod *cs_mod = desc->compute_shader->mod;
    X3dVkLayoutKey lkey;
    x3d_vk_build_layout_key(cs_mod, NULL, &lkey);
    uint64_t lhash = 0ULL;
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    VkPipelineLayout pl = VK_NULL_HANDLE;
    X3dStatus lst = x3d_vk_get_layout(dev, &lkey, &lhash, &dsl, &pl);
    if (lst != X3D_OK) return lst;

    VkPipeline pso = VK_NULL_HANDLE;
    if (vk->cpso_cache && vk->cpso_cache_cap > 0u) {
        uint32_t mask = vk->cpso_cache_cap - 1u;
        uint32_t idx = (uint32_t)cs_mod->hash & mask;
        for (uint32_t n = 0u; n < vk->cpso_cache_cap; ++n) {
            const X3dVkCpsoEntry *e = &vk->cpso_cache[(idx + n) & mask];
            if (!e->occupied) break;
            if (e->cs_hash == cs_mod->hash && e->layout_hash == lhash) {
                pso = e->pipeline;
                break;
            }
        }
    }

    if (pso != VK_NULL_HANDLE) {
        vk->stats.pso_cache_hits++;
    } else {
        vk->stats.pso_cache_misses++;
        VkComputePipelineCreateInfo cpci;
        memset(&cpci, 0, sizeof(cpci));
        cpci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        cpci.stage.sType  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        cpci.stage.stage  = VK_SHADER_STAGE_COMPUTE_BIT;
        cpci.stage.module = cs_mod->module;
        cpci.stage.pName  = cs_mod->entry_name;
        cpci.layout = pl;
        cpci.basePipelineIndex = -1;
        if (vk->procs.CreateComputePipelines(vk->device, vk->pipeline_cache, 1u, &cpci, NULL, &pso) != VK_SUCCESS) {
            return X3D_ERR_BACKEND;
        }
        if ((vk->cpso_cache_count + 1u) * 10u >= vk->cpso_cache_cap * 7u) {
            uint32_t ncap = vk->cpso_cache_cap ? vk->cpso_cache_cap * 2u : 32u;
            X3dVkCpsoEntry *nt = (X3dVkCpsoEntry *)x3d_calloc(&dev->alloc, ncap, sizeof(X3dVkCpsoEntry));
            if (nt) {
                uint32_t mask = ncap - 1u;
                for (uint32_t i = 0u; i < vk->cpso_cache_cap; ++i) {
                    if (vk->cpso_cache[i].occupied) {
                        uint32_t idx = (uint32_t)vk->cpso_cache[i].cs_hash & mask;
                        while (nt[idx].occupied) idx = (idx + 1u) & mask;
                        nt[idx] = vk->cpso_cache[i];
                    }
                }
                if (vk->cpso_cache) {
                    x3d_free(&dev->alloc, vk->cpso_cache, (size_t)vk->cpso_cache_cap * sizeof(X3dVkCpsoEntry));
                }
                vk->cpso_cache = nt;
                vk->cpso_cache_cap = ncap;
            }
        }
        if (vk->cpso_cache && vk->cpso_cache_cap > 0u) {
            uint32_t mask = vk->cpso_cache_cap - 1u;
            uint32_t idx = (uint32_t)cs_mod->hash & mask;
            while (vk->cpso_cache[idx].occupied) idx = (idx + 1u) & mask;
            vk->cpso_cache[idx].occupied = true;
            vk->cpso_cache[idx].cs_hash = cs_mod->hash;
            vk->cpso_cache[idx].layout_hash = lhash;
            vk->cpso_cache[idx].pipeline = pso;
            vk->cpso_cache_count++;
        }
    }

    X3dComputePipeline *cp = (X3dComputePipeline *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dComputePipeline));
    if (!cp) return X3D_ERR_NOMEM;
    cs_mod->ref_count++;
    cp->cs_mod        = cs_mod;
    cp->layout_key    = lkey;
    cp->layout_hash   = lhash;
    cp->set_layout    = dsl;
    cp->pipe_layout   = pl;
    cp->declared_mask = cs_mod->declared_mask;
    cp->pso           = pso;
    cp->workgroup_size[0] = cs_mod->workgroup_size[0];
    cp->workgroup_size[1] = cs_mod->workgroup_size[1];
    cp->workgroup_size[2] = cs_mod->workgroup_size[2];
    *out_pipe = cp;
    return X3D_OK;
}

static void x3d_vk_destroy_compute_pipeline(X3dDevice *dev, X3dComputePipeline *pipe)
{
    if (!dev || !dev->impl || !pipe) return;
    x3d_vk_shader_mod_release(dev, pipe->cs_mod);
    x3d_free(&dev->alloc, pipe, sizeof(X3dComputePipeline));
}
/* =========================================================================
 * Occlusion & Timestamp Queries
 * ========================================================================= */

static X3dStatus x3d_vk_create_query_set(X3dDevice *dev, X3dQueryType type, uint32_t count,
                                         X3dQuerySet **out_qs)
{
    if (!dev || !dev->impl || count == 0u || !out_qs) return X3D_ERR_INVALID_ARG;
    *out_qs = NULL;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->procs.CreateQueryPool || !vk->procs.DestroyQueryPool || !vk->procs.GetQueryPoolResults) {
        return X3D_ERR_UNSUPPORTED;
    }
    if (type == X3D_QUERY_TIMESTAMP && !vk->caps.supports_timestamp_query) {
        return X3D_ERR_UNSUPPORTED;
    }

    VkQueryPoolCreateInfo qpci;
    memset(&qpci, 0, sizeof(qpci));
    qpci.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    qpci.queryType = (type == X3D_QUERY_TIMESTAMP) ? VK_QUERY_TYPE_TIMESTAMP : VK_QUERY_TYPE_OCCLUSION;
    qpci.queryCount = count;

    VkQueryPool pool = VK_NULL_HANDLE;
    if (vk->procs.CreateQueryPool(vk->device, &qpci, NULL, &pool) != VK_SUCCESS) {
        return X3D_ERR_BACKEND;
    }

    X3dQuerySet *qs = (X3dQuerySet *)x3d_calloc(&dev->alloc, 1u, sizeof(X3dQuerySet));
    uint8_t *states = (uint8_t *)x3d_calloc(&dev->alloc, count, sizeof(uint8_t));
    if (!qs || !states) {
        if (qs) x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
        if (states) x3d_free(&dev->alloc, states, (size_t)count * sizeof(uint8_t));
        vk->procs.DestroyQueryPool(vk->device, pool, NULL);
        return X3D_ERR_NOMEM;
    }

    qs->type = type;
    qs->count = count;
    qs->pool = pool;
    qs->states = states;
    qs->active_idx = -1;
    qs->needs_pass_reset = true;
    *out_qs = qs;
    return X3D_OK;
}

static void x3d_vk_destroy_query_set(X3dDevice *dev, X3dQuerySet *qs)
{
    if (!dev || !dev->impl || !qs) return;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (qs->pool) vk->procs.DestroyQueryPool(vk->device, qs->pool, NULL);
    if (qs->states) x3d_free(&dev->alloc, qs->states, (size_t)qs->count * sizeof(uint8_t));
    x3d_free(&dev->alloc, qs, sizeof(X3dQuerySet));
}

static X3dStatus x3d_vk_read_query_results(X3dDevice *dev, X3dQuerySet *qs,
                                           uint32_t first, uint32_t count, uint64_t *out_vals)
{
    if (!dev || !dev->impl || !qs || !out_vals) return X3D_ERR_INVALID_ARG;
    if (first > qs->count || count > qs->count - first) return X3D_ERR_INVALID_ARG;
    if (count == 0u) return X3D_OK;

    X3dStatus st = x3d_vk_flush_and_wait(dev);
    if (st != X3D_OK) return st;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    bool all_written = true;
    for (uint32_t i = 0u; i < count; ++i) {
        if (qs->states[first + i] != X3D_VK_QSTATE_WRITTEN) {
            all_written = false;
            break;
        }
    }

    if (all_written) {
        VkResult vr = vk->procs.GetQueryPoolResults(
            vk->device, qs->pool, first, count,
            (size_t)count * sizeof(uint64_t), out_vals, sizeof(uint64_t),
            VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
        if (vr != VK_SUCCESS) return X3D_ERR_BACKEND;
    } else {
        for (uint32_t i = 0u; i < count; ++i) {
            if (qs->states[first + i] == X3D_VK_QSTATE_WRITTEN) {
                uint64_t v = 0ULL;
                if (vk->procs.GetQueryPoolResults(
                        vk->device, qs->pool, first + i, 1u,
                        sizeof(uint64_t), &v, sizeof(uint64_t),
                        VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT) == VK_SUCCESS) {
                    out_vals[i] = v;
                } else {
                    out_vals[i] = 0ULL;
                }
            } else {
                out_vals[i] = 0ULL;
            }
        }
    }

    if (qs->type == X3D_QUERY_TIMESTAMP) {
        float period = vk->phys_props.limits.timestampPeriod;
        if (period > 0.0f && period != 1.0f) {
            for (uint32_t i = 0u; i < count; ++i) {
                out_vals[i] = (uint64_t)((double)out_vals[i] * (double)period);
            }
        }
    }
    qs->needs_pass_reset = true;
    return X3D_OK;
}

/* =========================================================================
 * Per-Frame Linear VkDescriptorPool Ring & Set-0 Resource Binder
 * ========================================================================= */

static X3dStatus x3d_vk_push_desc_pool(X3dDevice *dev, X3dVkFrameSlot *slot)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (slot->desc_pool_count == slot->desc_pool_cap) {
        uint32_t ncap = slot->desc_pool_cap ? slot->desc_pool_cap * 2u : 4u;
        VkDescriptorPool *np = (VkDescriptorPool *)x3d_calloc(&dev->alloc, ncap, sizeof(VkDescriptorPool));
        if (!np) return X3D_ERR_NOMEM;
        if (slot->desc_pools) {
            memcpy(np, slot->desc_pools, (size_t)slot->desc_pool_count * sizeof(VkDescriptorPool));
            x3d_free(&dev->alloc, slot->desc_pools, (size_t)slot->desc_pool_cap * sizeof(VkDescriptorPool));
        }
        slot->desc_pools = np;
        slot->desc_pool_cap = ncap;
    }

    static const VkDescriptorPoolSize k_sizes[6] = {
        { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,         X3D_VK_DESC_POOL_MAX_SETS * 16u },
        { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,         X3D_VK_DESC_POOL_MAX_SETS * 8u  },
        { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,          X3D_VK_DESC_POOL_MAX_SETS * 16u },
        { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,          X3D_VK_DESC_POOL_MAX_SETS * 8u  },
        { VK_DESCRIPTOR_TYPE_SAMPLER,                X3D_VK_DESC_POOL_MAX_SETS * 16u },
        { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, X3D_VK_DESC_POOL_MAX_SETS * 4u  }
    };

    VkDescriptorPoolCreateInfo dpci;
    memset(&dpci, 0, sizeof(dpci));
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = X3D_VK_DESC_POOL_MAX_SETS;
    dpci.poolSizeCount = 6u;
    dpci.pPoolSizes = k_sizes;

    VkDescriptorPool pool = VK_NULL_HANDLE;
    if (vk->procs.CreateDescriptorPool(vk->device, &dpci, NULL, &pool) != VK_SUCCESS) {
        return X3D_ERR_NOMEM;
    }
    slot->desc_pools[slot->desc_pool_count++] = pool;
    return X3D_OK;
}

static X3dStatus x3d_vk_alloc_desc_set(X3dDevice *dev, VkDescriptorSetLayout dsl,
                                       VkDescriptorSet *out_set)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    X3dVkFrameSlot *slot = &vk->frames[vk->frame_idx];
    if (slot->desc_pool_count == 0u) {
        X3dStatus st = x3d_vk_push_desc_pool(dev, slot);
        if (st != X3D_OK) return st;
    }

    while (slot->cur_desc_pool < slot->desc_pool_count) {
        VkDescriptorSetAllocateInfo dsai;
        memset(&dsai, 0, sizeof(dsai));
        dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        dsai.descriptorPool = slot->desc_pools[slot->cur_desc_pool];
        dsai.descriptorSetCount = 1u;
        dsai.pSetLayouts = &dsl;
        VkResult vr = vk->procs.AllocateDescriptorSets(vk->device, &dsai, out_set);
        if (vr == VK_SUCCESS) return X3D_OK;
        if (vr != VK_ERROR_OUT_OF_POOL_MEMORY && vr != VK_ERROR_FRAGMENTED_POOL) {
            return X3D_ERR_BACKEND;
        }
        slot->cur_desc_pool++;
    }

    X3dStatus st = x3d_vk_push_desc_pool(dev, slot);
    if (st != X3D_OK) return st;
    VkDescriptorSetAllocateInfo dsai;
    memset(&dsai, 0, sizeof(dsai));
    dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    dsai.descriptorPool = slot->desc_pools[slot->cur_desc_pool];
    dsai.descriptorSetCount = 1u;
    dsai.pSetLayouts = &dsl;
    if (vk->procs.AllocateDescriptorSets(vk->device, &dsai, out_set) != VK_SUCCESS) {
        return X3D_ERR_BACKEND;
    }
    return X3D_OK;
}

static X3dStatus x3d_vk_stage_bindings(X3dDevice *dev, const X3dResourceBindings *src,
                                       X3dVkStagedBindings *dst)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (src->buffer_count > X3D_MAX_BIND_BUFFERS || src->texture_count > X3D_MAX_BIND_TEXTURES) {
        return X3D_ERR_LIMIT;
    }
    for (uint32_t i = 0u; i < src->buffer_count; ++i) {
        uint32_t b = 1u + src->buffers[i].group * 8u + src->buffers[i].binding;
        if (b >= 32u) return X3D_ERR_LIMIT;
    }

    memset(dst, 0, sizeof(*dst));
    dst->valid = true;

    if (src->inline_uniform_bytes > 0u && src->inline_uniform_data) {
        VkDeviceSize aligned_sz = x3d_vk_align_up(src->inline_uniform_bytes, 16ULL);
        VkBuffer rbuf = VK_NULL_HANDLE;
        VkDeviceSize roff = 0ULL;
        uint8_t *rptr = NULL;
        X3dStatus st = x3d_vk_ring_alloc(dev, aligned_sz, 0ULL, &rbuf, &roff, &rptr);
        if (st != X3D_OK) return st;
        memcpy(rptr, src->inline_uniform_data, src->inline_uniform_bytes);
        if (aligned_sz > src->inline_uniform_bytes) {
            memset(rptr + src->inline_uniform_bytes, 0, (size_t)(aligned_sz - src->inline_uniform_bytes));
        }
        vk->stats.ring_bytes_uploaded += src->inline_uniform_bytes;
        dst->inline_ubo_buf  = rbuf;
        dst->inline_ubo_off  = roff;
        dst->inline_ubo_size = aligned_sz;
    }

    dst->buffer_count = src->buffer_count;
    if (src->buffer_count && src->buffers) {
        memcpy(dst->buffers, src->buffers, (size_t)src->buffer_count * sizeof(X3dBufferBinding));
    }
    dst->texture_count = src->texture_count;
    if (src->texture_count && src->textures) {
        memcpy(dst->textures, src->textures, (size_t)src->texture_count * sizeof(X3dTextureBinding));
    }
    dst->xfb_buffer = src->xfb_buffer;
    dst->xfb_offset = src->xfb_offset;
    dst->xfb_size   = src->xfb_size;
    return X3D_OK;
}

static VkImageView x3d_vk_resolve_binding_view(X3dDevice *dev, const X3dTextureBinding *tb)
{
    X3dTexture *tex = tb->texture;
    uint32_t total_mips = tex->desc.mip_level_count;
    uint32_t total_layers = tex->array_layers;
    uint32_t bmip = (tb->base_mip < total_mips) ? tb->base_mip : (total_mips - 1u);
    uint32_t mcnt = tb->mip_count ? tb->mip_count : (total_mips - bmip);
    if (bmip + mcnt > total_mips) mcnt = total_mips - bmip;

    uint32_t blay = (tb->base_layer < total_layers) ? tb->base_layer : (total_layers - 1u);
    uint32_t lcnt = tb->layer_count ? tb->layer_count : (total_layers - blay);
    if (blay + lcnt > total_layers) lcnt = total_layers - blay;

    VkImageViewType vt = x3d_vk_default_view_type(tex->desc.dim);
    if (vt == VK_IMAGE_VIEW_TYPE_CUBE && lcnt < 6u) {
        vt = (lcnt == 1u) ? VK_IMAGE_VIEW_TYPE_2D : VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    }
    return x3d_vk_get_tex_view(dev, tex, vt, tex->sample_aspect, bmip, mcnt, blay, lcnt);
}

static X3dStatus x3d_vk_emit_descriptor_set(X3dDevice *dev, VkPipelineBindPoint bind_point,
                                            const X3dVkLayoutKey *lkey, uint64_t declared_mask,
                                            VkDescriptorSetLayout dsl, VkPipelineLayout pl,
                                            const X3dVkStagedBindings *st)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    VkDescriptorSet dset = VK_NULL_HANDLE;
    X3dStatus ast = x3d_vk_alloc_desc_set(dev, dsl, &dset);
    if (ast != X3D_OK) return ast;

    VkWriteDescriptorSet writes[X3D_VK_MAX_BINDING_SLOTS];
    VkDescriptorBufferInfo binfos[X3D_VK_MAX_BINDING_SLOTS];
    VkDescriptorImageInfo iinfos[X3D_VK_MAX_BINDING_SLOTS];
    uint32_t wcount = 0u;
    uint64_t written = 0ULL;

    if (st->inline_ubo_buf != VK_NULL_HANDLE && lkey->slot_types[0] != 0u) {
        binfos[wcount].buffer = st->inline_ubo_buf;
        binfos[wcount].offset = st->inline_ubo_off;
        binfos[wcount].range  = st->inline_ubo_size;
        memset(&writes[wcount], 0, sizeof(VkWriteDescriptorSet));
        writes[wcount].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[wcount].dstSet = dset;
        writes[wcount].dstBinding = 0u;
        writes[wcount].descriptorCount = 1u;
        writes[wcount].descriptorType = (VkDescriptorType)(lkey->slot_types[0] - 1u);
        writes[wcount].pBufferInfo = &binfos[wcount];
        wcount++;
        written |= 1ULL;
    }

    for (uint32_t i = 0u; i < st->buffer_count; ++i) {
        const X3dBufferBinding *bb = &st->buffers[i];
        if (!bb->buffer || !bb->buffer->buffer) continue;
        uint32_t b = 1u + bb->group * 8u + bb->binding;
        if (b >= 32u || lkey->slot_types[b] == 0u || (written & (1ULL << b))) continue;
        VkDeviceSize rem = (bb->buffer->byte_size > bb->offset)
                               ? (bb->buffer->byte_size - bb->offset) : VK_WHOLE_SIZE;
        binfos[wcount].buffer = bb->buffer->buffer;
        binfos[wcount].offset = bb->offset;
        binfos[wcount].range  = bb->size ? bb->size : rem;
        memset(&writes[wcount], 0, sizeof(VkWriteDescriptorSet));
        writes[wcount].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[wcount].dstSet = dset;
        writes[wcount].dstBinding = b;
        writes[wcount].descriptorCount = 1u;
        writes[wcount].descriptorType = (VkDescriptorType)(lkey->slot_types[b] - 1u);
        writes[wcount].pBufferInfo = &binfos[wcount];
        wcount++;
        written |= (1ULL << b);
    }

    if (st->xfb_buffer && st->xfb_buffer->buffer &&
        lkey->slot_types[X3D_VK_XFB_BINDING_SLOT] != 0u &&
        !(written & (1ULL << X3D_VK_XFB_BINDING_SLOT))) {
        VkDeviceSize rem = (st->xfb_buffer->byte_size > st->xfb_offset)
                               ? (st->xfb_buffer->byte_size - st->xfb_offset) : VK_WHOLE_SIZE;
        binfos[wcount].buffer = st->xfb_buffer->buffer;
        binfos[wcount].offset = st->xfb_offset;
        binfos[wcount].range  = st->xfb_size ? st->xfb_size : rem;
        memset(&writes[wcount], 0, sizeof(VkWriteDescriptorSet));
        writes[wcount].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[wcount].dstSet = dset;
        writes[wcount].dstBinding = X3D_VK_XFB_BINDING_SLOT;
        writes[wcount].descriptorCount = 1u;
        writes[wcount].descriptorType = (VkDescriptorType)(lkey->slot_types[X3D_VK_XFB_BINDING_SLOT] - 1u);
        writes[wcount].pBufferInfo = &binfos[wcount];
        wcount++;
        written |= (1ULL << X3D_VK_XFB_BINDING_SLOT);
    }

    for (uint32_t i = 0u; i < st->texture_count; ++i) {
        const X3dTextureBinding *tb = &st->textures[i];
        VkSampler smp = (tb->sampler && tb->sampler->sampler) ? tb->sampler->sampler : vk->smp_linear_clamp;
        if (tb->texture && tb->texture->image && tb->texture_slot < 16u) {
            uint32_t b = 32u + tb->texture_slot;
            if (lkey->slot_types[b] != 0u && !(written & (1ULL << b))) {
                VkDescriptorType dt = (VkDescriptorType)(lkey->slot_types[b] - 1u);
                VkImageView view = x3d_vk_resolve_binding_view(dev, tb);
                uint32_t bm = tb->base_mip < tb->texture->desc.mip_level_count ? tb->base_mip : 0u;
                uint32_t bl = (tb->texture->desc.dim == X3D_TEX_DIM_RHI_3D ||
                               tb->base_layer >= tb->texture->array_layers) ? 0u : tb->base_layer;
                VkImageLayout cur_l = tb->texture->subres_layouts[bm * tb->texture->array_layers + bl];
                VkImageLayout il = (dt == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE || cur_l == VK_IMAGE_LAYOUT_GENERAL)
                                       ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
                iinfos[wcount].sampler = (dt == VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER) ? smp : VK_NULL_HANDLE;
                iinfos[wcount].imageView = view;
                iinfos[wcount].imageLayout = il;
                memset(&writes[wcount], 0, sizeof(VkWriteDescriptorSet));
                writes[wcount].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                writes[wcount].dstSet = dset;
                writes[wcount].dstBinding = b;
                writes[wcount].descriptorCount = 1u;
                writes[wcount].descriptorType = dt;
                writes[wcount].pImageInfo = &iinfos[wcount];
                wcount++;
                written |= (1ULL << b);
            }
        }
        if (smp != VK_NULL_HANDLE && tb->sampler_slot < 16u) {
            uint32_t sb = 48u + tb->sampler_slot;
            if (lkey->slot_types[sb] != 0u && !(written & (1ULL << sb))) {
                iinfos[wcount].sampler = smp;
                iinfos[wcount].imageView = VK_NULL_HANDLE;
                iinfos[wcount].imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                memset(&writes[wcount], 0, sizeof(VkWriteDescriptorSet));
                writes[wcount].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
                writes[wcount].dstSet = dset;
                writes[wcount].dstBinding = sb;
                writes[wcount].descriptorCount = 1u;
                writes[wcount].descriptorType = (VkDescriptorType)(lkey->slot_types[sb] - 1u);
                writes[wcount].pImageInfo = &iinfos[wcount];
                wcount++;
                written |= (1ULL << sb);
            }
        }
    }

    uint64_t missing = declared_mask & ~written;
    if (missing != 0ULL) {
        for (uint32_t b = 0u; b < X3D_VK_MAX_BINDING_SLOTS; ++b) {
            if (!(missing & (1ULL << b)) || lkey->slot_types[b] == 0u) continue;
            VkDescriptorType dt = (VkDescriptorType)(lkey->slot_types[b] - 1u);
            memset(&writes[wcount], 0, sizeof(VkWriteDescriptorSet));
            writes[wcount].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            writes[wcount].dstSet = dset;
            writes[wcount].dstBinding = b;
            writes[wcount].descriptorCount = 1u;
            writes[wcount].descriptorType = dt;
            if (dt == VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER || dt == VK_DESCRIPTOR_TYPE_STORAGE_BUFFER) {
                if (!vk->dummy_buf) continue;
                binfos[wcount].buffer = vk->dummy_buf->buffer;
                binfos[wcount].offset = 0ULL;
                binfos[wcount].range  = 16ULL;
                writes[wcount].pBufferInfo = &binfos[wcount];
            } else if (dt == VK_DESCRIPTOR_TYPE_SAMPLER) {
                if (!vk->smp_linear_clamp) continue;
                iinfos[wcount].sampler = vk->smp_linear_clamp;
                iinfos[wcount].imageView = VK_NULL_HANDLE;
                iinfos[wcount].imageLayout = VK_IMAGE_LAYOUT_UNDEFINED;
                writes[wcount].pImageInfo = &iinfos[wcount];
            } else {
                if (!vk->dummy_tex || !vk->dummy_tex->default_view) continue;
                iinfos[wcount].sampler = vk->smp_linear_clamp;
                iinfos[wcount].imageView = vk->dummy_tex->default_view;
                iinfos[wcount].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
                writes[wcount].pImageInfo = &iinfos[wcount];
            }
            wcount++;
        }
    }

    if (wcount > 0u) {
        vk->procs.UpdateDescriptorSets(vk->device, wcount, writes, 0u, NULL);
    }
    vk->procs.CmdBindDescriptorSets(vk->active_cmd, bind_point, pl, 0u, 1u, &dset, 0u, NULL);
    return X3D_OK;
}
/* =========================================================================
 * Command Encoding: Render Pass & Dynamic State
 * ========================================================================= */

static bool x3d_vk_tex_in_pass_list(const X3dRenderPassDesc *desc, const X3dTexture *tex)
{
    for (uint32_t i = 0u; i < desc->color_attachment_count; ++i) {
        if (desc->color_attachments[i].texture == tex) return true;
        if (desc->color_attachments[i].resolve_target == tex) return true;
    }
    if (desc->depth_stencil_attachment && desc->depth_stencil_attachment->texture == tex) {
        return true;
    }
    return false;
}

static void x3d_vk_flush_pending_tex_for_pass(X3dVkImpl *vk, const X3dRenderPassDesc *desc)
{
    uint32_t i = 0u;
    while (i < vk->pending_tex_count) {
        X3dTexture *t = vk->pending_tex[i];
        if (desc && x3d_vk_tex_in_pass_list(desc, t)) {
            ++i;
            continue;
        }
        VkImageLayout dst = (t->desc.usage & X3D_TEX_STORAGE)
                                ? VK_IMAGE_LAYOUT_GENERAL
                                : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        x3d_vk_transition_image(vk, vk->active_cmd, t, 0u, t->desc.mip_level_count,
                                0u, t->array_layers, dst);
    }
}

static X3dStatus x3d_vk_begin_commands(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (vk->in_commands) return X3D_ERR_VALIDATION;

    X3dVkFrameSlot *slot = &vk->frames[vk->frame_idx];
    X3dStatus st = x3d_vk_prepare_frame_slot(vk, slot);
    if (st != X3D_OK) return st;

    if (vk->procs.ResetCommandBuffer) {
        vk->procs.ResetCommandBuffer(slot->cmd_buf, 0u);
    }
    VkCommandBufferBeginInfo bi;
    memset(&bi, 0, sizeof(bi));
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vk->procs.BeginCommandBuffer(slot->cmd_buf, &bi) != VK_SUCCESS) {
        return X3D_ERR_BACKEND;
    }

    vk->active_cmd      = slot->cmd_buf;
    vk->in_commands     = true;
    vk->cmd_has_work    = false;
    vk->in_render_pass  = false;
    vk->in_compute_pass = false;
    vk->bound_rpipe     = NULL;
    vk->bound_vk_rpso   = VK_NULL_HANDLE;
    vk->bound_cpipe     = NULL;
    vk->bound_ibuf      = NULL;
    vk->staged_gfx.valid  = false;
    vk->staged_comp.valid = false;
    return X3D_OK;
}

static X3dStatus x3d_vk_begin_render_pass(X3dDevice *dev, const X3dRenderPassDesc *desc)
{
    if (!dev || !dev->impl || !desc) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_commands || !vk->active_cmd || vk->in_render_pass || vk->in_compute_pass) {
        return X3D_ERR_VALIDATION;
    }
    if (desc->color_attachment_count > X3D_MAX_COLOR_ATTACHMENTS) return X3D_ERR_LIMIT;
    if (desc->color_attachment_count == 0u && !desc->depth_stencil_attachment) {
        return X3D_ERR_INVALID_ARG;
    }

    uint32_t pass_w = 0u, pass_h = 0u, samples = 1u;
    for (uint32_t i = 0u; i < desc->color_attachment_count; ++i) {
        const X3dColorAttachment *ca = &desc->color_attachments[i];
        if (!ca->texture || !ca->texture->image) return X3D_ERR_INVALID_ARG;
        if (ca->mip_level >= ca->texture->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
        if (pass_w == 0u) {
            pass_w  = x3d_vk_mip_dim(ca->texture->desc.width, ca->mip_level);
            pass_h  = x3d_vk_mip_dim(ca->texture->desc.height, ca->mip_level);
            samples = ca->texture->desc.sample_count;
        }
    }
    if (desc->depth_stencil_attachment) {
        const X3dDepthStencilAttachment *da = desc->depth_stencil_attachment;
        if (!da->texture || !da->texture->image) return X3D_ERR_INVALID_ARG;
        if (da->mip_level >= da->texture->desc.mip_level_count) return X3D_ERR_INVALID_ARG;
        if (pass_w == 0u) {
            pass_w  = x3d_vk_mip_dim(da->texture->desc.width, da->mip_level);
            pass_h  = x3d_vk_mip_dim(da->texture->desc.height, da->mip_level);
            samples = da->texture->desc.sample_count;
        }
    }
    if (pass_w == 0u || pass_h == 0u) return X3D_ERR_INVALID_ARG;

    if (desc->occlusion_query_set) {
        if (desc->occlusion_query_set->type != X3D_QUERY_OCCLUSION) return X3D_ERR_INVALID_ARG;
        X3dQuerySet *qs = desc->occlusion_query_set;
        if (qs->needs_pass_reset && vk->procs.CmdResetQueryPool) {
            vk->procs.CmdResetQueryPool(vk->active_cmd, qs->pool, 0u, qs->count);
            for (uint32_t q = 0u; q < qs->count; ++q) qs->states[q] = X3D_VK_QSTATE_RESET;
            qs->needs_pass_reset = false;
        }
    }

    x3d_vk_flush_pending_tex_for_pass(vk, desc);

    X3dVkRpKey rp_key;
    X3dVkFboKey fbo_key;
    VkClearValue clears[X3D_VK_MAX_FBO_ATTS];
    memset(&rp_key, 0, sizeof(rp_key));
    memset(&fbo_key, 0, sizeof(fbo_key));
    memset(clears, 0, sizeof(clears));

    rp_key.color_count = (uint8_t)desc->color_attachment_count;
    rp_key.samples     = (uint8_t)samples;
    fbo_key.width       = pass_w;
    fbo_key.height      = pass_h;
    fbo_key.color_count = (uint8_t)desc->color_attachment_count;
    fbo_key.samples     = (uint8_t)samples;

    vk->pass_color_count = desc->color_attachment_count;
    memset(vk->pass_color_tex, 0, sizeof(vk->pass_color_tex));
    memset(vk->pass_resolve_tex, 0, sizeof(vk->pass_resolve_tex));
    vk->pass_ds_tex = NULL;

    uint8_t resolve_mask = 0u;
    for (uint32_t i = 0u; i < desc->color_attachment_count; ++i) {
        const X3dColorAttachment *ca = &desc->color_attachments[i];
        X3dTexture *ct = ca->texture;
        uint32_t clayer = (ct->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : ca->slice;
        x3d_vk_transition_image(vk, vk->active_cmd, ct, ca->mip_level, 1u, clayer, 1u,
                                VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

        VkImageView cview = x3d_vk_get_tex_view(dev, ct, VK_IMAGE_VIEW_TYPE_2D,
                                                ct->full_aspect, ca->mip_level, 1u, clayer, 1u);
        if (cview == VK_NULL_HANDLE) return X3D_ERR_BACKEND;

        rp_key.color_fmts[i]  = (uint32_t)ct->vk_fmt;
        rp_key.color_load[i]  = (ca->load_op == X3D_LOAD_CLEAR)
                                    ? (uint8_t)VK_ATTACHMENT_LOAD_OP_CLEAR
                                    : (uint8_t)VK_ATTACHMENT_LOAD_OP_LOAD;
        rp_key.color_store[i] = (ca->store_op == X3D_STORE_DISCARD)
                                    ? (uint8_t)VK_ATTACHMENT_STORE_OP_DONT_CARE
                                    : (uint8_t)VK_ATTACHMENT_STORE_OP_STORE;

        uint32_t slot = fbo_key.att_count++;
        fbo_key.att_fmts[slot] = (uint32_t)ct->vk_fmt;
        fbo_key.views[slot]    = cview;
        fbo_key.tex_uids[slot] = ct->uid;
        memcpy(clears[slot].color.float32, ca->clear_color, sizeof(float) * 4u);

        vk->pass_color_tex[i]   = ct;
        vk->pass_color_mip[i]   = ca->mip_level;
        vk->pass_color_layer[i] = clayer;

        if (samples > 1u && ca->resolve_target && ca->resolve_target->image) {
            resolve_mask |= (uint8_t)(1u << i);
        }
    }

    rp_key.resolve_mask  = resolve_mask;
    fbo_key.resolve_mask = resolve_mask;

    if (samples > 1u && resolve_mask != 0u) {
        for (uint32_t i = 0u; i < desc->color_attachment_count; ++i) {
            if (!(resolve_mask & (1u << i))) continue;
            const X3dColorAttachment *ca = &desc->color_attachments[i];
            X3dTexture *rt = ca->resolve_target;
            uint32_t rlayer = (rt->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : ca->resolve_slice;
            x3d_vk_transition_image(vk, vk->active_cmd, rt, ca->resolve_mip, 1u, rlayer, 1u,
                                    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            VkImageView rview = x3d_vk_get_tex_view(dev, rt, VK_IMAGE_VIEW_TYPE_2D,
                                                    rt->full_aspect, ca->resolve_mip, 1u, rlayer, 1u);
            if (rview == VK_NULL_HANDLE) return X3D_ERR_BACKEND;
            uint32_t slot = fbo_key.att_count++;
            fbo_key.att_fmts[slot] = (uint32_t)rt->vk_fmt;
            fbo_key.views[slot]    = rview;
            fbo_key.tex_uids[slot] = rt->uid;

            vk->pass_resolve_tex[i]   = rt;
            vk->pass_resolve_mip[i]   = ca->resolve_mip;
            vk->pass_resolve_layer[i] = rlayer;
        }
    }

    if (desc->depth_stencil_attachment) {
        const X3dDepthStencilAttachment *da = desc->depth_stencil_attachment;
        X3dTexture *dt = da->texture;
        uint32_t dlayer = (dt->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : da->slice;
        x3d_vk_transition_image(vk, vk->active_cmd, dt, da->mip_level, 1u, dlayer, 1u,
                                VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        VkImageView dview = x3d_vk_get_tex_view(dev, dt, VK_IMAGE_VIEW_TYPE_2D,
                                                dt->full_aspect, da->mip_level, 1u, dlayer, 1u);
        if (dview == VK_NULL_HANDLE) return X3D_ERR_BACKEND;

        rp_key.has_ds        = 1u;
        rp_key.ds_fmt        = (uint32_t)dt->vk_fmt;
        rp_key.depth_load    = (da->depth_load_op == X3D_LOAD_CLEAR)
                                   ? (uint8_t)VK_ATTACHMENT_LOAD_OP_CLEAR
                                   : (uint8_t)VK_ATTACHMENT_LOAD_OP_LOAD;
        rp_key.depth_store   = (da->depth_store_op == X3D_STORE_DISCARD)
                                   ? (uint8_t)VK_ATTACHMENT_STORE_OP_DONT_CARE
                                   : (uint8_t)VK_ATTACHMENT_STORE_OP_STORE;
        rp_key.stencil_load  = (da->stencil_load_op == X3D_LOAD_CLEAR)
                                   ? (uint8_t)VK_ATTACHMENT_LOAD_OP_CLEAR
                                   : (uint8_t)VK_ATTACHMENT_LOAD_OP_LOAD;
        rp_key.stencil_store = (da->stencil_store_op == X3D_STORE_DISCARD)
                                   ? (uint8_t)VK_ATTACHMENT_STORE_OP_DONT_CARE
                                   : (uint8_t)VK_ATTACHMENT_STORE_OP_STORE;

        fbo_key.has_ds = 1u;
        uint32_t slot = fbo_key.att_count++;
        fbo_key.att_fmts[slot] = (uint32_t)dt->vk_fmt;
        fbo_key.views[slot]    = dview;
        fbo_key.tex_uids[slot] = dt->uid;
        clears[slot].depthStencil.depth   = da->clear_depth;
        clears[slot].depthStencil.stencil = da->clear_stencil;

        vk->pass_ds_tex   = dt;
        vk->pass_ds_mip   = da->mip_level;
        vk->pass_ds_layer = dlayer;
    }

    VkRenderPass rp = x3d_vk_get_render_pass(dev, &rp_key);
    if (rp == VK_NULL_HANDLE) return X3D_ERR_BACKEND;
    VkFramebuffer fbo = x3d_vk_get_framebuffer(dev, rp, &fbo_key);
    if (fbo == VK_NULL_HANDLE) return X3D_ERR_BACKEND;

    VkRenderPassBeginInfo rpbi;
    memset(&rpbi, 0, sizeof(rpbi));
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = rp;
    rpbi.framebuffer = fbo;
    rpbi.renderArea.offset.x = 0;
    rpbi.renderArea.offset.y = 0;
    rpbi.renderArea.extent.width = pass_w;
    rpbi.renderArea.extent.height = pass_h;
    rpbi.clearValueCount = fbo_key.att_count;
    rpbi.pClearValues = clears;

    vk->procs.CmdBeginRenderPass(vk->active_cmd, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport vp;
    vp.x = 0.0f;
    vp.y = vk->neg_viewport_y ? (float)pass_h : 0.0f;
    vp.width = (float)pass_w;
    vp.height = vk->neg_viewport_y ? -(float)pass_h : (float)pass_h;
    vp.minDepth = 0.0f;
    vp.maxDepth = 1.0f;
    vk->procs.CmdSetViewport(vk->active_cmd, 0u, 1u, &vp);

    VkRect2D sc = { { 0, 0 }, { pass_w, pass_h } };
    vk->procs.CmdSetScissor(vk->active_cmd, 0u, 1u, &sc);

    static const float k_zero_bc[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    vk->procs.CmdSetBlendConstants(vk->active_cmd, k_zero_bc);
    vk->procs.CmdSetStencilReference(vk->active_cmd, VK_STENCIL_FACE_FRONT_AND_BACK, 0u);

    vk->in_render_pass        = true;
    vk->cmd_has_work          = true;
    vk->pass_w                = pass_w;
    vk->pass_h                = pass_h;
    vk->pass_resolve_mask     = resolve_mask;
    vk->active_occlusion_qs   = desc->occlusion_query_set;
    vk->bound_rpipe           = NULL;
    vk->bound_vk_rpso         = VK_NULL_HANDLE;
    vk->bound_ibuf            = NULL;
    vk->staged_gfx.valid      = false;
    vk->bound_gfx_layout_hash = 0ULL;
    vk->scissor_empty         = false;
    return X3D_OK;
}

static X3dStatus x3d_vk_set_render_pipeline(X3dDevice *dev, X3dRenderPipeline *pipe)
{
    if (!dev || !dev->impl || !pipe || !pipe->default_pso) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;

    VkPipeline pso = pipe->default_pso;
    if (vk->pass_resolve_mask != 0u && pipe->base_key.samples > 1u) {
        X3dVkRpsoKey rkey = pipe->base_key;
        rkey.resolve_mask = vk->pass_resolve_mask;
        pso = x3d_vk_get_or_create_rpso(dev, pipe->vs_mod, pipe->fs_mod, pipe->pipe_layout, &rkey, false);
        if (pso == VK_NULL_HANDLE) return X3D_ERR_BACKEND;
    }

    if (pso != vk->bound_vk_rpso) {
        vk->procs.CmdBindPipeline(vk->active_cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pso);
        vk->bound_vk_rpso = pso;
    }
    vk->bound_rpipe = pipe;

    if (vk->staged_gfx.valid && vk->bound_gfx_layout_hash != pipe->layout_hash) {
        X3dStatus st = x3d_vk_emit_descriptor_set(
            dev, VK_PIPELINE_BIND_POINT_GRAPHICS, &pipe->layout_key,
            pipe->declared_mask, pipe->set_layout, pipe->pipe_layout, &vk->staged_gfx);
        if (st != X3D_OK) return st;
        vk->bound_gfx_layout_hash = pipe->layout_hash;
    }
    return X3D_OK;
}

static X3dStatus x3d_vk_set_viewport(X3dDevice *dev, float x, float y, float w, float h,
                                     float min_depth, float max_depth)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;
    if (w < 0.0f || h < 0.0f) return X3D_ERR_INVALID_ARG;
    if (w == 0.0f || h == 0.0f) return X3D_OK;

    VkViewport vp;
    vp.x        = x;
    vp.y        = vk->neg_viewport_y ? (y + h) : y;
    vp.width    = w;
    vp.height   = vk->neg_viewport_y ? -h : h;
    vp.minDepth = min_depth;
    vp.maxDepth = max_depth;
    vk->procs.CmdSetViewport(vk->active_cmd, 0u, 1u, &vp);
    return X3D_OK;
}

static X3dStatus x3d_vk_set_scissor(X3dDevice *dev, int32_t x, int32_t y, uint32_t w, uint32_t h)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;

    int64_t x0 = x;
    int64_t y0 = y;
    int64_t x1 = x0 + (int64_t)w;
    int64_t y1 = y0 + (int64_t)h;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > (int64_t)vk->pass_w) x1 = (int64_t)vk->pass_w;
    if (y1 > (int64_t)vk->pass_h) y1 = (int64_t)vk->pass_h;

    if (x1 <= x0 || y1 <= y0) {
        vk->scissor_empty = true;
        return X3D_OK;
    }
    vk->scissor_empty = false;
    VkRect2D sc;
    sc.offset.x = (int32_t)x0;
    sc.offset.y = (int32_t)y0;
    sc.extent.width  = (uint32_t)(x1 - x0);
    sc.extent.height = (uint32_t)(y1 - y0);
    vk->procs.CmdSetScissor(vk->active_cmd, 0u, 1u, &sc);
    return X3D_OK;
}

static X3dStatus x3d_vk_set_blend_constant(X3dDevice *dev, const float rgba[4])
{
    if (!dev || !dev->impl || !rgba) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;
    vk->procs.CmdSetBlendConstants(vk->active_cmd, rgba);
    return X3D_OK;
}

static X3dStatus x3d_vk_set_stencil_reference(X3dDevice *dev, uint32_t front_ref, uint32_t back_ref)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;
    if (front_ref == back_ref) {
        vk->procs.CmdSetStencilReference(vk->active_cmd, VK_STENCIL_FACE_FRONT_AND_BACK, front_ref);
    } else {
        vk->procs.CmdSetStencilReference(vk->active_cmd, VK_STENCIL_FACE_FRONT_BIT, front_ref);
        vk->procs.CmdSetStencilReference(vk->active_cmd, VK_STENCIL_FACE_BACK_BIT, back_ref);
    }
    return X3D_OK;
}

static X3dStatus x3d_vk_set_vertex_buffer(X3dDevice *dev, uint32_t slot, X3dBuffer *buf, uint64_t offset)
{
    if (!dev || !dev->impl || !buf || !buf->buffer) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;
    if (slot >= X3D_MAX_VERTEX_BUFFERS) return X3D_ERR_LIMIT;
    if (offset > buf->byte_size) return X3D_ERR_INVALID_ARG;

    VkBuffer vb = buf->buffer;
    VkDeviceSize voff = offset;
    vk->procs.CmdBindVertexBuffers(vk->active_cmd, slot, 1u, &vb, &voff);
    return X3D_OK;
}

static X3dStatus x3d_vk_set_index_buffer(X3dDevice *dev, X3dBuffer *buf, uint64_t offset, X3dIndexFormat fmt)
{
    if (!dev || !dev->impl || !buf || !buf->buffer) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;
    if (offset > buf->byte_size) return X3D_ERR_INVALID_ARG;

    VkIndexType it = (fmt == X3D_INDEX_UINT32) ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16;
    vk->procs.CmdBindIndexBuffer(vk->active_cmd, buf->buffer, offset, it);
    vk->bound_ibuf = buf;
    vk->bound_ibuf_offset = offset;
    vk->bound_ifmt = fmt;
    return X3D_OK;
}

static X3dStatus x3d_vk_set_render_resources(X3dDevice *dev, const X3dResourceBindings *bindings)
{
    if (!dev || !dev->impl || !bindings) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;

    X3dStatus st = x3d_vk_stage_bindings(dev, bindings, &vk->staged_gfx);
    if (st != X3D_OK) return st;

    if (vk->bound_rpipe) {
        st = x3d_vk_emit_descriptor_set(
            dev, VK_PIPELINE_BIND_POINT_GRAPHICS, &vk->bound_rpipe->layout_key,
            vk->bound_rpipe->declared_mask, vk->bound_rpipe->set_layout,
            vk->bound_rpipe->pipe_layout, &vk->staged_gfx);
        if (st != X3D_OK) return st;
        vk->bound_gfx_layout_hash = vk->bound_rpipe->layout_hash;
    } else {
        vk->bound_gfx_layout_hash = 0ULL;
    }
    return X3D_OK;
}
static X3dStatus x3d_vk_begin_query(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass || qs->type != X3D_QUERY_OCCLUSION || qs != vk->active_occlusion_qs) {
        return X3D_ERR_VALIDATION;
    }
    if (index >= qs->count || qs->active_idx >= 0 || !vk->procs.CmdBeginQuery) {
        return X3D_ERR_INVALID_ARG;
    }
    VkFlags flags = vk->enabled_features.occlusionQueryPrecise ? VK_QUERY_CONTROL_PRECISE_BIT : 0u;
    vk->procs.CmdBeginQuery(vk->active_cmd, qs->pool, index, flags);
    qs->active_idx = (int32_t)index;
    return X3D_OK;
}

static X3dStatus x3d_vk_end_query(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass || qs->type != X3D_QUERY_OCCLUSION || qs != vk->active_occlusion_qs) {
        return X3D_ERR_VALIDATION;
    }
    if (index >= qs->count || qs->active_idx != (int32_t)index || !vk->procs.CmdEndQuery) {
        return X3D_ERR_VALIDATION;
    }
    vk->procs.CmdEndQuery(vk->active_cmd, qs->pool, index);
    qs->active_idx = -1;
    qs->states[index] = X3D_VK_QSTATE_WRITTEN;
    return X3D_OK;
}

static X3dStatus x3d_vk_ensure_gfx_descriptors(X3dDevice *dev)
{
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    X3dRenderPipeline *rp = vk->bound_rpipe;
    if (vk->bound_gfx_layout_hash == rp->layout_hash) return X3D_OK;
    if (!vk->staged_gfx.valid && rp->declared_mask == 0ULL) return X3D_OK;
    X3dVkStagedBindings empty;
    memset(&empty, 0, sizeof(empty));
    const X3dVkStagedBindings *src = vk->staged_gfx.valid ? &vk->staged_gfx : &empty;
    X3dStatus st = x3d_vk_emit_descriptor_set(
        dev, VK_PIPELINE_BIND_POINT_GRAPHICS, &rp->layout_key,
        rp->declared_mask, rp->set_layout, rp->pipe_layout, src);
    if (st == X3D_OK) vk->bound_gfx_layout_hash = rp->layout_hash;
    return st;
}

static X3dStatus x3d_vk_draw(X3dDevice *dev, uint32_t vertex_count, uint32_t instance_count,
                             uint32_t first_vertex, uint32_t first_instance)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass || !vk->bound_rpipe) return X3D_ERR_VALIDATION;
    if (vertex_count == 0u || instance_count == 0u) return X3D_OK;

    X3dStatus st = x3d_vk_ensure_gfx_descriptors(dev);
    if (st != X3D_OK) return st;

    vk->stats.draw_calls++;
    if (vk->scissor_empty) return X3D_OK;

    vk->procs.CmdDraw(vk->active_cmd, vertex_count, instance_count, first_vertex, first_instance);
    return X3D_OK;
}

static X3dStatus x3d_vk_draw_indexed(X3dDevice *dev, uint32_t index_count, uint32_t instance_count,
                                     uint32_t first_index, int32_t base_vertex, uint32_t first_instance)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass || !vk->bound_rpipe || !vk->bound_ibuf) return X3D_ERR_VALIDATION;
    if (index_count == 0u || instance_count == 0u) return X3D_OK;

    uint64_t elem_bytes = (vk->bound_ifmt == X3D_INDEX_UINT32) ? 4ULL : 2ULL;
    uint64_t byte_off = vk->bound_ibuf_offset + (uint64_t)first_index * elem_bytes;
    if (byte_off + (uint64_t)index_count * elem_bytes > vk->bound_ibuf->byte_size) {
        return X3D_ERR_INVALID_ARG;
    }

    X3dStatus st = x3d_vk_ensure_gfx_descriptors(dev);
    if (st != X3D_OK) return st;

    vk->stats.draw_calls++;
    if (vk->scissor_empty) return X3D_OK;

    vk->procs.CmdDrawIndexed(vk->active_cmd, index_count, instance_count,
                             first_index, base_vertex, first_instance);
    return X3D_OK;
}

static void x3d_vk_post_pass_transition(X3dVkImpl *vk, X3dTexture *tex, uint32_t mip, uint32_t layer)
{
    if (!tex || !tex->image) return;
    if (tex->desc.usage & X3D_TEX_STORAGE) {
        x3d_vk_transition_image(vk, vk->active_cmd, tex, mip, 1u, layer, 1u, VK_IMAGE_LAYOUT_GENERAL);
    } else if (tex->desc.usage & X3D_TEX_SAMPLED) {
        x3d_vk_transition_image(vk, vk->active_cmd, tex, mip, 1u, layer, 1u,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
}

static X3dStatus x3d_vk_end_render_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_render_pass) return X3D_ERR_VALIDATION;

    if (vk->active_occlusion_qs && vk->active_occlusion_qs->active_idx >= 0 && vk->procs.CmdEndQuery) {
        uint32_t qidx = (uint32_t)vk->active_occlusion_qs->active_idx;
        vk->procs.CmdEndQuery(vk->active_cmd, vk->active_occlusion_qs->pool, qidx);
        vk->active_occlusion_qs->states[qidx] = X3D_VK_QSTATE_WRITTEN;
        vk->active_occlusion_qs->active_idx = -1;
    }

    vk->procs.CmdEndRenderPass(vk->active_cmd);
    vk->in_render_pass      = false;
    vk->bound_rpipe         = NULL;
    vk->bound_vk_rpso       = VK_NULL_HANDLE;
    vk->bound_ibuf          = NULL;
    vk->active_occlusion_qs = NULL;
    vk->staged_gfx.valid    = false;

    for (uint32_t i = 0u; i < vk->pass_color_count; ++i) {
        x3d_vk_post_pass_transition(vk, vk->pass_color_tex[i],
                                    vk->pass_color_mip[i], vk->pass_color_layer[i]);
        x3d_vk_post_pass_transition(vk, vk->pass_resolve_tex[i],
                                    vk->pass_resolve_mip[i], vk->pass_resolve_layer[i]);
    }
    x3d_vk_post_pass_transition(vk, vk->pass_ds_tex, vk->pass_ds_mip, vk->pass_ds_layer);
    return X3D_OK;
}

/* =========================================================================
 * Compute Pass
 * ========================================================================= */

static void x3d_vk_transition_compute_textures(X3dVkImpl *vk, const X3dVkLayoutKey *lkey,
                                               const X3dVkStagedBindings *st)
{
    for (uint32_t i = 0u; i < st->texture_count; ++i) {
        const X3dTextureBinding *tb = &st->textures[i];
        if (!tb->texture || !tb->texture->image || tb->texture_slot >= 16u) continue;
        uint32_t b = 32u + tb->texture_slot;
        bool is_storage = false;
        if (lkey && lkey->slot_types[b] != 0u) {
            is_storage = ((VkDescriptorType)(lkey->slot_types[b] - 1u) == VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
        } else {
            is_storage = ((tb->texture->desc.usage & X3D_TEX_STORAGE) != 0u && tb->sampler == NULL);
        }
        uint32_t bm = tb->base_mip < tb->texture->desc.mip_level_count ? tb->base_mip : 0u;
        uint32_t mc = tb->mip_count ? tb->mip_count : (tb->texture->desc.mip_level_count - bm);
        uint32_t bl = tb->base_layer < tb->texture->array_layers ? tb->base_layer : 0u;
        uint32_t lc = tb->layer_count ? tb->layer_count : (tb->texture->array_layers - bl);
        x3d_vk_transition_image(vk, vk->active_cmd, tb->texture, bm, mc, bl, lc,
                                is_storage ? VK_IMAGE_LAYOUT_GENERAL
                                           : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
}

static X3dStatus x3d_vk_begin_compute_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_commands || !vk->active_cmd || vk->in_render_pass || vk->in_compute_pass) {
        return X3D_ERR_VALIDATION;
    }
    if (!vk->caps.supports_compute) return X3D_ERR_UNSUPPORTED;

    vk->in_compute_pass        = true;
    vk->cmd_has_work           = true;
    vk->bound_cpipe            = NULL;
    vk->staged_comp.valid      = false;
    vk->bound_comp_layout_hash = 0ULL;
    return X3D_OK;
}

static X3dStatus x3d_vk_set_compute_pipeline(X3dDevice *dev, X3dComputePipeline *pipe)
{
    if (!dev || !dev->impl || !pipe || !pipe->pso) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_compute_pass) return X3D_ERR_VALIDATION;

    vk->procs.CmdBindPipeline(vk->active_cmd, VK_PIPELINE_BIND_POINT_COMPUTE, pipe->pso);
    vk->bound_cpipe = pipe;

    if (vk->staged_comp.valid && vk->bound_comp_layout_hash != pipe->layout_hash) {
        x3d_vk_transition_compute_textures(vk, &pipe->layout_key, &vk->staged_comp);
        X3dStatus st = x3d_vk_emit_descriptor_set(
            dev, VK_PIPELINE_BIND_POINT_COMPUTE, &pipe->layout_key,
            pipe->declared_mask, pipe->set_layout, pipe->pipe_layout, &vk->staged_comp);
        if (st != X3D_OK) return st;
        vk->bound_comp_layout_hash = pipe->layout_hash;
    }
    return X3D_OK;
}

static X3dStatus x3d_vk_set_compute_resources(X3dDevice *dev, const X3dResourceBindings *bindings)
{
    if (!dev || !dev->impl || !bindings) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_compute_pass) return X3D_ERR_VALIDATION;

    X3dStatus st = x3d_vk_stage_bindings(dev, bindings, &vk->staged_comp);
    if (st != X3D_OK) return st;

    if (vk->bound_cpipe) {
        x3d_vk_transition_compute_textures(vk, &vk->bound_cpipe->layout_key, &vk->staged_comp);
        st = x3d_vk_emit_descriptor_set(
            dev, VK_PIPELINE_BIND_POINT_COMPUTE, &vk->bound_cpipe->layout_key,
            vk->bound_cpipe->declared_mask, vk->bound_cpipe->set_layout,
            vk->bound_cpipe->pipe_layout, &vk->staged_comp);
        if (st != X3D_OK) return st;
        vk->bound_comp_layout_hash = vk->bound_cpipe->layout_hash;
    } else {
        vk->bound_comp_layout_hash = 0ULL;
    }
    return X3D_OK;
}

static X3dStatus x3d_vk_dispatch_workgroups(X3dDevice *dev, uint32_t x, uint32_t y, uint32_t z)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_compute_pass || !vk->bound_cpipe) return X3D_ERR_VALIDATION;
    if (x == 0u || y == 0u || z == 0u) return X3D_OK;

    X3dComputePipeline *cp = vk->bound_cpipe;
    if (vk->bound_comp_layout_hash != cp->layout_hash &&
        (vk->staged_comp.valid || cp->declared_mask != 0ULL)) {
        X3dVkStagedBindings empty;
        memset(&empty, 0, sizeof(empty));
        const X3dVkStagedBindings *src = vk->staged_comp.valid ? &vk->staged_comp : &empty;
        x3d_vk_transition_compute_textures(vk, &cp->layout_key, src);
        X3dStatus st = x3d_vk_emit_descriptor_set(
            dev, VK_PIPELINE_BIND_POINT_COMPUTE, &cp->layout_key,
            cp->declared_mask, cp->set_layout, cp->pipe_layout, src);
        if (st != X3D_OK) return st;
        vk->bound_comp_layout_hash = cp->layout_hash;
    }

    vk->stats.compute_dispatches++;
    vk->procs.CmdDispatch(vk->active_cmd, x, y, z);
    return X3D_OK;
}

static X3dStatus x3d_vk_end_compute_pass(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_compute_pass) return X3D_ERR_VALIDATION;

    VkMemoryBarrier mb;
    memset(&mb, 0, sizeof(mb));
    mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    mb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT |
                       VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT |
                       VK_ACCESS_UNIFORM_READ_BIT | VK_ACCESS_TRANSFER_READ_BIT;
    vk->procs.CmdPipelineBarrier(
        vk->active_cmd, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
        VK_PIPELINE_STAGE_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        0u, 1u, &mb, 0u, NULL, 0u, NULL);

    vk->in_compute_pass   = false;
    vk->bound_cpipe       = NULL;
    vk->staged_comp.valid = false;
    return X3D_OK;
}

/* =========================================================================
 * Transfers, Scaled Blit (vkCmdBlitImage), Timestamps & Submission
 * ========================================================================= */

static X3dStatus x3d_vk_copy_buffer_to_buffer(X3dDevice *dev, X3dBuffer *src, uint64_t src_off,
                                              X3dBuffer *dst, uint64_t dst_off, uint64_t bytes)
{
    if (!dev || !dev->impl || !src || !dst || !src->buffer || !dst->buffer) return X3D_ERR_INVALID_ARG;
    if (src_off > src->byte_size || bytes > src->byte_size - src_off) return X3D_ERR_INVALID_ARG;
    if (dst_off > dst->byte_size || bytes > dst->byte_size - dst_off) return X3D_ERR_INVALID_ARG;
    if (bytes == 0ULL) return X3D_OK;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (vk->in_render_pass || vk->in_compute_pass) return X3D_ERR_VALIDATION;

    bool use_aux = !vk->in_commands;
    VkCommandBuffer cmd = vk->active_cmd;
    X3dStatus st = X3D_OK;
    if (use_aux) {
        st = x3d_vk_aux_begin(vk, &cmd);
        if (st != X3D_OK) return st;
    } else {
        vk->cmd_has_work = true;
    }

    VkBufferCopy bc = { src_off, dst_off, bytes };
    vk->procs.CmdCopyBuffer(cmd, src->buffer, dst->buffer, 1u, &bc);

    if (use_aux) {
        return x3d_vk_aux_submit_wait(vk);
    }

    VkBufferMemoryBarrier bmb;
    memset(&bmb, 0, sizeof(bmb));
    bmb.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    bmb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    bmb.dstAccessMask = VK_ACCESS_INDEX_READ_BIT | VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT |
                        VK_ACCESS_UNIFORM_READ_BIT | VK_ACCESS_SHADER_READ_BIT |
                        VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT;
    bmb.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bmb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    bmb.buffer = dst->buffer;
    bmb.offset = dst_off;
    bmb.size   = bytes;
    vk->procs.CmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_VERTEX_INPUT_BIT | VK_PIPELINE_STAGE_VERTEX_SHADER_BIT |
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT |
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        0u, 0u, NULL, 1u, &bmb, 0u, NULL);
    return X3D_OK;
}

static X3dStatus x3d_vk_copy_texture_to_texture(X3dDevice *dev,
                                                X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                                                uint32_t sx, uint32_t sy, uint32_t sz,
                                                X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                                                uint32_t dx, uint32_t dy, uint32_t dz,
                                                uint32_t w, uint32_t h, uint32_t d)
{
    if (!dev || !dev->impl || !src || !dst || !src->image || !dst->image) return X3D_ERR_INVALID_ARG;
    if (src_mip >= src->desc.mip_level_count || dst_mip >= dst->desc.mip_level_count) {
        return X3D_ERR_INVALID_ARG;
    }
    if (w == 0u || h == 0u || d == 0u) return X3D_OK;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (vk->in_render_pass || vk->in_compute_pass) return X3D_ERR_VALIDATION;

    bool use_aux = !vk->in_commands;
    VkCommandBuffer cmd = vk->active_cmd;
    X3dStatus st = X3D_OK;
    if (use_aux) {
        st = x3d_vk_aux_begin(vk, &cmd);
        if (st != X3D_OK) return st;
    } else {
        vk->cmd_has_work = true;
    }

    uint32_t s_base_layer  = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? 0u : (src_slice + sz);
    uint32_t s_layer_count = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? 1u : d;
    uint32_t d_base_layer  = (dst->desc.dim == X3D_TEX_DIM_RHI_3D) ? 0u : (dst_slice + dz);
    uint32_t d_layer_count = (dst->desc.dim == X3D_TEX_DIM_RHI_3D) ? 1u : d;

    bool same_sub = (src == dst && src_mip == dst_mip &&
                     !(s_base_layer + s_layer_count <= d_base_layer ||
                       d_base_layer + d_layer_count <= s_base_layer));
    VkImageLayout s_lay = same_sub ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    VkImageLayout d_lay = same_sub ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;

    x3d_vk_transition_image(vk, cmd, src, src_mip, 1u, s_base_layer, s_layer_count, s_lay);
    if (!same_sub) {
        x3d_vk_transition_image(vk, cmd, dst, dst_mip, 1u, d_base_layer, d_layer_count, d_lay);
    }

    if ((src->desc.dim == X3D_TEX_DIM_RHI_3D) == (dst->desc.dim == X3D_TEX_DIM_RHI_3D)) {
        VkImageCopy ic;
        memset(&ic, 0, sizeof(ic));
        ic.srcSubresource.aspectMask = src->full_aspect;
        ic.srcSubresource.mipLevel = src_mip;
        ic.srcSubresource.baseArrayLayer = s_base_layer;
        ic.srcSubresource.layerCount = s_layer_count;
        ic.srcOffset.x = (int32_t)sx;
        ic.srcOffset.y = (int32_t)sy;
        ic.srcOffset.z = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? (int32_t)(src_slice + sz) : 0;

        ic.dstSubresource.aspectMask = dst->full_aspect;
        ic.dstSubresource.mipLevel = dst_mip;
        ic.dstSubresource.baseArrayLayer = d_base_layer;
        ic.dstSubresource.layerCount = d_layer_count;
        ic.dstOffset.x = (int32_t)dx;
        ic.dstOffset.y = (int32_t)dy;
        ic.dstOffset.z = (dst->desc.dim == X3D_TEX_DIM_RHI_3D) ? (int32_t)(dst_slice + dz) : 0;

        ic.extent.width  = w;
        ic.extent.height = h;
        ic.extent.depth  = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? d : 1u;
        vk->procs.CmdCopyImage(cmd, src->image, s_lay, dst->image, d_lay, 1u, &ic);
    } else {
        for (uint32_t layer = 0u; layer < d; ++layer) {
            VkImageCopy ic;
            memset(&ic, 0, sizeof(ic));
            ic.srcSubresource.aspectMask = src->full_aspect;
            ic.srcSubresource.mipLevel = src_mip;
            ic.srcSubresource.baseArrayLayer = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? 0u : (src_slice + sz + layer);
            ic.srcSubresource.layerCount = 1u;
            ic.srcOffset.x = (int32_t)sx;
            ic.srcOffset.y = (int32_t)sy;
            ic.srcOffset.z = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? (int32_t)(src_slice + sz + layer) : 0;

            ic.dstSubresource.aspectMask = dst->full_aspect;
            ic.dstSubresource.mipLevel = dst_mip;
            ic.dstSubresource.baseArrayLayer = (dst->desc.dim == X3D_TEX_DIM_RHI_3D) ? 0u : (dst_slice + dz + layer);
            ic.dstSubresource.layerCount = 1u;
            ic.dstOffset.x = (int32_t)dx;
            ic.dstOffset.y = (int32_t)dy;
            ic.dstOffset.z = (dst->desc.dim == X3D_TEX_DIM_RHI_3D) ? (int32_t)(dst_slice + dz + layer) : 0;

            ic.extent.width  = w;
            ic.extent.height = h;
            ic.extent.depth  = 1u;
            vk->procs.CmdCopyImage(cmd, src->image, s_lay, dst->image, d_lay, 1u, &ic);
        }
    }

    if (!same_sub && (src->desc.usage & X3D_TEX_SAMPLED)) {
        x3d_vk_transition_image(vk, cmd, src, src_mip, 1u, s_base_layer, s_layer_count,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    if (dst->desc.usage & X3D_TEX_STORAGE) {
        x3d_vk_transition_image(vk, cmd, dst, dst_mip, 1u, d_base_layer, d_layer_count,
                                VK_IMAGE_LAYOUT_GENERAL);
    } else if (dst->desc.usage & X3D_TEX_SAMPLED) {
        x3d_vk_transition_image(vk, cmd, dst, dst_mip, 1u, d_base_layer, d_layer_count,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    if (use_aux) {
        return x3d_vk_aux_submit_wait(vk);
    }
    return X3D_OK;
}
static X3dStatus x3d_vk_blit_texture(X3dDevice *dev,
                                     X3dTexture *src, uint32_t src_mip, uint32_t src_slice,
                                     int32_t sx0, int32_t sy0, int32_t sx1, int32_t sy1,
                                     X3dTexture *dst, uint32_t dst_mip, uint32_t dst_slice,
                                     int32_t dx0, int32_t dy0, int32_t dx1, int32_t dy1,
                                     X3dFilterMode filter)
{
    if (!dev || !dev->impl || !src || !dst || !src->image || !dst->image) return X3D_ERR_INVALID_ARG;
    if (src_mip >= src->desc.mip_level_count || dst_mip >= dst->desc.mip_level_count) {
        return X3D_ERR_INVALID_ARG;
    }
    if (dst->desc.sample_count > 1u || src->desc.sample_count > 1u) return X3D_ERR_UNSUPPORTED;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (vk->in_render_pass || vk->in_compute_pass) return X3D_ERR_VALIDATION;
    if (dx0 == dx1 || dy0 == dy1 || sx0 == sx1 || sy0 == sy1) return X3D_OK;

    VkFilter vfilter = VK_FILTER_NEAREST;
    if (filter == X3D_FILTER_LINEAR && src->full_aspect == VK_IMAGE_ASPECT_COLOR_BIT) {
        VkFormatProperties fp;
        memset(&fp, 0, sizeof(fp));
        vk->procs.GetPhysicalDeviceFormatProperties(vk->phys_dev, src->vk_fmt, &fp);
        if (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT) {
            vfilter = VK_FILTER_LINEAR;
        }
    }

    bool use_aux = !vk->in_commands;
    VkCommandBuffer cmd = vk->active_cmd;
    X3dStatus st = X3D_OK;
    if (use_aux) {
        st = x3d_vk_aux_begin(vk, &cmd);
        if (st != X3D_OK) return st;
    } else {
        vk->cmd_has_work = true;
    }

    uint32_t s_layer = (src->desc.dim == X3D_TEX_DIM_RHI_3D || src->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : src_slice;
    uint32_t d_layer = (dst->desc.dim == X3D_TEX_DIM_RHI_3D || dst->desc.dim == X3D_TEX_DIM_RHI_2D) ? 0u : dst_slice;
    int32_t  s_z0    = (src->desc.dim == X3D_TEX_DIM_RHI_3D) ? (int32_t)src_slice : 0;
    int32_t  d_z0    = (dst->desc.dim == X3D_TEX_DIM_RHI_3D) ? (int32_t)dst_slice : 0;

    bool same_sub = (src == dst && src_mip == dst_mip && s_layer == d_layer);
    VkImageLayout s_lay = same_sub ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    VkImageLayout d_lay = same_sub ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;

    x3d_vk_transition_image(vk, cmd, src, src_mip, 1u, s_layer, 1u, s_lay);
    if (!same_sub) {
        x3d_vk_transition_image(vk, cmd, dst, dst_mip, 1u, d_layer, 1u, d_lay);
    }

    VkImageBlit blit;
    memset(&blit, 0, sizeof(blit));
    blit.srcSubresource.aspectMask     = src->full_aspect;
    blit.srcSubresource.mipLevel       = src_mip;
    blit.srcSubresource.baseArrayLayer = s_layer;
    blit.srcSubresource.layerCount     = 1u;
    blit.srcOffsets[0].x = sx0;
    blit.srcOffsets[0].y = sy0;
    blit.srcOffsets[0].z = s_z0;
    blit.srcOffsets[1].x = sx1;
    blit.srcOffsets[1].y = sy1;
    blit.srcOffsets[1].z = s_z0 + 1;

    blit.dstSubresource.aspectMask     = dst->full_aspect;
    blit.dstSubresource.mipLevel       = dst_mip;
    blit.dstSubresource.baseArrayLayer = d_layer;
    blit.dstSubresource.layerCount     = 1u;
    blit.dstOffsets[0].x = dx0;
    blit.dstOffsets[0].y = dy0;
    blit.dstOffsets[0].z = d_z0;
    blit.dstOffsets[1].x = dx1;
    blit.dstOffsets[1].y = dy1;
    blit.dstOffsets[1].z = d_z0 + 1;

    vk->procs.CmdBlitImage(cmd, src->image, s_lay, dst->image, d_lay, 1u, &blit, vfilter);

    if (!same_sub && (src->desc.usage & X3D_TEX_SAMPLED)) {
        x3d_vk_transition_image(vk, cmd, src, src_mip, 1u, s_layer, 1u,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    if (dst->desc.usage & X3D_TEX_STORAGE) {
        x3d_vk_transition_image(vk, cmd, dst, dst_mip, 1u, d_layer, 1u, VK_IMAGE_LAYOUT_GENERAL);
    } else if (dst->desc.usage & X3D_TEX_SAMPLED) {
        x3d_vk_transition_image(vk, cmd, dst, dst_mip, 1u, d_layer, 1u,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    if (use_aux) {
        return x3d_vk_aux_submit_wait(vk);
    }
    return X3D_OK;
}

static X3dStatus x3d_vk_write_timestamp(X3dDevice *dev, X3dQuerySet *qs, uint32_t index)
{
    if (!dev || !dev->impl || !qs) return X3D_ERR_INVALID_ARG;
    if (qs->type != X3D_QUERY_TIMESTAMP || index >= qs->count) return X3D_ERR_INVALID_ARG;

    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_commands || !vk->active_cmd) return X3D_ERR_VALIDATION;
    if (!vk->procs.CmdWriteTimestamp) return X3D_ERR_UNSUPPORTED;

    if (!vk->in_render_pass && vk->procs.CmdResetQueryPool) {
        vk->procs.CmdResetQueryPool(vk->active_cmd, qs->pool, index, 1u);
        qs->states[index] = X3D_VK_QSTATE_RESET;
    } else if (vk->in_render_pass && qs->states[index] != X3D_VK_QSTATE_RESET) {
        return X3D_ERR_VALIDATION;
    }

    vk->procs.CmdWriteTimestamp(vk->active_cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, qs->pool, index);
    qs->states[index] = X3D_VK_QSTATE_WRITTEN;
    vk->cmd_has_work = true;
    return X3D_OK;
}

static X3dStatus x3d_vk_submit_commands(X3dDevice *dev, bool wait_for_completion)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (!vk->in_commands || !vk->active_cmd) return X3D_ERR_VALIDATION;

    if (vk->in_render_pass) {
        x3d_vk_end_render_pass(dev);
    }
    if (vk->in_compute_pass) {
        x3d_vk_end_compute_pass(dev);
    }

    VkCommandBuffer cmd = vk->active_cmd;
    vk->active_cmd   = VK_NULL_HANDLE;
    vk->in_commands  = false;
    vk->cmd_has_work = false;

    if (vk->procs.EndCommandBuffer(cmd) != VK_SUCCESS) return X3D_ERR_BACKEND;

    X3dVkFrameSlot *slot = &vk->frames[vk->frame_idx];
    vk->procs.ResetFences(vk->device, 1u, &slot->fence);

    VkSubmitInfo si;
    memset(&si, 0, sizeof(si));
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &cmd;
    if (vk->procs.QueueSubmit(vk->queue, 1u, &si, slot->fence) != VK_SUCCESS) {
        return X3D_ERR_BACKEND;
    }

    if (wait_for_completion) {
        if (vk->procs.WaitForFences(vk->device, 1u, &slot->fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) {
            return X3D_ERR_DEVICE_LOST;
        }
        vk->procs.ResetFences(vk->device, 1u, &slot->fence);
        slot->fence_pending = false;
    } else {
        slot->fence_pending = true;
    }

    vk->frame_idx = (vk->frame_idx + 1u) % X3D_VK_RING_FRAMES;
    return X3D_OK;
}

static X3dStatus x3d_vk_wait_idle(X3dDevice *dev)
{
    if (!dev || !dev->impl) return X3D_ERR_INVALID_ARG;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;

    for (uint32_t i = 0u; i < X3D_VK_RING_FRAMES; ++i) {
        if (vk->frames[i].fence_pending) {
            vk->procs.WaitForFences(vk->device, 1u, &vk->frames[i].fence, VK_TRUE, UINT64_MAX);
            vk->procs.ResetFences(vk->device, 1u, &vk->frames[i].fence);
            vk->frames[i].fence_pending = false;
        }
    }
    if (vk->procs.DeviceWaitIdle(vk->device) != VK_SUCCESS) {
        return X3D_ERR_DEVICE_LOST;
    }
    return X3D_OK;
}

/* =========================================================================
 * Device Teardown, Caps, Stats & Constructor
 * ========================================================================= */

static void x3d_vk_destroy(X3dDevice *dev)
{
    if (!dev) return;
    X3dAllocator alloc = dev->alloc;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    if (vk) {
        if (vk->device) {
            if (vk->in_commands && vk->active_cmd) {
                if (vk->in_render_pass && vk->procs.CmdEndRenderPass) {
                    vk->procs.CmdEndRenderPass(vk->active_cmd);
                }
                if (vk->procs.EndCommandBuffer) vk->procs.EndCommandBuffer(vk->active_cmd);
                vk->in_commands = false;
                vk->active_cmd = VK_NULL_HANDLE;
            }
            if (vk->procs.DeviceWaitIdle) vk->procs.DeviceWaitIdle(vk->device);

            if (vk->dummy_tex) {
                x3d_vk_destroy_texture(dev, vk->dummy_tex);
                vk->dummy_tex = NULL;
            }
            if (vk->dummy_buf) {
                x3d_vk_destroy_buffer(dev, vk->dummy_buf);
                vk->dummy_buf = NULL;
            }
            if (vk->smp_linear_clamp) vk->procs.DestroySampler(vk->device, vk->smp_linear_clamp, NULL);
            if (vk->smp_nearest_clamp) vk->procs.DestroySampler(vk->device, vk->smp_nearest_clamp, NULL);

            if (vk->rpso_cache) {
                for (uint32_t i = 0u; i < vk->rpso_cache_cap; ++i) {
                    if (vk->rpso_cache[i].occupied && vk->rpso_cache[i].pipeline) {
                        vk->procs.DestroyPipeline(vk->device, vk->rpso_cache[i].pipeline, NULL);
                    }
                }
                x3d_free(&alloc, vk->rpso_cache, (size_t)vk->rpso_cache_cap * sizeof(X3dVkRpsoEntry));
            }
            if (vk->cpso_cache) {
                for (uint32_t i = 0u; i < vk->cpso_cache_cap; ++i) {
                    if (vk->cpso_cache[i].occupied && vk->cpso_cache[i].pipeline) {
                        vk->procs.DestroyPipeline(vk->device, vk->cpso_cache[i].pipeline, NULL);
                    }
                }
                x3d_free(&alloc, vk->cpso_cache, (size_t)vk->cpso_cache_cap * sizeof(X3dVkCpsoEntry));
            }
            if (vk->pipeline_cache && vk->procs.DestroyPipelineCache) {
                vk->procs.DestroyPipelineCache(vk->device, vk->pipeline_cache, NULL);
            }
            if (vk->fbo_cache) {
                for (uint32_t i = 0u; i < vk->fbo_cache_cap; ++i) {
                    if (vk->fbo_cache[i].occupied && vk->fbo_cache[i].framebuffer) {
                        vk->procs.DestroyFramebuffer(vk->device, vk->fbo_cache[i].framebuffer, NULL);
                    }
                }
                x3d_free(&alloc, vk->fbo_cache, (size_t)vk->fbo_cache_cap * sizeof(X3dVkFboEntry));
            }
            if (vk->rp_cache) {
                for (uint32_t i = 0u; i < vk->rp_cache_cap; ++i) {
                    if (vk->rp_cache[i].occupied && vk->rp_cache[i].render_pass) {
                        vk->procs.DestroyRenderPass(vk->device, vk->rp_cache[i].render_pass, NULL);
                    }
                }
                x3d_free(&alloc, vk->rp_cache, (size_t)vk->rp_cache_cap * sizeof(X3dVkRpEntry));
            }
            if (vk->layout_cache) {
                for (uint32_t i = 0u; i < vk->layout_cache_cap; ++i) {
                    if (vk->layout_cache[i].occupied) {
                        if (vk->layout_cache[i].pipe_layout) {
                            vk->procs.DestroyPipelineLayout(vk->device, vk->layout_cache[i].pipe_layout, NULL);
                        }
                        if (vk->layout_cache[i].set_layout) {
                            vk->procs.DestroyDescriptorSetLayout(vk->device, vk->layout_cache[i].set_layout, NULL);
                        }
                    }
                }
                x3d_free(&alloc, vk->layout_cache, (size_t)vk->layout_cache_cap * sizeof(X3dVkLayoutEntry));
            }
            if (vk->pending_tex) {
                x3d_free(&alloc, vk->pending_tex, (size_t)vk->pending_tex_cap * sizeof(X3dTexture *));
            }

            for (uint32_t f = 0u; f < X3D_VK_RING_FRAMES; ++f) {
                X3dVkFrameSlot *slot = &vk->frames[f];
                if (slot->desc_pools) {
                    for (uint32_t p = 0u; p < slot->desc_pool_count; ++p) {
                        if (slot->desc_pools[p]) {
                            vk->procs.DestroyDescriptorPool(vk->device, slot->desc_pools[p], NULL);
                        }
                    }
                    x3d_free(&alloc, slot->desc_pools, (size_t)slot->desc_pool_cap * sizeof(VkDescriptorPool));
                }
                if (slot->ring_chunks) {
                    for (uint32_t c = 0u; c < slot->ring_count; ++c) {
                        if (slot->ring_chunks[c].ptr) {
                            vk->procs.UnmapMemory(vk->device, slot->ring_chunks[c].memory);
                        }
                        if (slot->ring_chunks[c].buffer) {
                            vk->procs.DestroyBuffer(vk->device, slot->ring_chunks[c].buffer, NULL);
                        }
                        if (slot->ring_chunks[c].memory) {
                            vk->procs.FreeMemory(vk->device, slot->ring_chunks[c].memory, NULL);
                        }
                    }
                    x3d_free(&alloc, slot->ring_chunks, (size_t)slot->ring_cap * sizeof(X3dVkRingChunk));
                }
                if (slot->fence) vk->procs.DestroyFence(vk->device, slot->fence, NULL);
                if (slot->cmd_pool) vk->procs.DestroyCommandPool(vk->device, slot->cmd_pool, NULL);
            }

            if (vk->aux_fence) vk->procs.DestroyFence(vk->device, vk->aux_fence, NULL);
            if (vk->aux_cmd_pool) vk->procs.DestroyCommandPool(vk->device, vk->aux_cmd_pool, NULL);

            x3d_vk_mem_destroy_all(dev);
            if (vk->procs.DestroyDevice) vk->procs.DestroyDevice(vk->device, NULL);
        }
        if (vk->instance && vk->procs.DestroyInstance) {
            vk->procs.DestroyInstance(vk->instance, NULL);
        }
        x3d_vk_close_loader(vk);
        x3d_free(&alloc, vk, sizeof(X3dVkImpl));
    }
    x3d_free(&alloc, dev, sizeof(X3dDevice));
}

static X3dStatus x3d_vk_get_caps(X3dDevice *dev, X3dDeviceCaps *out_caps)
{
    if (!dev || !dev->impl || !out_caps) return X3D_ERR_INVALID_ARG;
    const X3dVkImpl *vk = (const X3dVkImpl *)dev->impl;
    *out_caps = vk->caps;
    return X3D_OK;
}

static void x3d_vk_get_stats(X3dDevice *dev, X3dDeviceStats *out_stats)
{
    if (!dev || !dev->impl || !out_stats) return;
    const X3dVkImpl *vk = (const X3dVkImpl *)dev->impl;
    *out_stats = vk->stats;
}

static void x3d_vk_reset_stats(X3dDevice *dev)
{
    if (!dev || !dev->impl) return;
    X3dVkImpl *vk = (X3dVkImpl *)dev->impl;
    memset(&vk->stats, 0, sizeof(vk->stats));
}

static const X3dDeviceOps k_x3d_vulkan_ops = {
    .destroy                   = x3d_vk_destroy,
    .get_caps                  = x3d_vk_get_caps,
    .get_stats                 = x3d_vk_get_stats,
    .reset_stats               = x3d_vk_reset_stats,
    .create_buffer             = x3d_vk_create_buffer,
    .destroy_buffer            = x3d_vk_destroy_buffer,
    .write_buffer              = x3d_vk_write_buffer,
    .read_buffer               = x3d_vk_read_buffer,
    .create_texture            = x3d_vk_create_texture,
    .destroy_texture           = x3d_vk_destroy_texture,
    .write_texture             = x3d_vk_write_texture,
    .read_texture              = x3d_vk_read_texture,
    .generate_mipmaps          = x3d_vk_generate_mipmaps,
    .export_surface            = x3d_vk_export_surface,
    .import_surface            = x3d_vk_import_surface,
    .create_sampler            = x3d_vk_create_sampler,
    .destroy_sampler           = x3d_vk_destroy_sampler,
    .create_shader_from_source = x3d_vk_create_shader_from_source,
    .destroy_shader            = x3d_vk_destroy_shader,
    .create_render_pipeline    = x3d_vk_create_render_pipeline,
    .destroy_render_pipeline   = x3d_vk_destroy_render_pipeline,
    .create_compute_pipeline   = x3d_vk_create_compute_pipeline,
    .destroy_compute_pipeline  = x3d_vk_destroy_compute_pipeline,
    .create_query_set          = x3d_vk_create_query_set,
    .destroy_query_set         = x3d_vk_destroy_query_set,
    .read_query_results        = x3d_vk_read_query_results,
    .begin_commands            = x3d_vk_begin_commands,
    .begin_render_pass         = x3d_vk_begin_render_pass,
    .set_render_pipeline       = x3d_vk_set_render_pipeline,
    .set_viewport              = x3d_vk_set_viewport,
    .set_scissor               = x3d_vk_set_scissor,
    .set_blend_constant        = x3d_vk_set_blend_constant,
    .set_stencil_reference     = x3d_vk_set_stencil_reference,
    .set_vertex_buffer         = x3d_vk_set_vertex_buffer,
    .set_index_buffer          = x3d_vk_set_index_buffer,
    .set_render_resources      = x3d_vk_set_render_resources,
    .begin_query               = x3d_vk_begin_query,
    .end_query                 = x3d_vk_end_query,
    .draw                      = x3d_vk_draw,
    .draw_indexed              = x3d_vk_draw_indexed,
    .end_render_pass           = x3d_vk_end_render_pass,
    .begin_compute_pass        = x3d_vk_begin_compute_pass,
    .set_compute_pipeline      = x3d_vk_set_compute_pipeline,
    .set_compute_resources     = x3d_vk_set_compute_resources,
    .dispatch_workgroups       = x3d_vk_dispatch_workgroups,
    .end_compute_pass          = x3d_vk_end_compute_pass,
    .copy_buffer_to_buffer     = x3d_vk_copy_buffer_to_buffer,
    .copy_texture_to_texture   = x3d_vk_copy_texture_to_texture,
    .blit_texture              = x3d_vk_blit_texture,
    .write_timestamp           = x3d_vk_write_timestamp,
    .submit_commands           = x3d_vk_submit_commands,
    .wait_idle                 = x3d_vk_wait_idle
};
static bool x3d_vk_fmt_has_opt_feature(X3dVkImpl *vk, VkFormat fmt, VkFlags feat)
{
    VkFormatProperties fp;
    memset(&fp, 0, sizeof(fp));
    vk->procs.GetPhysicalDeviceFormatProperties(vk->phys_dev, fmt, &fp);
    return (fp.optimalTilingFeatures & feat) == feat;
}

static const char *x3d_vk_vendor_str(uint32_t vendor_id, char buf[32])
{
    switch (vendor_id) {
        case 0x10DEu:  return "NVIDIA";
        case 0x1002u:  return "AMD";
        case 0x8086u:  return "Intel";
        case 0x106Bu:  return "Apple";
        case 0x13B5u:  return "ARM";
        case 0x5143u:  return "Qualcomm";
        case 0x1010u:  return "ImgTec";
        case 0x1AE0u:  return "Google";
        case 0x10005u: return "Mesa";
        default:
            snprintf(buf, 32u, "Vendor 0x%04X", (unsigned)vendor_id);
            return buf;
    }
}

X3dStatus x3d_vulkan_device_create(const X3dDeviceConfig *cfg, X3dDevice **out_dev)
{
    if (!out_dev) return X3D_ERR_INVALID_ARG;
    *out_dev = NULL;

    X3dAllocator alloc = (cfg && cfg->allocator.alloc && cfg->allocator.free_fn)
                             ? cfg->allocator
                             : x3d_default_allocator();

    X3dDevice *dev = (X3dDevice *)x3d_calloc(&alloc, 1u, sizeof(X3dDevice));
    if (!dev) return X3D_ERR_NOMEM;

    X3dVkImpl *vk = (X3dVkImpl *)x3d_calloc(&alloc, 1u, sizeof(X3dVkImpl));
    if (!vk) {
        x3d_free(&alloc, dev, sizeof(X3dDevice));
        return X3D_ERR_NOMEM;
    }

    dev->abi_version = X3D_ABI_VERSION;
    dev->kind        = X3D_BACKEND_VULKAN;
    dev->alloc       = alloc;
    dev->ops         = &k_x3d_vulkan_ops;
    dev->impl        = vk;
    vk->enable_validation = (cfg && cfg->enable_validation);

    if (x3d_vk_open_loader(vk, cfg) != X3D_OK || !x3d_vk_load_global_procs(vk)) {
        x3d_vk_destroy(dev);
        return X3D_ERR_UNSUPPORTED;
    }

    const char *inst_exts[4];
    uint32_t inst_ext_count = 0u;
    VkFlags inst_flags = 0u;

    if (vk->procs.EnumerateInstanceExtensionProperties) {
        uint32_t ext_n = 0u;
        if (vk->procs.EnumerateInstanceExtensionProperties(NULL, &ext_n, NULL) == VK_SUCCESS && ext_n > 0u) {
            VkExtensionProperties *ep = (VkExtensionProperties *)x3d_calloc(&alloc, ext_n, sizeof(VkExtensionProperties));
            if (ep) {
                if (vk->procs.EnumerateInstanceExtensionProperties(NULL, &ext_n, ep) == VK_SUCCESS) {
                    bool has_port = false, has_gpdp2 = false, has_emc = false;
                    for (uint32_t i = 0u; i < ext_n; ++i) {
                        if (strcmp(ep[i].extensionName, "VK_KHR_portability_enumeration") == 0) has_port = true;
                        else if (strcmp(ep[i].extensionName, "VK_KHR_get_physical_device_properties2") == 0) has_gpdp2 = true;
                        else if (strcmp(ep[i].extensionName, "VK_KHR_external_memory_capabilities") == 0) has_emc = true;
                    }
                    if (has_port) {
                        inst_exts[inst_ext_count++] = "VK_KHR_portability_enumeration";
                        inst_flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
                    }
                    if (has_gpdp2) inst_exts[inst_ext_count++] = "VK_KHR_get_physical_device_properties2";
                    if (has_emc)   inst_exts[inst_ext_count++] = "VK_KHR_external_memory_capabilities";
                }
                x3d_free(&alloc, ep, (size_t)ext_n * sizeof(VkExtensionProperties));
            }
        }
    }

    const char *inst_layers[2];
    uint32_t inst_layer_count = 0u;
    if (vk->enable_validation && vk->procs.EnumerateInstanceLayerProperties) {
        uint32_t lay_n = 0u;
        if (vk->procs.EnumerateInstanceLayerProperties(&lay_n, NULL) == VK_SUCCESS && lay_n > 0u) {
            VkLayerProperties *lp = (VkLayerProperties *)x3d_calloc(&alloc, lay_n, sizeof(VkLayerProperties));
            if (lp) {
                if (vk->procs.EnumerateInstanceLayerProperties(&lay_n, lp) == VK_SUCCESS) {
                    for (uint32_t i = 0u; i < lay_n; ++i) {
                        if (strcmp(lp[i].layerName, "VK_LAYER_KHRONOS_validation") == 0) {
                            inst_layers[inst_layer_count++] = "VK_LAYER_KHRONOS_validation";
                            break;
                        }
                    }
                }
                x3d_free(&alloc, lp, (size_t)lay_n * sizeof(VkLayerProperties));
            }
        }
    }

    VkApplicationInfo app_info;
    memset(&app_info, 0, sizeof(app_info));
    app_info.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app_info.pApplicationName = "xuper3d";
    app_info.applicationVersion = 1u;
    app_info.pEngineName = "xuper3d";
    app_info.engineVersion = 1u;
    app_info.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo ici;
    memset(&ici, 0, sizeof(ici));
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.flags = inst_flags;
    ici.pApplicationInfo = &app_info;
    ici.enabledLayerCount = inst_layer_count;
    ici.ppEnabledLayerNames = inst_layer_count ? inst_layers : NULL;
    ici.enabledExtensionCount = inst_ext_count;
    ici.ppEnabledExtensionNames = inst_ext_count ? inst_exts : NULL;

    VkResult vr = vk->procs.CreateInstance(&ici, NULL, &vk->instance);
    if (vr == VK_ERROR_INCOMPATIBLE_DRIVER) {
        app_info.apiVersion = VK_API_VERSION_1_0;
        vr = vk->procs.CreateInstance(&ici, NULL, &vk->instance);
    }
    if (vr != VK_SUCCESS || !vk->instance || !x3d_vk_load_instance_procs(vk)) {
        x3d_vk_destroy(dev);
        return X3D_ERR_UNSUPPORTED;
    }
    vk->instance_api_version = app_info.apiVersion;

    uint32_t pdev_n = 0u;
    if (vk->procs.EnumeratePhysicalDevices(vk->instance, &pdev_n, NULL) != VK_SUCCESS || pdev_n == 0u) {
        x3d_vk_destroy(dev);
        return X3D_ERR_UNSUPPORTED;
    }
    VkPhysicalDevice *pdevs = (VkPhysicalDevice *)x3d_calloc(&alloc, pdev_n, sizeof(VkPhysicalDevice));
    if (!pdevs) {
        x3d_vk_destroy(dev);
        return X3D_ERR_NOMEM;
    }
    if (vk->procs.EnumeratePhysicalDevices(vk->instance, &pdev_n, pdevs) != VK_SUCCESS) {
        x3d_free(&alloc, pdevs, (size_t)pdev_n * sizeof(VkPhysicalDevice));
        x3d_vk_destroy(dev);
        return X3D_ERR_UNSUPPORTED;
    }

    int32_t best_score = -1;
    for (uint32_t i = 0u; i < pdev_n; ++i) {
        VkPhysicalDeviceProperties props;
        memset(&props, 0, sizeof(props));
        vk->procs.GetPhysicalDeviceProperties(pdevs[i], &props);

        uint32_t qf_n = 0u;
        vk->procs.GetPhysicalDeviceQueueFamilyProperties(pdevs[i], &qf_n, NULL);
        if (qf_n == 0u) continue;
        VkQueueFamilyProperties *qfp = (VkQueueFamilyProperties *)x3d_calloc(&alloc, qf_n, sizeof(VkQueueFamilyProperties));
        if (!qfp) continue;
        vk->procs.GetPhysicalDeviceQueueFamilyProperties(pdevs[i], &qf_n, qfp);

        for (uint32_t q = 0u; q < qf_n; ++q) {
            if (qfp[q].queueCount == 0u || !(qfp[q].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
            int32_t score = 100;
            if (qfp[q].queueFlags & VK_QUEUE_COMPUTE_BIT) score += 200;
            if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU) score += 1000;
            else if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) score += 500;
            else if (props.deviceType == VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU) score += 250;
            if (score > best_score) {
                best_score       = score;
                vk->phys_dev     = pdevs[i];
                vk->queue_family = q;
                vk->queue_flags  = qfp[q].queueFlags;
                vk->queue_ts_bits = qfp[q].timestampValidBits;
            }
        }
        x3d_free(&alloc, qfp, (size_t)qf_n * sizeof(VkQueueFamilyProperties));
    }
    x3d_free(&alloc, pdevs, (size_t)pdev_n * sizeof(VkPhysicalDevice));

    if (best_score < 0 || !vk->phys_dev) {
        x3d_vk_destroy(dev);
        return X3D_ERR_UNSUPPORTED;
    }

    vk->procs.GetPhysicalDeviceProperties(vk->phys_dev, &vk->phys_props);
    vk->procs.GetPhysicalDeviceFeatures(vk->phys_dev, &vk->phys_features);
    vk->procs.GetPhysicalDeviceMemoryProperties(vk->phys_dev, &vk->mem_props);

    const char *dev_exts[8];
    uint32_t dev_ext_count = 0u;
    bool adv_maint1 = false, adv_ext_mem = false, adv_ext_mem_fd = false, adv_dma_buf = false;

    if (vk->procs.EnumerateDeviceExtensionProperties) {
        uint32_t dext_n = 0u;
        if (vk->procs.EnumerateDeviceExtensionProperties(vk->phys_dev, NULL, &dext_n, NULL) == VK_SUCCESS && dext_n > 0u) {
            VkExtensionProperties *dep = (VkExtensionProperties *)x3d_calloc(&alloc, dext_n, sizeof(VkExtensionProperties));
            if (dep) {
                if (vk->procs.EnumerateDeviceExtensionProperties(vk->phys_dev, NULL, &dext_n, dep) == VK_SUCCESS) {
                    bool adv_port_sub = false;
                    for (uint32_t i = 0u; i < dext_n; ++i) {
                        if (strcmp(dep[i].extensionName, "VK_KHR_portability_subset") == 0) adv_port_sub = true;
                        else if (strcmp(dep[i].extensionName, "VK_KHR_maintenance1") == 0) adv_maint1 = true;
                        else if (strcmp(dep[i].extensionName, "VK_KHR_external_memory") == 0) adv_ext_mem = true;
                        else if (strcmp(dep[i].extensionName, "VK_KHR_external_memory_fd") == 0) adv_ext_mem_fd = true;
                        else if (strcmp(dep[i].extensionName, "VK_EXT_external_memory_dma_buf") == 0) adv_dma_buf = true;
                    }
                    if (adv_port_sub)   dev_exts[dev_ext_count++] = "VK_KHR_portability_subset";
                    if (adv_maint1)     dev_exts[dev_ext_count++] = "VK_KHR_maintenance1";
                    if (adv_ext_mem)    dev_exts[dev_ext_count++] = "VK_KHR_external_memory";
                    if (adv_ext_mem_fd) dev_exts[dev_ext_count++] = "VK_KHR_external_memory_fd";
                    if (adv_dma_buf)    dev_exts[dev_ext_count++] = "VK_EXT_external_memory_dma_buf";
                }
                x3d_free(&alloc, dep, (size_t)dext_n * sizeof(VkExtensionProperties));
            }
        }
    }

    uint32_t dev_ver = vk->phys_props.apiVersion;
    vk->neg_viewport_y = (VK_VERSION_MAJOR(dev_ver) > 1u ||
                         (VK_VERSION_MAJOR(dev_ver) == 1u && VK_VERSION_MINOR(dev_ver) >= 1u) ||
                         adv_maint1);

    vk->enabled_features.independentBlend                   = vk->phys_features.independentBlend;
    vk->enabled_features.samplerAnisotropy                  = vk->phys_features.samplerAnisotropy;
    vk->enabled_features.occlusionQueryPrecise              = vk->phys_features.occlusionQueryPrecise;
    vk->enabled_features.textureCompressionBC               = vk->phys_features.textureCompressionBC;
    vk->enabled_features.textureCompressionETC2             = vk->phys_features.textureCompressionETC2;
    vk->enabled_features.textureCompressionASTC_LDR         = vk->phys_features.textureCompressionASTC_LDR;
    vk->enabled_features.imageCubeArray                     = vk->phys_features.imageCubeArray;
    vk->enabled_features.fragmentStoresAndAtomics           = vk->phys_features.fragmentStoresAndAtomics;
    vk->enabled_features.vertexPipelineStoresAndAtomics     = vk->phys_features.vertexPipelineStoresAndAtomics;
    vk->enabled_features.shaderStorageImageExtendedFormats  = vk->phys_features.shaderStorageImageExtendedFormats;

    float qprio = 1.0f;
    VkDeviceQueueCreateInfo dqci;
    memset(&dqci, 0, sizeof(dqci));
    dqci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    dqci.queueFamilyIndex = vk->queue_family;
    dqci.queueCount = 1u;
    dqci.pQueuePriorities = &qprio;

    VkDeviceCreateInfo dci;
    memset(&dci, 0, sizeof(dci));
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1u;
    dci.pQueueCreateInfos = &dqci;
    dci.enabledExtensionCount = dev_ext_count;
    dci.ppEnabledExtensionNames = dev_ext_count ? dev_exts : NULL;
    dci.pEnabledFeatures = &vk->enabled_features;

    if (vk->procs.CreateDevice(vk->phys_dev, &dci, NULL, &vk->device) != VK_SUCCESS ||
        !vk->device || !x3d_vk_load_device_procs(vk)) {
        x3d_vk_destroy(dev);
        return X3D_ERR_UNSUPPORTED;
    }

    vk->procs.GetDeviceQueue(vk->device, vk->queue_family, 0u, &vk->queue);
    vk->has_ext_mem_fd = (vk->procs.GetMemoryFdKHR != NULL) &&
                         (adv_ext_mem_fd || vk->procs.EnumerateDeviceExtensionProperties == NULL);
    vk->ext_handle_type = adv_dma_buf ? VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT
                                      : VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;

    bool has_d24    = x3d_vk_fmt_has_opt_feature(vk, VK_FORMAT_X8_D24_UNORM_PACK32, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
    bool has_d24_s8 = x3d_vk_fmt_has_opt_feature(vk, VK_FORMAT_D24_UNORM_S8_UINT, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
    bool has_d32_s8 = x3d_vk_fmt_has_opt_feature(vk, VK_FORMAT_D32_SFLOAT_S8_UINT, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
    bool has_s8     = x3d_vk_fmt_has_opt_feature(vk, VK_FORMAT_S8_UINT, VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);

    vk->fmt_d24    = has_d24 ? VK_FORMAT_X8_D24_UNORM_PACK32 : VK_FORMAT_D32_SFLOAT;
    vk->fmt_d24_s8 = has_d24_s8 ? VK_FORMAT_D24_UNORM_S8_UINT : VK_FORMAT_D32_SFLOAT_S8_UINT;
    vk->fmt_s8     = has_s8 ? VK_FORMAT_S8_UINT : vk->fmt_d24_s8;

    /* Populate X3dDeviceCaps */
    const VkPhysicalDeviceLimits *lim = &vk->phys_props.limits;
    X3dDeviceCaps *c = &vk->caps;
    char vbuf[32];
    c->backend = X3D_BACKEND_VULKAN;
    snprintf(c->vendor_name, sizeof(c->vendor_name), "%s", x3d_vk_vendor_str(vk->phys_props.vendorID, vbuf));
    snprintf(c->renderer_name, sizeof(c->renderer_name), "%s",
             vk->phys_props.deviceName[0] ? vk->phys_props.deviceName : "Vulkan GPU");
    snprintf(c->api_version, sizeof(c->api_version), "Vulkan %u.%u.%u",
             (unsigned)VK_VERSION_MAJOR(dev_ver),
             (unsigned)VK_VERSION_MINOR(dev_ver),
             (unsigned)VK_VERSION_PATCH(dev_ver));

    c->max_texture_2d   = lim->maxImageDimension2D ? lim->maxImageDimension2D : 4096u;
    c->max_texture_3d   = lim->maxImageDimension3D ? lim->maxImageDimension3D : 256u;
    c->max_texture_cube = lim->maxImageDimensionCube ? lim->maxImageDimensionCube : 4096u;
    c->max_array_layers = lim->maxImageArrayLayers ? lim->maxImageArrayLayers : 256u;
    c->max_color_attachments = (lim->maxColorAttachments && lim->maxColorAttachments < X3D_MAX_COLOR_ATTACHMENTS)
                                   ? lim->maxColorAttachments : X3D_MAX_COLOR_ATTACHMENTS;
    c->max_vertex_attribs = (lim->maxVertexInputAttributes && lim->maxVertexInputAttributes < X3D_MAX_VERTEX_ATTRIBS)
                                ? lim->maxVertexInputAttributes : X3D_MAX_VERTEX_ATTRIBS;
    c->max_vertex_buffers = (lim->maxVertexInputBindings && lim->maxVertexInputBindings < X3D_MAX_VERTEX_BUFFERS)
                                ? lim->maxVertexInputBindings : X3D_MAX_VERTEX_BUFFERS;
    c->max_uniform_block_bytes   = lim->maxUniformBufferRange ? lim->maxUniformBufferRange : 65536u;
    c->max_storage_buffer_bytes  = lim->maxStorageBufferRange ? (uint64_t)lim->maxStorageBufferRange : (128ULL * 1024ULL * 1024ULL);
    c->max_compute_workgroup_size[0] = lim->maxComputeWorkGroupSize[0] ? lim->maxComputeWorkGroupSize[0] : 256u;
    c->max_compute_workgroup_size[1] = lim->maxComputeWorkGroupSize[1] ? lim->maxComputeWorkGroupSize[1] : 256u;
    c->max_compute_workgroup_size[2] = lim->maxComputeWorkGroupSize[2] ? lim->maxComputeWorkGroupSize[2] : 64u;
    c->max_compute_invocations   = lim->maxComputeWorkGroupInvocations ? lim->maxComputeWorkGroupInvocations : 256u;
    c->max_compute_shared_bytes  = lim->maxComputeSharedMemorySize ? lim->maxComputeSharedMemorySize : 16384u;
    c->max_anisotropy = (vk->enabled_features.samplerAnisotropy && lim->maxSamplerAnisotropy > 1.0f)
                            ? lim->maxSamplerAnisotropy : 1.0f;
    c->supports_compute = (vk->queue_flags & VK_QUEUE_COMPUTE_BIT) != 0u;
    c->supports_float32_filterable = x3d_vk_fmt_has_opt_feature(
        vk, VK_FORMAT_R32G32B32A32_SFLOAT, VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT);
    c->supports_float_color_attachment = x3d_vk_fmt_has_opt_feature(
        vk, VK_FORMAT_R16G16B16A16_SFLOAT, VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT);
    c->supports_depth24_stencil8  = has_d24_s8 || has_d32_s8;
    c->supports_depth32f_stencil8 = has_d32_s8;
    c->supports_msaa_4x = (lim->framebufferColorSampleCounts & VK_SAMPLE_COUNT_4_BIT) != 0u;
    c->supports_timestamp_query = (lim->timestampComputeAndGraphics != 0u || vk->queue_ts_bits > 0u) &&
                                  (vk->procs.CreateQueryPool != NULL) && (vk->procs.CmdWriteTimestamp != NULL);
    c->supports_bc_compression   = (vk->enabled_features.textureCompressionBC != 0u);
    c->supports_etc2_compression = (vk->enabled_features.textureCompressionETC2 != 0u);
    c->supports_astc_compression = (vk->enabled_features.textureCompressionASTC_LDR != 0u);
    c->supports_iosurface = false;
    c->supports_dmabuf    = vk->has_ext_mem_fd;

    /* Command pools, command buffers & fences */
    VkCommandPoolCreateInfo cpci = {
        VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, NULL,
        VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, vk->queue_family
    };
    VkFenceCreateInfo fci = { VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, NULL, 0u };

    if (vk->procs.CreateCommandPool(vk->device, &cpci, NULL, &vk->aux_cmd_pool) != VK_SUCCESS ||
        vk->procs.CreateFence(vk->device, &fci, NULL, &vk->aux_fence) != VK_SUCCESS) {
        x3d_vk_destroy(dev);
        return X3D_ERR_BACKEND;
    }
    VkCommandBufferAllocateInfo cbai = {
        VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, NULL,
        vk->aux_cmd_pool, VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1u
    };
    if (vk->procs.AllocateCommandBuffers(vk->device, &cbai, &vk->aux_cmd_buf) != VK_SUCCESS) {
        x3d_vk_destroy(dev);
        return X3D_ERR_BACKEND;
    }

    for (uint32_t f = 0u; f < X3D_VK_RING_FRAMES; ++f) {
        X3dVkFrameSlot *slot = &vk->frames[f];
        if (vk->procs.CreateCommandPool(vk->device, &cpci, NULL, &slot->cmd_pool) != VK_SUCCESS ||
            vk->procs.CreateFence(vk->device, &fci, NULL, &slot->fence) != VK_SUCCESS) {
            x3d_vk_destroy(dev);
            return X3D_ERR_BACKEND;
        }
        cbai.commandPool = slot->cmd_pool;
        if (vk->procs.AllocateCommandBuffers(vk->device, &cbai, &slot->cmd_buf) != VK_SUCCESS) {
            x3d_vk_destroy(dev);
            return X3D_ERR_BACKEND;
        }
    }

    X3dStatus rst = x3d_vk_ring_push_chunk(dev, &vk->frames[0], X3D_VK_RING_DEFAULT_BYTES);
    if (rst != X3D_OK) {
        x3d_vk_destroy(dev);
        return rst;
    }

    if (vk->procs.CreatePipelineCache) {
        VkPipelineCacheCreateInfo pcci = { VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, NULL, 0u, 0u, NULL };
        vk->procs.CreatePipelineCache(vk->device, &pcci, NULL, &vk->pipeline_cache);
    }

    /* Default samplers & dummy fallback descriptors */
    VkSamplerCreateInfo sci;
    memset(&sci, 0, sizeof(sci));
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = VK_FILTER_LINEAR;
    sci.minFilter = VK_FILTER_LINEAR;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    sci.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    sci.maxLod = 0.25f;
    if (vk->procs.CreateSampler(vk->device, &sci, NULL, &vk->smp_linear_clamp) != VK_SUCCESS) {
        x3d_vk_destroy(dev);
        return X3D_ERR_BACKEND;
    }
    sci.magFilter = VK_FILTER_NEAREST;
    sci.minFilter = VK_FILTER_NEAREST;
    if (vk->procs.CreateSampler(vk->device, &sci, NULL, &vk->smp_nearest_clamp) != VK_SUCCESS) {
        x3d_vk_destroy(dev);
        return X3D_ERR_BACKEND;
    }

    uint8_t zero16[16] = {0};
    if (x3d_vk_create_buffer(dev, 16ULL, X3D_BUF_UNIFORM | X3D_BUF_STORAGE, zero16, &vk->dummy_buf) != X3D_OK) {
        x3d_vk_destroy(dev);
        return X3D_ERR_BACKEND;
    }
    X3dTextureDesc dtd;
    memset(&dtd, 0, sizeof(dtd));
    dtd.dim = X3D_TEX_DIM_RHI_2D;
    dtd.format = X3D_FMT_RGBA8_UNORM;
    dtd.width = 1u;
    dtd.height = 1u;
    dtd.depth_or_array_layers = 1u;
    dtd.mip_level_count = 1u;
    dtd.sample_count = 1u;
    dtd.usage = X3D_TEX_SAMPLED | X3D_TEX_STORAGE | X3D_TEX_COPY_DST;
    const uint8_t black_px[4] = { 0u, 0u, 0u, 255u };
    if (x3d_vk_create_texture(dev, &dtd, &vk->dummy_tex) != X3D_OK ||
        x3d_vk_write_texture(dev, vk->dummy_tex, 0u, 0u, 0u, 0u, 1u, 1u, 1u, black_px, 4u, 1u) != X3D_OK) {
        x3d_vk_destroy(dev);
        return X3D_ERR_BACKEND;
    }

    vk->stats.ring_bytes_uploaded = 0ULL;
    *out_dev = dev;
    return X3D_OK;
}
