#include <stdio.h>
#include "copy_protection.h"

int main(void) {
  uint32_t version = COPY_PROTECTION_VERSION_2_2;
  const int rc = BHDM_HDCP_GetHdcpVersion(NULL, &version);
  const int ok = !rc && version == COPY_PROTECTION_VERSION_1;
  printf(ok ? "copy_protection_test ok\n" : "FAILED copy protection version\n");
  return ok ? 0 : 1;
}
