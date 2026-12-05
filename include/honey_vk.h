#ifndef HONEY_VK_H
#define HONEY_VK_H

#include <stdbool.h>
#include <stdint.h>


typedef enum hny_format_t {
    HNY_FORMAT_UNEDFINED,
    // sub-byte components
    HNY_FORMAT_R5G6B5_UNORM_PACK16,         //      CA
    HNY_FORMAT_A1R5G5B5_UNORM_PACK16,       //      CA
    // 1-3 byte sized components
    HNY_FORMAT_R8_UNORM,                    //  VB  CA
    HNY_FORMAT_R8_SNORM,                    //  VB
    HNY_FORMAT_R8_UINT,                     //  VB  CA
    HNY_FORMAT_R8_SINT,                     //  VB  CA
    HNY_FORMAT_R8G8_UNORM,                  //  VB  CA
    HNY_FORMAT_R8G8_SNORM,                  //  VB
    HNY_FORMAT_R8G8_UINT,                   //  VB  CA
    HNY_FORMAT_R8G8_SINT,                   //  VB  CA
    // 4 byte sized components
    HNY_FORMAT_R8G8B8A8_UNORM,              //  VB  CA
    HNY_FORMAT_R8G8B8A8_SNORM,              //  VB
    HNY_FORMAT_R8G8B8A8_UINT,               //  VB  CA
    HNY_FORMAT_R8G8B8A8_SINT,               //  VB  CA
    HNY_FORMAT_R8G8B8A8_SRGB,               //      CA
    HNY_FORMAT_B8G8R8A8_UNORM,              //  VB
    HNY_FORMAT_B8G8R8A8_SRGB,               //      CA
    HNY_FORMAT_A8B8G8R8_UNORM_PACK32,       //  VB  CA
    HNY_FORMAT_A8B8G8R8_SNORM_PACK32,       //  VB
    HNY_FORMAT_A8B8G8R8_UINT_PACK32,        //  VB  CA
    HNY_FORMAT_A8B8G8R8_SINT_PACK32,        //  VB  CA
    HNY_FORMAT_A8B8G8R8_SRGB_PACK32,        //      CA
    // 10/12/14 bit components
    HNY_FORMAT_A2B10G10R10_UNORM_PACK32,    //  VB  CA
    HNY_FORMAT_A2B10G10R10_UINT_PACK32,     //      CA
    // 16 bit components
    HNY_FORMAT_R16_UNORM,                   //  VB
    HNY_FORMAT_R16_SNORM,                   //  VB
    HNY_FORMAT_R16_UINT,                    //  VB  CA
    HNY_FORMAT_R16_SINT,                    //  VB  CA
    HNY_FORMAT_R16_SFLOAT,                  //  VB  CA
    HNY_FORMAT_R16G16_UNORM,                //  VB
    HNY_FORMAT_R16G16_SNORM,                //  VB
    HNY_FORMAT_R16G16_UINT,                 //  VB  CA
    HNY_FORMAT_R16G16_SINT,                 //  VB  CA
    HNY_FORMAT_R16G16_SFLOAT,               //  VB  CA
    HNY_FORMAT_R16G16B16A16_UNORM,          //  VB
    HNY_FORMAT_R16G16B16A16_SNORM,          //  VB
    HNY_FORMAT_R16G16B16A16_UINT,           //  VB  CA
    HNY_FORMAT_R16G16B16A16_SINT,           //  VB  CA
    HNY_FORMAT_R16G16B16A16_SFLOAT,         //  VB  CA
    // 32 bit components
    HNY_FORMAT_R32_UINT,                    //  VB  CA
    HNY_FORMAT_R32_SINT,                    //  VB  CA
    HNY_FORMAT_R32_SFLOAT,                  //  VB  CA
    HNY_FORMAT_R32G32_UINT,                 //  VB  CA
    HNY_FORMAT_R32G32_SINT,                 //  VB  CA
    HNY_FORMAT_R32G32_SFLOAT,               //  VB  CA
    HNY_FORMAT_R32G32B32_UINT,              //  VB
    HNY_FORMAT_R32G32B32_SINT,              //  VB
    HNY_FORMAT_R32G32B32_SFLOAT,            //  VB
    HNY_FORMAT_R32G32B32A32_UINT,           //  VB  CA
    HNY_FORMAT_R32G32B32A32_SINT,           //  VB  CA
    HNY_FORMAT_R32G32B32A32_SFLOAT,         //  VB  CA
} hny_format_t;

typedef enum hny_vertex_input_rate_t {
    HNY_VERTEX_INPUT_RATE_VERTEX,
    HNY_VERTEX_INPUT_RATE_INSTANCE
} hny_vertex_input_rate_t;

typedef enum hny_sample_count_t {
    HNY_SAMPLE_COUNT_1,
    HNY_SAMPLE_COUNT_2,
    HNY_SAMPLE_COUNT_4,
    HNY_SAMPLE_COUNT_8,
    HNY_SAMPLE_COUNT_16,
    HNY_SAMPLE_COUNT_32,
    HNY_SAMPLE_COUNT_64
} hny_sample_count_t;

typedef enum hny_front_face_t {
    HNY_FRONT_FACE_COUNTER_CLOCKWISE,
    HNY_FRONT_FACE_CLOCKWISE
} hny_front_face_t;

typedef enum hny_cull_mode_t {
    HNY_CULL_MODE_NONE,
    HNY_CULL_MODE_FRONT,
    HNY_CULL_MODE_BACK,
    HNY_CULL_MODE_ALL
} hny_cull_mode_t;

typedef enum hny_polygon_mode_t {
    HNY_POLYGON_MODE_FILL,
    HNY_POLYGON_MODE_LINE,
    HNY_POLYGON_MODE_POINT
} hny_polygon_mode_t;

typedef enum hny_primitive_topology_t {
    HNY_PRIMITIVE_TOPOLOGY_POINT_LIST,
    HNY_PRIMITIVE_TOPOLOGY_LINE_LIST,
    HNY_PRIMITIVE_TOPOLOGY_LINE_STRIP,
    HNY_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    HNY_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
    HNY_PRIMITIVE_TOPOLOGY_TRIANGLE_FAN
} hny_primitive_topology_t;

typedef enum hny_shader_stage_t {
    HNY_SHADER_STAGE_VERTEX,
    HNY_SHADER_STAGE_FRAGMENT
} hny_shader_stage_t;

typedef enum hny_command_buffer_level_t {
    HNY_COMMAND_BUFFER_LEVEL_PRIMARY,
    HNY_COMMAND_BUFFER_LEVEL_SECONDARY
} hny_command_buffer_level_t;

// preference->discrete->integrated->virtual->cpu
typedef enum hny_processor_type_t {
    HNY_PROCESSOR_TYPE_OTHER            = 0,
    HNY_PROCESSOR_TYPE_CPU              = 1,
    HNY_PROCESSOR_TYPE_VIRTUAL_GPU      = 2,
    HNY_PROCESSOR_TYPE_INTEGRATED_GPU   = 3,
    HNY_PROCESSOR_TYPE_DISCRETE_GPU     = 4
} hny_processor_type_t;

// immediate->mailbox->fifo<-relaxed
typedef enum hny_present_mode_t {
    HNY_PRESENT_MODE_IMMEDIATE  = 0,
    HNY_PRESENT_MODE_MAILBOX    = 1,
    HNY_PRESENT_MODE_FIFO       = 2,
    HNY_PRESENT_MODE_RELAXED    = 3
} hny_present_mode_t;

typedef struct hny_instance_t hny_instance_t;
typedef struct hny_device_t hny_device_t;
typedef struct hny_surface_t hny_surface_t;
typedef struct hny_swapchain_t hny_swapchain_t;
typedef struct hny_shader_module_t hny_shader_module_t;
typedef struct hny_pipeline_layout_t hny_pipeline_layout_t;
typedef struct hny_graphics_pipeline_t hny_graphics_pipeline_t;
typedef struct hny_command_pool_t hny_command_pool_t;
typedef struct hny_command_buffer_array_t hny_command_buffer_array_t;

typedef struct hny_vertex_binding_t {
    uint32_t                binding;
    uint32_t                stride;
    hny_vertex_input_rate_t input_rate;
} hny_vertex_binding_t;

typedef struct hny_vertex_attribute_t {
    uint32_t        location;
    uint32_t        binding;
    hny_format_t    format;
    uint32_t        offset;
} hny_vertex_attribute_t;

typedef struct hny_shader_stage_info {
    const hny_shader_module_t*  shader_module;
    hny_shader_stage_t          shader_stage;
    const char*                 name;
} hny_shader_stage_info;

// ===== pipeline create info
typedef struct hny_pipeline_shader_stages_t {
    const hny_shader_stage_info*    stages;
    uint32_t                        stage_count;
} hny_pipeline_shader_stages_t;

typedef struct hny_pipeline_vertex_input_state_t {
    const hny_vertex_binding_t*     bindings;
    uint32_t                        binding_count;
    const hny_vertex_attribute_t*   attributes;
    uint32_t                        attribute_count;
} hny_pipeline_vertex_input_state_t;

typedef struct hny_pipeline_input_assembly_state_t {
    hny_primitive_topology_t        topology;
    bool                            primitive_restart;
} hny_pipeline_input_assembly_state_t;

typedef struct hny_pipeline_viewport_state_t {
    uint32_t viewport_count;
    uint32_t scissor_count;
} hny_pipeline_viewport_state_t;

typedef struct hny_rasterization_state_t {
    bool                depth_clamp;
    bool                rasterizer_discard;
    hny_polygon_mode_t  polygon_mode;
    hny_cull_mode_t     cull_mode;
    hny_front_face_t    front_face;
    bool                depth_bias;
    float               depth_bias_constant_factor;
    float               depth_bias_clamp;
    float               depth_bias_slope_factor;
    float               line_width;
} hny_rasterization_state_t;

typedef struct hny_pipeline_multisample_state_t {
    hny_sample_count_t  sample_count;
    bool                sample_shading;
    float               min_sample_shading;
    bool                alpha_to_coverage;
    bool                alpha_to_one;
} hny_pipeline_multisample_state_t;

typedef struct hny_pipeline_rendering_info_t {
    uint32_t            view_mask;
    const hny_format_t* formats;
    uint32_t            format_count;
} hny_pipeline_rendering_info_t;

hny_instance_t* hny_instance_create(const char* name, uint32_t variant, uint32_t major, uint32_t minor, uint32_t patch);
hny_device_t* hny_device_create(const hny_instance_t* instance, hny_processor_type_t pref);
hny_surface_t* hny_surface_create(const hny_instance_t* instance, void* hwnd);
hny_swapchain_t* hny_swapchain_create(
    const hny_device_t* device,
    const hny_surface_t* surface,
    uint32_t width,
    uint32_t height,
    hny_present_mode_t pref
);
hny_shader_module_t* hny_shader_module_create(const hny_device_t* device, const char* path);
hny_pipeline_layout_t* hny_pipeline_layout_create(const hny_device_t* device);
hny_graphics_pipeline_t* hny_graphics_pipeline_create(
    const hny_pipeline_shader_stages_t* shader_stages,
    const hny_pipeline_vertex_input_state_t* vertex_input_state,
    const hny_pipeline_input_assembly_state_t* input_assembly_state,
    const hny_pipeline_viewport_state_t* viewport_state,
    const hny_rasterization_state_t* rasterization_state,
    const hny_pipeline_multisample_state_t* multisample_state,
    const hny_pipeline_rendering_info_t* rendering_info,
    const hny_pipeline_layout_t* layout
);
hny_command_pool_t* hny_command_pool_create(const hny_device_t* device);
hny_command_buffer_array_t* hny_command_buffer_array_allocate(
    const hny_command_pool_t* command_pool,
    hny_command_buffer_level_t level,
    uint32_t count
);

hny_format_t hny_swapchain_format(const hny_swapchain_t* swapchain);

typedef struct hny_sync_object_t hny_sync_object_t;
hny_sync_object_t* hny_sync_objects_create(const hny_device_t* device);
void hny_sync_object_destroy(hny_sync_object_t* sync_object);
void hny_sync_object_draw_frame(
    const hny_sync_object_t* sync_object,
    const hny_swapchain_t* swapchain,
    const hny_command_buffer_array_t* command_buffer_array,
    uint32_t command_buffer_index,
    const hny_graphics_pipeline_t* pipeline
);
void hny_wait_idle(const hny_device_t* device);

void hny_instance_destroy(hny_instance_t* instance);
void hny_device_destroy(hny_device_t* device);
void hny_surface_destroy(hny_surface_t* surface);
void hny_swapchain_destroy(hny_swapchain_t* swapchain);
void hny_shader_module_destroy(hny_shader_module_t* shader_module);
void hny_pipeline_layout_destroy(hny_pipeline_layout_t* pipeline_layout);
void hny_graphics_pipeline_destroy(hny_graphics_pipeline_t* graphics_pipeline);
void hny_command_pool_destroy(hny_command_pool_t* command_pool);
void hny_command_buffer_array_destroy(hny_command_buffer_array_t* command_buffer_array);

bool hny_vk_init(void);

#endif