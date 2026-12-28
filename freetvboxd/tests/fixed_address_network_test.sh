#!/bin/sh
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
PATH=/box:/usr/sbin:/usr/bin:/sbin:/bin
script=/root/freetvbox/udhcpc.script
conf=/root/freetvbox/fixed-address.conf
pid=/tmp/udhcpc.pid
failures=0

main() {
  build_network
  test_lease_then_fixed_address
  test_renewals_keep_the_fixed_address
  test_renewal_asked_by_the_cable_watcher
  test_requested_address
  test_requested_address_of_another_network
  test_arp_probe
  test_automatic_again
  [ $failures = 0 ] || { echo "fixed_address_network_test: $failures failures"; exit 1; }
  echo "fixed_address_network_test: all passed with udhcpc of BusyBox 1.21.1"
}

build_network() {
  ip netns add home
  ip link add eth0 type veth peer name lan0 netns home
  ip link set eth0 up
  ip netns exec home ip link set lan0 up
  ip netns exec home ip addr add 192.168.77.1/24 dev lan0
  mkdir -p /root/freetvbox /tmp/router
  cp $repo/boot-hook/udhcpc.script $script
  touch /tmp/router/leases
  cat > /tmp/router/conf <<END
start 192.168.77.100
end 192.168.77.120
interface lan0
min_lease 5
lease_file /tmp/router/leases
option subnet 255.255.255.0
option router 192.168.77.1
option dns 192.168.77.1
option lease 12
END
  ip netns exec home udhcpd -f /tmp/router/conf > /tmp/router/log 2>&1 &
  sleep 1
  gcc -Wall -Wextra -Werror -I$repo/freetvboxd -I$repo/ui -o /tmp/arp-probe \
    $repo/freetvboxd/tests/arp_probe_main.c $repo/freetvboxd/arp_probe.c \
    $repo/freetvboxd/monotonic.c $repo/ui/ui_address_rules.c || failures=1
}

test_lease_then_fixed_address() {
  start_client
  wait_for_choice automatic
  leased=$(address)
  expect "${leased%.*}" 192.168.77 "the router gives an address"
  expect "$(reaches_router)" yes "the lease works"
  echo eth0=192.168.77.60 > $conf
  interface=eth0 sh $script reapply
  expect "$(address)" 192.168.77.60 "the fixed address replaces the lease"
  expect "$(ip -4 addr show eth0 | grep -c 'inet ')" 1 "one address only"
  expect "$(reaches_router)" yes "the fixed address works"
}

test_renewals_keep_the_fixed_address() {
  local before=$(leases)
  sleep 20
  expect "$([ $(leases) -ge $((before + 2)) ] && echo renewed)" renewed "the lease renews"
  expect "$(address)" 192.168.77.60 "the fixed address stays after renewals"
  expect "$(reaches_router)" yes "the network works after renewals"
}

test_renewal_asked_by_the_cable_watcher() {
  local before=$(leases)
  ip addr del 192.168.77.60/24 dev eth0
  rm /tmp/freetvbox-dhcp/eth0/address /tmp/freetvbox-dhcp/eth0/router
  kill -USR1 "$(cat $pid)"
  sleep 4
  expect "$([ $(leases) -gt $before ] && echo renewed)" renewed "USR1 renews"
  expect "$(address)" 192.168.77.60 "the fixed address comes back after the cable"
}

test_requested_address() {
  stop_client
  restart_router_with_no_leases
  echo eth0=192.168.77.110 > $conf
  start_client -r 192.168.77.110
  wait_for_choice "fixed 192.168.77.110"
  expect "$(grep -c '^ip=192.168.77.110$' /tmp/freetvbox-dhcp/eth0/lease)" 1 \
    "the router gives the address that udhcpc asks for"
}

test_requested_address_of_another_network() {
  stop_client
  echo eth0=10.1.1.1 > $conf
  start_client -r 10.1.1.1
  wait_for_choice "outside 10.1.1.1"
  expect "$(reaches_router)" yes "a request for another network still gets a lease"
}

test_arp_probe() {
  expect "$(/tmp/arp-probe eth0 0.0.0.0 192.168.77.1)" answered "probe: the router answers"
  expect "$(/tmp/arp-probe eth0 0.0.0.0 192.168.77.61)" "no answer" "probe: a free address"
  expect "$(/tmp/arp-probe eth0 192.168.77.61 192.168.77.1)" answered \
    "probe: the router answers an address that the box doesn't have yet"
  expect "$(/tmp/arp-probe eth0 0.0.0.0 "$(address)")" "no answer" "probe: own address"
  expect "$(/tmp/arp-probe none0 0.0.0.0 192.168.77.1)" failed "probe: no such interface"
}

test_automatic_again() {
  rm $conf
  interface=eth0 sh $script reapply
  expect "$(cat /tmp/freetvbox-dhcp/eth0/choice)" automatic "Automatic again"
  expect "$(address)" "$(sed -n 's/^ip=//p' /tmp/freetvbox-dhcp/eth0/lease)" "the lease is back"
  expect "$(reaches_router)" yes "Automatic works"
}

start_client() {
  udhcpc -i eth0 -b -t 5 -T 1 -A 5 -s $script "$@" -p $pid > /tmp/client.log 2>&1 &
}

stop_client() {
  kill "$(cat $pid)"
  sleep 1
  rm -f /tmp/freetvbox-dhcp/eth0/choice
}

restart_router_with_no_leases() {
  killall udhcpd
  sleep 1
  : > /tmp/router/leases
  ip netns exec home udhcpd -f /tmp/router/conf > /tmp/router/log 2>&1 &
  sleep 1
}

wait_for_choice() {
  local tries=0
  until [ "$(cat /tmp/freetvbox-dhcp/eth0/choice 2>/dev/null)" = "$1" ]; do
    tries=$((tries + 1))
    [ $tries -le 15 ] || break
    sleep 1
  done
  expect "$(cat /tmp/freetvbox-dhcp/eth0/choice 2>/dev/null)" "$1" "choice $1"
  sleep 1
}

address() { ip -4 addr show eth0 | sed -n 's|.*inet \([0-9.]*\)/24.*|\1|p' | head -n 1; }
leases() { grep -c ' LEASE ' /root/freetvbox/dhcp.log; }
reaches_router() { ping -c 1 -W 2 192.168.77.1 > /dev/null 2>&1 && echo yes || echo no; }

expect() {
  [ "$1" = "$2" ] && return 0
  failures=$((failures + 1))
  echo "FAIL $3: got \"$1\", wanted \"$2\""
}

main
