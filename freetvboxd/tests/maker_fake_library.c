#include <stdint.h>
#include <string.h>

#define OBJECT_BYTES 104204
#define SETTINGS_BYTES 228

char gSettopParams[OBJECT_BYTES] __attribute__((aligned(8)));

static uint32_t word(int offset) {
  uint32_t value;
  memcpy(&value, gSettopParams + offset, sizeof value);
  return value;
}

int ys_get_default_settings(void *settings) {
  memset(settings, 0, SETTINGS_BYTES);
  return 0;
}

int ys_get_settings(void *settings) {
#ifdef OTHER_SETTINGS
  memset(settings, 0, SETTINGS_BYTES);
#else
  memcpy(settings, gSettopParams, SETTINGS_BYTES);
#endif
  return 0;
}

void *yhw_vout_getHybroadNexusWindowHandle(void) { return (void *)(uintptr_t)word(236); }

#ifndef WITHOUT_WITNESSES
uint32_t ys_get_hdcp_mode(void) { return word(HDCP_AT); }

int yhw_aout_getSpdifOutputMode(uint32_t *mode) {
  if (!mode) return -100;
  *mode = word(20);
  return 0;
}
#endif
