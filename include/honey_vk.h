#ifndef HONEY_VK_H
#define HONEY_VK_H

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t hny_flags_t;

typedef enum hny_debug_utils_message_severity_flag_bits_t {
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE    = 0x00000001,
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_INFO       = 0x00000010,
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING    = 0x00000100,
    HNY_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR      = 0x00001000
} hny_debug_utils_message_severity_flag_bits_t;
typedef hny_flags_t hny_debug_utils_message_severity_flags_t;

typedef enum hny_debug_utils_message_type_flag_bits_t {
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_GENERAL                   = 0x00000001,
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_VALIDATION                = 0x00000002,
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_PERFORMANCE               = 0x00000004,
    HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_DEVICE_ADDRESS_BINDING    = 0x00000008,
} hny_debug_utils_message_type_flag_bits_t;
typedef hny_flags_t hny_debug_utils_message_type_flags_t;

typedef void (*hny_debug_utils_messenger_callback_fn_t)(
    hny_debug_utils_message_severity_flag_bits_t,
    hny_debug_utils_message_type_flags_t,
    const char*
);

typedef struct hny_instance_t hny_instance_t;
typedef struct hny_debug_utils_messenger_t hny_debug_utils_messenger_t;
typedef struct hny_physical_device_t hny_physical_device_t;
typedef struct hny_device_t hny_device_t;
typedef struct hny_surface_t hny_surface_t;
typedef struct hny_swapchain_t hny_swapchain_t;

hny_instance_t* hny_instance_create(const char* name, uint32_t variant, uint32_t major, uint32_t minor, uint32_t patch);
hny_debug_utils_messenger_t* hny_debug_utils_messenger_create(
    hny_instance_t* instance,
    hny_debug_utils_messenger_callback_fn_t callback,
    hny_debug_utils_message_severity_flags_t severity_flags,
    hny_debug_utils_message_type_flags_t message_type_flags
);
hny_physical_device_t* hny_physical_device_create(hny_instance_t* instance);
hny_device_t* hny_device_create(hny_physical_device_t* physical_device);
hny_surface_t* hny_surface_create(hny_instance_t* instance, void* hwnd);
hny_swapchain_t* hny_swapchain_create(hny_device_t* device, hny_surface_t* surface_khr, uint32_t width, uint32_t height);

void hny_instance_destroy(hny_instance_t* instance);
void hny_debug_utils_messenger_destroy(hny_debug_utils_messenger_t* debug_utils_messenger);
void hny_physical_device_destroy(hny_physical_device_t* physical_device);
void hny_device_destroy(hny_device_t* device);
void hny_surface_destroy(hny_surface_t* surface_khr);
void hny_swapchain_destroy(hny_swapchain_t* swapchain_khr);

bool hny_vk_init(void);

#endif