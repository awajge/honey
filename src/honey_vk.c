#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR
#define VOLK_IMPLEMENTATION
#define WIN32_LEAN_AND_MEAN

#ifndef NDEBUG
    #define HNY_VALIDATION
#endif

#include "honey_vk.h"
#include "internal.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <cglm/cglm.h>
#include <windows.h>
#include <vulkan/vulkan.h>
#include <Volk/volk.h>

#define HNY_VK_API_VER      VK_API_VERSION_1_3
#define HNY_ENGINE_VER      VK_MAKE_API_VERSION(0, 0, 1, 0)
#define HNY_ENGINE_NAME     "Honey_VK"

static const char* const required_extensions[] = {
#ifdef HNY_VALIDATION
    VK_EXT_DEBUG_UTILS_EXTENSION_NAME,
#endif
    VK_KHR_SURFACE_EXTENSION_NAME,
    VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
};
static const u32 required_extension_count = sizeof required_extensions / sizeof *required_extensions;

static const char* const required_device_extensions[] = {
    VK_KHR_SWAPCHAIN_EXTENSION_NAME
};
static const u32 required_device_extension_count = sizeof required_device_extensions / sizeof *required_device_extensions;

static const VkFlags required_queue_family_flags = (
    VK_QUEUE_GRAPHICS_BIT
);

static const VkImageUsageFlags required_image_usage_flags = (
    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
);

// dynamic states are become variables required to be defined @ draw time (rest are baked)
static const VkDynamicState pipeline_dynamic_states[] = {
    VK_DYNAMIC_STATE_VIEWPORT,
    VK_DYNAMIC_STATE_SCISSOR
};
static const u32 pipeline_dynamic_state_count = sizeof pipeline_dynamic_states / sizeof *pipeline_dynamic_states;
static VkPipelineDynamicStateCreateInfo pipeline_dynamic_state_create_info;

#ifdef HNY_VALIDATION
static const char* const required_layers[] = {
    "VK_LAYER_KHRONOS_validation"
};
static const u32 required_layer_count = sizeof required_layers / sizeof *required_layers;

static const VkDebugUtilsMessageSeverityFlagsEXT debug_utils_message_severity_flags = (
    // VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
    // VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
    VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
    VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT
);

static const VkDebugUtilsMessageTypeFlagsEXT debug_utils_message_type_flags = (
    VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
    VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
    VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT |
    VK_DEBUG_UTILS_MESSAGE_TYPE_DEVICE_ADDRESS_BINDING_BIT_EXT
);

static VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(
    VkDebugUtilsMessageSeverityFlagBitsEXT severity,
    VkDebugUtilsMessageTypeFlagsEXT type,
    const VkDebugUtilsMessengerCallbackDataEXT* callback_data,
    void* user_data
) {
    (void) user_data;
    printf("[Honey_VK] Severity: %d | Type: %d | Message: %s\n", severity, type, callback_data->pMessage);
    return VK_FALSE;    // don't abort the operation that triggered the callback
}

static VkDebugUtilsMessengerCreateInfoEXT debug_utils_messenger_create_info;
#endif

// ========== helpers ========== //
static inline u32 clamp_u32(u32 val, u32 hi, u32 lo) {
    return val < lo ? lo : val > hi ? hi : val;
}

static inline hny_processor_type_t switch_processor_type(VkPhysicalDeviceType type) {
    switch (type) {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:      return HNY_PROCESSOR_TYPE_DISCRETE_GPU;
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:    return HNY_PROCESSOR_TYPE_INTEGRATED_GPU;
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:       return HNY_PROCESSOR_TYPE_VIRTUAL_GPU;
        case VK_PHYSICAL_DEVICE_TYPE_CPU:               return HNY_PROCESSOR_TYPE_CPU;
        default:                                        return HNY_PROCESSOR_TYPE_OTHER;
    }
}

static inline u32* read_shader(const char* path, size_t* out) {
    FILE* file = fopen(path, "rb");
    if (!file)
        return NULL;

    u32* code = NULL;
    long size = 0;

    if (fseek(file, 0, SEEK_END))
        return fclose(file), NULL;
    size = ftell(file);
    if (size <= 0 || (size_t) size % sizeof(u32))
        return fclose(file), NULL;
    rewind(file);

    code = malloc((size_t) size);
    if (!code)
        return fclose(file), NULL;

    if (fread(code, 1, (size_t) size, file) != (size_t) size)
        return free(code), fclose(file), NULL;
    fclose(file);
    
    if (code[0] != 0x07230203)
        return free(code), NULL;

    return *out = (size_t) size, code;
}

static inline VkStencilOp hny2vk_stencil_op(hny_stencil_op_t stencil_op) {
    switch (stencil_op) {
        case HNY_STENCIL_OP_KEEP:                   return VK_STENCIL_OP_KEEP;                
        case HNY_STENCIL_OP_ZERO:                   return VK_STENCIL_OP_ZERO;                
        case HNY_STENCIL_OP_REPLACE:                return VK_STENCIL_OP_REPLACE;             
        case HNY_STENCIL_OP_INCREMENT_AND_CLAMP:    return VK_STENCIL_OP_INCREMENT_AND_CLAMP; 
        case HNY_STENCIL_OP_DECREMENT_AND_CLAMP:    return VK_STENCIL_OP_DECREMENT_AND_CLAMP; 
        case HNY_STENCIL_OP_INVERT:                 return VK_STENCIL_OP_INVERT;              
        case HNY_STENCIL_OP_INCREMENT_AND_WRAP:     return VK_STENCIL_OP_INCREMENT_AND_WRAP;  
        case HNY_STENCIL_OP_DECREMENT_AND_WRAP:     return VK_STENCIL_OP_DECREMENT_AND_WRAP;  
        default:                                    return VK_STENCIL_OP_MAX_ENUM;            
    }
}

static inline VkCompareOp hny2vk_compare_op(hny_compare_op_t compare_op) {
    switch (compare_op) {
        case HNY_COMPARE_OP_NEVER:              return VK_COMPARE_OP_NEVER;
        case HNY_COMPARE_OP_LESS:               return VK_COMPARE_OP_LESS;
        case HNY_COMPARE_OP_EQUAL:              return VK_COMPARE_OP_EQUAL;
        case HNY_COMPARE_OP_LESS_OR_EQUAL:      return VK_COMPARE_OP_LESS_OR_EQUAL;
        case HNY_COMPARE_OP_GREATER:            return VK_COMPARE_OP_GREATER;
        case HNY_COMPARE_OP_NOT_EQUAL:          return VK_COMPARE_OP_NOT_EQUAL;
        case HNY_COMPARE_OP_GREATER_OR_EQUAL:   return VK_COMPARE_OP_GREATER_OR_EQUAL;
        case HNY_COMPARE_OP_ALWAYS:             return VK_COMPARE_OP_ALWAYS;
        default:                                return VK_COMPARE_OP_MAX_ENUM;
    }
}

static inline VkPolygonMode hny2vk_polygon_mode(hny_polygon_mode_t polygon_mode) {
    switch (polygon_mode) {
        case HNY_POLYGON_MODE_FILL:     return VK_POLYGON_MODE_FILL; 
        case HNY_POLYGON_MODE_LINE:     return VK_POLYGON_MODE_LINE; 
        case HNY_POLYGON_MODE_POINT:    return VK_POLYGON_MODE_POINT;
        default:                        return VK_POLYGON_MODE_MAX_ENUM;
    }
}

static inline VkCullModeFlagBits hny2vk_cull_mode(hny_cull_mode_t cull_mode) {
    switch (cull_mode) {
        case HNY_CULL_MODE_NONE:    return VK_CULL_MODE_NONE;          
        case HNY_CULL_MODE_FRONT:   return VK_CULL_MODE_FRONT_BIT;     
        case HNY_CULL_MODE_BACK:    return VK_CULL_MODE_BACK_BIT;      
        case HNY_CULL_MODE_ALL:     return VK_CULL_MODE_FRONT_AND_BACK;
        default:                    return VK_CULL_MODE_FLAG_BITS_MAX_ENUM;
    }
}

static inline VkFrontFace hny2vk_front_face(hny_front_face_t front_face) {
    switch (front_face) {
        case HNY_FRONT_FACE_COUNTER_CLOCKWISE:  return VK_FRONT_FACE_COUNTER_CLOCKWISE;
        case HNY_FRONT_FACE_CLOCKWISE:          return VK_FRONT_FACE_CLOCKWISE;
        default:                                return VK_FRONT_FACE_MAX_ENUM;
    }
}

static inline VkSampleCountFlagBits hny2vk_sample_count(hny_sample_count_t sample_count) {
    switch (sample_count) {
        case HNY_SAMPLE_COUNT_1:    return VK_SAMPLE_COUNT_1_BIT; 
        case HNY_SAMPLE_COUNT_2:    return VK_SAMPLE_COUNT_2_BIT; 
        case HNY_SAMPLE_COUNT_4:    return VK_SAMPLE_COUNT_4_BIT; 
        case HNY_SAMPLE_COUNT_8:    return VK_SAMPLE_COUNT_8_BIT; 
        case HNY_SAMPLE_COUNT_16:   return VK_SAMPLE_COUNT_16_BIT;
        case HNY_SAMPLE_COUNT_32:   return VK_SAMPLE_COUNT_32_BIT;
        case HNY_SAMPLE_COUNT_64:   return VK_SAMPLE_COUNT_64_BIT;
        default:                    return VK_SAMPLE_COUNT_FLAG_BITS_MAX_ENUM;
    }
}

static inline VkShaderStageFlagBits hny2vk_shader_stage(hny_shader_stage_t shader_stage) {
    switch(shader_stage) {
        case HNY_SHADER_STAGE_VERTEX:   return VK_SHADER_STAGE_VERTEX_BIT;
        case HNY_SHADER_STAGE_FRAGMENT: return VK_SHADER_STAGE_FRAGMENT_BIT;
        default:                        return VK_SHADER_STAGE_FLAG_BITS_MAX_ENUM;
    }
}

static inline VkVertexInputRate hny2vk_vertex_input_rate(hny_vertex_input_rate_t vertex_input_rate) {
    switch (vertex_input_rate) {
        case HNY_VERTEX_INPUT_RATE_VERTEX:      return VK_VERTEX_INPUT_RATE_VERTEX;
        case HNY_VERTEX_INPUT_RATE_INSTANCE:    return VK_VERTEX_INPUT_RATE_INSTANCE;
        default:                                return VK_VERTEX_INPUT_RATE_MAX_ENUM;
    }
}

static inline VkFormat hny2vk_vertex_buffer_format(hny_format_t format) {
    switch (format) {
        case HNY_FORMAT_R8_UNORM:                   return VK_FORMAT_R8_UNORM;                
        case HNY_FORMAT_R8_SNORM:                   return VK_FORMAT_R8_SNORM;                
        case HNY_FORMAT_R8_UINT:                    return VK_FORMAT_R8_UINT;                 
        case HNY_FORMAT_R8_SINT:                    return VK_FORMAT_R8_SINT;                 
        case HNY_FORMAT_R8G8_UNORM:                 return VK_FORMAT_R8G8_UNORM;              
        case HNY_FORMAT_R8G8_SNORM:                 return VK_FORMAT_R8G8_SNORM;              
        case HNY_FORMAT_R8G8_UINT:                  return VK_FORMAT_R8G8_UINT;               
        case HNY_FORMAT_R8G8_SINT:                  return VK_FORMAT_R8G8_SINT;               
        case HNY_FORMAT_R8G8B8A8_UNORM:             return VK_FORMAT_R8G8B8A8_UNORM;          
        case HNY_FORMAT_R8G8B8A8_SNORM:             return VK_FORMAT_R8G8B8A8_SNORM;          
        case HNY_FORMAT_R8G8B8A8_UINT:              return VK_FORMAT_R8G8B8A8_UINT;           
        case HNY_FORMAT_R8G8B8A8_SINT:              return VK_FORMAT_R8G8B8A8_SINT;           
        case HNY_FORMAT_B8G8R8A8_UNORM:             return VK_FORMAT_B8G8R8A8_UNORM;          
        case HNY_FORMAT_A8B8G8R8_UNORM_PACK32:      return VK_FORMAT_A8B8G8R8_UNORM_PACK32;   
        case HNY_FORMAT_A8B8G8R8_SNORM_PACK32:      return VK_FORMAT_A8B8G8R8_SNORM_PACK32;   
        case HNY_FORMAT_A8B8G8R8_UINT_PACK32:       return VK_FORMAT_A8B8G8R8_UINT_PACK32;    
        case HNY_FORMAT_A8B8G8R8_SINT_PACK32:       return VK_FORMAT_A8B8G8R8_SINT_PACK32;    
        case HNY_FORMAT_A2B10G10R10_UNORM_PACK32:   return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
        case HNY_FORMAT_R16_UNORM:                  return VK_FORMAT_R16_UNORM;               
        case HNY_FORMAT_R16_SNORM:                  return VK_FORMAT_R16_SNORM;               
        case HNY_FORMAT_R16_UINT:                   return VK_FORMAT_R16_UINT;                
        case HNY_FORMAT_R16_SINT:                   return VK_FORMAT_R16_SINT;                
        case HNY_FORMAT_R16_SFLOAT:                 return VK_FORMAT_R16_SFLOAT;              
        case HNY_FORMAT_R16G16_UNORM:               return VK_FORMAT_R16G16_UNORM;            
        case HNY_FORMAT_R16G16_SNORM:               return VK_FORMAT_R16G16_SNORM;            
        case HNY_FORMAT_R16G16_UINT:                return VK_FORMAT_R16G16_UINT;             
        case HNY_FORMAT_R16G16_SINT:                return VK_FORMAT_R16G16_SINT;             
        case HNY_FORMAT_R16G16_SFLOAT:              return VK_FORMAT_R16G16_SFLOAT;           
        case HNY_FORMAT_R16G16B16A16_UNORM:         return VK_FORMAT_R16G16B16A16_UNORM;      
        case HNY_FORMAT_R16G16B16A16_SNORM:         return VK_FORMAT_R16G16B16A16_SNORM;      
        case HNY_FORMAT_R16G16B16A16_UINT:          return VK_FORMAT_R16G16B16A16_UINT;       
        case HNY_FORMAT_R16G16B16A16_SINT:          return VK_FORMAT_R16G16B16A16_SINT;       
        case HNY_FORMAT_R16G16B16A16_SFLOAT:        return VK_FORMAT_R16G16B16A16_SFLOAT;     
        case HNY_FORMAT_R32_UINT:                   return VK_FORMAT_R32_UINT;                
        case HNY_FORMAT_R32_SINT:                   return VK_FORMAT_R32_SINT;                
        case HNY_FORMAT_R32_SFLOAT:                 return VK_FORMAT_R32_SFLOAT;              
        case HNY_FORMAT_R32G32_UINT:                return VK_FORMAT_R32G32_UINT;             
        case HNY_FORMAT_R32G32_SINT:                return VK_FORMAT_R32G32_SINT;             
        case HNY_FORMAT_R32G32_SFLOAT:              return VK_FORMAT_R32G32_SFLOAT;           
        case HNY_FORMAT_R32G32B32_UINT:             return VK_FORMAT_R32G32B32_UINT;          
        case HNY_FORMAT_R32G32B32_SINT:             return VK_FORMAT_R32G32B32_SINT;          
        case HNY_FORMAT_R32G32B32_SFLOAT:           return VK_FORMAT_R32G32B32_SFLOAT;        
        case HNY_FORMAT_R32G32B32A32_UINT:          return VK_FORMAT_R32G32B32A32_UINT;       
        case HNY_FORMAT_R32G32B32A32_SINT:          return VK_FORMAT_R32G32B32A32_SINT;       
        case HNY_FORMAT_R32G32B32A32_SFLOAT:        return VK_FORMAT_R32G32B32A32_SFLOAT;     
        default:                                    return VK_FORMAT_MAX_ENUM;
    }
}

static inline VkPrimitiveTopology hny2vk_primitive_topology(hny_primitive_topology_t primitive_topology) {
    switch (primitive_topology) {
        case HNY_PRIMITIVE_TOPOLOGY_POINT_LIST:     return VK_PRIMITIVE_TOPOLOGY_POINT_LIST;    
        case HNY_PRIMITIVE_TOPOLOGY_LINE_LIST:      return VK_PRIMITIVE_TOPOLOGY_LINE_LIST;     
        case HNY_PRIMITIVE_TOPOLOGY_LINE_STRIP:     return VK_PRIMITIVE_TOPOLOGY_LINE_STRIP;    
        case HNY_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST:  return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST; 
        case HNY_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP: return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP;
        case HNY_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN:   return VK_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN;  
        default:                                    return VK_PRIMITIVE_TOPOLOGY_MAX_ENUM;
    }
}

static inline VkBlendFactor hny2vk_blend_factor(hny_blend_factor_t blend_factor) {
    switch (blend_factor) {
        case HNY_BLEND_FACTOR_ZERO:                     return VK_BLEND_FACTOR_ZERO;
        case HNY_BLEND_FACTOR_ONE:                      return VK_BLEND_FACTOR_ONE;
        case HNY_BLEND_FACTOR_SRC_COLOR:                return VK_BLEND_FACTOR_SRC_COLOR;
        case HNY_BLEND_FACTOR_ONE_MINUS_SRC_COLOR:      return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
        case HNY_BLEND_FACTOR_DST_COLOR:                return VK_BLEND_FACTOR_DST_COLOR;
        case HNY_BLEND_FACTOR_ONE_MINUS_DST_COLOR:      return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
        case HNY_BLEND_FACTOR_SRC_ALPHA:                return VK_BLEND_FACTOR_SRC_ALPHA;
        case HNY_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA:      return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        case HNY_BLEND_FACTOR_DST_ALPHA:                return VK_BLEND_FACTOR_DST_ALPHA;
        case HNY_BLEND_FACTOR_ONE_MINUS_DST_ALPHA:      return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
        case HNY_BLEND_FACTOR_CONSTANT_COLOR:           return VK_BLEND_FACTOR_CONSTANT_COLOR;
        case HNY_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_COLOR;
        case HNY_BLEND_FACTOR_CONSTANT_ALPHA:           return VK_BLEND_FACTOR_CONSTANT_ALPHA;
        case HNY_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_CONSTANT_ALPHA;
        case HNY_BLEND_FACTOR_SRC_ALPHA_SATURATE:       return VK_BLEND_FACTOR_SRC_ALPHA_SATURATE;
        case HNY_BLEND_FACTOR_SRC1_COLOR:               return VK_BLEND_FACTOR_SRC1_COLOR;
        case HNY_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR:     return VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR;
        case HNY_BLEND_FACTOR_SRC1_ALPHA:               return VK_BLEND_FACTOR_SRC1_ALPHA;
        case HNY_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA:     return VK_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA;
        default:                                        return VK_BLEND_FACTOR_MAX_ENUM;
    }
}

static inline VkBlendOp hny2vk_blend_op(hny_blend_op_t blend_op) {
    switch (blend_op) {
        case HNY_BLEND_OP_ADD:              return VK_BLEND_OP_ADD;
        case HNY_BLEND_OP_SUBTRACT:         return VK_BLEND_OP_SUBTRACT;
        case HNY_BLEND_OP_REVERSE_SUBTRACT: return VK_BLEND_OP_REVERSE_SUBTRACT;
        case HNY_BLEND_OP_MIN:              return VK_BLEND_OP_MIN;
        case HNY_BLEND_OP_MAX:              return VK_BLEND_OP_MAX;
        default:                            return VK_BLEND_OP_MAX_ENUM;
    }
}

static inline VkColorComponentFlags hny2vk_color_component_flags(hny_color_component_flags_t color_component_flags) {
    VkColorComponentFlags result = 0;
    if (color_component_flags & HNY_COLOR_COMPONENT_R_BIT) result |= VK_COLOR_COMPONENT_R_BIT;
    if (color_component_flags & HNY_COLOR_COMPONENT_G_BIT) result |= VK_COLOR_COMPONENT_G_BIT;
    if (color_component_flags & HNY_COLOR_COMPONENT_B_BIT) result |= VK_COLOR_COMPONENT_B_BIT;
    if (color_component_flags & HNY_COLOR_COMPONENT_A_BIT) result |= VK_COLOR_COMPONENT_A_BIT;
    return result;  
}

static inline VkLogicOp hny2vk_logic_op(hny_logic_op_t logic_op) {
    switch(logic_op) {
        case HNY_LOGIC_OP_CLEAR:            return VK_LOGIC_OP_CLEAR;
        case HNY_LOGIC_OP_AND:              return VK_LOGIC_OP_AND;
        case HNY_LOGIC_OP_AND_REVERSE:      return VK_LOGIC_OP_AND_REVERSE;
        case HNY_LOGIC_OP_COPY:             return VK_LOGIC_OP_COPY;
        case HNY_LOGIC_OP_AND_INVERTED:     return VK_LOGIC_OP_AND_INVERTED;
        case HNY_LOGIC_OP_NO_OP:            return VK_LOGIC_OP_NO_OP;
        case HNY_LOGIC_OP_XOR:              return VK_LOGIC_OP_XOR;
        case HNY_LOGIC_OP_OR:               return VK_LOGIC_OP_OR;
        case HNY_LOGIC_OP_NOR:              return VK_LOGIC_OP_NOR;
        case HNY_LOGIC_OP_EQUIVALENT:       return VK_LOGIC_OP_EQUIVALENT;
        case HNY_LOGIC_OP_INVERT:           return VK_LOGIC_OP_INVERT;
        case HNY_LOGIC_OP_OR_REVERSE:       return VK_LOGIC_OP_OR_REVERSE;
        case HNY_LOGIC_OP_COPY_INVERTED:    return VK_LOGIC_OP_COPY_INVERTED;
        case HNY_LOGIC_OP_OR_INVERTED:      return VK_LOGIC_OP_OR_INVERTED;
        case HNY_LOGIC_OP_NAND:             return VK_LOGIC_OP_NAND;
        case HNY_LOGIC_OP_SET:              return VK_LOGIC_OP_SET;
        default:                            return VK_LOGIC_OP_MAX_ENUM;
    }
}

static inline VkFormat hny2vk_color_attachement_format(hny_format_t format) {
    switch (format) {
        case HNY_FORMAT_R5G6B5_UNORM_PACK16:        return VK_FORMAT_R5G6B5_UNORM_PACK16;
        case HNY_FORMAT_A1R5G5B5_UNORM_PACK16:      return VK_FORMAT_A1R5G5B5_UNORM_PACK16;
        case HNY_FORMAT_R8_UNORM:                   return VK_FORMAT_R8_UNORM;
        case HNY_FORMAT_R8_UINT:                    return VK_FORMAT_R8_UINT;
        case HNY_FORMAT_R8_SINT:                    return VK_FORMAT_R8_SINT;
        case HNY_FORMAT_R8G8_UNORM:                 return VK_FORMAT_R8G8_UNORM;
        case HNY_FORMAT_R8G8_UINT:                  return VK_FORMAT_R8G8_UINT;
        case HNY_FORMAT_R8G8_SINT:                  return VK_FORMAT_R8G8_SINT;
        case HNY_FORMAT_R8G8B8A8_UNORM:             return VK_FORMAT_R8G8B8A8_UNORM;
        case HNY_FORMAT_R8G8B8A8_UINT:              return VK_FORMAT_R8G8B8A8_UINT;
        case HNY_FORMAT_R8G8B8A8_SINT:              return VK_FORMAT_R8G8B8A8_SINT;
        case HNY_FORMAT_R8G8B8A8_SRGB:              return VK_FORMAT_R8G8B8A8_SRGB;
        case HNY_FORMAT_B8G8R8A8_SRGB:              return VK_FORMAT_B8G8R8A8_SRGB;
        case HNY_FORMAT_A8B8G8R8_UNORM_PACK32:      return VK_FORMAT_A8B8G8R8_UNORM_PACK32;
        case HNY_FORMAT_A8B8G8R8_UINT_PACK32:       return VK_FORMAT_A8B8G8R8_UINT_PACK32;
        case HNY_FORMAT_A8B8G8R8_SINT_PACK32:       return VK_FORMAT_A8B8G8R8_SINT_PACK32;
        case HNY_FORMAT_A8B8G8R8_SRGB_PACK32:       return VK_FORMAT_A8B8G8R8_SRGB_PACK32;
        case HNY_FORMAT_A2B10G10R10_UNORM_PACK32:   return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
        case HNY_FORMAT_A2B10G10R10_UINT_PACK32:    return VK_FORMAT_A2B10G10R10_UINT_PACK32;
        case HNY_FORMAT_R16_UINT:                   return VK_FORMAT_R16_UINT;
        case HNY_FORMAT_R16_SINT:                   return VK_FORMAT_R16_SINT;
        case HNY_FORMAT_R16_SFLOAT:                 return VK_FORMAT_R16_SFLOAT;
        case HNY_FORMAT_R16G16_UINT:                return VK_FORMAT_R16G16_UINT;
        case HNY_FORMAT_R16G16_SINT:                return VK_FORMAT_R16G16_SINT;
        case HNY_FORMAT_R16G16_SFLOAT:              return VK_FORMAT_R16G16_SFLOAT;
        case HNY_FORMAT_R16G16B16A16_UINT:          return VK_FORMAT_R16G16B16A16_UINT;
        case HNY_FORMAT_R16G16B16A16_SINT:          return VK_FORMAT_R16G16B16A16_SINT;
        case HNY_FORMAT_R16G16B16A16_SFLOAT:        return VK_FORMAT_R16G16B16A16_SFLOAT;
        case HNY_FORMAT_R32_UINT:                   return VK_FORMAT_R32_UINT;
        case HNY_FORMAT_R32_SINT:                   return VK_FORMAT_R32_SINT;
        case HNY_FORMAT_R32_SFLOAT:                 return VK_FORMAT_R32_SFLOAT;
        case HNY_FORMAT_R32G32_UINT:                return VK_FORMAT_R32G32_UINT;
        case HNY_FORMAT_R32G32_SINT:                return VK_FORMAT_R32G32_SINT;
        case HNY_FORMAT_R32G32_SFLOAT:              return VK_FORMAT_R32G32_SFLOAT;
        case HNY_FORMAT_R32G32B32A32_UINT:          return VK_FORMAT_R32G32B32A32_UINT;
        case HNY_FORMAT_R32G32B32A32_SINT:          return VK_FORMAT_R32G32B32A32_SINT;
        case HNY_FORMAT_R32G32B32A32_SFLOAT:        return VK_FORMAT_R32G32B32A32_SFLOAT;
        default:                                    return VK_FORMAT_MAX_ENUM;
    }
}

static inline VkFormat hny2vk_depth_stencil_format(hny_format_t format) {
    switch (format) {
        case HNY_FORMAT_D16_UNORM:              return VK_FORMAT_D16_UNORM;
        case HNY_FORMAT_X8_D24_UNORM_PACK32:    return VK_FORMAT_X8_D24_UNORM_PACK32;
        case HNY_FORMAT_D32_SFLOAT:             return VK_FORMAT_D32_SFLOAT;
        case HNY_FORMAT_D24_UNORM_S8_UINT:      return VK_FORMAT_D24_UNORM_S8_UINT;
        case HNY_FORMAT_D32_SFLOAT_S8_UINT:     return VK_FORMAT_D32_SFLOAT_S8_UINT;
        default:                                return VK_FORMAT_MAX_ENUM;
    }
}

// ========== hny_instance_t (VkInstance, VolkInstanceTable) ========== //
struct hny_instance_t {
    VkInstance                  vk_instance;
#ifdef HNY_VALIDATION
    VkDebugUtilsMessengerEXT    vk_debug_utils_messenger;
#endif
    struct VolkInstanceTable    vk_instance_table;
};

hny_instance_t* hny_instance_create(const char* name, uint32_t variant, uint32_t major, uint32_t minor, uint32_t patch) {
    if (!name)  return NULL;

    bool fail       = true;
    VkResult result = VK_SUCCESS;

#ifdef HNY_VALIDATION
    VkLayerProperties* layer_properties         = NULL;
    u32 layer_property_count                    = 0;
#endif
    VkExtensionProperties* extension_properties = NULL;
    u32 extension_property_count                = 0;

    hny_instance_t* hny_instance = calloc(1, sizeof *hny_instance);
    if (!hny_instance)
        return NULL;
    
    // ===== verify all instance validation layers
#ifdef HNY_VALIDATION
    result = vkEnumerateInstanceLayerProperties(&layer_property_count, NULL);
    if (result != VK_SUCCESS)
        goto cleanup;
    if (layer_property_count) {
        layer_properties = malloc(layer_property_count * sizeof *layer_properties);
        if (!layer_properties)
            goto cleanup;
        result = vkEnumerateInstanceLayerProperties(&layer_property_count, layer_properties);
        if (result != VK_SUCCESS)
            goto cleanup;
    }
    for (u32 i = 0; i < required_layer_count; ++i) {
        for (u32 j = 0; j < layer_property_count; ++j)
            if (!strcmp(layer_properties[j].layerName, required_layers[i]))
                goto validation_layer_found;
        goto cleanup;
        validation_layer_found:;
    }
#endif
    
    // ===== verify all instance extensions    
    result = vkEnumerateInstanceExtensionProperties(NULL, &extension_property_count, NULL);
    if (result != VK_SUCCESS)
        goto cleanup;
    if (extension_property_count) {
        extension_properties = malloc(extension_property_count * sizeof *extension_properties);
        if (!extension_properties)
            goto cleanup;
        result = vkEnumerateInstanceExtensionProperties(NULL, &extension_property_count, extension_properties);
        if (result != VK_SUCCESS)
            goto cleanup;
    }
    for (u32 i = 0; i < required_extension_count; ++i) {
        for (u32 j = 0; j < extension_property_count; ++j)
            if (!strcmp(extension_properties[j].extensionName, required_extensions[i]))
                goto extension_found;
        goto cleanup;
        extension_found:;
    }
    
    // ===== application info
    const VkApplicationInfo app_info = {
        .sType              = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pNext              = NULL,
        .pApplicationName   = name,
        .applicationVersion = VK_MAKE_API_VERSION(variant, major, minor, patch),
        .pEngineName        = HNY_ENGINE_NAME,
        .engineVersion      = HNY_ENGINE_VER,
        .apiVersion         = HNY_VK_API_VER
    };

    // ===== instance create info
    VkInstanceCreateInfo create_info = {
        .sType                      = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pNext                      = NULL,
        .flags                      = 0,
        .pApplicationInfo           = &app_info,
#ifdef HNY_VALIDATION
        .enabledLayerCount          = required_layer_count,
        .ppEnabledLayerNames        = required_layers,
#endif
        .enabledExtensionCount      = required_extension_count,
        .ppEnabledExtensionNames    = required_extensions
    };
    
    result = vkCreateInstance(&create_info, NULL, &hny_instance->vk_instance);
    if (result != VK_SUCCESS)
        goto cleanup;

    volkLoadInstanceTable(&hny_instance->vk_instance_table, hny_instance->vk_instance);

    // ===== bind debug callback to instance
#ifdef HNY_VALIDATION
    result = hny_instance->vk_instance_table.vkCreateDebugUtilsMessengerEXT(
        hny_instance->vk_instance,
        &debug_utils_messenger_create_info,
        NULL,
        &hny_instance->vk_debug_utils_messenger
    );
    if (result != VK_SUCCESS)
        goto cleanup;
#endif

    fail = false;
    cleanup:
#ifdef HNY_VALIDATION
        free(layer_properties);
#endif
        free(extension_properties);
        if (fail) {
#ifdef HNY_VALIDATION
            if (hny_instance->vk_debug_utils_messenger) {
                hny_instance->vk_instance_table.vkDestroyDebugUtilsMessengerEXT(
                    hny_instance->vk_instance,
                    hny_instance->vk_debug_utils_messenger,
                    NULL
                );
            }
#endif
            if (hny_instance->vk_instance)
                hny_instance->vk_instance_table.vkDestroyInstance(hny_instance->vk_instance, NULL);
            free(hny_instance);
        }
        return fail ? NULL : hny_instance;
}

void hny_instance_destroy(hny_instance_t* instance) {
    if (instance) {
#ifdef HNY_VALIDATION
        instance->vk_instance_table.vkDestroyDebugUtilsMessengerEXT(
            instance->vk_instance,
            instance->vk_debug_utils_messenger,
            NULL
        );
#endif
        instance->vk_instance_table.vkDestroyInstance(instance->vk_instance, NULL);
        free(instance);
    }
}

// ========== hny_device_t (VkPhysicalDevice, VkDevice, VkQueue, VolkDeviceTable) ========== //
typedef struct hny_device_feature_cache_t {
    bool depth_clamp;
    bool fill_mode_nonsolid;
    bool depth_bias_clamp;
    bool wide_lines;
    bool sample_shading;
    bool alpha_to_one;
    bool depth_bounds_test;
    bool multi_viewport;
    bool dual_src_blend;
    bool logic_op;
    bool independent_blend;
} hny_device_feature_cache_t;

struct hny_device_t {
    const hny_instance_t*       instance;
    hny_device_feature_cache_t  feature_cache;
    VkPhysicalDevice            vk_physical_device;
    VkPhysicalDeviceProperties2 vk_physical_device_properties;
    VkDevice                    vk_device;
    VkQueue                     vk_queue;
    u32                         queue_family_index;
    struct VolkDeviceTable      vk_device_table;
};

hny_device_t* hny_device_create(const hny_instance_t* instance, hny_processor_type_t pref) {
    if (!instance)
        return NULL;

    bool fail       = true;        
    VkResult result = VK_SUCCESS;

    VkPhysicalDevice* physical_devices  = NULL;
    u32 physical_device_count           = 0;

    hny_device_t* hny_device = calloc(1, sizeof *hny_device);
    if (!hny_device)
        return NULL;

    // ===== choose best physical device
    result = instance->vk_instance_table.vkEnumeratePhysicalDevices(instance->vk_instance, &physical_device_count, NULL);
    if (result != VK_SUCCESS || !physical_device_count)
        goto cleanup;
    physical_devices = malloc(physical_device_count * sizeof *physical_devices);
    if (!physical_devices)
        goto cleanup;
    result = instance->vk_instance_table.vkEnumeratePhysicalDevices(instance->vk_instance, &physical_device_count, physical_devices);
    if (result != VK_SUCCESS)
        goto cleanup;

    hny_processor_type_t best_physical_device_type  = 0;
    u64 best_physical_device_vram                   = 0;
    u32 best_queue_family_index                     = UINT32_MAX;
    u32 best_physical_device_index                  = UINT32_MAX;
    for (u32 i = 0; i < physical_device_count; ++i) {
        VkExtensionProperties* device_extension_properties       = NULL;
        VkQueueFamilyProperties2* device_queue_family_properties = NULL;
        u32 device_extension_property_count                      = 0;
        u32 device_queue_family_property_count                   = 0;

        // ==== verify device supports target Vulkan API version
        VkPhysicalDeviceProperties2 physical_device_properties = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
        };
        instance->vk_instance_table.vkGetPhysicalDeviceProperties2(physical_devices[i], &physical_device_properties);
        if (physical_device_properties.properties.apiVersion < HNY_VK_API_VER)
            goto skip_physical_device;

        // ===== verify device supports required device features
        //       v11 shaderDrawParameters, v13 dynamicRendering, EDS extendedDynamicState
        VkPhysicalDeviceVulkan11Features device_features_v11 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
            .pNext = NULL
        };
        VkPhysicalDeviceVulkan13Features device_features_v13 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
            .pNext = &device_features_v11
        };
        VkPhysicalDeviceExtendedDynamicStateFeaturesEXT device_features_eds = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,
            .pNext = &device_features_v13
        };
        VkPhysicalDeviceFeatures2 device_features_2 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &device_features_eds
        };
        instance->vk_instance_table.vkGetPhysicalDeviceFeatures2(physical_devices[i], &device_features_2);
        if (
            !device_features_v11.shaderDrawParameters ||
            !device_features_v13.dynamicRendering ||
            !device_features_eds.extendedDynamicState
        )
            goto skip_physical_device;

        // ===== verify required device extension properties
        result = instance->vk_instance_table.vkEnumerateDeviceExtensionProperties(
            physical_devices[i],
            NULL,
            &device_extension_property_count,
            NULL
        );
        if (result != VK_SUCCESS)
            goto skip_physical_device;
        if (device_extension_property_count) {
            device_extension_properties = malloc(device_extension_property_count * sizeof *device_extension_properties);
            if (!device_extension_properties)
                goto skip_physical_device;
            result = instance->vk_instance_table.vkEnumerateDeviceExtensionProperties(
                physical_devices[i],
                NULL,
                &device_extension_property_count,
                device_extension_properties
            );
            if (result != VK_SUCCESS)
                goto skip_physical_device;
        }
        for (u32 j = 0; j < required_device_extension_count; ++j) {
            for (u32 k = 0; k < device_extension_property_count; ++k)
                if (!strcmp(device_extension_properties[k].extensionName, required_device_extensions[j]))
                    goto extension_found;
            goto skip_physical_device;
            extension_found:;
        }
        
        // ===== find queue family w/ required device queue family property flags & platform presentation support
        instance->vk_instance_table.vkGetPhysicalDeviceQueueFamilyProperties2(
            physical_devices[i],
            &device_queue_family_property_count,
            NULL
        );
        if (device_queue_family_property_count) {
            device_queue_family_properties = malloc(device_queue_family_property_count * sizeof *device_queue_family_properties);
            if (!device_queue_family_properties)
                goto skip_physical_device;
            for (u32 j = 0; j < device_queue_family_property_count; ++j)
                device_queue_family_properties[j] = (VkQueueFamilyProperties2) {
                    .sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2,
                };
            instance->vk_instance_table.vkGetPhysicalDeviceQueueFamilyProperties2(
                physical_devices[i],
                &device_queue_family_property_count,
                device_queue_family_properties
            );
        }
        u32 queue_family_index = 0;
        for (u32 j = 0; j < device_queue_family_property_count; ++j) {
            // check platform-specific presentation support
            if (!instance->vk_instance_table.vkGetPhysicalDeviceWin32PresentationSupportKHR(physical_devices[i], j))
                continue;
            if ((!device_queue_family_properties[j].queueFamilyProperties.queueCount) ||
                (device_queue_family_properties[j].queueFamilyProperties.queueFlags & required_queue_family_flags) !=
                required_queue_family_flags
            )
                continue;

            queue_family_index = j;
            goto valid_queue_family_found;
        }
        goto skip_physical_device;
        valid_queue_family_found:;

        // ===== evaluate physical device (GPU type, VRAM)
        hny_processor_type_t physical_device_type = switch_processor_type(physical_device_properties.properties.deviceType);
        u64 physical_device_vram = 0;

        VkPhysicalDeviceMemoryProperties2 physical_device_memory_property = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2,
        };
        instance->vk_instance_table.vkGetPhysicalDeviceMemoryProperties2(
            physical_devices[i],
            &physical_device_memory_property
        );
        for (u32 j = 0; j < physical_device_memory_property.memoryProperties.memoryHeapCount; ++j)
            if (physical_device_memory_property.memoryProperties.memoryHeaps[j].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
                physical_device_vram += physical_device_memory_property.memoryProperties.memoryHeaps[j].size;
    
        if ((best_physical_device_index == UINT32_MAX) ||
            ((physical_device_type == pref) && (best_physical_device_type != pref)) ||
            ((physical_device_type == pref) == (best_physical_device_type == pref) &&
             (physical_device_type > best_physical_device_type ||
             (physical_device_type == best_physical_device_type &&
              physical_device_vram > best_physical_device_vram)))
        ) {
            best_physical_device_type = physical_device_type;
            best_physical_device_vram = physical_device_vram;
            best_queue_family_index = queue_family_index;
            best_physical_device_index = i;
        }

        skip_physical_device:
            free(device_extension_properties);
            free(device_queue_family_properties);
    }
    
    if (best_physical_device_index == UINT32_MAX)
        goto cleanup;
    
    hny_device->instance = instance;
    hny_device->vk_physical_device = physical_devices[best_physical_device_index];
    hny_device->queue_family_index = best_queue_family_index;

    // ===== initialize logical device & queue(s)
    //       assume 1 queue in family & set it at highest priority (1.0f)
    float device_queue_priorities = 1.0f;
    VkDeviceQueueCreateInfo device_queue_create_info = {
        .sType              = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .pNext              = NULL,
        .flags              = 0,
        .queueFamilyIndex   = hny_device->queue_family_index,
        .queueCount         = 1,
        .pQueuePriorities   = &device_queue_priorities,
    };

    VkPhysicalDeviceVulkan11Features device_features_v11 = {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
        .pNext                  = NULL,
    };
    VkPhysicalDeviceVulkan13Features device_features_v13 = {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext                  = &device_features_v11,
    };
    VkPhysicalDeviceExtendedDynamicStateFeaturesEXT device_features_eds = {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,
        .pNext                  = &device_features_v13,
    };
    VkPhysicalDeviceFeatures2 device_features_2 = {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext                  = &device_features_eds
    };
    // === query for feature cache
    instance->vk_instance_table.vkGetPhysicalDeviceFeatures2(hny_device->vk_physical_device, &device_features_2);
    hny_device->feature_cache = (hny_device_feature_cache_t) {
        .depth_clamp        = device_features_2.features.depthClamp,
        .fill_mode_nonsolid = device_features_2.features.fillModeNonSolid,
        .depth_bias_clamp   = device_features_2.features.depthBiasClamp,
        .wide_lines         = device_features_2.features.wideLines,
        .sample_shading     = device_features_2.features.sampleRateShading,
        .alpha_to_one       = device_features_2.features.alphaToOne,
        .depth_bounds_test  = device_features_2.features.depthBounds,
        .multi_viewport     = device_features_2.features.multiViewport,
        .dual_src_blend     = device_features_2.features.dualSrcBlend,
        .logic_op           = device_features_2.features.logicOp,
        .independent_blend  = device_features_2.features.independentBlend
    };
    // === reset the feature chain to only enable what we need/is optional
    //     mandatory: shaderDrawParameters, dynamicRendering, extendedDynamicState
    device_features_v11 = (VkPhysicalDeviceVulkan11Features) {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
        .pNext                  = NULL,
        .shaderDrawParameters   = VK_TRUE
    };
    device_features_v13 = (VkPhysicalDeviceVulkan13Features) {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext                  = &device_features_v11,
        .dynamicRendering       = VK_TRUE
    };
    device_features_eds = (VkPhysicalDeviceExtendedDynamicStateFeaturesEXT) {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,
        .pNext                  = &device_features_v13,
        .extendedDynamicState   = VK_TRUE
    };
    device_features_2 = (VkPhysicalDeviceFeatures2) {
        .sType                      = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext                      = &device_features_eds,
        .features.depthClamp        = hny_device->feature_cache.depth_clamp,
        .features.fillModeNonSolid  = hny_device->feature_cache.fill_mode_nonsolid,
        .features.depthBiasClamp    = hny_device->feature_cache.depth_bias_clamp,
        .features.wideLines         = hny_device->feature_cache.wide_lines,
        .features.sampleRateShading = hny_device->feature_cache.sample_shading,
        .features.alphaToOne        = hny_device->feature_cache.alpha_to_one,
        .features.depthBounds       = hny_device->feature_cache.depth_bounds_test,
        .features.multiViewport     = hny_device->feature_cache.multi_viewport,
        .features.dualSrcBlend      = hny_device->feature_cache.dual_src_blend,
        .features.logicOp           = hny_device->feature_cache.logic_op,
        .features.independentBlend  = hny_device->feature_cache.independent_blend
    };

    VkDeviceCreateInfo device_create_info = {
        .sType                      = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext                      = &device_features_2,
        .flags                      = 0,
        .queueCreateInfoCount       = 1,
        .pQueueCreateInfos          = &device_queue_create_info,
        .enabledExtensionCount      = required_device_extension_count,
        .ppEnabledExtensionNames    = required_device_extensions,
        .pEnabledFeatures           = NULL // must be NULL when using VkPhysicalDeviceFeatures2
    };

    VkDeviceQueueInfo2 device_queue_info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_INFO_2,
        .queueFamilyIndex = hny_device->queue_family_index,
        .queueIndex = 0
    };

    result = hny_device->instance->vk_instance_table.vkCreateDevice(
        hny_device->vk_physical_device,
        &device_create_info,
        NULL,
        &hny_device->vk_device
    );
    if (result != VK_SUCCESS)
        goto cleanup;

    volkLoadDeviceTable(&hny_device->vk_device_table, hny_device->vk_device);
    hny_device->vk_device_table.vkGetDeviceQueue2(
        hny_device->vk_device,
        &device_queue_info,
        &hny_device->vk_queue
    );
    hny_device->vk_physical_device_properties = (VkPhysicalDeviceProperties2) {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2
    };
    instance->vk_instance_table.vkGetPhysicalDeviceProperties2(
        hny_device->vk_physical_device,
        &hny_device->vk_physical_device_properties
    );

    fail = false;
    cleanup:
        free(physical_devices);
        if (fail) {
            if (hny_device->vk_device)
                hny_device->vk_device_table.vkDestroyDevice(hny_device->vk_device, NULL);
            free(hny_device);
        }
        return fail ? NULL : hny_device;
}

void hny_device_destroy(hny_device_t* device) {
    if (device) {
        device->vk_device_table.vkDestroyDevice(device->vk_device, NULL);
        free(device);
    }
}

// ========== hny_surface_khr_t (VkSurfaceKHR) ========== //
struct hny_surface_t {
    const hny_instance_t*   instance;
    VkSurfaceKHR            vk_surface;
};

hny_surface_t* hny_surface_create(const hny_instance_t* instance, void* hwnd) {
    if (!instance || !hwnd)
        return NULL;
    
    bool fail       = true;
    VkResult result = VK_SUCCESS;

    hny_surface_t* hny_surface = calloc(1, sizeof *hny_surface);
    if (!hny_surface)
        return NULL;

    VkWin32SurfaceCreateInfoKHR surface_create_info_khr = {
        .sType      = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
        .pNext      = NULL,
        .flags      = 0,
        .hinstance  = (HINSTANCE) GetWindowLongPtrW((HWND) hwnd, GWLP_HINSTANCE),
        .hwnd       = (HWND) hwnd
    };

    result = instance->vk_instance_table.vkCreateWin32SurfaceKHR(
        instance->vk_instance,
        &surface_create_info_khr,
        NULL,
        &hny_surface->vk_surface
    );
    if (result != VK_SUCCESS)
        goto cleanup;

    hny_surface->instance = instance;
    
    fail = false;
    cleanup:
        if (fail) {
            free(hny_surface);
        }
        return fail ? NULL : hny_surface;
}

void hny_surface_destroy(hny_surface_t* surface) {
    if (surface) {
        surface->instance->vk_instance_table.vkDestroySurfaceKHR(
            surface->instance->vk_instance,
            surface->vk_surface,
            NULL
        );
        free(surface);
    }
}

// ========== hny_swapchain_t (VkSwapchainKHR, VkSurfaceFormat2KHR, VkExtent2D, VkImage*, VkImageView*) ========== //
struct hny_swapchain_t {
    const hny_device_t*     device;
    const hny_surface_t*    surface;
    VkSwapchainKHR          vk_swapchain;
    VkSurfaceFormatKHR      vk_surface_format;
    VkExtent2D              vk_extent;
    VkImage*                vk_images;
    VkImageView*            vk_image_views;
    u32                     vk_image_count;
};

hny_swapchain_t* hny_swapchain_create(
    const hny_device_t* device,
    const hny_surface_t* surface,
    uint32_t width,
    uint32_t height,
    hny_present_mode_t pref
) {
    if (!device || !surface)
        return NULL;

    bool fail       = true;
    VkResult result = VK_SUCCESS;

    hny_swapchain_t* hny_swapchain = calloc(1, sizeof *hny_swapchain);
    if (!hny_swapchain)
        return NULL;

    VkSurfaceFormatKHR* surface_formats = NULL;
    VkPresentModeKHR* present_modes     = NULL;
    VkImage* swapchain_images           = NULL;
    VkImageView* swapchain_image_views  = NULL;
    u32 surface_format_count            = 0;
    u32 present_mode_count              = 0;
    u32 swapchain_image_count           = 0;

    // ===== verify queue family supports surface sanity check
    VkBool32 surface_supported = VK_FALSE;
    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceSupportKHR(
        device->vk_physical_device,
        device->queue_family_index,
        surface->vk_surface,
        &surface_supported
    );
    if (result != VK_SUCCESS || !surface_supported)
        goto cleanup;

    // ===== choose the first RGBA8 nonlinear SRGB swapchain surface
    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceFormatsKHR(
        device->vk_physical_device,
        surface->vk_surface,
        &surface_format_count,
        NULL
    );
    if (result != VK_SUCCESS || !surface_format_count) // theoretically, the spec guarantees at least 1 result
        goto cleanup;
    surface_formats = malloc(surface_format_count * sizeof *surface_formats);
    if (!surface_formats)
        goto cleanup;
    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceFormatsKHR(
        device->vk_physical_device,
        surface->vk_surface,
        &surface_format_count,
        surface_formats
    );
    if (result != VK_SUCCESS)
        goto cleanup;
    VkSurfaceFormatKHR best_surface_format = {0};
    for (u32 i = 0; i < surface_format_count; ++i) {
        if ((surface_formats[i].format == VK_FORMAT_B8G8R8A8_SRGB ||
            surface_formats[i].format == VK_FORMAT_R8G8B8A8_SRGB) &&
            surface_formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR
        ) {
            best_surface_format = surface_formats[i];
            goto surface_format_found;
        }
    }
    goto cleanup;
    surface_format_found:;
    
    // ===== choose present mode type - prefer immediate, mailbox, then FIFO, which is guaranteed
    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfacePresentModesKHR(
        device->vk_physical_device,
        surface->vk_surface,
        &present_mode_count,
        NULL
    );
    if (result != VK_SUCCESS || !present_mode_count)
        goto cleanup;
    present_modes = malloc(present_mode_count * sizeof *present_modes);
    if (!present_modes)
        goto cleanup;
    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfacePresentModesKHR(
        device->vk_physical_device,
        surface->vk_surface,
        &present_mode_count,
        present_modes
    );
    if (result != VK_SUCCESS)
        goto cleanup;
    /*
     * presentmode types:
     * immediate    - no vsync, may cause tearing
     * fifo         - vsync, waits for vblank, no tearing
     * fiforelaxed  - vsync, doesn't wait for vblank when missed vblank, may cause tearing
     * mailbox      - vsync, waits for vblank, replces old frames w/ newer ones, no tearing
     */
    VkPresentModeKHR best_present_mode = VK_PRESENT_MODE_FIFO_KHR;
    bool mailbox_found = false;
    for (u32 i = 0; i < present_mode_count; ++i) {
        if (present_modes[i] == (VkPresentModeKHR) pref) {
            best_present_mode = present_modes[i];
            goto present_mode_found;
        } else if (present_modes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
            mailbox_found = true;
        }
    }
    if (pref == HNY_PRESENT_MODE_IMMEDIATE && mailbox_found)
        best_present_mode = VK_PRESENT_MODE_MAILBOX_KHR;
    present_mode_found:;

    // ===== create extent w/ clamped user width & height to surface capability extent
    VkSurfaceCapabilitiesKHR surface_capabilities = {0};
    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(
        device->vk_physical_device,
        surface->vk_surface,
        &surface_capabilities
    );
    if (result != VK_SUCCESS)
        goto cleanup;
    
    VkExtent2D extent = {0};
    if (surface_capabilities.currentExtent.width != UINT32_MAX)
        extent = surface_capabilities.currentExtent;
    else { // clamp width & height
        if (!width || !height)
            goto cleanup;
        extent.width = clamp_u32(width, surface_capabilities.minImageExtent.width, surface_capabilities.maxImageExtent.width);
        extent.height = clamp_u32(height, surface_capabilities.minImageExtent.height, surface_capabilities.maxImageExtent.height);
    }
    if (!extent.width || !extent.height)
        goto cleanup;
    
    // ===== define min image count
    u32 min_image_count = surface_capabilities.minImageCount + 1;
    if (
        surface_capabilities.maxImageCount > 0 &&
        surface_capabilities.maxImageCount < min_image_count
    )
        min_image_count = surface_capabilities.maxImageCount;

    // ===== create swapchain with hardcoded color attachment bit
    //       see https://docs.vulkan.org/tutorial/latest/03_Drawing_a_triangle/01_Presentation/01_Swap_chain.html
    VkSwapchainCreateInfoKHR swapchain_create_info_khr = {
        .sType                  = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .pNext                  = NULL,
        .flags                  = 0,
        .surface                = surface->vk_surface,
        .minImageCount          = min_image_count,
        .imageFormat            = best_surface_format.format,
        .imageColorSpace        = best_surface_format.colorSpace,
        .imageExtent            = extent,
        .imageArrayLayers       = 1, // general for 2D image rendering
        .imageUsage             = required_image_usage_flags,
        .imageSharingMode       = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount  = 0, // uses w/ ^ - only 1 queue family owns image at a time
        .pQueueFamilyIndices    = NULL, // w/ ^
        .preTransform           = surface_capabilities.currentTransform,
        .compositeAlpha         = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR, // alpha is ignored in images
        .presentMode            = best_present_mode,
        .clipped                = VK_TRUE,
        .oldSwapchain           = VK_NULL_HANDLE
    };

    result = device->vk_device_table.vkCreateSwapchainKHR(
        device->vk_device,
        &swapchain_create_info_khr,
        NULL,
        &hny_swapchain->vk_swapchain
    );
    if (result != VK_SUCCESS)
        goto cleanup;

    result = device->vk_device_table.vkGetSwapchainImagesKHR(
        device->vk_device,
        hny_swapchain->vk_swapchain,
        &swapchain_image_count,
        NULL
    );
    if (result != VK_SUCCESS || !swapchain_image_count)
        goto cleanup;
    swapchain_images = malloc(swapchain_image_count * sizeof *swapchain_images);
    if (!swapchain_images)
        goto cleanup;
    result = device->vk_device_table.vkGetSwapchainImagesKHR(
        device->vk_device,
        hny_swapchain->vk_swapchain,
        &swapchain_image_count,
        swapchain_images
    );
    if (result != VK_SUCCESS)
        goto cleanup;

    // ===== create image views per image
    //       see https://docs.vulkan.org/tutorial/latest/03_Drawing_a_triangle/01_Presentation/02_Image_views.html
    VkImageViewCreateInfo swapchain_image_view_create_info = {
        .sType              = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .viewType           = VK_IMAGE_VIEW_TYPE_2D,
        .format             = best_surface_format.format,
        .components         = {
            .r = VK_COMPONENT_SWIZZLE_IDENTITY,
            .g = VK_COMPONENT_SWIZZLE_IDENTITY,
            .b = VK_COMPONENT_SWIZZLE_IDENTITY,
            .a = VK_COMPONENT_SWIZZLE_IDENTITY
        },
        .subresourceRange   = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1
        }
    };

    // calloc so we can check for null handle on failure
    swapchain_image_views = calloc(swapchain_image_count, sizeof *swapchain_image_views);
    if (!swapchain_image_views)
        goto cleanup;
    for (u32 i = 0; i < swapchain_image_count; ++i) {
        swapchain_image_view_create_info.image = swapchain_images[i];
        result = device->vk_device_table.vkCreateImageView(
            device->vk_device,
            &swapchain_image_view_create_info,
            NULL,
            &swapchain_image_views[i]
        );
        if (result != VK_SUCCESS)
            goto cleanup;
    }

    hny_swapchain->device = device;
    hny_swapchain->surface = surface;
    hny_swapchain->vk_surface_format = best_surface_format;
    hny_swapchain->vk_extent = extent;
    hny_swapchain->vk_images = swapchain_images;
    hny_swapchain->vk_image_views = swapchain_image_views;
    hny_swapchain->vk_image_count = swapchain_image_count;

    fail = false;
    cleanup:
        free(surface_formats);
        free(present_modes);
        if (fail) {
            if (swapchain_image_views) {
                for (u32 i = 0; i < swapchain_image_count; ++i) {
                    device->vk_device_table.vkDestroyImageView(device->vk_device, swapchain_image_views[i], NULL);
                }
            }
            device->vk_device_table.vkDestroySwapchainKHR(device->vk_device, hny_swapchain->vk_swapchain, NULL);
            free(swapchain_images);
            free(swapchain_image_views);
            free(hny_swapchain);
        }
        return fail ? NULL : hny_swapchain;
}

void hny_swapchain_destroy(hny_swapchain_t* swapchain) {
    if (swapchain) {
        for (u32 i = 0; i < swapchain->vk_image_count; ++i)
            swapchain->device->vk_device_table.vkDestroyImageView(
                swapchain->device->vk_device,
                swapchain->vk_image_views[i],
                NULL
            );
        swapchain->device->vk_device_table.vkDestroySwapchainKHR(
            swapchain->device->vk_device,
            swapchain->vk_swapchain,
            NULL
        );
        free(swapchain->vk_images);
        free(swapchain->vk_image_views);
        free(swapchain);
    }
}

// ========== hny_shader_module_t (VkShaderModule) ========== //
struct hny_shader_module_t {
    const hny_device_t* device;
    VkShaderModule      vk_shader_module;
};

hny_shader_module_t* hny_shader_module_create(const hny_device_t* device, const char* path) {
    if (!device || !path)
        return NULL;

    bool fail       = true;
    VkResult result = VK_SUCCESS;

    hny_shader_module_t* hny_shader_module = calloc(1, sizeof *hny_shader_module);
    if (!hny_shader_module)
        return NULL;

    // ===== create shader module from spirv bytecode
    u32* shader_code = NULL;
    size_t shader_code_size = 0;
    shader_code = read_shader(path, &shader_code_size);
    if (!shader_code)
        goto cleanup;

    VkShaderModuleCreateInfo shader_module_create_info = {
        .sType      = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .pNext      = NULL,
        .flags      = 0,
        .codeSize   = shader_code_size,
        .pCode      = shader_code
    };

    result = device->vk_device_table.vkCreateShaderModule(
        device->vk_device,
        &shader_module_create_info,
        NULL,
        &hny_shader_module->vk_shader_module
    );
    if (result != VK_SUCCESS)
        goto cleanup;

    fail = false;
    cleanup:
        free(shader_code);
        if (fail) {
            device->vk_device_table.vkDestroyShaderModule(device->vk_device, hny_shader_module->vk_shader_module, NULL);
            free(hny_shader_module);
        }
        return fail ? NULL : hny_shader_module;
}

void hny_shader_module_destroy(hny_shader_module_t* shader_module) {
    if (shader_module) {
        shader_module->device->vk_device_table.vkDestroyShaderModule(
            shader_module->device->vk_device,
            shader_module->vk_shader_module,
            NULL
        );
        free(shader_module);
    }
}

// ========== hny_pipeline_layout_t (VkPipelineLayout) ========== //
struct hny_pipeline_layout_t {
    const hny_device_t* device;
    VkPipelineLayout vk_pipeline_layout;
};

hny_pipeline_layout_t* hny_pipeline_layout_create(const hny_device_t* device) {
    if (!device)
        return NULL;

    bool fail       = true;
    VkResult result = VK_SUCCESS;
    
    hny_pipeline_layout_t* hny_pipeline_layout = calloc(1, sizeof *hny_pipeline_layout);
    if (!hny_pipeline_layout)
        goto cleanup;

    VkPipelineLayoutCreateInfo pipeline_layout_create_info = {
        .sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pNext                  = NULL,
        .flags                  = 0,
        .setLayoutCount         = 0,
        .pSetLayouts            = NULL,
        .pushConstantRangeCount = 0,
        .pPushConstantRanges    = NULL
    };
    
    result = device->vk_device_table.vkCreatePipelineLayout(
        device->vk_device,
        &pipeline_layout_create_info,
        NULL,
        &hny_pipeline_layout->vk_pipeline_layout
    );
    if (!result)
        goto cleanup;

    fail = true;
    cleanup:
        if (fail)
            free(hny_pipeline_layout);
        return fail ? NULL : hny_pipeline_layout;
}

void hny_pipeline_layout_destroy(hny_pipeline_layout_t* pipeline_layout) {
    if (pipeline_layout) {
        pipeline_layout->device->vk_device_table.vkDestroyPipelineLayout(
            pipeline_layout->device->vk_device,
            pipeline_layout->vk_pipeline_layout,
            NULL
        );
        free(pipeline_layout);
    }
}

// ========== hny_graphics_pipeline_t (VkPipeline) ========== //
struct hny_graphics_pipeline_t {
    const hny_device_t* device;
    VkPipeline vk_pipeline;
};

hny_graphics_pipeline_t* hny_graphics_pipeline_create(
    const hny_pipeline_shader_stages_t* shader_stages,
    const hny_pipeline_vertex_input_state_t* vertex_input_state,
    const hny_pipeline_input_assembly_state_t* input_assembly_state,
    const hny_pipeline_viewport_state_t* viewport_state,
    const hny_rasterization_state_t* rasterization_state,
    const hny_pipeline_multisample_state_t* multisample_state,
    const hny_pipeline_depth_stencil_state_t* depth_stencil_state,
    const hny_pipeline_color_blend_state_t* color_blend_state,
    const hny_pipeline_rendering_info_t* rendering_info,
    const hny_pipeline_layout_t* layout
) {
    // ===== sanitize
    if (!layout)
        return NULL;
    if (!shader_stages->stages || !shader_stages->stage_count)
        return NULL;
    if (!vertex_input_state->bindings   || !vertex_input_state->binding_count ||
        !vertex_input_state->attributes || !vertex_input_state->attribute_count)
        return NULL;
    if (input_assembly_state->primitive_restart && (
            input_assembly_state->topology == HNY_PRIMITIVE_TOPOLOGY_POINT_LIST ||
            input_assembly_state->topology == HNY_PRIMITIVE_TOPOLOGY_LINE_LIST ||
            input_assembly_state->topology == HNY_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST))
        return NULL;
    if (!viewport_state->viewport_scissor_count)
        return NULL;

    const hny_device_t* device      = layout->device;
    VkPhysicalDeviceLimits limits   = device->vk_physical_device_properties.properties.limits;
    VkResult result                 = VK_SUCCESS;
    bool fail                       = true;

    hny_graphics_pipeline_t* hny_graphics_pipeline = calloc(1, sizeof *hny_graphics_pipeline);
    if (!hny_graphics_pipeline)
        return NULL;

    // ===== usage validity checks
    if (limits.maxVertexInputBindings < vertex_input_state->binding_count)
        return NULL;
    if (limits.maxVertexInputAttributes < vertex_input_state->attribute_count)
        return NULL;
    if ((limits.maxViewports < viewport_state->viewport_scissor_count) ||
        (viewport_state->viewport_scissor_count > 1 && !device->feature_cache.multi_viewport))
        return NULL;
    if (rasterization_state->depth_clamp && !device->feature_cache.depth_clamp)
        return NULL;
    if (!device->feature_cache.fill_mode_nonsolid && (
            rasterization_state->polygon_mode == HNY_POLYGON_MODE_LINE ||
            rasterization_state->polygon_mode == HNY_POLYGON_MODE_POINT))
        return NULL;
    if (rasterization_state->depth_bias_clamp && !device->feature_cache.depth_bias_clamp)
        return NULL;
    if (rasterization_state->line_width != 1.0f && !device->feature_cache.wide_lines)
        return NULL;
    if (multisample_state->sample_shading && !device->feature_cache.sample_shading)
        return NULL;
    if (multisample_state->min_sample_shading < 0.0f || multisample_state->min_sample_shading > 1.0f)
        return NULL;
    if (multisample_state->alpha_to_one && !device->feature_cache.alpha_to_one)
        return NULL;
    VkSampleCountFlagBits vk_sample_count = hny2vk_sample_count(multisample_state->sample_count);
    if (!(limits.framebufferColorSampleCounts & vk_sample_count))
        return NULL;
    if (depth_stencil_state->depth_bounds_test && !device->feature_cache.depth_bounds_test)
        return NULL;
    if (color_blend_state->logic_op && !device->feature_cache.logic_op)
        return NULL;

    // ===== define/allocate memory
    VkPipelineShaderStageCreateInfo* shader_stage_create_infos              = NULL;
    VkVertexInputBindingDescription* vertex_input_binding_descriptions      = NULL;
    VkVertexInputAttributeDescription* vertex_input_attribute_descriptions  = NULL;
    VkPipelineColorBlendAttachmentState* vk_attachement_states              = NULL;
    VkFormat* vk_color_attachement_formats                                  = NULL;

    shader_stage_create_infos = malloc(shader_stages->stage_count * sizeof *shader_stage_create_infos);
    if (!shader_stage_create_infos)
        goto cleanup;
    vertex_input_binding_descriptions = malloc(vertex_input_state->binding_count * sizeof *vertex_input_binding_descriptions);
    if (!vertex_input_binding_descriptions)
        goto cleanup;
    vertex_input_attribute_descriptions = malloc(vertex_input_state->attribute_count * sizeof *vertex_input_attribute_descriptions);
    if (!vertex_input_attribute_descriptions)
        goto cleanup;
    if (color_blend_state->attachement_state_count) {
        vk_attachement_states = malloc(color_blend_state->attachement_state_count * sizeof *vk_attachement_states);
        if (!vk_attachement_states)
            goto cleanup;
    }
    if (rendering_info->format_count) {
        vk_color_attachement_formats = malloc(rendering_info->format_count * sizeof *vk_color_attachement_formats);
        if (!vk_color_attachement_formats)
            goto cleanup;
    }

    // ===== shader stages
    for (u32 i = 0; i < shader_stages->stage_count; ++i) {
        shader_stage_create_infos[i] = (VkPipelineShaderStageCreateInfo) {
            .sType                  = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
            .pNext                  = NULL,
            .flags                  = 0,
            .stage                  = hny2vk_shader_stage(shader_stages->stages[i].shader_stage),
            .module                 = shader_stages->stages[i].shader_module->vk_shader_module,
            .pName                  = shader_stages->stages[i].name,
            .pSpecializationInfo    = NULL
        };
    }
    
    // ===== vertex input state
    for (u32 i = 0; i < vertex_input_state->binding_count; ++i) {
        if (limits.maxVertexInputBindingStride < vertex_input_state->bindings[i].stride)
            goto cleanup;
        vertex_input_binding_descriptions[i] = (VkVertexInputBindingDescription) {
            .binding    = vertex_input_state->bindings[i].binding,
            .stride     = vertex_input_state->bindings[i].stride,
            .inputRate  = hny2vk_vertex_input_rate(vertex_input_state->bindings[i].input_rate) 
        };
    }
    for (u32 i = 0; i < vertex_input_state->attribute_count; ++i) {
        if (limits.maxVertexInputAttributeOffset < vertex_input_state->attributes[i].offset)
            goto cleanup;
        vertex_input_attribute_descriptions[i] = (VkVertexInputAttributeDescription) {
            .location   = vertex_input_state->attributes[i].location,
            .binding    = vertex_input_state->attributes[i].binding,
            .format     = hny2vk_vertex_buffer_format(vertex_input_state->attributes[i].format),
            .offset     = vertex_input_state->attributes[i].offset
        };
    }
    VkPipelineVertexInputStateCreateInfo pipeline_vertex_input_state_create_info = {
        .sType                              = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .pNext                              = NULL,
        .flags                              = 0,
        .vertexBindingDescriptionCount      = vertex_input_state->binding_count,
        .pVertexBindingDescriptions         = vertex_input_binding_descriptions,
        .vertexAttributeDescriptionCount    = vertex_input_state->attribute_count,
        .pVertexAttributeDescriptions       = vertex_input_attribute_descriptions
    };

    // ===== input assembly state
    VkPipelineInputAssemblyStateCreateInfo pipeline_input_assembly_state_create_info = {
        .sType                  = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .pNext                  = NULL,
        .flags                  = 0,
        .topology               = hny2vk_primitive_topology(input_assembly_state->topology),
        .primitiveRestartEnable = input_assembly_state->primitive_restart
    };

    // ===== viewport state
    VkPipelineViewportStateCreateInfo pipeline_viewport_state_create_info = {
        .sType          = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .pNext          = NULL,
        .flags          = 0,
        .viewportCount  = viewport_state->viewport_scissor_count,
        .pViewports     = NULL, // NULL w/ dynamic state
        .scissorCount   = viewport_state->viewport_scissor_count,
        .pScissors      = NULL 
    };

    // ===== rasterization state
    VkPipelineRasterizationStateCreateInfo pipeline_rasterization_state_create_info = {
        .sType                      = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .pNext                      = NULL,
        .flags                      = 0,
        .depthClampEnable           = rasterization_state->depth_clamp,
        .rasterizerDiscardEnable    = rasterization_state->rasterizer_discard,
        .polygonMode                = hny2vk_polygon_mode(rasterization_state->polygon_mode),
        .cullMode                   = hny2vk_cull_mode(rasterization_state->cull_mode),
        .frontFace                  = hny2vk_front_face(rasterization_state->front_face),
        .depthBiasEnable            = rasterization_state->depth_bias,
        .depthBiasConstantFactor    = rasterization_state->depth_bias_constant_factor,
        .depthBiasClamp             = rasterization_state->depth_bias_clamp,
        .depthBiasSlopeFactor       = rasterization_state->depth_bias_slope_factor,
        .lineWidth                  = rasterization_state->line_width
    };

    // ===== multisample state
    VkPipelineMultisampleStateCreateInfo pipeline_multisample_state_create_info = {
        .sType                  = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .pNext                  = NULL,
        .flags                  = 0,
        .rasterizationSamples   = vk_sample_count,
        .sampleShadingEnable    = multisample_state->sample_shading,
        .minSampleShading       = multisample_state->min_sample_shading,
        .pSampleMask            = NULL, // just not exposing
        .alphaToCoverageEnable  = multisample_state->alpha_to_coverage,
        .alphaToOneEnable       = multisample_state->alpha_to_one
    };

    // ===== depth stencil state
    VkPipelineDepthStencilStateCreateInfo pipeline_depth_stencil_state_create_info = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .pNext = NULL,
        .flags = 0,
        .depthTestEnable = depth_stencil_state->depth_test,
        .depthWriteEnable = depth_stencil_state->depth_write,
        .depthCompareOp = hny2vk_compare_op(depth_stencil_state->compare_op),
        .depthBoundsTestEnable = depth_stencil_state->depth_bounds_test,
        .stencilTestEnable = depth_stencil_state->stencil_test,
        .front = {
            .failOp = hny2vk_stencil_op(depth_stencil_state->front.fail_op),
            .passOp = hny2vk_stencil_op(depth_stencil_state->front.pass_op),
            .depthFailOp = hny2vk_stencil_op(depth_stencil_state->front.depth_fail_op),
            .compareOp = hny2vk_compare_op(depth_stencil_state->front.compare_op),
            .compareMask = depth_stencil_state->front.compare_mask,
            .writeMask = depth_stencil_state->front.write_mask,
            .reference = depth_stencil_state->front.reference
        },
        .back = {
            .failOp = hny2vk_stencil_op(depth_stencil_state->back.fail_op),
            .passOp = hny2vk_stencil_op(depth_stencil_state->back.pass_op),
            .depthFailOp = hny2vk_stencil_op(depth_stencil_state->back.depth_fail_op),
            .compareOp = hny2vk_compare_op(depth_stencil_state->back.compare_op),
            .compareMask = depth_stencil_state->back.compare_mask,
            .writeMask = depth_stencil_state->back.write_mask,
            .reference = depth_stencil_state->back.reference
        },
        .minDepthBounds = depth_stencil_state->min_depth_bounds,
        .maxDepthBounds = depth_stencil_state->max_depth_bounds
    };

    // ===== color blend state
    for (u32 i = 0; i < color_blend_state->attachement_state_count; ++i) {
        if (!device->feature_cache.dual_src_blend && (
                color_blend_state->attachement_states[i].src_blend_factor == HNY_BLEND_FACTOR_SRC1_COLOR ||
                color_blend_state->attachement_states[i].src_blend_factor == HNY_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR ||
                color_blend_state->attachement_states[i].src_blend_factor == HNY_BLEND_FACTOR_SRC1_ALPHA ||
                color_blend_state->attachement_states[i].src_blend_factor == HNY_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA ||
                color_blend_state->attachement_states[i].dst_blend_factor == HNY_BLEND_FACTOR_SRC1_COLOR ||
                color_blend_state->attachement_states[i].dst_blend_factor == HNY_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR ||
                color_blend_state->attachement_states[i].dst_blend_factor == HNY_BLEND_FACTOR_SRC1_ALPHA ||
                color_blend_state->attachement_states[i].dst_blend_factor == HNY_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA ||
                color_blend_state->attachement_states[i].src_alpha_blend_factor == HNY_BLEND_FACTOR_SRC1_COLOR ||
                color_blend_state->attachement_states[i].src_alpha_blend_factor == HNY_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR ||
                color_blend_state->attachement_states[i].src_alpha_blend_factor == HNY_BLEND_FACTOR_SRC1_ALPHA ||
                color_blend_state->attachement_states[i].src_alpha_blend_factor == HNY_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA ||
                color_blend_state->attachement_states[i].dst_alpha_blend_factor == HNY_BLEND_FACTOR_SRC1_COLOR ||
                color_blend_state->attachement_states[i].dst_alpha_blend_factor == HNY_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR ||
                color_blend_state->attachement_states[i].dst_alpha_blend_factor == HNY_BLEND_FACTOR_SRC1_ALPHA ||
                color_blend_state->attachement_states[i].dst_alpha_blend_factor == HNY_BLEND_FACTOR_ONE_MINUS_SRC1_ALPHA))
            goto cleanup;
        if (!i && (
                color_blend_state->attachement_states[i-1].blend_enable
                    != color_blend_state->attachement_states[i].blend_enable ||          
                color_blend_state->attachement_states[i-1].src_blend_factor
                    != color_blend_state->attachement_states[i].src_blend_factor ||      
                color_blend_state->attachement_states[i-1].dst_blend_factor 
                    != color_blend_state->attachement_states[i].dst_blend_factor ||      
                color_blend_state->attachement_states[i-1].blend_op
                    != color_blend_state->attachement_states[i].blend_op ||     
                color_blend_state->attachement_states[i-1].src_alpha_blend_factor
                    != color_blend_state->attachement_states[i].src_alpha_blend_factor ||
                color_blend_state->attachement_states[i-1].dst_alpha_blend_factor
                    != color_blend_state->attachement_states[i].dst_alpha_blend_factor ||
                color_blend_state->attachement_states[i-1].alpha_blend_op
                    != color_blend_state->attachement_states[i].alpha_blend_op ||        
                color_blend_state->attachement_states[i-1].color_write_mask
                    != color_blend_state->attachement_states[i].color_write_mask))
            goto cleanup;

        vk_attachement_states[i] = (VkPipelineColorBlendAttachmentState) {
            .blendEnable            = color_blend_state->attachement_states[i].blend_enable,
            .srcColorBlendFactor    = hny2vk_blend_factor(color_blend_state->attachement_states[i].src_blend_factor),
            .dstColorBlendFactor    = hny2vk_blend_factor(color_blend_state->attachement_states[i].dst_blend_factor),
            .colorBlendOp           = hny2vk_blend_op(color_blend_state->attachement_states[i].blend_op),
            .srcAlphaBlendFactor    = hny2vk_blend_factor(color_blend_state->attachement_states[i].src_alpha_blend_factor),
            .dstAlphaBlendFactor    = hny2vk_blend_factor(color_blend_state->attachement_states[i].dst_alpha_blend_factor),
            .alphaBlendOp           = hny2vk_blend_op(color_blend_state->attachement_states[i].alpha_blend_op),
            .colorWriteMask         = hny2vk_color_component_flags(color_blend_state->attachement_states[i].color_write_mask)
        };
    }
    VkPipelineColorBlendStateCreateInfo pipeline_color_blend_state_create_info = {
        .sType              = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .pNext              = NULL,
        .flags              = 0,
        .logicOpEnable      = color_blend_state->logic_op_enable,
        .logicOp            = hny2vk_logic_op(color_blend_state->logic_op),
        .attachmentCount    = color_blend_state->attachement_state_count,
        .pAttachments       = vk_attachement_states,
        .blendConstants     = {
            color_blend_state->blend_constants[0],
            color_blend_state->blend_constants[1],
            color_blend_state->blend_constants[2],
            color_blend_state->blend_constants[3]
        }
    };

    // ===== rendering info
    for (u32 i = 0; i < rendering_info->format_count; ++i) {
        vk_color_attachement_formats[i] = hny2vk_color_attachement_format(rendering_info->formats[i]);
    }
    VkPipelineRenderingCreateInfo pipeline_rendering_create_info = {
        .sType                      = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .pNext                      = NULL,
        .viewMask                   = rendering_info->view_mask,
        .colorAttachmentCount       = rendering_info->format_count,
        .pColorAttachmentFormats    = vk_color_attachement_formats,
        .depthAttachmentFormat      = hny2vk_depth_stencil_format(rendering_info->depth_format),
        .stencilAttachmentFormat    = hny2vk_depth_stencil_format(rendering_info->stencil_format)
    };
    
    // ===== graphics pipeline
    VkGraphicsPipelineCreateInfo graphics_pipeline_create_info = {
        .sType                  = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext                  = &pipeline_rendering_create_info,
        .flags                  = 0,
        .stageCount             = shader_stages->stage_count,
        .pStages                = shader_stage_create_infos,
        .pVertexInputState      = &pipeline_vertex_input_state_create_info,
        .pInputAssemblyState    = &pipeline_input_assembly_state_create_info,
        .pTessellationState     = NULL,
        .pViewportState         = &pipeline_viewport_state_create_info,
        .pRasterizationState    = &pipeline_rasterization_state_create_info,
        .pMultisampleState      = &pipeline_multisample_state_create_info,
        .pDepthStencilState     = &pipeline_depth_stencil_state_create_info,
        .pColorBlendState       = &pipeline_color_blend_state_create_info,
        .pDynamicState          = &pipeline_dynamic_state_create_info,
        .layout                 = layout->vk_pipeline_layout,
        .renderPass             = VK_NULL_HANDLE,
        .subpass                = 0,
        .basePipelineHandle     = VK_NULL_HANDLE,
        .basePipelineIndex      = 0
    };
    result = device->vk_device_table.vkCreateGraphicsPipelines(
        device->vk_device,
        VK_NULL_HANDLE,
        1,
        &graphics_pipeline_create_info,
        NULL,
        &hny_graphics_pipeline->vk_pipeline
    );
    if (result != VK_SUCCESS)
        goto cleanup;

    fail = true;
    cleanup:
        if (fail)
            free(hny_graphics_pipeline);
        free(shader_stage_create_infos);
        free(vertex_input_binding_descriptions);
        free(vertex_input_attribute_descriptions);
        free(vk_attachement_states);
        free(vk_color_attachement_formats);
        return fail ? NULL : hny_graphics_pipeline;
}

void hny_graphics_pipeline_destroy(hny_graphics_pipeline_t* graphics_pipeline) {
    if (graphics_pipeline) {
        graphics_pipeline->device->vk_device_table.vkDestroyPipeline(
            graphics_pipeline->device->vk_device,
            graphics_pipeline->vk_pipeline,
            NULL
        );
        free(graphics_pipeline);
    }
}

bool hny_vk_init(void) {
#ifdef HNY_VALIDATION
    debug_utils_messenger_create_info = (VkDebugUtilsMessengerCreateInfoEXT) {
        .sType              = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .pNext              = NULL,
        .flags              = 0,
        .messageSeverity    = debug_utils_message_severity_flags,
        .messageType        = debug_utils_message_type_flags,
        .pfnUserCallback    = debug_callback,
        .pUserData          = NULL
    };
#endif

    pipeline_dynamic_state_create_info = (VkPipelineDynamicStateCreateInfo) {
        .sType              = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .pNext              = NULL,
        .flags              = 0,
        .dynamicStateCount  = pipeline_dynamic_state_count,
        .pDynamicStates     = pipeline_dynamic_states
    };

    return volkInitialize() == VK_SUCCESS;
}