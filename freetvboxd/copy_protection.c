#include <stdint.h>
#include "copy_protection.h"

#ifndef COPY_PROTECTION_ANSWER
#define COPY_PROTECTION_ANSWER COPY_PROTECTION_VERSION_1
#endif

int BHDM_HDCP_GetHdcpVersion(void *hdmi, uint32_t *version) {
  (void)hdmi;
  *version = COPY_PROTECTION_ANSWER;
  return 0;
}
