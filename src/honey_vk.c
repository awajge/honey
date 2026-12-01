#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR
#define VOLK_IMPLEMENTATION
#define WIN32_LEAN_AND_MEAN

#define NDEBUG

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
    VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME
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

// ========== hny_instance_t (VkInstance, VolkInstanceTable) ========== //
struct hny_instance_t {
    VkInstance vk_instance;
#ifdef HNY_VALIDATION
    VkDebugUtilsMessengerEXT vk_debug_utils_messenger;
#endif
    struct VolkInstanceTable vk_instance_table;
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
            if (hny_instance->vk_instance) {
                hny_instance->vk_instance_table.vkDestroyInstance(hny_instance->vk_instance, NULL);
            }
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
struct hny_device_t {
    hny_instance_t* instance;
    VkPhysicalDevice vk_physical_device;
    VkDevice vk_device;
    VkQueue vk_queue;
    u32 queue_family_index;
    struct VolkDeviceTable vk_device_table;
};

hny_device_t* hny_device_create(hny_instance_t* instance) {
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

    u32 best_physical_device_type_score = 0;
    u64 best_physical_device_vram_score = 0;
    u32 best_queue_family_index         = UINT32_MAX;
    u32 best_physical_device_index      = UINT32_MAX;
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
        VkPhysicalDeviceVulkan11Features required_device_features_v11 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
            .pNext = NULL
        };
        VkPhysicalDeviceVulkan13Features required_device_features_v13 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
            .pNext = &required_device_features_v11
        };
        VkPhysicalDeviceExtendedDynamicStateFeaturesEXT required_device_features_eds = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,
            .pNext = &required_device_features_v13
        };
        VkPhysicalDeviceFeatures2 required_device_features_2 = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
            .pNext = &required_device_features_eds
        };
        instance->vk_instance_table.vkGetPhysicalDeviceFeatures2(physical_devices[i], &required_device_features_2);
        if (
            !required_device_features_v11.shaderDrawParameters ||
            !required_device_features_v13.dynamicRendering ||
            !required_device_features_eds.extendedDynamicState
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

        // ===== score physical device (GPU type, VRAM)
        u32 physical_device_type_score = 0;
        u64 physical_device_vram_score = 0;
        switch (physical_device_properties.properties.deviceType) {
            case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:      physical_device_type_score += 1000; break;
            case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:    physical_device_type_score += 500;  break;
            case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:       physical_device_type_score += 250;  break;
            case VK_PHYSICAL_DEVICE_TYPE_CPU:               physical_device_type_score += 100;  break;
            default:                                                                            break;
        }

        VkPhysicalDeviceMemoryProperties2 physical_device_memory_property = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2,
        };
        instance->vk_instance_table.vkGetPhysicalDeviceMemoryProperties2(
            physical_devices[i],
            &physical_device_memory_property
        );
        for (u32 j = 0; j < physical_device_memory_property.memoryProperties.memoryHeapCount; ++j)
            if (physical_device_memory_property.memoryProperties.memoryHeaps[j].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
                physical_device_vram_score += physical_device_memory_property.memoryProperties.memoryHeaps[j].size;

        if (
            (physical_device_type_score > best_physical_device_type_score) || 
            (
                physical_device_type_score == best_physical_device_type_score &&
                physical_device_vram_score > best_physical_device_vram_score
            )
        ) {
            best_physical_device_type_score = physical_device_type_score;
            best_physical_device_vram_score = physical_device_vram_score;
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

    VkPhysicalDeviceVulkan11Features required_device_features_v11 = {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
        .pNext                  = NULL,
        .shaderDrawParameters   = VK_TRUE
    };
    VkPhysicalDeviceVulkan13Features required_device_features_v13 = {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext                  = &required_device_features_v11,
        .dynamicRendering       = VK_TRUE
    };
    VkPhysicalDeviceExtendedDynamicStateFeaturesEXT required_device_features_eds = {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,
        .pNext                  = &required_device_features_v13,
        .extendedDynamicState   = VK_TRUE
    };
    VkPhysicalDeviceFeatures2 required_device_features_2 = {
        .sType                  = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext                  = &required_device_features_eds
    };
    VkDeviceCreateInfo device_create_info = {
        .sType                      = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext                      = &required_device_features_2,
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

    fail = false;
    cleanup:
        free(physical_devices);
        if (fail) {
            if (hny_device->vk_device) {
                hny_device->vk_device_table.vkDestroyDevice(hny_device->vk_device, NULL);
            }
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
    hny_instance_t* instance;
    VkSurfaceKHR vk_surface;
};

hny_surface_t* hny_surface_create(hny_instance_t* instance, void* hwnd) {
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
    hny_device_t* device;
    VkSwapchainKHR vk_swapchain;
    VkSurfaceFormat2KHR vk_surface_format;
    VkExtent2D vk_extent;
    VkImage* vk_images;
    VkImageView* vk_image_views;
    u32 vk_image_count;
};

hny_swapchain_t* hny_swapchain_create(hny_device_t* device, hny_surface_t* surface, uint32_t width, uint32_t height) {
    if (!device || !surface || (!width || !height))
        return NULL;

    bool fail       = true;
    VkResult result = VK_SUCCESS;

    hny_swapchain_t* hny_swapchain = calloc(1, sizeof *hny_swapchain);
    if (!hny_swapchain)
        return NULL;

    VkSurfaceFormat2KHR* surface_formats    = NULL;
    VkPresentModeKHR* present_modes         = NULL;
    VkImage* swapchain_images               = NULL;
    VkImageView* swapchain_image_views      = NULL;
    u32 surface_format_count                = 0;
    u32 present_mode_count                  = 0;
    u32 swapchain_image_count               = 0;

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
    VkPhysicalDeviceSurfaceInfo2KHR physical_device_surface_info = {
        .sType      = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR,
        .pNext      = NULL,
        .surface    = surface->vk_surface
    };

    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceFormats2KHR(
        device->vk_physical_device,
        &physical_device_surface_info,
        &surface_format_count,
        NULL
    );
    if (result != VK_SUCCESS || !surface_format_count)
        goto cleanup;
    surface_formats = malloc(surface_format_count * sizeof *surface_formats);
    if (!surface_formats)
        goto cleanup;
    for (u32 i = 0; i < surface_format_count; ++i)
        surface_formats[i] = (VkSurfaceFormat2KHR) {
            .sType = VK_STRUCTURE_TYPE_SURFACE_FORMAT_2_KHR,
        };
    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceFormats2KHR(
        device->vk_physical_device,
        &physical_device_surface_info,
        &surface_format_count,
        surface_formats
    );
    if (result != VK_SUCCESS)
        goto cleanup;
    VkSurfaceFormat2KHR best_surface_format = surface_formats[0];
    for (u32 i = 0; i < surface_format_count; ++i) {
        if (
            surface_formats[i].surfaceFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
            surface_formats[i].surfaceFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR
        ) {
            best_surface_format = surface_formats[i];
            break;
        }
    }
    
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
    for (u32 i = 0; i < present_mode_count; ++i) {
        if (present_modes[i] == VK_PRESENT_MODE_IMMEDIATE_KHR) {
            best_present_mode = present_modes[i];
            break;
        } else if (present_modes[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
            best_present_mode = present_modes[i];
        }
    }

    VkSurfaceCapabilities2KHR surface_capabilities = {
        .sType = VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR,
    };
    result = device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceCapabilities2KHR(
        device->vk_physical_device,
        &physical_device_surface_info,
        &surface_capabilities
    );
    if (result != VK_SUCCESS)
        goto cleanup;

    // ===== create extent w/ clamped user width & height to surface capability extent
    VkExtent2D extent = {0};
    if (surface_capabilities.surfaceCapabilities.currentExtent.width != UINT32_MAX)
        extent = surface_capabilities.surfaceCapabilities.currentExtent;
    else { // clamp width & height
        width = width < surface_capabilities.surfaceCapabilities.minImageExtent.width
            ? surface_capabilities.surfaceCapabilities.minImageExtent.width
            : width > surface_capabilities.surfaceCapabilities.maxImageExtent.width
                ? surface_capabilities.surfaceCapabilities.maxImageExtent.width
                : width;
        height = height < surface_capabilities.surfaceCapabilities.minImageExtent.height
            ? surface_capabilities.surfaceCapabilities.minImageExtent.height
            : height > surface_capabilities.surfaceCapabilities.maxImageExtent.height
                ? surface_capabilities.surfaceCapabilities.maxImageExtent.height
                : height;
        extent.width = width;
        extent.height = height;
    }
    if (!extent.width || !extent.height)
        goto cleanup;
    
    // ===== define min image count
    u32 min_image_count = surface_capabilities.surfaceCapabilities.minImageCount + 1;
    if (
        surface_capabilities.surfaceCapabilities.maxImageCount > 0 &&
        surface_capabilities.surfaceCapabilities.maxImageCount < min_image_count
    )
        min_image_count = surface_capabilities.surfaceCapabilities.maxImageCount;

    // ===== create swapchain with hardcoded color attachment bit
    //       see https://docs.vulkan.org/tutorial/latest/03_Drawing_a_triangle/01_Presentation/01_Swap_chain.html
    VkSwapchainCreateInfoKHR swapchain_create_info_khr = {
        .sType                  = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .pNext                  = NULL,
        .flags                  = 0,
        .surface                = surface->vk_surface,
        .minImageCount          = min_image_count,
        .imageFormat            = best_surface_format.surfaceFormat.format,
        .imageColorSpace        = best_surface_format.surfaceFormat.colorSpace,
        .imageExtent            = extent,
        .imageArrayLayers       = 1, // general for 2D image rendering
        .imageUsage             = required_image_usage_flags,
        .imageSharingMode       = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount  = 0, // uses w/ ^ - only 1 queue family owns image at a time
        .pQueueFamilyIndices    = NULL, // w/ ^
        .preTransform           = surface_capabilities.surfaceCapabilities.currentTransform,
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
        .format             = best_surface_format.surfaceFormat.format,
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
                    if (swapchain_image_views[i] != VK_NULL_HANDLE) {
                        device->vk_device_table.vkDestroyImageView(
                            device->vk_device,
                            swapchain_image_views[i],
                            NULL
                        );
                    }
                }
            }
            if (hny_swapchain->vk_swapchain != VK_NULL_HANDLE) {
                device->vk_device_table.vkDestroySwapchainKHR(
                    device->vk_device,
                    hny_swapchain->vk_swapchain,
                    NULL
                );
            }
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

    return volkInitialize() == VK_SUCCESS;
}