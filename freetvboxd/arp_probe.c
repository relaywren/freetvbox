#include <arpa/inet.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <netpacket/packet.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include "arp_probe.h"
#include "monotonic.h"

#define TRIES 3
#define TRY_MS 700
#define ARP_ETHERNET 1
#define ARP_REQUEST 1
#define ARP_REPLY 2
#define MAC_BYTES 6

struct arp_packet {
  uint16_t hardware;
  uint16_t protocol;
  uint8_t mac_bytes;
  uint8_t address_bytes;
  uint16_t operation;
  uint8_t sender_mac[MAC_BYTES];
  uint8_t sender_address[4];
  uint8_t target_mac[MAC_BYTES];
  uint8_t target_address[4];
} __attribute__((packed));

static const char *const own_interfaces[] = {"eth0", "wlan0"};

static enum arp_answer probe_on(int socket_fd, const char *interface, uint32_t sender,
  uint32_t target);
static int send_request(int socket_fd, int index, const uint8_t *mac, uint32_t sender,
  uint32_t target);
static int answered_within(int socket_fd, uint32_t target, int wait_ms);
static int answers(const struct arp_packet *packet, uint32_t target);
static int from_this_box(const uint8_t *mac);
static int mac_of(int socket_fd, const char *interface, uint8_t *mac);

enum arp_answer arp_probe(const char *interface, uint32_t sender, uint32_t target) {
  const int socket_fd = socket(AF_PACKET, SOCK_DGRAM | SOCK_CLOEXEC, htons(ETHERTYPE_ARP));
  if (socket_fd < 0) return ARP_FAILED;
  const enum arp_answer answer = probe_on(socket_fd, interface, sender, target);
  close(socket_fd);
  return answer;
}

static enum arp_answer probe_on(int socket_fd, const char *interface, uint32_t sender,
  uint32_t target) {
  uint8_t mac[MAC_BYTES];
  const int index = (int)if_nametoindex(interface);
  const struct sockaddr_ll here = {.sll_family = AF_PACKET, .sll_protocol = htons(ETHERTYPE_ARP),
    .sll_ifindex = index};
  if (!index || mac_of(socket_fd, interface, mac)) return ARP_FAILED;
  if (bind(socket_fd, (const struct sockaddr *)&here, sizeof here)) return ARP_FAILED;
  for (int i = 0; i < TRIES; i++) {
    if (send_request(socket_fd, index, mac, sender, target)) return ARP_FAILED;
    if (answered_within(socket_fd, target, TRY_MS)) return ARP_ANSWERED;
  }
  return ARP_NO_ANSWER;
}

static int send_request(int socket_fd, int index, const uint8_t *mac, uint32_t sender,
  uint32_t target) {
  struct arp_packet packet = {htons(ARP_ETHERNET), htons(ETHERTYPE_IP), MAC_BYTES, 4,
    htons(ARP_REQUEST), {0}, {0}, {0}, {0}};
  const uint32_t from = htonl(sender);
  const uint32_t to = htonl(target);
  memcpy(packet.sender_mac, mac, MAC_BYTES);
  memcpy(packet.sender_address, &from, sizeof from);
  memcpy(packet.target_address, &to, sizeof to);
  struct sockaddr_ll everyone = {.sll_family = AF_PACKET, .sll_protocol = htons(ETHERTYPE_ARP),
    .sll_ifindex = index, .sll_halen = MAC_BYTES};
  memset(everyone.sll_addr, 0xff, MAC_BYTES);
  return sendto(socket_fd, &packet, sizeof packet, 0, (const struct sockaddr *)&everyone,
    sizeof everyone) != (ssize_t)sizeof packet;
}

static int answered_within(int socket_fd, uint32_t target, int wait_ms) {
  const int64_t until = monotonic_ms() + wait_ms;
  for (;;) {
    const int64_t left = until - monotonic_ms();
    struct pollfd ready = {socket_fd, POLLIN, 0};
    if (left <= 0 || poll(&ready, 1, (int)left) <= 0) return 0;
    struct arp_packet packet;
    const ssize_t got = recv(socket_fd, &packet, sizeof packet, 0);
    if (got == (ssize_t)sizeof packet && answers(&packet, target)) return 1;
  }
}

static int answers(const struct arp_packet *packet, uint32_t target) {
  uint32_t sender;
  memcpy(&sender, packet->sender_address, sizeof sender);
  return packet->operation == htons(ARP_REPLY) && ntohl(sender) == target &&
    !from_this_box(packet->sender_mac);
}

static int from_this_box(const uint8_t *mac) {
  const int socket_fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
  if (socket_fd < 0) return 0;
  int same = 0;
  for (size_t i = 0; i < sizeof own_interfaces / sizeof own_interfaces[0] && !same; i++) {
    uint8_t own[MAC_BYTES];
    same = !mac_of(socket_fd, own_interfaces[i], own) && !memcmp(own, mac, MAC_BYTES);
  }
  close(socket_fd);
  return same;
}

static int mac_of(int socket_fd, const char *interface, uint8_t *mac) {
  struct ifreq request;
  memset(&request, 0, sizeof request);
  snprintf(request.ifr_name, sizeof request.ifr_name, "%s", interface);
  if (ioctl(socket_fd, SIOCGIFHWADDR, &request)) return 1;
  memcpy(mac, request.ifr_hwaddr.sa_data, MAC_BYTES);
  return 0;
}
