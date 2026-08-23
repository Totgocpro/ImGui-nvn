#include "imgui_nvn.h"
#include "imgui_backend/imgui_impl_nvn.hpp"
#include "init.h"
#include "lib.hpp"
#include "logger/Logger.hpp"
#include "helpers/memoryHelper.h"
#include "helpers/InputHelper.h"
#include "nvn_CppFuncPtrImpl.h"
#include "nn/fs.h"

nvn::Device *nvnDevice;
nvn::Queue *nvnQueue;
nvn::CommandBuffer *nvnCmdBuf;

static nvn::CommandBuffer* __cmdBuf = nullptr;
static const nvn::TexturePool* __texturePool = nullptr;
static const nvn::SamplerPool* __samplerPool = nullptr;

nvn::DeviceGetProcAddressFunc tempGetProcAddressFuncPtr;

nvn::CommandBufferInitializeFunc tempBufferInitFuncPtr;
nvn::DeviceInitializeFunc tempDeviceInitFuncPtr;
nvn::QueueInitializeFunc tempQueueInitFuncPtr;
nvn::QueuePresentTextureFunc tempPresentTexFunc;
nvn::WindowSetCropFunc tempSetCropFunc;

nvn::CommandBufferSetTexturePoolFunc tempCommandSetTexturePoolFunc;
nvn::CommandBufferSetSamplerPoolFunc tempCommandSetSamplerPoolFunc;

bool hasInitImGui = false;

namespace nvnImGui {
    ImVector<ProcDrawFunc> drawQueue;
}

void setTexturePool(nvn::CommandBuffer* cmdBuf, const nvn::TexturePool* pool) {
    __cmdBuf = cmdBuf;
    __texturePool = pool;

    tempCommandSetTexturePoolFunc(cmdBuf, pool);
}

void setSamplerPool(nvn::CommandBuffer* cmdBuf, const nvn::SamplerPool* pool) {
    __samplerPool = pool;

    tempCommandSetSamplerPoolFunc(cmdBuf, pool);
}

void setCrop(nvn::Window *window, int x, int y, int w, int h) {

    tempSetCropFunc(window, x, y, w, h);

    if (hasInitImGui)
        ImGui::GetIO().DisplaySize = ImVec2(w - x, h - y);
}

void presentTexture(nvn::Queue *queue, nvn::Window *window, int texIndex) {
    // save state; modified by procDraw
    auto* buf = __cmdBuf;
    auto* pool = __texturePool;
    auto* samplerPool = __samplerPool;

    // end previous recording (we dont need to submit)
    buf->EndRecording();

    if (hasInitImGui)
       nvnImGui::procDraw();

    // restore state
    buf->BeginRecording();
    setTexturePool(buf, pool);
    setSamplerPool(buf, samplerPool);
    auto handle = buf->EndRecording();
    queue->SubmitCommands(1, &handle);

    // start new recording back up (for next frame)
    buf->BeginRecording();

    tempPresentTexFunc(queue, window, texIndex);
}

NVNboolean deviceInit(nvn::Device *device, const nvn::DeviceBuilder *builder) {
    NVNboolean result = tempDeviceInitFuncPtr(device, builder);
    nvnDevice = device;
    nvn::nvnLoadCPPProcs(nvnDevice, tempGetProcAddressFuncPtr);
    return result;
}

NVNboolean queueInit(nvn::Queue *queue, const nvn::QueueBuilder *builder) {
    NVNboolean result = tempQueueInitFuncPtr(queue, builder);
    nvnQueue = queue;
    return result;
}

NVNboolean cmdBufInit(nvn::CommandBuffer *buffer, nvn::Device *device) {
    NVNboolean result = tempBufferInitFuncPtr(buffer, device);
    nvnCmdBuf = buffer;

    if (!hasInitImGui) {
        hasInitImGui = nvnImGui::InitImGui();
    }

    return result;
}

nvn::GenericFuncPtrFunc getProc(nvn::Device *device, const char *procName) {
    nvn::GenericFuncPtrFunc ptr = tempGetProcAddressFuncPtr(nvnDevice, procName);

    if (strcmp(procName, "nvnQueueInitialize") == 0) {
        tempQueueInitFuncPtr = (nvn::QueueInitializeFunc) ptr;
        return (nvn::GenericFuncPtrFunc) &queueInit;
    } else if (strcmp(procName, "nvnCommandBufferInitialize") == 0) {
        tempBufferInitFuncPtr = (nvn::CommandBufferInitializeFunc) ptr;
        return (nvn::GenericFuncPtrFunc) &cmdBufInit;
    } else if (strcmp(procName, "nvnQueuePresentTexture") == 0) {
        tempPresentTexFunc = (nvn::QueuePresentTextureFunc) ptr;
        return (nvn::GenericFuncPtrFunc) &presentTexture;
    } else if (strcmp(procName, "nvnDeviceInitialize") == 0) {
        tempDeviceInitFuncPtr = (nvn::DeviceInitializeFunc) ptr;
        return (nvn::GenericFuncPtrFunc) &deviceInit;
    } else if (strcmp(procName, "nvnCommandBufferSetSamplerPool") == 0) {
        tempCommandSetSamplerPoolFunc = (nvn::CommandBufferSetSamplerPoolFunc)ptr;
        return (nvn::GenericFuncPtrFunc) &setSamplerPool;
    } else if (strcmp(procName, "nvnCommandBufferSetTexturePool") == 0) {
        tempCommandSetTexturePoolFunc = (nvn::CommandBufferSetTexturePoolFunc)ptr;
        return (nvn::GenericFuncPtrFunc) &setTexturePool;
    } else if (strcmp(procName, "nvnWindowSetCrop") == 0) {
        tempSetCropFunc = (nvn::WindowSetCropFunc)ptr;
        return (nvn::GenericFuncPtrFunc) &setCrop;
    }

    return ptr;
}

HOOK_DEFINE_TRAMPOLINE(NvnBootstrapHook) {
    static void *Callback(const char *funcName) {

        void *result = Orig(funcName);

        Logger::log("Getting Proc from Bootstrap: %s\n", funcName);

        if (strcmp(funcName, "nvnDeviceInitialize") == 0) {
            tempDeviceInitFuncPtr = (nvn::DeviceInitializeFunc) result;
            return (void *) &deviceInit;
        }
        if (strcmp(funcName, "nvnDeviceGetProcAddress") == 0) {
            tempGetProcAddressFuncPtr = (nvn::DeviceGetProcAddressFunc) result;
            return (void *) &getProc;
        }

        return result;
    }
};

void nvnImGui::addDrawFunc(ProcDrawFunc func) {
    EXL_ASSERT(!drawQueue.contains(func), "Function has already been added to queue!");

    drawQueue.push_back(func);
}

void nvnImGui::procDraw() {    
    ImguiNvnBackend::newFrame();
    ImGui::NewFrame();

    for (auto drawFunc: drawQueue) {
        drawFunc();
    }

    ImGui::Render();
    ImguiNvnBackend::renderDrawData(ImGui::GetDrawData());
}

void nvnImGui::InstallHooks() {
    NvnBootstrapHook::InstallAtSymbol("nvnBootstrapLoader");
}

bool nvnImGui::InitImGui() {
    if (nvnDevice && nvnQueue && nvnCmdBuf) {

        Logger::log("Creating ImGui.\n");

        IMGUI_CHECKVERSION();

        Mem::Init();

        ImGuiMemAllocFunc allocFunc = [](size_t size, void *user_data) {
            (void)user_data;
            void *ptr = Mem::Allocate(size);
            return ptr;
        };

        ImGuiMemFreeFunc freeFunc = [](void *ptr, void *user_data) {
            (void)user_data;
            Mem::Deallocate(ptr);
        };

        ImGui::SetAllocatorFunctions(allocFunc, freeFunc, nullptr);

        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        (void) io;

        ImGui::StyleColorsDark();

        ImguiNvnBackend::NvnBackendInitInfo initInfo = {
                .device = nvnDevice,
                .queue = nvnQueue,
                .cmdBuf = nvnCmdBuf
        };

        Logger::log("Mounting SD Card.\n");
        if(nn::fs::MountSdCardForDebug("sd").isFailure()) {
            Logger::log("Unable to Mount SD!\n");
            return false;
        }
        Logger::log("Initializing Backend.\n");

        ImguiNvnBackend::InitBackend(initInfo);

        Logger::log("Initialized Backend.\n");

        InputHelper::setPort(0); // set input helpers default port to zero


        return true;

    } else {
        Logger::log("Unable to create ImGui Renderer!\n");

        return false;
    }
}