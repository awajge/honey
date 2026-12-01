#ifndef HONEY_VK_H
#define HONEY_VK_H

#include <stdbool.h>
#include <stdint.h>

// preference->discrete->integrated->virtual->cpu
typedef enum hny_processor_type_t {
    HNY_PROCESSOR_TYPE_OTHER            = 0,
    HNY_PROCESSOR_TYPE_CPU              = 1,
    HNY_PROCESSOR_TYPE_GPU_VIRTUAL      = 2,
    HNY_PROCESSOR_TYPE_GPU_INTEGRATED   = 3,
    HNY_PROCESSOR_TYPE_GPU_DISCRETE     = 4,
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

void hny_instance_destroy(hny_instance_t* instance);
void hny_device_destroy(hny_device_t* device);
void hny_surface_destroy(hny_surface_t* surface);
void hny_swapchain_destroy(hny_swapchain_t* swapchain);

bool hny_vk_init(void);

#endif