/*
 * The driver symbols of a Switch build without Mesa's NVK
 * (REXGLUE_SWITCH_NO_NVK, cmake/rexglue_switch.cmake): the title draws with its
 * own renderer. The SDK links vkGetInstanceProcAddr and vkDestroyInstance by
 * name and gets every other Vulkan function through them, so creating a Vulkan
 * instance fails cleanly here.
 */
#include <errno.h>
#include <malloc.h>
#include <stddef.h>

/* newlib declares it and does not define it; the driver archive brought one. */
int posix_memalign(void** out, size_t alignment, size_t size) {
  if (alignment < sizeof(void*) || (alignment & (alignment - 1))) return EINVAL;
  void* block = memalign(alignment, size);
  if (!block && size) return ENOMEM;
  *out = block;
  return 0;
}

typedef void (*vulkan_function)(void);

vulkan_function vkGetInstanceProcAddr(void* instance, const char* name) {
  (void)instance;
  (void)name;
  return NULL;
}

void vkDestroyInstance(void* instance, const void* allocator) {
  (void)instance;
  (void)allocator;
}
