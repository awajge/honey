#ifndef HONEY_VK_H
#define HONEY_VK_H

#include <stdbool.h>
#include <stdint.h>

typedef enum hny_debug_utils_message_severity_t {
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_SENTINEL,
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE,
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_INFO,
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING,
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR
} hny_debug_utils_message_severity_t;

typedef enum hny_debug_utils_message_type_flag_bit_t {
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_SENTINEL                  = 0u,
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_GENERAL                   = 1u << 0,
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_VALIDATION                = 1u << 1,
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_PERFORMANCE               = 1u << 2,
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_DEVICE_ADDRESS_BINDING    = 1u << 3,
} hny_debug_utils_message_type_flag_bit_t;
typedef uint32_t hny_debug_utils_message_type_flags_t;

typedef void (*hny_debug_utils_messenger_callback_fn_t)(
    hny_debug_utils_message_severity_t,
    hny_debug_utils_message_type_flags_t,
    const char*
);

typedef struct hny_instance_t hny_instance_t;
typedef struct hny_debug_utils_messenger_t hny_debug_utils_messenger_t;
typedef struct hny_physical_device_t hny_physical_device_t;
typedef struct hny_device_t hny_device_t;
typedef struct hny_surface_khr_t hny_surface_khr_t;
typedef struct hny_swapchain_khr_t hny_swapchain_khr_t;

hny_instance_t* hny_instance_create(
    const char* application_name,
    const char* engine_name
);
hny_debug_utils_messenger_t* hny_debug_utils_messenger_create(
    hny_instance_t* instance,
    hny_debug_utils_messenger_callback_fn_t debug_utils_messenger_callback
);
hny_physical_device_t* hny_physical_device_create(hny_instance_t* instance);
hny_device_t* hny_device_create(hny_physical_device_t* physical_device);
hny_surface_khr_t* hny_surface_khr_create(hny_instance_t* instance, void* hwnd);
hny_swapchain_khr_t* hny_swapchain_khr_create(hny_device_t* device, hny_surface_khr_t* surface_khr, uint32_t width, uint32_t height);

void hny_instance_destroy(hny_instance_t* instance);
void hny_debug_utils_messenger_destroy(hny_debug_utils_messenger_t* debug_utils_messenger);
void hny_physical_device_destroy(hny_physical_device_t* physical_device);
void hny_device_destroy(hny_device_t* device);
void hny_surface_khr_destroy(hny_surface_khr_t* surface_khr);
void hny_swapchain_khr_destroy(hny_swapchain_khr_t* swapchain_khr);

bool hny_vk_init(void);

#endif