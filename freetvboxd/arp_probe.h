#ifndef FREETVBOX_ARP_PROBE_H
#define FREETVBOX_ARP_PROBE_H

#include <stdint.h>

enum arp_answer { ARP_NO_ANSWER, ARP_ANSWERED, ARP_FAILED };

enum arp_answer arp_probe(const char *interface, uint32_t sender, uint32_t target);

#endif
