/** @file device.c
 * @brief Release dahil her profilde çizicinin gerçekten seçtiği aygıtı
 * kaydeder.
 */
#include "../src/renderer/vulkan/internal.h"
#include "check.h"
#include <inttypes.h>
#include <string.h>

static const char *device_type(VkPhysicalDeviceType type) {
  switch (type) {
  case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
    return "discrete";
  case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
    return "integrated";
  case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
    return "virtual";
  case VK_PHYSICAL_DEVICE_TYPE_CPU:
    return "cpu";
  default:
    return "other";
  }
}

int main(int argc, char **argv) {
  CHECK(argc == 1 || (argc == 2 && strcmp(argv[1], "--hardware") == 0));
  MtWindow *window = NULL;
  MtRenderer *renderer = NULL;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot | GPU",
                                          .width = 320,
                                          .height = 240},
                         &window) == MT_SUCCESS);
  CHECK(mt_renderer_create(window, &renderer) == MT_SUCCESS);

  // İlk listelenen aygıt, sunuma uygun olan aygıttan farklı olabilir.
  VkPhysicalDeviceDriverProperties driver;
  driver.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES;
  driver.pNext = NULL;
  VkPhysicalDeviceProperties2 info = {
      .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
      .pNext = &driver};
  vkGetPhysicalDeviceProperties2(renderer->physical, &info);
  const VkPhysicalDeviceProperties *p = &info.properties;
  printf("SDL: %s / %s\nGPU: %s (%s)\n", SDL_GetPlatform(),
         SDL_GetCurrentVideoDriver(), p->deviceName,
         device_type(p->deviceType));
  printf("Vulkan: %u.%u.%u\nDriver: %s | %s | raw=%" PRIu32 "\n",
         VK_API_VERSION_MAJOR(p->apiVersion),
         VK_API_VERSION_MINOR(p->apiVersion),
         VK_API_VERSION_PATCH(p->apiVersion), driver.driverName,
         driver.driverInfo, p->driverVersion);
  fflush(stdout);
  CHECK(mt_renderer_present(renderer, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_wait(renderer) == MT_SUCCESS);
  CHECK(mt_renderer_stats(renderer).frames == 1);
  mt_renderer_destroy(renderer);
  mt_window_destroy(window);

  if (argc == 2 && p->deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU &&
      p->deviceType != VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU) {
    puts("Fiziksel GPU testi için ayrık veya tümleşik bir aygıt gerekiyor.");
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
