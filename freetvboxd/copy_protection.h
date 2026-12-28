#ifndef COPY_PROTECTION_H
#define COPY_PROTECTION_H
#include <stdint.h>

#define COPY_PROTECTION_VERSION_1 1
#define COPY_PROTECTION_VERSION_2_2 3

int BHDM_HDCP_GetHdcpVersion(void *hdmi, uint32_t *version);

#endif
