// FH2 native renderer: a thread that records the Vulkan commands for the ring thread (fh2_nativo_grabador).
//
// The ring thread spends about 3 us of each draw inside the driver (vkCmdBindPipeline, set 4, vkCmdDrawIndexed). With
// this, the vkCmd* functions the renderer calls only copy their arguments to a queue, and one thread replays them in
// the same order. vkEndCommandBuffer and everything else that needs the recorded state waits for the queue first, so
// the command buffers are the same as without the thread.
#pragma once

#include <rex/ui/vulkan/device.h>

namespace nfsmw::nativo::grabador {

// The function table for the renderer: the device's own table when the cvar is off.
const rex::ui::vulkan::VulkanDevice::Functions& Funciones(const rex::ui::vulkan::VulkanDevice* dispositivo);

// vkGetDeviceProcAddr for the vkCmd* functions that table does not have. A command recorded around the queue would go
// to the command buffer out of order, so every vkCmd* function has to come from here or from Funciones.
PFN_vkVoidFunction Pedir(const rex::ui::vulkan::VulkanDevice* dispositivo, const char* nombre);

}  // namespace nfsmw::nativo::grabador
