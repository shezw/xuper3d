/* xuper3d | Vulkan 1.1+ Zero-SDK Pure-C11 ABI Definitions & Dynamic Proc Table | 2026-12-31
 * @link: https://shezw.com | @author: shezw | @email: hello@shezw.com */
#ifndef XUPER3D_VULKAN_DEFS_H
#define XUPER3D_VULKAN_DEFS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) && !defined(_WIN64)
#define X3D_VKAPI_PTR __stdcall
#else
#define X3D_VKAPI_PTR
#endif

typedef uint32_t VkFlags;
typedef uint32_t VkBool32;
typedef uint64_t VkDeviceSize;
typedef uint32_t VkSampleMask;
typedef void (X3D_VKAPI_PTR *PFN_vkVoidFunction)(void);

#define VK_TRUE                          1u
#define VK_FALSE                         0u
#define VK_NULL_HANDLE                   0
#define VK_API_VERSION_1_0               (((1u) << 22) | ((0u) << 12) | (0u))
#define VK_API_VERSION_1_1               (((1u) << 22) | ((1u) << 12) | (0u))
#define VK_VERSION_MAJOR(v)              ((uint32_t)(v) >> 22)
#define VK_VERSION_MINOR(v)              (((uint32_t)(v) >> 12) & 0x3FFu)
#define VK_VERSION_PATCH(v)              ((uint32_t)(v) & 0xFFFu)
#define VK_WHOLE_SIZE                    (~0ULL)
#define VK_ATTACHMENT_UNUSED             (~0u)
#define VK_QUEUE_FAMILY_IGNORED          (~0u)
#define VK_REMAINING_MIP_LEVELS          (~0u)
#define VK_REMAINING_ARRAY_LAYERS        (~0u)
#define VK_SUBPASS_EXTERNAL              (~0u)
#define VK_MAX_PHYSICAL_DEVICE_NAME_SIZE 256u
#define VK_UUID_SIZE                     16u
#define VK_MAX_MEMORY_TYPES              32u
#define VK_MAX_MEMORY_HEAPS              16u
#define VK_MAX_EXTENSION_NAME_SIZE       256u
#define VK_MAX_DESCRIPTION_SIZE          256u

typedef struct VkInstance_T       *VkInstance;
typedef struct VkPhysicalDevice_T *VkPhysicalDevice;
typedef struct VkDevice_T         *VkDevice;
typedef struct VkQueue_T          *VkQueue;
typedef struct VkCommandBuffer_T  *VkCommandBuffer;

typedef uint64_t VkDeviceMemory;
typedef uint64_t VkBuffer;
typedef uint64_t VkImage;
typedef uint64_t VkImageView;
typedef uint64_t VkSampler;
typedef uint64_t VkShaderModule;
typedef uint64_t VkRenderPass;
typedef uint64_t VkFramebuffer;
typedef uint64_t VkDescriptorSetLayout;
typedef uint64_t VkPipelineLayout;
typedef uint64_t VkPipelineCache;
typedef uint64_t VkPipeline;
typedef uint64_t VkDescriptorPool;
typedef uint64_t VkDescriptorSet;
typedef uint64_t VkCommandPool;
typedef uint64_t VkFence;
typedef uint64_t VkSemaphore;
typedef uint64_t VkQueryPool;

typedef PFN_vkVoidFunction (X3D_VKAPI_PTR *PFN_vkGetInstanceProcAddr)(VkInstance, const char *);
typedef PFN_vkVoidFunction (X3D_VKAPI_PTR *PFN_vkGetDeviceProcAddr)(VkDevice, const char *);

/* Headless / Mock ICD injection hook passed via X3dDeviceConfig::native_display.
 * When native_display points to a struct starting with X3D_VULKAN_INJECT_MAGIC,
 * x3d_vulkan_device_create uses get_instance_proc_addr (or library_path) instead of system dlopen. */
#define X3D_VULKAN_INJECT_MAGIC 0x583344564B505243ULL /* "X3DVKPRC" */

typedef struct {
    uint64_t                  magic;
    PFN_vkGetInstanceProcAddr get_instance_proc_addr;
    const char               *library_path;
} X3dVulkanInjectedLoader;

typedef enum {
    VK_SUCCESS                        = 0,
    VK_NOT_READY                      = 1,
    VK_TIMEOUT                        = 2,
    VK_EVENT_SET                      = 3,
    VK_EVENT_RESET                    = 4,
    VK_INCOMPLETE                     = 5,
    VK_ERROR_OUT_OF_HOST_MEMORY       = -1,
    VK_ERROR_OUT_OF_DEVICE_MEMORY     = -2,
    VK_ERROR_INITIALIZATION_FAILED    = -3,
    VK_ERROR_DEVICE_LOST              = -4,
    VK_ERROR_MEMORY_MAP_FAILED        = -5,
    VK_ERROR_LAYER_NOT_PRESENT        = -6,
    VK_ERROR_EXTENSION_NOT_PRESENT    = -7,
    VK_ERROR_FEATURE_NOT_PRESENT      = -8,
    VK_ERROR_INCOMPATIBLE_DRIVER      = -9,
    VK_ERROR_TOO_MANY_OBJECTS         = -10,
    VK_ERROR_FORMAT_NOT_SUPPORTED     = -11,
    VK_ERROR_FRAGMENTED_POOL          = -12,
    VK_ERROR_OUT_OF_POOL_MEMORY       = -1000069000,
    VK_ERROR_INVALID_EXTERNAL_HANDLE  = -1000072003
} VkResult;

typedef enum {
    VK_STRUCTURE_TYPE_APPLICATION_INFO                           = 0,
    VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO                       = 1,
    VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO                   = 2,
    VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO                         = 3,
    VK_STRUCTURE_TYPE_SUBMIT_INFO                                = 4,
    VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO                       = 5,
    VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE                        = 6,
    VK_STRUCTURE_TYPE_FENCE_CREATE_INFO                          = 8,
    VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO                     = 11,
    VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO                         = 12,
    VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO                          = 14,
    VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO                     = 15,
    VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO                  = 16,
    VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO                 = 17,
    VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO          = 18,
    VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO    = 19,
    VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO  = 20,
    VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO        = 22,
    VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO   = 23,
    VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO     = 24,
    VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO   = 25,
    VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO     = 26,
    VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO         = 27,
    VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO              = 28,
    VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO               = 29,
    VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO                = 30,
    VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO                        = 31,
    VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO          = 32,
    VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO                = 33,
    VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO               = 34,
    VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET                       = 35,
    VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO                    = 37,
    VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO                    = 38,
    VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO                   = 39,
    VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO               = 40,
    VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO                  = 42,
    VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO                     = 43,
    VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER                      = 44,
    VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER                       = 45,
    VK_STRUCTURE_TYPE_MEMORY_BARRIER                             = 46,
    VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO          = 1000072000,
    VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO                = 1000072002,
    VK_STRUCTURE_TYPE_IMPORT_MEMORY_FD_INFO_KHR                  = 1000074000,
    VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR                     = 1000074002
} VkStructureType;

typedef enum {
    VK_FORMAT_UNDEFINED                  = 0,
    VK_FORMAT_R8_UNORM                   = 9,
    VK_FORMAT_R8_SNORM                   = 10,
    VK_FORMAT_R8_UINT                    = 13,
    VK_FORMAT_R8_SINT                    = 14,
    VK_FORMAT_R8G8_UNORM                 = 16,
    VK_FORMAT_R8G8_SNORM                 = 17,
    VK_FORMAT_R8G8_UINT                  = 20,
    VK_FORMAT_R8G8_SINT                  = 21,
    VK_FORMAT_R8G8B8A8_UNORM             = 37,
    VK_FORMAT_R8G8B8A8_SNORM             = 38,
    VK_FORMAT_R8G8B8A8_UINT              = 41,
    VK_FORMAT_R8G8B8A8_SINT              = 42,
    VK_FORMAT_R8G8B8A8_SRGB              = 43,
    VK_FORMAT_B8G8R8A8_UNORM             = 44,
    VK_FORMAT_B8G8R8A8_SRGB              = 50,
    VK_FORMAT_A2B10G10R10_UNORM_PACK32   = 64,
    VK_FORMAT_A2B10G10R10_UINT_PACK32    = 68,
    VK_FORMAT_R16_UINT                   = 74,
    VK_FORMAT_R16_SINT                   = 75,
    VK_FORMAT_R16_SFLOAT                 = 76,
    VK_FORMAT_R16G16_UNORM               = 77,
    VK_FORMAT_R16G16_SNORM               = 78,
    VK_FORMAT_R16G16_UINT                = 81,
    VK_FORMAT_R16G16_SINT                = 82,
    VK_FORMAT_R16G16_SFLOAT              = 83,
    VK_FORMAT_R16G16B16A16_UNORM         = 91,
    VK_FORMAT_R16G16B16A16_SNORM         = 92,
    VK_FORMAT_R16G16B16A16_UINT          = 95,
    VK_FORMAT_R16G16B16A16_SINT          = 96,
    VK_FORMAT_R16G16B16A16_SFLOAT        = 97,
    VK_FORMAT_R32_UINT                   = 98,
    VK_FORMAT_R32_SINT                   = 99,
    VK_FORMAT_R32_SFLOAT                 = 100,
    VK_FORMAT_R32G32_UINT                = 101,
    VK_FORMAT_R32G32_SINT                = 102,
    VK_FORMAT_R32G32_SFLOAT              = 103,
    VK_FORMAT_R32G32B32_UINT             = 104,
    VK_FORMAT_R32G32B32_SINT             = 105,
    VK_FORMAT_R32G32B32_SFLOAT           = 106,
    VK_FORMAT_R32G32B32A32_UINT          = 107,
    VK_FORMAT_R32G32B32A32_SINT          = 108,
    VK_FORMAT_R32G32B32A32_SFLOAT        = 109,
    VK_FORMAT_B10G11R11_UFLOAT_PACK32    = 122,
    VK_FORMAT_E5B9G9R9_UFLOAT_PACK32     = 123,
    VK_FORMAT_D16_UNORM                  = 124,
    VK_FORMAT_X8_D24_UNORM_PACK32        = 125,
    VK_FORMAT_D32_SFLOAT                 = 126,
    VK_FORMAT_S8_UINT                    = 127,
    VK_FORMAT_D24_UNORM_S8_UINT          = 129,
    VK_FORMAT_D32_SFLOAT_S8_UINT         = 130,
    VK_FORMAT_BC1_RGBA_UNORM_BLOCK       = 133,
    VK_FORMAT_BC1_RGBA_SRGB_BLOCK        = 134,
    VK_FORMAT_BC2_UNORM_BLOCK            = 135,
    VK_FORMAT_BC3_UNORM_BLOCK            = 137,
    VK_FORMAT_BC7_UNORM_BLOCK            = 145,
    VK_FORMAT_ETC2_R8G8B8_UNORM_BLOCK    = 147,
    VK_FORMAT_ETC2_R8G8B8_SRGB_BLOCK     = 148,
    VK_FORMAT_ETC2_R8G8B8A8_UNORM_BLOCK  = 151,
    VK_FORMAT_ETC2_R8G8B8A8_SRGB_BLOCK   = 152,
    VK_FORMAT_ASTC_4x4_UNORM_BLOCK       = 157,
    VK_FORMAT_ASTC_4x4_SRGB_BLOCK        = 158
} VkFormat;

typedef enum {
    VK_IMAGE_TYPE_1D = 0,
    VK_IMAGE_TYPE_2D = 1,
    VK_IMAGE_TYPE_3D = 2
} VkImageType;

typedef enum {
    VK_IMAGE_TILING_OPTIMAL = 0,
    VK_IMAGE_TILING_LINEAR  = 1
} VkImageTiling;

typedef enum {
    VK_IMAGE_LAYOUT_UNDEFINED                        = 0,
    VK_IMAGE_LAYOUT_GENERAL                          = 1,
    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL         = 2,
    VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL = 3,
    VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL  = 4,
    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL         = 5,
    VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL             = 6,
    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL             = 7
} VkImageLayout;

typedef enum {
    VK_IMAGE_VIEW_TYPE_1D         = 0,
    VK_IMAGE_VIEW_TYPE_2D         = 1,
    VK_IMAGE_VIEW_TYPE_3D         = 2,
    VK_IMAGE_VIEW_TYPE_CUBE       = 3,
    VK_IMAGE_VIEW_TYPE_1D_ARRAY   = 4,
    VK_IMAGE_VIEW_TYPE_2D_ARRAY   = 5,
    VK_IMAGE_VIEW_TYPE_CUBE_ARRAY = 6
} VkImageViewType;

typedef enum {
    VK_COMPONENT_SWIZZLE_IDENTITY = 0
} VkComponentSwizzle;

typedef enum {
    VK_SHARING_MODE_EXCLUSIVE = 0
} VkSharingMode;

typedef enum {
    VK_SAMPLE_COUNT_1_BIT = 0x00000001,
    VK_SAMPLE_COUNT_2_BIT = 0x00000002,
    VK_SAMPLE_COUNT_4_BIT = 0x00000004,
    VK_SAMPLE_COUNT_8_BIT = 0x00000008
} VkSampleCountFlagBits;

typedef enum {
    VK_ATTACHMENT_LOAD_OP_LOAD      = 0,
    VK_ATTACHMENT_LOAD_OP_CLEAR     = 1,
    VK_ATTACHMENT_LOAD_OP_DONT_CARE = 2
} VkAttachmentLoadOp;

typedef enum {
    VK_ATTACHMENT_STORE_OP_STORE     = 0,
    VK_ATTACHMENT_STORE_OP_DONT_CARE = 1
} VkAttachmentStoreOp;

typedef enum {
    VK_PIPELINE_BIND_POINT_GRAPHICS = 0,
    VK_PIPELINE_BIND_POINT_COMPUTE  = 1
} VkPipelineBindPoint;

typedef enum {
    VK_SUBPASS_CONTENTS_INLINE = 0
} VkSubpassContents;

typedef enum {
    VK_DESCRIPTOR_TYPE_SAMPLER                = 0,
    VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER = 1,
    VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE          = 2,
    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE          = 3,
    VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER         = 6,
    VK_DESCRIPTOR_TYPE_STORAGE_BUFFER         = 7
} VkDescriptorType;

typedef enum {
    VK_FILTER_NEAREST = 0,
    VK_FILTER_LINEAR  = 1
} VkFilter;

typedef enum {
    VK_SAMPLER_MIPMAP_MODE_NEAREST = 0,
    VK_SAMPLER_MIPMAP_MODE_LINEAR  = 1
} VkSamplerMipmapMode;

typedef enum {
    VK_SAMPLER_ADDRESS_MODE_REPEAT          = 0,
    VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT = 1,
    VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE   = 2
} VkSamplerAddressMode;

typedef enum {
    VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK = 0
} VkBorderColor;

typedef enum {
    VK_COMPARE_OP_NEVER            = 0,
    VK_COMPARE_OP_LESS             = 1,
    VK_COMPARE_OP_EQUAL            = 2,
    VK_COMPARE_OP_LESS_OR_EQUAL    = 3,
    VK_COMPARE_OP_GREATER          = 4,
    VK_COMPARE_OP_NOT_EQUAL        = 5,
    VK_COMPARE_OP_GREATER_OR_EQUAL = 6,
    VK_COMPARE_OP_ALWAYS           = 7
} VkCompareOp;

typedef enum {
    VK_STENCIL_OP_KEEP                = 0,
    VK_STENCIL_OP_ZERO                = 1,
    VK_STENCIL_OP_REPLACE             = 2,
    VK_STENCIL_OP_INCREMENT_AND_CLAMP = 3,
    VK_STENCIL_OP_DECREMENT_AND_CLAMP = 4,
    VK_STENCIL_OP_INVERT              = 5,
    VK_STENCIL_OP_INCREMENT_AND_WRAP  = 6,
    VK_STENCIL_OP_DECREMENT_AND_WRAP  = 7
} VkStencilOp;

typedef enum {
    VK_PRIMITIVE_TOPOLOGY_POINT_LIST     = 0,
    VK_PRIMITIVE_TOPOLOGY_LINE_LIST      = 1,
    VK_PRIMITIVE_TOPOLOGY_LINE_STRIP     = 2,
    VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST  = 3,
    VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP = 4
} VkPrimitiveTopology;

typedef enum {
    VK_POLYGON_MODE_FILL = 0
} VkPolygonMode;

typedef enum {
    VK_CULL_MODE_NONE      = 0,
    VK_CULL_MODE_FRONT_BIT = 1,
    VK_CULL_MODE_BACK_BIT  = 2
} VkCullModeFlagBits;

typedef enum {
    VK_FRONT_FACE_COUNTER_CLOCKWISE = 0,
    VK_FRONT_FACE_CLOCKWISE         = 1
} VkFrontFace;

typedef enum {
    VK_BLEND_FACTOR_ZERO                     = 0,
    VK_BLEND_FACTOR_ONE                      = 1,
    VK_BLEND_FACTOR_SRC_COLOR                = 2,
    VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR      = 3,
    VK_BLEND_FACTOR_DST_COLOR                = 4,
    VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR      = 5,
    VK_BLEND_FACTOR_SRC_ALPHA                = 6,
    VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA      = 7,
    VK_BLEND_FACTOR_DST_ALPHA                = 8,
    VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA      = 9,
    VK_BLEND_FACTOR_CONSTANT_COLOR           = 10,
    VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR = 11,
    VK_BLEND_FACTOR_CONSTANT_ALPHA           = 12,
    VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA = 13,
    VK_BLEND_FACTOR_SRC_ALPHA_SATURATE       = 14
} VkBlendFactor;

typedef enum {
    VK_BLEND_OP_ADD              = 0,
    VK_BLEND_OP_SUBTRACT         = 1,
    VK_BLEND_OP_REVERSE_SUBTRACT = 2,
    VK_BLEND_OP_MIN              = 3,
    VK_BLEND_OP_MAX              = 4
} VkBlendOp;

typedef enum {
    VK_LOGIC_OP_COPY = 3
} VkLogicOp;

typedef enum {
    VK_DYNAMIC_STATE_VIEWPORT          = 0,
    VK_DYNAMIC_STATE_SCISSOR           = 1,
    VK_DYNAMIC_STATE_BLEND_CONSTANTS   = 4,
    VK_DYNAMIC_STATE_STENCIL_REFERENCE = 8
} VkDynamicState;

typedef enum {
    VK_VERTEX_INPUT_RATE_VERTEX   = 0,
    VK_VERTEX_INPUT_RATE_INSTANCE = 1
} VkVertexInputRate;

typedef enum {
    VK_INDEX_TYPE_UINT16 = 0,
    VK_INDEX_TYPE_UINT32 = 1
} VkIndexType;

typedef enum {
    VK_COMMAND_BUFFER_LEVEL_PRIMARY = 0
} VkCommandBufferLevel;

typedef enum {
    VK_QUERY_TYPE_OCCLUSION           = 0,
    VK_QUERY_TYPE_PIPELINE_STATISTICS = 1,
    VK_QUERY_TYPE_TIMESTAMP           = 2
} VkQueryType;

typedef enum {
    VK_PHYSICAL_DEVICE_TYPE_OTHER          = 0,
    VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU = 1,
    VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU   = 2,
    VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU    = 3,
    VK_PHYSICAL_DEVICE_TYPE_CPU            = 4
} VkPhysicalDeviceType;

#define VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR 0x00000001u

#define VK_QUEUE_GRAPHICS_BIT                            0x00000001u
#define VK_QUEUE_COMPUTE_BIT                             0x00000002u
#define VK_QUEUE_TRANSFER_BIT                            0x00000004u

#define VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT              0x00000001u
#define VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT              0x00000002u
#define VK_MEMORY_PROPERTY_HOST_COHERENT_BIT             0x00000004u
#define VK_MEMORY_PROPERTY_HOST_CACHED_BIT               0x00000008u

#define VK_BUFFER_USAGE_TRANSFER_SRC_BIT                 0x00000001u
#define VK_BUFFER_USAGE_TRANSFER_DST_BIT                 0x00000002u
#define VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT               0x00000010u
#define VK_BUFFER_USAGE_STORAGE_BUFFER_BIT               0x00000020u
#define VK_BUFFER_USAGE_INDEX_BUFFER_BIT                 0x00000040u
#define VK_BUFFER_USAGE_VERTEX_BUFFER_BIT                0x00000080u

#define VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT              0x00000010u
#define VK_IMAGE_CREATE_2D_ARRAY_COMPATIBLE_BIT          0x00000020u

#define VK_IMAGE_USAGE_TRANSFER_SRC_BIT                  0x00000001u
#define VK_IMAGE_USAGE_TRANSFER_DST_BIT                  0x00000002u
#define VK_IMAGE_USAGE_SAMPLED_BIT                       0x00000004u
#define VK_IMAGE_USAGE_STORAGE_BIT                       0x00000008u
#define VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT              0x00000010u
#define VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT      0x00000020u

#define VK_IMAGE_ASPECT_COLOR_BIT                        0x00000001u
#define VK_IMAGE_ASPECT_DEPTH_BIT                        0x00000002u
#define VK_IMAGE_ASPECT_STENCIL_BIT                      0x00000004u

#define VK_SHADER_STAGE_VERTEX_BIT                       0x00000001u
#define VK_SHADER_STAGE_FRAGMENT_BIT                     0x00000010u
#define VK_SHADER_STAGE_COMPUTE_BIT                      0x00000020u
#define VK_SHADER_STAGE_ALL_STAGES_X3D                   (VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT)

#define VK_COLOR_COMPONENT_R_BIT                         0x00000001u
#define VK_COLOR_COMPONENT_G_BIT                         0x00000002u
#define VK_COLOR_COMPONENT_B_BIT                         0x00000004u
#define VK_COLOR_COMPONENT_A_BIT                         0x00000008u
#define VK_COLOR_COMPONENT_ALL_BITS                      0x0000000Fu

#define VK_STENCIL_FACE_FRONT_BIT                        0x00000001u
#define VK_STENCIL_FACE_BACK_BIT                         0x00000002u
#define VK_STENCIL_FACE_FRONT_AND_BACK                   0x00000003u

#define VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT  0x00000002u
#define VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT      0x00000001u

#define VK_QUERY_CONTROL_PRECISE_BIT                     0x00000001u
#define VK_QUERY_RESULT_64_BIT                           0x00000001u
#define VK_QUERY_RESULT_WAIT_BIT                         0x00000002u

#define VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT                0x00000001u
#define VK_PIPELINE_STAGE_VERTEX_INPUT_BIT               0x00000004u
#define VK_PIPELINE_STAGE_VERTEX_SHADER_BIT              0x00000008u
#define VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT            0x00000080u
#define VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT       0x00000100u
#define VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT        0x00000200u
#define VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT    0x00000400u
#define VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT             0x00000800u
#define VK_PIPELINE_STAGE_TRANSFER_BIT                   0x00001000u
#define VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT             0x00002000u
#define VK_PIPELINE_STAGE_HOST_BIT                       0x00004000u
#define VK_PIPELINE_STAGE_ALL_COMMANDS_BIT               0x00010000u

#define VK_ACCESS_INDEX_READ_BIT                         0x00000002u
#define VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT              0x00000004u
#define VK_ACCESS_UNIFORM_READ_BIT                       0x00000008u
#define VK_ACCESS_SHADER_READ_BIT                        0x00000020u
#define VK_ACCESS_SHADER_WRITE_BIT                       0x00000040u
#define VK_ACCESS_COLOR_ATTACHMENT_READ_BIT              0x00000080u
#define VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT             0x00000100u
#define VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT      0x00000200u
#define VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT     0x00000400u
#define VK_ACCESS_TRANSFER_READ_BIT                      0x00000800u
#define VK_ACCESS_TRANSFER_WRITE_BIT                     0x00001000u
#define VK_ACCESS_HOST_READ_BIT                          0x00002000u
#define VK_ACCESS_HOST_WRITE_BIT                         0x00004000u
#define VK_ACCESS_MEMORY_READ_BIT                        0x00008000u
#define VK_ACCESS_MEMORY_WRITE_BIT                       0x00010000u

#define VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT               0x00000001u
#define VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT               0x00000002u
#define VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT            0x00000080u
#define VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT    0x00000200u
#define VK_FORMAT_FEATURE_BLIT_SRC_BIT                    0x00000400u
#define VK_FORMAT_FEATURE_BLIT_DST_BIT                    0x00000800u
#define VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT 0x00001000u

#define VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT      0x00000001u
#define VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT    0x00000200u

typedef struct { int32_t x, y; } VkOffset2D;
typedef struct { int32_t x, y, z; } VkOffset3D;
typedef struct { uint32_t width, height; } VkExtent2D;
typedef struct { uint32_t width, height, depth; } VkExtent3D;
typedef struct { VkOffset2D offset; VkExtent2D extent; } VkRect2D;
typedef struct { float x, y, width, height, minDepth, maxDepth; } VkViewport;
typedef union  { float float32[4]; int32_t int32[4]; uint32_t uint32[4]; } VkClearColorValue;
typedef struct { float depth; uint32_t stencil; } VkClearDepthStencilValue;
typedef union  { VkClearColorValue color; VkClearDepthStencilValue depthStencil; } VkClearValue;

typedef struct {
    char     extensionName[VK_MAX_EXTENSION_NAME_SIZE];
    uint32_t specVersion;
} VkExtensionProperties;

typedef struct {
    char     layerName[VK_MAX_EXTENSION_NAME_SIZE];
    uint32_t specVersion;
    uint32_t implementationVersion;
    char     description[VK_MAX_DESCRIPTION_SIZE];
} VkLayerProperties;

typedef struct {
    VkFlags linearTilingFeatures;
    VkFlags optimalTilingFeatures;
    VkFlags bufferFeatures;
} VkFormatProperties;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    const char     *pApplicationName;
    uint32_t        applicationVersion;
    const char     *pEngineName;
    uint32_t        engineVersion;
    uint32_t        apiVersion;
} VkApplicationInfo;

typedef struct {
    VkStructureType          sType;
    const void              *pNext;
    VkFlags                  flags;
    const VkApplicationInfo *pApplicationInfo;
    uint32_t                 enabledLayerCount;
    const char *const       *ppEnabledLayerNames;
    uint32_t                 enabledExtensionCount;
    const char *const       *ppEnabledExtensionNames;
} VkInstanceCreateInfo;

typedef struct {
    VkBool32 robustBufferAccess;
    VkBool32 fullDrawIndexUint32;
    VkBool32 imageCubeArray;
    VkBool32 independentBlend;
    VkBool32 geometryShader;
    VkBool32 tessellationShader;
    VkBool32 sampleRateShading;
    VkBool32 dualSrcBlend;
    VkBool32 logicOp;
    VkBool32 multiDrawIndirect;
    VkBool32 drawIndirectFirstInstance;
    VkBool32 depthClamp;
    VkBool32 depthBiasClamp;
    VkBool32 fillModeNonSolid;
    VkBool32 depthBounds;
    VkBool32 wideLines;
    VkBool32 largePoints;
    VkBool32 alphaToOne;
    VkBool32 multiViewport;
    VkBool32 samplerAnisotropy;
    VkBool32 textureCompressionETC2;
    VkBool32 textureCompressionASTC_LDR;
    VkBool32 textureCompressionBC;
    VkBool32 occlusionQueryPrecise;
    VkBool32 pipelineStatisticsQuery;
    VkBool32 vertexPipelineStoresAndAtomics;
    VkBool32 fragmentStoresAndAtomics;
    VkBool32 shaderTessellationAndGeometryPointSize;
    VkBool32 shaderImageGatherExtended;
    VkBool32 shaderStorageImageExtendedFormats;
    VkBool32 shaderStorageImageMultisample;
    VkBool32 shaderStorageImageReadWithoutFormat;
    VkBool32 shaderStorageImageWriteWithoutFormat;
    VkBool32 shaderUniformBufferArrayDynamicIndexing;
    VkBool32 shaderSampledImageArrayDynamicIndexing;
    VkBool32 shaderStorageBufferArrayDynamicIndexing;
    VkBool32 shaderStorageImageArrayDynamicIndexing;
    VkBool32 shaderClipDistance;
    VkBool32 shaderCullDistance;
    VkBool32 shaderFloat64;
    VkBool32 shaderInt64;
    VkBool32 shaderInt16;
    VkBool32 shaderResourceResidency;
    VkBool32 shaderResourceMinLod;
    VkBool32 sparseBinding;
    VkBool32 sparseResidencyBuffer;
    VkBool32 sparseResidencyImage2D;
    VkBool32 sparseResidencyImage3D;
    VkBool32 sparseResidency2Samples;
    VkBool32 sparseResidency4Samples;
    VkBool32 sparseResidency8Samples;
    VkBool32 sparseResidency16Samples;
    VkBool32 sparseResidencyAliased;
    VkBool32 variableMultisampleRate;
    VkBool32 inheritedQueries;
} VkPhysicalDeviceFeatures;

typedef struct {
    uint32_t     maxImageDimension1D;
    uint32_t     maxImageDimension2D;
    uint32_t     maxImageDimension3D;
    uint32_t     maxImageDimensionCube;
    uint32_t     maxImageArrayLayers;
    uint32_t     maxTexelBufferElements;
    uint32_t     maxUniformBufferRange;
    uint32_t     maxStorageBufferRange;
    uint32_t     maxPushConstantsSize;
    uint32_t     maxMemoryAllocationCount;
    uint32_t     maxSamplerAllocationCount;
    VkDeviceSize bufferImageGranularity;
    VkDeviceSize sparseAddressSpaceSize;
    uint32_t     maxBoundDescriptorSets;
    uint32_t     maxPerStageDescriptorSamplers;
    uint32_t     maxPerStageDescriptorUniformBuffers;
    uint32_t     maxPerStageDescriptorStorageBuffers;
    uint32_t     maxPerStageDescriptorSampledImages;
    uint32_t     maxPerStageDescriptorStorageImages;
    uint32_t     maxPerStageDescriptorInputAttachments;
    uint32_t     maxPerStageResources;
    uint32_t     maxDescriptorSetSamplers;
    uint32_t     maxDescriptorSetUniformBuffers;
    uint32_t     maxDescriptorSetUniformBuffersDynamic;
    uint32_t     maxDescriptorSetStorageBuffers;
    uint32_t     maxDescriptorSetStorageBuffersDynamic;
    uint32_t     maxDescriptorSetSampledImages;
    uint32_t     maxDescriptorSetStorageImages;
    uint32_t     maxDescriptorSetInputAttachments;
    uint32_t     maxVertexInputAttributes;
    uint32_t     maxVertexInputBindings;
    uint32_t     maxVertexInputAttributeOffset;
    uint32_t     maxVertexInputBindingStride;
    uint32_t     maxVertexOutputComponents;
    uint32_t     maxTessellationGenerationLevel;
    uint32_t     maxTessellationPatchSize;
    uint32_t     maxTessellationControlPerVertexInputComponents;
    uint32_t     maxTessellationControlPerVertexOutputComponents;
    uint32_t     maxTessellationControlPerPatchOutputComponents;
    uint32_t     maxTessellationControlTotalOutputComponents;
    uint32_t     maxTessellationEvaluationInputComponents;
    uint32_t     maxTessellationEvaluationOutputComponents;
    uint32_t     maxGeometryShaderInvocations;
    uint32_t     maxGeometryInputComponents;
    uint32_t     maxGeometryOutputComponents;
    uint32_t     maxGeometryOutputVertices;
    uint32_t     maxGeometryTotalOutputComponents;
    uint32_t     maxFragmentInputComponents;
    uint32_t     maxFragmentOutputAttachments;
    uint32_t     maxFragmentDualSrcAttachments;
    uint32_t     maxFragmentCombinedOutputResources;
    uint32_t     maxComputeSharedMemorySize;
    uint32_t     maxComputeWorkGroupCount[3];
    uint32_t     maxComputeWorkGroupInvocations;
    uint32_t     maxComputeWorkGroupSize[3];
    uint32_t     subPixelPrecisionBits;
    uint32_t     subTexelPrecisionBits;
    uint32_t     mipmapPrecisionBits;
    uint32_t     maxDrawIndexedIndexValue;
    uint32_t     maxDrawIndirectCount;
    float        maxSamplerLodBias;
    float        maxSamplerAnisotropy;
    uint32_t     maxViewports;
    uint32_t     maxViewportDimensions[2];
    float        viewportBoundsRange[2];
    uint32_t     viewportSubPixelBits;
    size_t       minMemoryMapAlignment;
    VkDeviceSize minTexelBufferOffsetAlignment;
    VkDeviceSize minUniformBufferOffsetAlignment;
    VkDeviceSize minStorageBufferOffsetAlignment;
    int32_t      minTexelOffset;
    uint32_t     maxTexelOffset;
    int32_t      minTexelGatherOffset;
    uint32_t     maxTexelGatherOffset;
    float        minInterpolationOffset;
    float        maxInterpolationOffset;
    uint32_t     subPixelInterpolationOffsetBits;
    uint32_t     maxFramebufferWidth;
    uint32_t     maxFramebufferHeight;
    uint32_t     maxFramebufferLayers;
    VkFlags      framebufferColorSampleCounts;
    VkFlags      framebufferDepthSampleCounts;
    VkFlags      framebufferStencilSampleCounts;
    VkFlags      framebufferNoAttachmentsSampleCounts;
    uint32_t     maxColorAttachments;
    VkFlags      sampledImageColorSampleCounts;
    VkFlags      sampledImageIntegerSampleCounts;
    VkFlags      sampledImageDepthSampleCounts;
    VkFlags      sampledImageStencilSampleCounts;
    VkFlags      storageImageSampleCounts;
    uint32_t     maxSampleMaskWords;
    VkBool32     timestampComputeAndGraphics;
    float        timestampPeriod;
    uint32_t     maxClipDistances;
    uint32_t     maxCullDistances;
    uint32_t     maxCombinedClipAndCullDistances;
    uint32_t     discreteQueuePriorities;
    float        pointSizeRange[2];
    float        lineWidthRange[2];
    float        pointSizeGranularity;
    float        lineWidthGranularity;
    VkBool32     strictLines;
    VkBool32     standardSampleLocations;
    VkDeviceSize optimalBufferCopyOffsetAlignment;
    VkDeviceSize optimalBufferCopyRowPitchAlignment;
    VkDeviceSize nonCoherentAtomSize;
} VkPhysicalDeviceLimits;

typedef struct {
    VkBool32 residencyStandard2DBlockShape;
    VkBool32 residencyStandard2DMultisampleBlockShape;
    VkBool32 residencyStandard3DBlockShape;
    VkBool32 residencyAlignedMipSize;
    VkBool32 residencyNonResidentStrict;
} VkPhysicalDeviceSparseProperties;

typedef struct {
    uint32_t                         apiVersion;
    uint32_t                         driverVersion;
    uint32_t                         vendorID;
    uint32_t                         deviceID;
    VkPhysicalDeviceType             deviceType;
    char                             deviceName[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE];
    uint8_t                          pipelineCacheUUID[VK_UUID_SIZE];
    VkPhysicalDeviceLimits           limits;
    VkPhysicalDeviceSparseProperties sparseProperties;
} VkPhysicalDeviceProperties;

typedef struct {
    VkFlags    queueFlags;
    uint32_t   queueCount;
    uint32_t   timestampValidBits;
    VkExtent3D minImageTransferGranularity;
} VkQueueFamilyProperties;

typedef struct { VkFlags propertyFlags; uint32_t heapIndex; } VkMemoryType;
typedef struct { VkDeviceSize size; VkFlags flags; } VkMemoryHeap;
typedef struct {
    uint32_t     memoryTypeCount;
    VkMemoryType memoryTypes[VK_MAX_MEMORY_TYPES];
    uint32_t     memoryHeapCount;
    VkMemoryHeap memoryHeaps[VK_MAX_MEMORY_HEAPS];
} VkPhysicalDeviceMemoryProperties;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    uint32_t        queueFamilyIndex;
    uint32_t        queueCount;
    const float    *pQueuePriorities;
} VkDeviceQueueCreateInfo;

typedef struct {
    VkStructureType                 sType;
    const void                     *pNext;
    VkFlags                         flags;
    uint32_t                        queueCreateInfoCount;
    const VkDeviceQueueCreateInfo  *pQueueCreateInfos;
    uint32_t                        enabledLayerCount;
    const char *const              *ppEnabledLayerNames;
    uint32_t                        enabledExtensionCount;
    const char *const              *ppEnabledExtensionNames;
    const VkPhysicalDeviceFeatures *pEnabledFeatures;
} VkDeviceCreateInfo;

typedef struct {
    VkDeviceSize size;
    VkDeviceSize alignment;
    uint32_t     memoryTypeBits;
} VkMemoryRequirements;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkDeviceSize    allocationSize;
    uint32_t        memoryTypeIndex;
} VkMemoryAllocateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         handleTypes;
} VkExternalMemoryImageCreateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         handleTypes;
} VkExportMemoryAllocateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         handleType;
    int             fd;
} VkImportMemoryFdInfoKHR;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkDeviceMemory  memory;
    VkFlags         handleType;
} VkMemoryGetFdInfoKHR;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    VkDeviceSize    size;
    VkFlags         usage;
    VkSharingMode   sharingMode;
    uint32_t        queueFamilyIndexCount;
    const uint32_t *pQueueFamilyIndices;
} VkBufferCreateInfo;

typedef struct {
    VkStructureType       sType;
    const void           *pNext;
    VkFlags               flags;
    VkImageType           imageType;
    VkFormat              format;
    VkExtent3D            extent;
    uint32_t              mipLevels;
    uint32_t              arrayLayers;
    VkSampleCountFlagBits samples;
    VkImageTiling         tiling;
    VkFlags               usage;
    VkSharingMode         sharingMode;
    uint32_t              queueFamilyIndexCount;
    const uint32_t       *pQueueFamilyIndices;
    VkImageLayout         initialLayout;
} VkImageCreateInfo;

typedef struct { VkComponentSwizzle r, g, b, a; } VkComponentMapping;
typedef struct {
    VkFlags  aspectMask;
    uint32_t baseMipLevel;
    uint32_t levelCount;
    uint32_t baseArrayLayer;
    uint32_t layerCount;
} VkImageSubresourceRange;

typedef struct {
    VkFlags  aspectMask;
    uint32_t mipLevel;
    uint32_t baseArrayLayer;
    uint32_t layerCount;
} VkImageSubresourceLayers;

typedef struct {
    VkStructureType         sType;
    const void             *pNext;
    VkFlags                 flags;
    VkImage                 image;
    VkImageViewType         viewType;
    VkFormat                format;
    VkComponentMapping      components;
    VkImageSubresourceRange subresourceRange;
} VkImageViewCreateInfo;

typedef struct {
    VkStructureType      sType;
    const void          *pNext;
    VkFlags              flags;
    VkFilter             magFilter;
    VkFilter             minFilter;
    VkSamplerMipmapMode  mipmapMode;
    VkSamplerAddressMode addressModeU;
    VkSamplerAddressMode addressModeV;
    VkSamplerAddressMode addressModeW;
    float                mipLodBias;
    VkBool32             anisotropyEnable;
    float                maxAnisotropy;
    VkBool32             compareEnable;
    VkCompareOp          compareOp;
    float                minLod;
    float                maxLod;
    VkBorderColor        borderColor;
    VkBool32             unnormalizedCoordinates;
} VkSamplerCreateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    size_t          codeSize;
    const uint32_t *pCode;
} VkShaderModuleCreateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    size_t          initialDataSize;
    const void     *pInitialData;
} VkPipelineCacheCreateInfo;

typedef struct {
    VkFlags               flags;
    VkFormat              format;
    VkSampleCountFlagBits samples;
    VkAttachmentLoadOp    loadOp;
    VkAttachmentStoreOp   storeOp;
    VkAttachmentLoadOp    stencilLoadOp;
    VkAttachmentStoreOp   stencilStoreOp;
    VkImageLayout         initialLayout;
    VkImageLayout         finalLayout;
} VkAttachmentDescription;

typedef struct {
    uint32_t      attachment;
    VkImageLayout layout;
} VkAttachmentReference;

typedef struct {
    VkFlags                      flags;
    VkPipelineBindPoint          pipelineBindPoint;
    uint32_t                     inputAttachmentCount;
    const VkAttachmentReference *pInputAttachments;
    uint32_t                     colorAttachmentCount;
    const VkAttachmentReference *pColorAttachments;
    const VkAttachmentReference *pResolveAttachments;
    const VkAttachmentReference *pDepthStencilAttachment;
    uint32_t                     preserveAttachmentCount;
    const uint32_t              *pPreserveAttachments;
} VkSubpassDescription;

typedef struct {
    uint32_t srcSubpass;
    uint32_t dstSubpass;
    VkFlags  srcStageMask;
    VkFlags  dstStageMask;
    VkFlags  srcAccessMask;
    VkFlags  dstAccessMask;
    VkFlags  dependencyFlags;
} VkSubpassDependency;

typedef struct {
    VkStructureType                sType;
    const void                    *pNext;
    VkFlags                        flags;
    uint32_t                       attachmentCount;
    const VkAttachmentDescription *pAttachments;
    uint32_t                       subpassCount;
    const VkSubpassDescription    *pSubpasses;
    uint32_t                       dependencyCount;
    const VkSubpassDependency     *pDependencies;
} VkRenderPassCreateInfo;

typedef struct {
    VkStructureType    sType;
    const void        *pNext;
    VkFlags            flags;
    VkRenderPass       renderPass;
    uint32_t           attachmentCount;
    const VkImageView *pAttachments;
    uint32_t           width;
    uint32_t           height;
    uint32_t           layers;
} VkFramebufferCreateInfo;

typedef struct {
    uint32_t         binding;
    VkDescriptorType descriptorType;
    uint32_t         descriptorCount;
    VkFlags          stageFlags;
    const VkSampler *pImmutableSamplers;
} VkDescriptorSetLayoutBinding;

typedef struct {
    VkStructureType                     sType;
    const void                         *pNext;
    VkFlags                             flags;
    uint32_t                            bindingCount;
    const VkDescriptorSetLayoutBinding *pBindings;
} VkDescriptorSetLayoutCreateInfo;

typedef struct {
    VkStructureType              sType;
    const void                  *pNext;
    VkFlags                      flags;
    uint32_t                     setLayoutCount;
    const VkDescriptorSetLayout *pSetLayouts;
    uint32_t                     pushConstantRangeCount;
    const void                  *pPushConstantRanges;
} VkPipelineLayoutCreateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    VkFlags         stage;
    VkShaderModule  module;
    const char     *pName;
    const void     *pSpecializationInfo;
} VkPipelineShaderStageCreateInfo;

typedef struct {
    uint32_t          binding;
    uint32_t          stride;
    VkVertexInputRate inputRate;
} VkVertexInputBindingDescription;

typedef struct {
    uint32_t location;
    uint32_t binding;
    VkFormat format;
    uint32_t offset;
} VkVertexInputAttributeDescription;

typedef struct {
    VkStructureType                          sType;
    const void                              *pNext;
    VkFlags                                  flags;
    uint32_t                                 vertexBindingDescriptionCount;
    const VkVertexInputBindingDescription   *pVertexBindingDescriptions;
    uint32_t                                 vertexAttributeDescriptionCount;
    const VkVertexInputAttributeDescription *pVertexAttributeDescriptions;
} VkPipelineVertexInputStateCreateInfo;

typedef struct {
    VkStructureType     sType;
    const void         *pNext;
    VkFlags             flags;
    VkPrimitiveTopology topology;
    VkBool32            primitiveRestartEnable;
} VkPipelineInputAssemblyStateCreateInfo;

typedef struct {
    VkStructureType   sType;
    const void       *pNext;
    VkFlags           flags;
    uint32_t          viewportCount;
    const VkViewport *pViewports;
    uint32_t          scissorCount;
    const VkRect2D   *pScissors;
} VkPipelineViewportStateCreateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    VkBool32        depthClampEnable;
    VkBool32        rasterizerDiscardEnable;
    VkPolygonMode   polygonMode;
    VkFlags         cullMode;
    VkFrontFace     frontFace;
    VkBool32        depthBiasEnable;
    float           depthBiasConstantFactor;
    float           depthBiasClamp;
    float           depthBiasSlopeFactor;
    float           lineWidth;
} VkPipelineRasterizationStateCreateInfo;

typedef struct {
    VkStructureType       sType;
    const void           *pNext;
    VkFlags               flags;
    VkSampleCountFlagBits rasterizationSamples;
    VkBool32              sampleShadingEnable;
    float                 minSampleShading;
    const VkSampleMask   *pSampleMask;
    VkBool32              alphaToCoverageEnable;
    VkBool32              alphaToOneEnable;
} VkPipelineMultisampleStateCreateInfo;

typedef struct {
    VkStencilOp failOp;
    VkStencilOp passOp;
    VkStencilOp depthFailOp;
    VkCompareOp compareOp;
    uint32_t    compareMask;
    uint32_t    writeMask;
    uint32_t    reference;
} VkStencilOpState;

typedef struct {
    VkStructureType  sType;
    const void      *pNext;
    VkFlags          flags;
    VkBool32         depthTestEnable;
    VkBool32         depthWriteEnable;
    VkCompareOp      depthCompareOp;
    VkBool32         depthBoundsTestEnable;
    VkBool32         stencilTestEnable;
    VkStencilOpState front;
    VkStencilOpState back;
    float            minDepthBounds;
    float            maxDepthBounds;
} VkPipelineDepthStencilStateCreateInfo;

typedef struct {
    VkBool32      blendEnable;
    VkBlendFactor srcColorBlendFactor;
    VkBlendFactor dstColorBlendFactor;
    VkBlendOp     colorBlendOp;
    VkBlendFactor srcAlphaBlendFactor;
    VkBlendFactor dstAlphaBlendFactor;
    VkBlendOp     alphaBlendOp;
    VkFlags       colorWriteMask;
} VkPipelineColorBlendAttachmentState;

typedef struct {
    VkStructureType                            sType;
    const void                                *pNext;
    VkFlags                                    flags;
    VkBool32                                   logicOpEnable;
    VkLogicOp                                  logicOp;
    uint32_t                                   attachmentCount;
    const VkPipelineColorBlendAttachmentState *pAttachments;
    float                                      blendConstants[4];
} VkPipelineColorBlendStateCreateInfo;

typedef struct {
    VkStructureType      sType;
    const void          *pNext;
    VkFlags              flags;
    uint32_t             dynamicStateCount;
    const VkDynamicState *pDynamicStates;
} VkPipelineDynamicStateCreateInfo;

typedef struct {
    VkStructureType                               sType;
    const void                                   *pNext;
    VkFlags                                       flags;
    uint32_t                                      stageCount;
    const VkPipelineShaderStageCreateInfo        *pStages;
    const VkPipelineVertexInputStateCreateInfo   *pVertexInputState;
    const VkPipelineInputAssemblyStateCreateInfo *pInputAssemblyState;
    const void                                   *pTessellationState;
    const VkPipelineViewportStateCreateInfo      *pViewportState;
    const VkPipelineRasterizationStateCreateInfo *pRasterizationState;
    const VkPipelineMultisampleStateCreateInfo   *pMultisampleState;
    const VkPipelineDepthStencilStateCreateInfo  *pDepthStencilState;
    const VkPipelineColorBlendStateCreateInfo    *pColorBlendState;
    const VkPipelineDynamicStateCreateInfo       *pDynamicState;
    VkPipelineLayout                              layout;
    VkRenderPass                                  renderPass;
    uint32_t                                      subpass;
    VkPipeline                                    basePipelineHandle;
    int32_t                                       basePipelineIndex;
} VkGraphicsPipelineCreateInfo;

typedef struct {
    VkStructureType                 sType;
    const void                     *pNext;
    VkFlags                         flags;
    VkPipelineShaderStageCreateInfo stage;
    VkPipelineLayout                layout;
    VkPipeline                      basePipelineHandle;
    int32_t                         basePipelineIndex;
} VkComputePipelineCreateInfo;

typedef struct {
    VkDescriptorType type;
    uint32_t         descriptorCount;
} VkDescriptorPoolSize;

typedef struct {
    VkStructureType             sType;
    const void                 *pNext;
    VkFlags                     flags;
    uint32_t                    maxSets;
    uint32_t                    poolSizeCount;
    const VkDescriptorPoolSize *pPoolSizes;
} VkDescriptorPoolCreateInfo;

typedef struct {
    VkStructureType              sType;
    const void                  *pNext;
    VkDescriptorPool             descriptorPool;
    uint32_t                     descriptorSetCount;
    const VkDescriptorSetLayout *pSetLayouts;
} VkDescriptorSetAllocateInfo;

typedef struct {
    VkSampler     sampler;
    VkImageView   imageView;
    VkImageLayout imageLayout;
} VkDescriptorImageInfo;

typedef struct {
    VkBuffer     buffer;
    VkDeviceSize offset;
    VkDeviceSize range;
} VkDescriptorBufferInfo;

typedef struct {
    VkStructureType               sType;
    const void                   *pNext;
    VkDescriptorSet               dstSet;
    uint32_t                      dstBinding;
    uint32_t                      dstArrayElement;
    uint32_t                      descriptorCount;
    VkDescriptorType              descriptorType;
    const VkDescriptorImageInfo  *pImageInfo;
    const VkDescriptorBufferInfo *pBufferInfo;
    const void                   *pTexelBufferView;
} VkWriteDescriptorSet;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    uint32_t        queueFamilyIndex;
} VkCommandPoolCreateInfo;

typedef struct {
    VkStructureType      sType;
    const void          *pNext;
    VkCommandPool        commandPool;
    VkCommandBufferLevel level;
    uint32_t             commandBufferCount;
} VkCommandBufferAllocateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    const void     *pInheritanceInfo;
} VkCommandBufferBeginInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
} VkFenceCreateInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         flags;
    VkQueryType     queryType;
    uint32_t        queryCount;
    VkFlags         pipelineStatistics;
} VkQueryPoolCreateInfo;

typedef struct {
    VkStructureType    sType;
    const void        *pNext;
    VkRenderPass       renderPass;
    VkFramebuffer      framebuffer;
    VkRect2D           renderArea;
    uint32_t           clearValueCount;
    const VkClearValue *pClearValues;
} VkRenderPassBeginInfo;

typedef struct {
    VkStructureType        sType;
    const void            *pNext;
    uint32_t               waitSemaphoreCount;
    const VkSemaphore     *pWaitSemaphores;
    const VkFlags         *pWaitDstStageMask;
    uint32_t               commandBufferCount;
    const VkCommandBuffer *pCommandBuffers;
    uint32_t               signalSemaphoreCount;
    const VkSemaphore     *pSignalSemaphores;
} VkSubmitInfo;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         srcAccessMask;
    VkFlags         dstAccessMask;
} VkMemoryBarrier;

typedef struct {
    VkStructureType sType;
    const void     *pNext;
    VkFlags         srcAccessMask;
    VkFlags         dstAccessMask;
    uint32_t        srcQueueFamilyIndex;
    uint32_t        dstQueueFamilyIndex;
    VkBuffer        buffer;
    VkDeviceSize    offset;
    VkDeviceSize    size;
} VkBufferMemoryBarrier;

typedef struct {
    VkStructureType         sType;
    const void             *pNext;
    VkFlags                 srcAccessMask;
    VkFlags                 dstAccessMask;
    VkImageLayout           oldLayout;
    VkImageLayout           newLayout;
    uint32_t                srcQueueFamilyIndex;
    uint32_t                dstQueueFamilyIndex;
    VkImage                 image;
    VkImageSubresourceRange subresourceRange;
} VkImageMemoryBarrier;

typedef struct {
    VkDeviceSize srcOffset;
    VkDeviceSize dstOffset;
    VkDeviceSize size;
} VkBufferCopy;

typedef struct {
    VkDeviceSize             bufferOffset;
    uint32_t                 bufferRowLength;
    uint32_t                 bufferImageHeight;
    VkImageSubresourceLayers imageSubresource;
    VkOffset3D               imageOffset;
    VkExtent3D               imageExtent;
} VkBufferImageCopy;

typedef struct {
    VkImageSubresourceLayers srcSubresource;
    VkOffset3D               srcOffset;
    VkImageSubresourceLayers dstSubresource;
    VkOffset3D               dstOffset;
    VkExtent3D               extent;
} VkImageCopy;

typedef struct {
    VkImageSubresourceLayers srcSubresource;
    VkOffset3D               srcOffsets[2];
    VkImageSubresourceLayers dstSubresource;
    VkOffset3D               dstOffsets[2];
} VkImageBlit;

typedef struct {
    PFN_vkGetInstanceProcAddr GetInstanceProcAddr;
    PFN_vkGetDeviceProcAddr   GetDeviceProcAddr;

    /* Global & Instance */
    VkResult (X3D_VKAPI_PTR *EnumerateInstanceExtensionProperties)(const char *, uint32_t *, VkExtensionProperties *);
    VkResult (X3D_VKAPI_PTR *EnumerateInstanceLayerProperties)(uint32_t *, VkLayerProperties *);
    VkResult (X3D_VKAPI_PTR *CreateInstance)(const VkInstanceCreateInfo *, const void *, VkInstance *);
    void     (X3D_VKAPI_PTR *DestroyInstance)(VkInstance, const void *);
    VkResult (X3D_VKAPI_PTR *EnumeratePhysicalDevices)(VkInstance, uint32_t *, VkPhysicalDevice *);
    void     (X3D_VKAPI_PTR *GetPhysicalDeviceProperties)(VkPhysicalDevice, VkPhysicalDeviceProperties *);
    void     (X3D_VKAPI_PTR *GetPhysicalDeviceFeatures)(VkPhysicalDevice, VkPhysicalDeviceFeatures *);
    void     (X3D_VKAPI_PTR *GetPhysicalDeviceFormatProperties)(VkPhysicalDevice, VkFormat, VkFormatProperties *);
    void     (X3D_VKAPI_PTR *GetPhysicalDeviceQueueFamilyProperties)(VkPhysicalDevice, uint32_t *, VkQueueFamilyProperties *);
    void     (X3D_VKAPI_PTR *GetPhysicalDeviceMemoryProperties)(VkPhysicalDevice, VkPhysicalDeviceMemoryProperties *);
    VkResult (X3D_VKAPI_PTR *EnumerateDeviceExtensionProperties)(VkPhysicalDevice, const char *, uint32_t *, VkExtensionProperties *);
    VkResult (X3D_VKAPI_PTR *CreateDevice)(VkPhysicalDevice, const VkDeviceCreateInfo *, const void *, VkDevice *);

    /* Device */
    void     (X3D_VKAPI_PTR *DestroyDevice)(VkDevice, const void *);
    void     (X3D_VKAPI_PTR *GetDeviceQueue)(VkDevice, uint32_t, uint32_t, VkQueue *);
    VkResult (X3D_VKAPI_PTR *DeviceWaitIdle)(VkDevice);
    VkResult (X3D_VKAPI_PTR *AllocateMemory)(VkDevice, const VkMemoryAllocateInfo *, const void *, VkDeviceMemory *);
    void     (X3D_VKAPI_PTR *FreeMemory)(VkDevice, VkDeviceMemory, const void *);
    VkResult (X3D_VKAPI_PTR *MapMemory)(VkDevice, VkDeviceMemory, VkDeviceSize, VkDeviceSize, VkFlags, void **);
    void     (X3D_VKAPI_PTR *UnmapMemory)(VkDevice, VkDeviceMemory);
    VkResult (X3D_VKAPI_PTR *GetMemoryFdKHR)(VkDevice, const VkMemoryGetFdInfoKHR *, int *);
    VkResult (X3D_VKAPI_PTR *CreateBuffer)(VkDevice, const VkBufferCreateInfo *, const void *, VkBuffer *);
    void     (X3D_VKAPI_PTR *DestroyBuffer)(VkDevice, VkBuffer, const void *);
    void     (X3D_VKAPI_PTR *GetBufferMemoryRequirements)(VkDevice, VkBuffer, VkMemoryRequirements *);
    VkResult (X3D_VKAPI_PTR *BindBufferMemory)(VkDevice, VkBuffer, VkDeviceMemory, VkDeviceSize);
    VkResult (X3D_VKAPI_PTR *CreateImage)(VkDevice, const VkImageCreateInfo *, const void *, VkImage *);
    void     (X3D_VKAPI_PTR *DestroyImage)(VkDevice, VkImage, const void *);
    void     (X3D_VKAPI_PTR *GetImageMemoryRequirements)(VkDevice, VkImage, VkMemoryRequirements *);
    VkResult (X3D_VKAPI_PTR *BindImageMemory)(VkDevice, VkImage, VkDeviceMemory, VkDeviceSize);
    VkResult (X3D_VKAPI_PTR *CreateImageView)(VkDevice, const VkImageViewCreateInfo *, const void *, VkImageView *);
    void     (X3D_VKAPI_PTR *DestroyImageView)(VkDevice, VkImageView, const void *);
    VkResult (X3D_VKAPI_PTR *CreateSampler)(VkDevice, const VkSamplerCreateInfo *, const void *, VkSampler *);
    void     (X3D_VKAPI_PTR *DestroySampler)(VkDevice, VkSampler, const void *);
    VkResult (X3D_VKAPI_PTR *CreateShaderModule)(VkDevice, const VkShaderModuleCreateInfo *, const void *, VkShaderModule *);
    void     (X3D_VKAPI_PTR *DestroyShaderModule)(VkDevice, VkShaderModule, const void *);
    VkResult (X3D_VKAPI_PTR *CreatePipelineCache)(VkDevice, const VkPipelineCacheCreateInfo *, const void *, VkPipelineCache *);
    void     (X3D_VKAPI_PTR *DestroyPipelineCache)(VkDevice, VkPipelineCache, const void *);
    VkResult (X3D_VKAPI_PTR *CreateRenderPass)(VkDevice, const VkRenderPassCreateInfo *, const void *, VkRenderPass *);
    void     (X3D_VKAPI_PTR *DestroyRenderPass)(VkDevice, VkRenderPass, const void *);
    VkResult (X3D_VKAPI_PTR *CreateFramebuffer)(VkDevice, const VkFramebufferCreateInfo *, const void *, VkFramebuffer *);
    void     (X3D_VKAPI_PTR *DestroyFramebuffer)(VkDevice, VkFramebuffer, const void *);
    VkResult (X3D_VKAPI_PTR *CreateDescriptorSetLayout)(VkDevice, const VkDescriptorSetLayoutCreateInfo *, const void *, VkDescriptorSetLayout *);
    void     (X3D_VKAPI_PTR *DestroyDescriptorSetLayout)(VkDevice, VkDescriptorSetLayout, const void *);
    VkResult (X3D_VKAPI_PTR *CreatePipelineLayout)(VkDevice, const VkPipelineLayoutCreateInfo *, const void *, VkPipelineLayout *);
    void     (X3D_VKAPI_PTR *DestroyPipelineLayout)(VkDevice, VkPipelineLayout, const void *);
    VkResult (X3D_VKAPI_PTR *CreateGraphicsPipelines)(VkDevice, VkPipelineCache, uint32_t, const VkGraphicsPipelineCreateInfo *, const void *, VkPipeline *);
    VkResult (X3D_VKAPI_PTR *CreateComputePipelines)(VkDevice, VkPipelineCache, uint32_t, const VkComputePipelineCreateInfo *, const void *, VkPipeline *);
    void     (X3D_VKAPI_PTR *DestroyPipeline)(VkDevice, VkPipeline, const void *);
    VkResult (X3D_VKAPI_PTR *CreateDescriptorPool)(VkDevice, const VkDescriptorPoolCreateInfo *, const void *, VkDescriptorPool *);
    void     (X3D_VKAPI_PTR *DestroyDescriptorPool)(VkDevice, VkDescriptorPool, const void *);
    VkResult (X3D_VKAPI_PTR *AllocateDescriptorSets)(VkDevice, const VkDescriptorSetAllocateInfo *, VkDescriptorSet *);
    void     (X3D_VKAPI_PTR *UpdateDescriptorSets)(VkDevice, uint32_t, const VkWriteDescriptorSet *, uint32_t, const void *);
    VkResult (X3D_VKAPI_PTR *ResetDescriptorPool)(VkDevice, VkDescriptorPool, VkFlags);
    VkResult (X3D_VKAPI_PTR *CreateCommandPool)(VkDevice, const VkCommandPoolCreateInfo *, const void *, VkCommandPool *);
    void     (X3D_VKAPI_PTR *DestroyCommandPool)(VkDevice, VkCommandPool, const void *);
    VkResult (X3D_VKAPI_PTR *AllocateCommandBuffers)(VkDevice, const VkCommandBufferAllocateInfo *, VkCommandBuffer *);
    VkResult (X3D_VKAPI_PTR *BeginCommandBuffer)(VkCommandBuffer, const VkCommandBufferBeginInfo *);
    VkResult (X3D_VKAPI_PTR *EndCommandBuffer)(VkCommandBuffer);
    VkResult (X3D_VKAPI_PTR *ResetCommandBuffer)(VkCommandBuffer, VkFlags);
    VkResult (X3D_VKAPI_PTR *CreateFence)(VkDevice, const VkFenceCreateInfo *, const void *, VkFence *);
    void     (X3D_VKAPI_PTR *DestroyFence)(VkDevice, VkFence, const void *);
    VkResult (X3D_VKAPI_PTR *WaitForFences)(VkDevice, uint32_t, const VkFence *, VkBool32, uint64_t);
    VkResult (X3D_VKAPI_PTR *ResetFences)(VkDevice, uint32_t, const VkFence *);
    VkResult (X3D_VKAPI_PTR *QueueSubmit)(VkQueue, uint32_t, const VkSubmitInfo *, VkFence);
    VkResult (X3D_VKAPI_PTR *QueueWaitIdle)(VkQueue);
    VkResult (X3D_VKAPI_PTR *CreateQueryPool)(VkDevice, const VkQueryPoolCreateInfo *, const void *, VkQueryPool *);
    void     (X3D_VKAPI_PTR *DestroyQueryPool)(VkDevice, VkQueryPool, const void *);
    VkResult (X3D_VKAPI_PTR *GetQueryPoolResults)(VkDevice, VkQueryPool, uint32_t, uint32_t, size_t, void *, VkDeviceSize, VkFlags);

    /* Commands */
    void     (X3D_VKAPI_PTR *CmdPipelineBarrier)(VkCommandBuffer, VkFlags, VkFlags, VkFlags,
                                                 uint32_t, const VkMemoryBarrier *,
                                                 uint32_t, const VkBufferMemoryBarrier *,
                                                 uint32_t, const VkImageMemoryBarrier *);
    void     (X3D_VKAPI_PTR *CmdCopyBuffer)(VkCommandBuffer, VkBuffer, VkBuffer, uint32_t, const VkBufferCopy *);
    void     (X3D_VKAPI_PTR *CmdCopyImage)(VkCommandBuffer, VkImage, VkImageLayout, VkImage, VkImageLayout, uint32_t, const VkImageCopy *);
    void     (X3D_VKAPI_PTR *CmdBlitImage)(VkCommandBuffer, VkImage, VkImageLayout, VkImage, VkImageLayout, uint32_t, const VkImageBlit *, VkFilter);
    void     (X3D_VKAPI_PTR *CmdCopyBufferToImage)(VkCommandBuffer, VkBuffer, VkImage, VkImageLayout, uint32_t, const VkBufferImageCopy *);
    void     (X3D_VKAPI_PTR *CmdCopyImageToBuffer)(VkCommandBuffer, VkImage, VkImageLayout, VkBuffer, uint32_t, const VkBufferImageCopy *);
    void     (X3D_VKAPI_PTR *CmdBeginRenderPass)(VkCommandBuffer, const VkRenderPassBeginInfo *, VkSubpassContents);
    void     (X3D_VKAPI_PTR *CmdEndRenderPass)(VkCommandBuffer);
    void     (X3D_VKAPI_PTR *CmdBindPipeline)(VkCommandBuffer, VkPipelineBindPoint, VkPipeline);
    void     (X3D_VKAPI_PTR *CmdSetViewport)(VkCommandBuffer, uint32_t, uint32_t, const VkViewport *);
    void     (X3D_VKAPI_PTR *CmdSetScissor)(VkCommandBuffer, uint32_t, uint32_t, const VkRect2D *);
    void     (X3D_VKAPI_PTR *CmdSetBlendConstants)(VkCommandBuffer, const float[4]);
    void     (X3D_VKAPI_PTR *CmdSetStencilReference)(VkCommandBuffer, VkFlags, uint32_t);
    void     (X3D_VKAPI_PTR *CmdBindVertexBuffers)(VkCommandBuffer, uint32_t, uint32_t, const VkBuffer *, const VkDeviceSize *);
    void     (X3D_VKAPI_PTR *CmdBindIndexBuffer)(VkCommandBuffer, VkBuffer, VkDeviceSize, VkIndexType);
    void     (X3D_VKAPI_PTR *CmdBindDescriptorSets)(VkCommandBuffer, VkPipelineBindPoint, VkPipelineLayout,
                                                    uint32_t, uint32_t, const VkDescriptorSet *, uint32_t, const uint32_t *);
    void     (X3D_VKAPI_PTR *CmdDraw)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, uint32_t);
    void     (X3D_VKAPI_PTR *CmdDrawIndexed)(VkCommandBuffer, uint32_t, uint32_t, uint32_t, int32_t, uint32_t);
    void     (X3D_VKAPI_PTR *CmdDispatch)(VkCommandBuffer, uint32_t, uint32_t, uint32_t);
    void     (X3D_VKAPI_PTR *CmdResetQueryPool)(VkCommandBuffer, VkQueryPool, uint32_t, uint32_t);
    void     (X3D_VKAPI_PTR *CmdBeginQuery)(VkCommandBuffer, VkQueryPool, uint32_t, VkFlags);
    void     (X3D_VKAPI_PTR *CmdEndQuery)(VkCommandBuffer, VkQueryPool, uint32_t);
    void     (X3D_VKAPI_PTR *CmdWriteTimestamp)(VkCommandBuffer, VkFlags, VkQueryPool, uint32_t);
} X3dVkProcs;

#ifdef __cplusplus
}
#endif

#endif /* XUPER3D_VULKAN_DEFS_H */
