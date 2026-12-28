#include <stdio.h>
#include "arp_probe.h"
#include "ui_address_rules.h"

int main(int argc, char **argv) {
  uint32_t sender = 0;
  uint32_t target = 0;
  if (argc != 4 || ui_address_parse(argv[2], &sender) || ui_address_parse(argv[3], &target)) {
    return 2;
  }
  static const char *const names[] = {"no answer", "answered", "failed"};
  printf("%s\n", names[arp_probe(argv[1], sender, target)]);
  return 0;
}
