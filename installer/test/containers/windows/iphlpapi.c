#include <arpa/inet.h>
#include <net/if.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static char added[INET_ADDRSTRLEN];
static char card[IF_NAMESIZE];
static int prefix;

static uint32_t run(const char *action) {
  char command[128];
  snprintf(command, sizeof command, "ip addr %s %s/%d dev %s", action, added, prefix, card);
  return system(command) == 0 ? 0 : 87;
}

uint32_t AddIPAddress(uint32_t address, uint32_t mask, uint32_t index, uint32_t *context,
                      uint32_t *instance) {
  prefix = __builtin_popcount(mask);
  if ((ntohl(mask) != 0xffffff00 && ntohl(mask) != 0xff000000) || !if_indextoname(index, card)) return 87;
  inet_ntop(AF_INET, &address, added, sizeof added);
  *context = 4711;
  *instance = 1;
  return run("add");
}

uint32_t DeleteIPAddress(uint32_t context) { return context == 4711 ? run("del") : 1168; }
