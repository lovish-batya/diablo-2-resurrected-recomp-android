#include <vulkan/vulkan.h>
#include <cstring>
#include <iostream>
#include <vector>

int main() {
    VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
    app.pApplicationName="synthetic-fsr-fp16-capabilities";
    app.apiVersion=VK_API_VERSION_1_1;
    VkInstanceCreateInfo ci{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO}; ci.pApplicationInfo=&app;
    VkInstance instance{};
    if(vkCreateInstance(&ci,nullptr,&instance)!=VK_SUCCESS) return 1;
    uint32_t count=0;
    if(vkEnumeratePhysicalDevices(instance,&count,nullptr)!=VK_SUCCESS || !count) return 2;
    std::vector<VkPhysicalDevice> devices(count);
    if(vkEnumeratePhysicalDevices(instance,&count,devices.data())!=VK_SUCCESS) return 3;
    for(auto p:devices) {
        VkPhysicalDeviceProperties props{}; vkGetPhysicalDeviceProperties(p,&props);
        uint32_t n=0;
        if(vkEnumerateDeviceExtensionProperties(p,nullptr,&n,nullptr)!=VK_SUCCESS) return 4;
        std::vector<VkExtensionProperties> ext(n);
        if(vkEnumerateDeviceExtensionProperties(p,nullptr,&n,ext.data())!=VK_SUCCESS) return 5;
        auto has=[&](const char* s) {
            for(const auto& e:ext) if(std::strcmp(e.extensionName,s)==0) return true;
            return false;
        };
        const bool float16_ext=has(VK_KHR_SHADER_FLOAT16_INT8_EXTENSION_NAME);
        const bool core12=props.apiVersion>=VK_API_VERSION_1_2;
        VkPhysicalDeviceShaderFloat16Int8Features f16{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_FLOAT16_INT8_FEATURES};
        VkPhysicalDevice16BitStorageFeatures storage{
            VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_16BIT_STORAGE_FEATURES};
        VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        features.pNext=&storage;
        if(float16_ext || core12) storage.pNext=&f16;
        vkGetPhysicalDeviceFeatures2(p,&features);
        std::cout << "device=" << props.deviceName << " api="
                  << VK_VERSION_MAJOR(props.apiVersion) << "."
                  << VK_VERSION_MINOR(props.apiVersion) << "."
                  << VK_VERSION_PATCH(props.apiVersion)
                  << " KHR_shader_float16_int8=" << float16_ext
                  << " shaderFloat16=" << f16.shaderFloat16
                  << " shaderInt8=" << f16.shaderInt8
                  << " shaderInt16=" << features.features.shaderInt16
                  << " KHR_16bit_storage=" << has(VK_KHR_16BIT_STORAGE_EXTENSION_NAME)
                  << " storageBuffer16BitAccess=" << storage.storageBuffer16BitAccess
                  << " uniformAndStorageBuffer16BitAccess=" << storage.uniformAndStorageBuffer16BitAccess
                  << " storagePushConstant16=" << storage.storagePushConstant16
                  << " storageInputOutput16=" << storage.storageInputOutput16 << "\n";
    }
    vkDestroyInstance(instance,nullptr);
}
