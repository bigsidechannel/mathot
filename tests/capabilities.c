#include "../src/renderer/vulkan/internal.h"
#include "check.h"
#include <string.h>

int main(void) {
  MtCapabilities caps = {VK_API_VERSION_1_2, true, true, true};
  CHECK(strstr(mt_vk_missing(caps), "Vulkan 1.3"));
  caps.version = VK_API_VERSION_1_3;
  CHECK(!mt_vk_missing(caps));
  caps.present = false;
  CHECK(strstr(mt_vk_missing(caps), "presentation"));
  caps.sync = false;
  CHECK(strstr(mt_vk_missing(caps), "synchronization2"));
  caps.rendering = false;
  CHECK(strstr(mt_vk_missing(caps), "dynamicRendering"));
  CHECK(strcmp(mt_result_name(MT_ERROR_UNSUPPORTED), "MT_ERROR_UNSUPPORTED") ==
        0);
  return 0;
}
