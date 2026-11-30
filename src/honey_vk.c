#define VK_NO_PROTOTYPES
#define VK_USE_PLATFORM_WIN32_KHR
#define VOLK_IMPLEMENTATION
#define WIN32_LEAN_AND_MEAN

#include "honey_vk.h"
#include "internal.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <vulkan/vulkan.h>
#include <Volk/volk.h>
#include <cglm/cglm.h>
#include <windows.h>

#define HNY_TARGET_API_VER VK_API_VERSION_1_3
#define LOG printf("here\n")

// hardcoded instance-creation assets 
static const char* const validation_layers[] = {
    "VK_LAYER_KHRONOS_validation"
};
static const uint32_t validation_layer_count = sizeof validation_layers / sizeof *validation_layers;

static const char* const extensions[] = {
    VK_EXT_DEBUG_UTILS_EXTENSION_NAME,
    VK_KHR_SURFACE_EXTENSION_NAME,
    VK_KHR_WIN32_SURFACE_EXTENSION_NAME,
    VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME
};
static const uint32_t extension_count = sizeof extensions / sizeof *extensions;

// below are used for both physical and logical device
static VkFlags required_queue_family_flags = (
    VK_QUEUE_GRAPHICS_BIT
);

// device features check
/*
 * it is hardcoded into physical and logical device creation that we check for
 *  required_device_features_v11.shaderDrawParameters
 *  required_device_features_v13.dynamicRendering
 *  required_device_features_eds.extendedDynamicState
 * required_device_features_2 is the start of the chain
 */
static VkPhysicalDeviceVulkan11Features required_device_features_v11 = {
    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
    .pNext = NULL
};

static VkPhysicalDeviceVulkan13Features required_device_features_v13 = {
    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
    .pNext = &required_device_features_v11
};

static VkPhysicalDeviceExtendedDynamicStateFeaturesEXT required_device_features_eds = {
    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_FEATURES_EXT,
    .pNext = &required_device_features_v13
};

static VkPhysicalDeviceFeatures2 required_device_features_2 = {
    .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
    .pNext = &required_device_features_eds
};

// ========== hny_instance_t (VkInstance) ========== //
/**
 * vk_instance: the instance to wrap
 */
struct hny_instance_t {
    VkInstance vk_instance;
    struct VolkInstanceTable vk_instance_table;
};

/*
 * creates a hny_instance with validation layers & extensions. this hardcodes application &
 * engine version numbers as well as targeted vulkan api version, as well as disregards layer-specific
 * extensions, instead assuming that there are none.
 */
hny_instance_t* hny_instance_create(
    const char* application_name,
    const char* engine_name
) {
    if (!application_name) return NULL;
    if (!engine_name) return NULL;

    VkResult vk_result;

    // define ptrs that will be dynamically allocated for cleanup label
    VkLayerProperties* vk_layer_properties = NULL;
    VkExtensionProperties* vk_extension_properties = NULL;

    hny_instance_t* instance = calloc(1, sizeof *instance);
    if (!instance)
        goto cleanup;

    // ====== validation layers
    if (!validation_layers || !validation_layer_count)
        goto skip_validation_layers;
    
    u32 vk_layer_property_count;
    
    vk_result = vkEnumerateInstanceLayerProperties(&vk_layer_property_count, NULL);
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    vk_layer_properties = malloc(vk_layer_property_count * sizeof *vk_layer_properties);
    if (!vk_layer_properties)
        goto cleanup;
    vk_result = vkEnumerateInstanceLayerProperties(&vk_layer_property_count, vk_layer_properties);
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    
    for (u32 i = 0; i < validation_layer_count; ++i) {
        for (u32 j = 0; j < vk_layer_property_count; ++j) {
            if (!strcmp(vk_layer_properties[j].layerName, validation_layers[i]))
                goto validation_layer_found;
        }
        goto cleanup;
        validation_layer_found:;
    }
    skip_validation_layers:;
    
    // ===== extensions
    if (!extensions || !extension_count)
        goto skip_extensions;
    
    u32 vk_extension_property_count;

    // hardcoded: we assume non-layer based extenensions w/ first NULL
    vk_result = vkEnumerateInstanceExtensionProperties(NULL, &vk_extension_property_count, NULL);
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    vk_extension_properties = malloc(vk_extension_property_count * sizeof *vk_extension_properties);
    if (!vk_extension_properties)
        goto cleanup;
    vk_result = vkEnumerateInstanceExtensionProperties(NULL, &vk_extension_property_count, vk_extension_properties);
    if (vk_result != VK_SUCCESS)
        goto cleanup;

    for (u32 i = 0; i < extension_count; ++i) {
        for (u32 j = 0; j < vk_extension_property_count; ++j) {
            if (!strcmp(vk_extension_properties[j].extensionName, extensions[i]))
                goto extension_found;
        }
        goto cleanup;
        extension_found:;
    }
    skip_extensions:;
    
    // ===== application info
    // hardcoded: target vulkan 1.3, disregard application & engine version
    const VkApplicationInfo app_info = {
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = application_name,
        .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
        .pEngineName = engine_name,
        .engineVersion = VK_MAKE_VERSION(1, 0, 0),
        .apiVersion = HNY_TARGET_API_VER
    };

    // ===== instance create info
    VkInstanceCreateInfo create_info = {
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app_info,
        .enabledLayerCount = validation_layer_count,
        .ppEnabledLayerNames = validation_layers,
        .enabledExtensionCount = extension_count,
        .ppEnabledExtensionNames = extensions
    };
    
    vk_result = vkCreateInstance(&create_info, NULL, &instance->vk_instance);
    if (vk_result != VK_SUCCESS)
        goto cleanup;

    free(vk_layer_properties);
    free(vk_extension_properties);
    volkLoadInstanceTable(&instance->vk_instance_table, instance->vk_instance);
    return instance;

    cleanup:
        free(vk_layer_properties);
        free(vk_extension_properties);
        free(instance);
        return NULL;
}

/*
 * destroys the hny_instance_t 
 */
void hny_instance_destroy(hny_instance_t* instance) {
    if (instance) {
        instance->vk_instance_table.vkDestroyInstance(instance->vk_instance, NULL);
        free(instance);
    }
}

// ========== hny_debug_utils_messenger_t (VkDebugUtilsMessengerEXT) ========== //
/*
 * vk_instance: the instance the vk_debug... is tied to (max 1)
 * vk_debug...: the actual messenger (instances can have multiple) 
 */
struct hny_debug_utils_messenger_t {
    hny_instance_t* instance;
    hny_debug_utils_messenger_callback_fn_t debug_utils_messenger_callback;
    VkDebugUtilsMessengerEXT vk_debug_utils_messenger;
};

/**
 * currently only gives bacak the callback data's message
 */
static VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(VkDebugUtilsMessageSeverityFlagBitsEXT vk_severity,
    VkDebugUtilsMessageTypeFlagsEXT vk_type,
    const VkDebugUtilsMessengerCallbackDataEXT* vk_pCallbackData,
    void* vk_pUserData
) {
    hny_debug_utils_message_severity_t severity = HNY_DEBUG_UTILS_MESSAGE_SEVERITY_SENTINEL;
    hny_debug_utils_message_type_flags_t type = HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_SENTINEL;
    const char* message = NULL;

    switch (vk_severity) {
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT: {
            severity = HNY_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE;
            break;
        }
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT: {
            severity = HNY_DEBUG_UTILS_MESSAGE_SEVERITY_INFO;
            break;
        }
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT: {
            severity = HNY_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING;
            break;
        }
        case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT: {
            severity = HNY_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR;
            break;
        }
        default: {
            severity = HNY_DEBUG_UTILS_MESSAGE_SEVERITY_SENTINEL;
            break;
        }
    }

    if (vk_type & VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT)
        type |= HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_GENERAL;
    if (vk_type & VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT)
        type |= HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_VALIDATION;
    if (vk_type & VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT)
        type |= HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_PERFORMANCE;
    if (vk_type & VK_DEBUG_UTILS_MESSAGE_TYPE_DEVICE_ADDRESS_BINDING_BIT_EXT)
        type |= HNY_DEBUG_UTILS_MESSAGE_TYPE_FLAG_BIT_DEVICE_ADDRESS_BINDING;

    message = vk_pCallbackData->pMessage;

    if (vk_pUserData)
        ((hny_debug_utils_messenger_t*) vk_pUserData)->debug_utils_messenger_callback(severity, type, message);
    // don't abort the operation that triggered the callback
    return VK_FALSE;
}

/*
 * creates a hny_debug_utils_messenger_t with:
 * severity flags: warning | error
 * message type flags: general | performance | validation
 */
hny_debug_utils_messenger_t* hny_debug_utils_messenger_create(
    hny_instance_t* instance,
    hny_debug_utils_messenger_callback_fn_t debug_utils_messenger_callback
) {
    if (!instance)
        return NULL;
    if (!debug_utils_messenger_callback)
        return NULL;
    
    VkResult vk_result;

    hny_debug_utils_messenger_t* debug_utils_messenger = calloc(1, sizeof *debug_utils_messenger);
    if (!debug_utils_messenger)
        return NULL;

    debug_utils_messenger->debug_utils_messenger_callback = debug_utils_messenger_callback;  

    // hardcoded
    VkDebugUtilsMessageSeverityFlagsEXT severity_flags = (
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT
    );

    // hardcoded
    VkDebugUtilsMessageTypeFlagsEXT message_type_flags = (
        VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT |
        VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT
    );
    
    // dynamic for severity_flags & message_type_flags
    VkDebugUtilsMessengerCreateInfoEXT debug_create_info = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
        .messageSeverity = severity_flags,
        .messageType = message_type_flags,
        .pfnUserCallback = debug_callback,
        .pUserData = debug_utils_messenger
    };
    
    vk_result = instance->vk_instance_table.vkCreateDebugUtilsMessengerEXT(
        instance->vk_instance,
        &debug_create_info,
        NULL,
        &debug_utils_messenger->vk_debug_utils_messenger
    );
    if (vk_result != VK_SUCCESS)
        return free(debug_utils_messenger), NULL;

    debug_utils_messenger->instance = instance;
    return debug_utils_messenger;
}

/*
 * destroys the hny_debug_utils_messenger_t
 */
void hny_debug_utils_messenger_destroy(hny_debug_utils_messenger_t* debug_utils_messenger) {
    if (debug_utils_messenger) {
        debug_utils_messenger->instance->vk_instance_table.vkDestroyDebugUtilsMessengerEXT(
            debug_utils_messenger->instance->vk_instance,
            debug_utils_messenger->vk_debug_utils_messenger,
            NULL
        );
        free(debug_utils_messenger);
    }
}

// ========== hny_physical_device_t (VkPhysicalDevice) ========== //
struct hny_physical_device_t {
    hny_instance_t* instance;
    VkPhysicalDevice vk_physical_device;
};

/*
 * currently, this function scores each found physical device on a set criteria that is pretty
 * limited. this should change. minimum support vulkan 1.3, and required device extensions are
 * decied by honey (only VK_KHR_SWAPCHAIN_EXTENSION_NAME)
 */
hny_physical_device_t* hny_physical_device_create(hny_instance_t* instance) {
    if (!instance)
        return NULL;

    VkResult vk_result;

    // define ptrs that will be dynamically allocated for cleanup label
    VkPhysicalDevice* vk_physical_devices = NULL;

    hny_physical_device_t* physical_device = calloc(1, sizeof *physical_device);
    if (!physical_device)
        goto cleanup;

    // ===== physical devices
    u32 vk_physical_device_count;
    
    vk_result = instance->vk_instance_table.vkEnumeratePhysicalDevices(instance->vk_instance, &vk_physical_device_count, NULL);
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    if (!vk_physical_device_count)
        goto cleanup;
    vk_physical_devices = malloc(vk_physical_device_count * sizeof *vk_physical_devices);
    if (!vk_physical_devices)
        goto cleanup;
    vk_result = instance->vk_instance_table.vkEnumeratePhysicalDevices(
        instance->vk_instance,
        &vk_physical_device_count,
        vk_physical_devices
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    
    // hardcoded
    const char* const required_device_extensions[] = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };
    u32 required_device_extension_count = sizeof required_device_extensions / sizeof *required_device_extensions;
    
    u32 best_physical_device_score = 0, best_physical_device_index = 0;
    for (u32 i = 0; i < vk_physical_device_count; ++i) {
        VkPhysicalDeviceProperties2 physical_device_properties = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2
        };
        instance->vk_instance_table.vkGetPhysicalDeviceProperties2(vk_physical_devices[i], &physical_device_properties);
        
        // ===== filters
        VkExtensionProperties* vk_device_extension_properties = NULL;
        VkQueueFamilyProperties2* vk_device_queue_family_properties = NULL;
        
        // api version compatibility check
        if (physical_device_properties.properties.apiVersion < HNY_TARGET_API_VER)
            goto skip_physical_device_scoring;

        // device extension requirements
        u32 vk_device_extension_property_count;
        vk_result = instance->vk_instance_table.vkEnumerateDeviceExtensionProperties(
            vk_physical_devices[i],
            NULL,
            &vk_device_extension_property_count,
            NULL
        );
        if (vk_result != VK_SUCCESS)
            goto skip_physical_device_scoring;
        vk_device_extension_properties = malloc(vk_device_extension_property_count * sizeof *vk_device_extension_properties);
        if (!vk_device_extension_properties)
            goto skip_physical_device_scoring;
        vk_result = instance->vk_instance_table.vkEnumerateDeviceExtensionProperties(
            vk_physical_devices[i],
            NULL,
            &vk_device_extension_property_count,
            vk_device_extension_properties
        );
        if (vk_result != VK_SUCCESS)
            goto skip_physical_device_scoring;
        
        for (u32 j = 0; j < required_device_extension_count; ++j) {
            for (u32 k = 0; k < vk_device_extension_property_count; ++k) {
                if (!strcmp(vk_device_extension_properties[k].extensionName, required_device_extensions[j]))
                    goto extension_found;
            }
            goto skip_physical_device_scoring;
            extension_found:;
        }
        
        // queue family check
        u32 vk_device_queue_family_property_count;

        instance->vk_instance_table.vkGetPhysicalDeviceQueueFamilyProperties2(
            vk_physical_devices[i],
            &vk_device_queue_family_property_count,
            NULL
        );
        vk_device_queue_family_properties = malloc(vk_device_queue_family_property_count * sizeof *vk_device_queue_family_properties);
        if (!vk_device_queue_family_properties)
            goto skip_physical_device_scoring;
        for (u32 j = 0; j < vk_device_queue_family_property_count; ++j)
            vk_device_queue_family_properties[j] = (VkQueueFamilyProperties2) {
                .sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2,
                .pNext = NULL
            };
        instance->vk_instance_table.vkGetPhysicalDeviceQueueFamilyProperties2(
            vk_physical_devices[i],
            &vk_device_queue_family_property_count,
            vk_device_queue_family_properties
        );
        
        for (u32 j = 0; j < vk_device_queue_family_property_count; ++j) {
            if (
                (vk_device_queue_family_properties[j].queueFamilyProperties.queueFlags & required_queue_family_flags) ==
                required_queue_family_flags
            )
                goto queue_flag_found;
        }
        goto skip_physical_device_scoring;
        queue_flag_found:;

        instance->vk_instance_table.vkGetPhysicalDeviceFeatures2(vk_physical_devices[i], &required_device_features_2);
        if (
            !required_device_features_v11.shaderDrawParameters ||
            !required_device_features_v13.dynamicRendering ||
            !required_device_features_eds.extendedDynamicState
        )
            goto skip_physical_device_scoring;

        u32 physical_device_score = 0;
        switch (physical_device_properties.properties.deviceType) {
            case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU: {
                physical_device_score += 1000;
                break;
            }
            case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: {
                physical_device_score += 500;
                break;
            }
            case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU: {
                physical_device_score += 250;
                break;
            }
            case VK_PHYSICAL_DEVICE_TYPE_CPU: {
                physical_device_score += 100;
                break;
            }
            default:
                physical_device_score += 1;
                break;
        }

        if (physical_device_score > best_physical_device_score) {
            best_physical_device_score = physical_device_score;
            best_physical_device_index = i;
        }

        skip_physical_device_scoring:
            free(vk_device_extension_properties);
            free(vk_device_queue_family_properties);
    }
    
    if (!best_physical_device_score)
        goto cleanup;

    *physical_device = (hny_physical_device_t) {
        .instance = instance,
        .vk_physical_device = vk_physical_devices[best_physical_device_index]
    };

    free(vk_physical_devices);
    return (physical_device);

    cleanup:
        free(physical_device);
        free(vk_physical_devices);
        return NULL;
}

void hny_physical_device_destroy(hny_physical_device_t* physical_device) {
    free(physical_device);
}

// ========== hny_device_t (VkDevice, VkQueue) ========== //
struct hny_device_t {
    hny_physical_device_t* physical_device;
    struct VolkDeviceTable vk_device_table;
    VkDevice vk_device;
    VkQueue vk_graphics_queue;
    u32 graphics_queue_family_index;
};

hny_device_t* hny_device_create(hny_physical_device_t* physical_device) {
    VkResult vk_result;

    VkQueueFamilyProperties2* queue_family_properties = NULL;

    hny_device_t* device = calloc(1, sizeof *device);
    if (!device)
        goto cleanup;

    u32 queue_family_property_count = 0;
    physical_device->instance->vk_instance_table.vkGetPhysicalDeviceQueueFamilyProperties2(
        physical_device->vk_physical_device,
        &queue_family_property_count,
        NULL
    );
    queue_family_properties = malloc(queue_family_property_count * sizeof *queue_family_properties);
    if (!queue_family_properties)
        goto cleanup;
    for (u32 i = 0; i < queue_family_property_count; ++i)
        queue_family_properties[i] = (VkQueueFamilyProperties2) {
            .sType = VK_STRUCTURE_TYPE_QUEUE_FAMILY_PROPERTIES_2
        };
    physical_device->instance->vk_instance_table.vkGetPhysicalDeviceQueueFamilyProperties2(
        physical_device->vk_physical_device,
        &queue_family_property_count,
        queue_family_properties
    );

    // required_queue_family_flags
    u32 graphics_queue_family_index = 0;
    for (u32 i = 0; i < queue_family_property_count; ++i) {
        if ((queue_family_properties[i].queueFamilyProperties.queueCount > 0) &&
            (queue_family_properties[i].queueFamilyProperties.queueFlags & required_queue_family_flags) == required_queue_family_flags
        ) {
            graphics_queue_family_index = i;
            goto queue_family_properties_found;
        }
    }
    goto cleanup;
    queue_family_properties_found:;

    // hardcoded: assume 1 queue & set it at highest priority (1.0f)
    float device_queue_priorities = 1.0f;
    VkDeviceQueueCreateInfo device_queue_create_info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = graphics_queue_family_index,
        .queueCount = 1,
        .pQueuePriorities = &device_queue_priorities,
        .pNext = NULL
    };

    static const char* const required_device_extensions[] = {
        VK_KHR_SWAPCHAIN_EXTENSION_NAME
    };
    u32 required_device_extension_count = sizeof required_device_extensions / sizeof *required_device_extensions;

    // hardcoded: 1 queue create info count, 
    VkDeviceCreateInfo device_create_info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &device_queue_create_info,
        .enabledExtensionCount = required_device_extension_count,
        .ppEnabledExtensionNames = required_device_extensions,
        .pNext = &required_device_features_2,
        .pEnabledFeatures = NULL // must be null w/ pnext ^
    };

    *device = (hny_device_t) {
        .physical_device = physical_device,
        .graphics_queue_family_index = device_queue_create_info.queueFamilyIndex
    };
    vk_result = physical_device->instance->vk_instance_table.vkCreateDevice(
        physical_device->vk_physical_device,
        &device_create_info,
        NULL,
        &device->vk_device
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    volkLoadDeviceTable(&device->vk_device_table, device->vk_device);

    VkDeviceQueueInfo2 device_queue_info = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_INFO_2,
        .queueFamilyIndex = device->graphics_queue_family_index,
        .queueIndex = 0
    };
    device->vk_device_table.vkGetDeviceQueue2(device->vk_device, &device_queue_info, &device->vk_graphics_queue);

    free(queue_family_properties);
    return device;

    cleanup:
        free(queue_family_properties);
        free(device);
        return NULL;
}

void hny_device_destroy(hny_device_t* device) {
    if (device) {
        device->vk_device_table.vkDestroyDevice(device->vk_device, NULL);
        free(device);
    }
}

// ========== hny_surface_khr_t (VkSurfaceKHR) ========== //
struct hny_surface_khr_t {
    hny_instance_t* instance;
    VkSurfaceKHR vk_surface_khr;
};

hny_surface_khr_t* hny_surface_khr_create(hny_instance_t* instance, void* hwnd) {
    if (!instance || !hwnd)
        return NULL;
    
    VkResult vk_result;

    hny_surface_khr_t* surface_khr = calloc(1, sizeof *surface_khr);
    if (!surface_khr)
        goto cleanup;

    if (!hwnd)
        goto cleanup;
    VkWin32SurfaceCreateInfoKHR surface_create_info_khr = {
        .sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR,
        .hwnd = (HWND) hwnd,
        .hinstance = (HINSTANCE) GetWindowLongPtrW((HWND) hwnd, GWLP_HINSTANCE),
    };

    *surface_khr = (hny_surface_khr_t) {
        .instance = instance
    };

    vk_result = instance->vk_instance_table.vkCreateWin32SurfaceKHR(
        instance->vk_instance,
        &surface_create_info_khr,
        NULL,
        &surface_khr->vk_surface_khr
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    
    return surface_khr;

    cleanup:
        free(surface_khr);
        return NULL; 
}

void hny_surface_khr_destroy(hny_surface_khr_t* surface_khr) {
    if (surface_khr) {
        surface_khr->instance->vk_instance_table.vkDestroySurfaceKHR(
            surface_khr->instance->vk_instance,
            surface_khr->vk_surface_khr,
            NULL
        );
        free(surface_khr);
    }
}

// ========== hny_swapchain_khr_t (VkSwapchainKHR, VkSurfaceFormat2KHR, VkExtent2D, VkImage*, VkImageView*) ========== //
struct hny_swapchain_khr_t {
    hny_device_t* device;
    VkSwapchainKHR vk_swapchain_khr;
    VkSurfaceFormat2KHR vk_surface_format;
    VkExtent2D vk_extent;
    VkImage* vk_images;
    u32 vk_image_count;
    VkImageView* vk_image_views;
    u32 vk_image_view_count;
};

hny_swapchain_khr_t* hny_swapchain_khr_create(hny_device_t* device, hny_surface_khr_t* surface_khr, uint32_t width, uint32_t height) {
    if (!device || !surface_khr)
        return NULL;

    hny_swapchain_khr_t* swapchain_khr = calloc(1, sizeof *swapchain_khr);
    if (!swapchain_khr)
        return NULL;

    hny_physical_device_t* physical_device = device->physical_device;

    VkResult vk_result;

    VkSurfaceFormat2KHR* surface_formats_khr = NULL;
    VkPresentModeKHR* present_modes_khr = NULL;
    VkImage* swapchain_images = NULL;
    VkImageView* swapchain_image_views = NULL;

    VkPhysicalDeviceSurfaceInfo2KHR physical_device_surface_info = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SURFACE_INFO_2_KHR,
        .surface = surface_khr->vk_surface_khr,
        .pNext = NULL
    };

    VkSurfaceCapabilities2KHR surface_capabilities_khr = {
        .sType = VK_STRUCTURE_TYPE_SURFACE_CAPABILITIES_2_KHR,
        .surfaceCapabilities = {0}, // querying for this field
        .pNext = NULL
    };

    vk_result = physical_device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceCapabilities2KHR(
        physical_device->vk_physical_device,
        &physical_device_surface_info,
        &surface_capabilities_khr
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;

    // get surface formats
    u32 surface_format_khr_count = 0;
    vk_result = physical_device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceFormats2KHR(
        physical_device->vk_physical_device,
        &physical_device_surface_info,
        &surface_format_khr_count,
        NULL
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    if (!surface_format_khr_count)
        goto cleanup;
    surface_formats_khr = malloc(surface_format_khr_count * sizeof *surface_formats_khr);
    if (!surface_formats_khr)
        goto cleanup;
    for (u32 i = 0; i < surface_format_khr_count; ++i) {
        surface_formats_khr[i] = (VkSurfaceFormat2KHR) {
            .sType = VK_STRUCTURE_TYPE_SURFACE_FORMAT_2_KHR,
            .surfaceFormat = {0},
            .pNext = NULL 
        };
    }
    vk_result = physical_device->instance->vk_instance_table.vkGetPhysicalDeviceSurfaceFormats2KHR(
        physical_device->vk_physical_device,
        &physical_device_surface_info,
        &surface_format_khr_count,
        surface_formats_khr
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;
    
    // get present modes
    u32 present_mode_khr_count = 0;
    vk_result = physical_device->instance->vk_instance_table.vkGetPhysicalDeviceSurfacePresentModesKHR(
        physical_device->vk_physical_device,
        surface_khr->vk_surface_khr,
        &present_mode_khr_count,
        NULL
    );
    if (vk_result != VK_SUCCESS || !present_mode_khr_count)
        goto cleanup;
    present_modes_khr = malloc(present_mode_khr_count * sizeof *present_modes_khr);
    if (!present_modes_khr)
        goto cleanup;
    vk_result = physical_device->instance->vk_instance_table.vkGetPhysicalDeviceSurfacePresentModesKHR(
        physical_device->vk_physical_device,
        surface_khr->vk_surface_khr,
        &present_mode_khr_count,
        present_modes_khr
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;

    // choosing swap surface format
    VkSurfaceFormat2KHR best_surface_format_khr = surface_formats_khr[0];
    for (u32 i = 0; i < surface_format_khr_count; ++i) {
        if (
            surface_formats_khr[i].surfaceFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
            surface_formats_khr[i].surfaceFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR
        ) {
            best_surface_format_khr = surface_formats_khr[i];
            break;
        }
    }

    /*
     * presentmode types:
     * immediate - no vsync, uncapped
     * fifo - frames in flight, vsync - only one guaranteed to be available
     * fiforelaxed - vsync w/ immediate for late frames
     * mailbox - vsync w/ high fps latency reduction
     */
    VkPresentModeKHR best_present_mode_khr = VK_PRESENT_MODE_FIFO_KHR;
    for (u32 i = 0; i < present_mode_khr_count; ++i) {
        if (present_modes_khr[i] == VK_PRESENT_MODE_MAILBOX_KHR) {
            best_present_mode_khr = VK_PRESENT_MODE_MAILBOX_KHR;
            break;
        }
    }

    // surface dictates fixed extent
    VkExtent2D extent = {0};
    if (surface_capabilities_khr.surfaceCapabilities.currentExtent.width != UINT32_MAX)
        extent = surface_capabilities_khr.surfaceCapabilities.currentExtent;
    else {
        width = width < surface_capabilities_khr.surfaceCapabilities.minImageExtent.width
            ? surface_capabilities_khr.surfaceCapabilities.minImageExtent.width
            : width > surface_capabilities_khr.surfaceCapabilities.maxImageExtent.width
                ? surface_capabilities_khr.surfaceCapabilities.maxImageExtent.width
                : width;
        height = height < surface_capabilities_khr.surfaceCapabilities.minImageExtent.height
            ? surface_capabilities_khr.surfaceCapabilities.minImageExtent.height
            : height > surface_capabilities_khr.surfaceCapabilities.maxImageExtent.height
                ? surface_capabilities_khr.surfaceCapabilities.maxImageExtent.height
                : height;
        extent = (VkExtent2D) {
            .width = width,
            .height = height
        };
    }
    
    // request at least 3 images
    u32 min_image_count = surface_capabilities_khr.surfaceCapabilities.minImageCount < 3
        ? 3 
        : surface_capabilities_khr.surfaceCapabilities.minImageCount;
    if (
        surface_capabilities_khr.surfaceCapabilities.maxImageCount > 0 &&
        surface_capabilities_khr.surfaceCapabilities.maxImageCount < min_image_count
    )
        min_image_count = surface_capabilities_khr.surfaceCapabilities.maxImageCount;

    /*
     * creating the swapchain. for info on magic #s, visit
     * https://docs.vulkan.org/tutorial/latest/03_Drawing_a_triangle/01_Presentation/01_Swap_chain.html
     */
    VkImageUsageFlags image_usage_flags = (
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
    );
    VkSwapchainCreateInfoKHR swapchain_create_info_khr = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = surface_khr->vk_surface_khr,
        .minImageCount = min_image_count,
        .imageFormat = best_surface_format_khr.surfaceFormat.format,
        .imageColorSpace = best_surface_format_khr.surfaceFormat.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        .imageUsage = image_usage_flags,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .preTransform = surface_capabilities_khr.surfaceCapabilities.currentTransform,
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = best_present_mode_khr,
        .oldSwapchain = VK_NULL_HANDLE, // TODO: look into this
        .clipped = VK_TRUE,
        .pNext = NULL
    };

    vk_result = device->vk_device_table.vkCreateSwapchainKHR(
        device->vk_device,
        &swapchain_create_info_khr,
        NULL,
        &swapchain_khr->vk_swapchain_khr
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;

    u32 swapchain_image_count = 0;
    vk_result = device->vk_device_table.vkGetSwapchainImagesKHR(
        device->vk_device,
        swapchain_khr->vk_swapchain_khr,
        &swapchain_image_count,
        NULL
    );
    if (vk_result != VK_SUCCESS || !swapchain_image_count)
        goto cleanup;
    swapchain_images = malloc(swapchain_image_count * sizeof *swapchain_images);
    if (!swapchain_images)
        goto cleanup;
    vk_result = device->vk_device_table.vkGetSwapchainImagesKHR(
        device->vk_device,
        swapchain_khr->vk_swapchain_khr,
        &swapchain_image_count,
        swapchain_images
    );
    if (vk_result != VK_SUCCESS)
        goto cleanup;

    /*
     * see https://docs.vulkan.org/tutorial/latest/03_Drawing_a_triangle/01_Presentation/02_Image_views.html
     */
    VkImageViewCreateInfo swapchain_image_view_create_info = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = best_surface_format_khr.surfaceFormat.format,
        .components = {
            .r = VK_COMPONENT_SWIZZLE_IDENTITY,
            .g = VK_COMPONENT_SWIZZLE_IDENTITY,
            .b = VK_COMPONENT_SWIZZLE_IDENTITY,
            .a = VK_COMPONENT_SWIZZLE_IDENTITY
        },
        .subresourceRange = {
            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
            .baseMipLevel = 0,
            .levelCount = 1,
            .baseArrayLayer = 0,
            .layerCount = 1
        }
    };

    u32 swapchain_image_view_count = swapchain_image_count;
    swapchain_image_views = malloc(swapchain_image_count * sizeof *swapchain_image_views);
    if (!swapchain_image_views)
        goto cleanup;
    for (u32 i = 0; i < swapchain_image_count; ++i) {
        swapchain_image_view_create_info.image = swapchain_images[i];
        vk_result = device->vk_device_table.vkCreateImageView(
            device->vk_device,
            &swapchain_image_view_create_info,
            NULL,
            &swapchain_image_views[i]
        );
        if (vk_result != VK_SUCCESS)
            goto cleanup;
    }

    *swapchain_khr = (hny_swapchain_khr_t) {
        .device = device,
        .vk_swapchain_khr = swapchain_khr->vk_swapchain_khr,
        .vk_extent = extent,
        .vk_surface_format = best_surface_format_khr,
        .vk_images = swapchain_images,
        .vk_image_count = swapchain_image_count,
        .vk_image_views = swapchain_khr->vk_image_views,
        .vk_image_view_count = swapchain_image_view_count
    };

    free(surface_formats_khr);
    free(present_modes_khr);
    return swapchain_khr;

    cleanup:
        device->vk_device_table.vkDestroySwapchainKHR(
            device->vk_device,
            swapchain_khr->vk_swapchain_khr,
            NULL
        );
        free(swapchain_khr);
        free(surface_formats_khr);
        free(present_modes_khr);
        free(swapchain_images);
        free(swapchain_image_views);
        return NULL;
}

void hny_swapchain_khr_destroy(hny_swapchain_khr_t* swapchain_khr) {
    if (swapchain_khr) {
        swapchain_khr->device->vk_device_table.vkDestroySwapchainKHR(
            swapchain_khr->device->vk_device,
            swapchain_khr->vk_swapchain_khr,
            NULL
        );
        free(swapchain_khr->vk_images);
        free(swapchain_khr->vk_image_views);
        free(swapchain_khr);
    }
}

bool hny_vk_init(void) {
    return volkInitialize() == VK_SUCCESS;
}