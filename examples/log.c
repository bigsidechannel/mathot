#include <mathot/mathot.h>

static MtResult set_volume(const MtLogger *logger, int percent) {
  if (percent < 0 || percent > 100)
    return MT_FAIL(logger, MT_ERROR_INVALID_ARGUMENT, "example", "set_volume",
                   "Ses düzeyi 0 ile 100 arasında olmalı.");
  MT_LOG(logger, MT_LOG_INFO, "example", "set_volume", "Değer geçerli.");
  return MT_SUCCESS;
}

int main(void) {
  MtLogger logger = mt_logger_default();
  if (set_volume(&logger, 50) != MT_SUCCESS)
    return 1;
  return set_volume(&logger, 120) != MT_ERROR_INVALID_ARGUMENT;
}
