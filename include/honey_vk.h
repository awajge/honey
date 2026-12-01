#ifndef HONEY_VK_H
#define HONEY_VK_H

#include <stdbool.h>
#include <stdint.h>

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
hny_device_t* hny_device_create(hny_instance_t* instance);
hny_surface_t* hny_surface_create(hny_instance_t* instance, void* hwnd);
hny_swapchain_t* hny_swapchain_create(
    hny_device_t* device,
    hny_surface_t* surface,
    uint32_t width,
    uint32_t height,
    hny_present_mode_t preferred
);

void hny_instance_destroy(hny_instance_t* instance);
void hny_device_destroy(hny_device_t* physical_device);
void hny_surface_destroy(hny_surface_t* surface_khr);
void hny_swapchain_destroy(hny_swapchain_t* swapchain_khr);

bool hny_vk_init(void);

#endif