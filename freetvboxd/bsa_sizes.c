#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include "bsa_sizes.h"
#include "bt_bsa.h"
#include "struct_size.h"

#define COUNT_OF(list) (sizeof(list) / sizeof(list)[0])

typedef uint16_t (*bsa_init_fn)(void *request);

static const struct {
  const char *function;
  size_t bytes;
  enum bsa_part part;
} requests[] = {
  {"BSA_MgtOpenInit", 104, BSA_PART_CORE},
  {"BSA_SecSetSecurityInit", 12, BSA_PART_CORE},
  {"BSA_SecSpCfmReplyInit", 8, BSA_PART_CORE},
  {"BSA_SecAddDeviceInit", 416, BSA_PART_CORE},
  {"BSA_SecRemoveDeviceInit", 6, BSA_PART_CORE},
  {"BSA_DmSetConfigInit", 720, BSA_PART_CORE},
  {"BSA_DiscStartInit", 32, BSA_PART_CORE},
  {"BSA_HhEnableInit", 12, BSA_PART_CORE},
  {"BSA_HhOpenInit", 9, BSA_PART_CORE},
  {"BSA_HhAddDevInit", 838, BSA_PART_CORE},
  {"BSA_HhRemoveDevInit", 7, BSA_PART_CORE},
  {"BSA_HhSendDataInit", 804, BSA_PART_CORE},
  {"BSA_BleClAppRegisterInit", 28, BSA_PART_BLE},
  {"BSA_BleClCacheLoadInit", 296, BSA_PART_BLE},
  {"BSA_BleClConnectInit", 8, BSA_PART_BLE},
  {"BSA_BleClReadInit", 136, BSA_PART_BLE},
  {"BSA_AvEnableInit", 32, BSA_PART_SOUND},
  {"BSA_AvRegisterInit", 132, BSA_PART_SOUND},
  {"BSA_AvOpenInit", 9, BSA_PART_SOUND},
  {"BSA_AvStartInit", 28, BSA_PART_SOUND},
};

static void fill_request(void *function, void *bytes);

int bsa_sizes_fit(enum bsa_part part) {
  static const char *const names[] = {"Bluetooth", "Bluetooth battery level", "Bluetooth sound"};
  int too_large = 0;
  int asked = 0;
  int differ = 0;
  for (size_t i = 0; i < COUNT_OF(requests); i++) {
    if (requests[i].part != part) continue;
    void *function = dlsym(RTLD_DEFAULT, requests[i].function);
    const size_t bytes = function ? struct_size_written(fill_request, function) : 0;
    asked++;
    if (bytes == requests[i].bytes) continue;
    differ++;
    too_large += bytes > requests[i].bytes + BSA_REQUEST_ROOM;
    printf("FREETVBOXD MAKER_SIZE NAME=%s BYTES=%u USUAL=%u FITS=%d\n", requests[i].function,
      (unsigned)bytes, (unsigned)requests[i].bytes, bytes <= requests[i].bytes + BSA_REQUEST_ROOM);
  }
  printf("FREETVBOXD MAKER_BLUETOOTH PART=\"%s\" ASKED=%d DIFFER=%d\n", names[part], asked, differ);
  if (too_large) printf("FREETVBOXD FEATURE_OFF NAME=\"%s\" REASON=request_size\n", names[part]);
  return !too_large;
}

static void fill_request(void *function, void *bytes) {
  ((bsa_init_fn)(uintptr_t)function)(bytes);
}
