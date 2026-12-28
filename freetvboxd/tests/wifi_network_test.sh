#!/bin/sh
set -u
repo=$(cd "$(dirname "$0")/../.." && pwd)
dhcp_script=$repo/boot-hook/udhcpc.script
wifi_up=$repo/freetvboxd/wifi-up.sh
failures=0

main() {
  test_ethernet_lease_writes_dns
  test_wifi_lease_with_cable_in_keeps_ethernet_dns
  test_wifi_lease_without_cable_writes_dns
  test_wifi_lease_before_alpine_exists
  test_cable_out_moves_dns_to_wifi
  test_old_lease_without_dns_uses_router
  test_fetch_security_types
  test_join_matches_security
  test_password_never_logged
  test_no_fixed_address_changes_nothing
  test_fixed_address_replaces_the_lease
  test_fixed_address_outside_the_network
  test_fixed_address_that_is_reserved
  test_fixed_address_follows_the_network_size
  test_fixed_address_taken_by_another_device
  test_fixed_address_taken_by_the_other_link
  test_links_have_their_own_fixed_address
  test_trial_wins_and_ends
  test_damaged_settings_fall_back
  test_address_that_cannot_be_added_falls_back
  test_reapply_after_an_older_script
  test_self_check
  test_cable_out_and_in_with_a_fixed_address
  test_requested_address
  [ $failures = 0 ] || { echo "wifi_network_test: $failures failures"; exit 1; }
  echo "wifi_network_test: all passed"
}

test_ethernet_lease_writes_dns() {
  setup
  carrier 1
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  expect "$(cat $root/resolv.conf)" "nameserver 192.168.1.1" "eth0: DNS written"
  expect "$(cat $root/lan-address)" "192.168.1.41/24" "eth0: LAN address written"
}

test_wifi_lease_with_cable_in_keeps_ethernet_dns() {
  setup
  carrier 1
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  lease wlan0 192.168.1.51 192.168.1.1 "9.9.9.9"
  expect "$(cat $root/resolv.conf)" "nameserver 192.168.1.1" "cable in: Ethernet DNS kept"
  expect "$(cat $root/lan-address)" "192.168.1.41/24" "cable in: Ethernet address kept"
  expect "$(cat $root/dhcp/wlan0/resolv.conf)" "nameserver 9.9.9.9" "cable in: Wi-Fi DNS saved"
}

test_wifi_lease_without_cable_writes_dns() {
  setup
  carrier 0
  lease wlan0 192.168.1.51 192.168.1.1 "192.168.1.1 1.1.1.1"
  expect "$(cat $root/resolv.conf)" "nameserver 192.168.1.1
nameserver 1.1.1.1" "cable out: Wi-Fi DNS written"
  expect "$(cat $root/alpine/etc/resolv.conf)" "$(cat $root/resolv.conf)" "cable out: Alpine copy"
  expect "$(cat $root/lan-address)" "192.168.1.51/24" "cable out: Wi-Fi address written"
}

test_wifi_lease_before_alpine_exists() {
  setup
  rm -rf $root/alpine $root/data/alpine
  carrier 0
  lease wlan0 192.168.1.51 192.168.1.1 "192.168.1.1"
  expect "$(cat $root/resolv.conf)" "nameserver 192.168.1.1" "no Alpine: DNS still written"
  expect "$([ -e $root/data/alpine ] && echo made)" "" "no Alpine: nothing made"
}

test_cable_out_moves_dns_to_wifi() {
  setup
  carrier 1
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  lease wlan0 192.168.1.51 192.168.1.1 "9.9.9.9"
  carrier 0
  wifi_up_run keep_wifi_dns_without_ethernet > /dev/null
  expect "$(cat $root/resolv.conf)" "nameserver 9.9.9.9" "cable out later: Wi-Fi DNS"
  expect "$(cat $root/alpine/etc/resolv.conf)" "$(cat $root/resolv.conf)" "cable out later: Alpine"
}

test_old_lease_without_dns_uses_router() {
  setup
  carrier 0
  mkdir -p $root/dhcp/wlan0
  echo 192.168.1.51/24 > $root/dhcp/wlan0/address
  echo 192.168.1.1 > $root/dhcp/wlan0/router
  : > $root/resolv.conf
  wifi_up_run keep_wifi_dns_without_ethernet > /dev/null
  expect "$(cat $root/resolv.conf)" "nameserver 192.168.1.1" "old script: router as DNS"
}

test_fetch_security_types() {
  setup
  expect "$(fetch_security WPA2-PSK AES secret99)" "wpa2 aes" "WPA2-PSK"
  expect "$(fetch_security WPA-PSK TKIP secret99)" "wpa tkip" "WPA-PSK"
  expect "$(fetch_security WPAPSKWPA2PSK TKIPAES secret99)" "wpa2 both" "mixed WPA and WPA2"
  expect "$(fetch_security NONE '' '')" "open " "open network"
  expect "$(fetch_security '' '' '')" "open " "no mode, no password"
  expect "$(fetch_security '' '' secret99)" "wpa2 " "no mode, with password"
  expect "$(fetch_security WEP '' 12345)" "wep " "WEP"
}

test_join_matches_security() {
  setup
  wifi_conf "ssid=Home\npsk=secret99\nsecurity=wpa\ncipher=tkip\n"
  wifi_up_run join > /dev/null
  expect "$(grep -E 'wsec|wpa_auth| join ' $root/wl.calls | tr '\n' ';')" \
    "-i wlan0 wsec 2;-i wlan0 wpa_auth 4;-i wlan0 join Home imode bss amode wpapsk;" "WPA join"
  setup
  wifi_conf "ssid=Cafe\npsk=\nsecurity=open\ncipher=\n"
  wifi_up_run join > /dev/null
  expect "$(grep -c set_pmk $root/wl.calls)" 0 "open join: no password set"
  expect "$(grep ' join ' $root/wl.calls)" "-i wlan0 join Cafe imode bss amode open" "open join"
  setup
  wifi_conf "ssid=Home\npsk=secret99\n"
  wifi_up_run join > /dev/null
  expect "$(grep -E 'wsec|wpa_auth| join ' $root/wl.calls | tr '\n' ';')" \
    "-i wlan0 wsec 4;-i wlan0 wpa_auth 128;-i wlan0 join Home imode bss amode wpa2psk;" \
    "settings from the TV: WPA2"
  setup
  wifi_conf "ssid=Old\npsk=12345\nsecurity=wep\n"
  expect "$(wifi_up_run join)" "UNSUPPORTED Wi-Fi security wep" "WEP: not joined"
  expect "$(cat $root/wl.calls 2>/dev/null)" "" "WEP: radio untouched"
}

test_password_never_logged() {
  setup
  printf 'ssid=Home\npasswd=TopSecret123\nauthmode=WPA2-PSK\nencrypttype=AES\n' > $root/fetch.ini
  output=$(wifi_up_run import_fetch_settings; wifi_up_run join)
  expect "$(echo "$output" | grep -c TopSecret123)" 0 "password not in the log"
  expect "$(stat -c %a $root/data/wifi.conf)" 600 "settings readable by root only"
}

test_no_fixed_address_changes_nothing() {
  setup
  carrier 1
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  expect "$(tr '\n' ';' < $root/ip.calls)" "addr add 192.168.1.41/24 dev eth0;route add\
 default via 192.168.1.1 dev eth0 metric 0;" "no fixed address: the same ip commands as before"
  expect "$(cat $root/dhcp/eth0/choice)" automatic "no fixed address: automatic"
}

test_fixed_address_replaces_the_lease() {
  setup
  carrier 1
  fixed eth0=192.168.1.60
  lease eth0 192.168.1.41 192.168.1.1 "9.9.9.9"
  expect_address eth0 192.168.1.60/24 "fixed address"
  expect "$(cat $root/lan-address)" 192.168.1.60/24 "fixed address: LAN address"
  expect "$(cat $root/resolv.conf)" "nameserver 9.9.9.9" "fixed address: DNS from the router"
  expect "$(cat $root/dhcp/eth0/router)" 192.168.1.1 "fixed address: router from the lease"
  expect "$(cat $root/dhcp/eth0/choice)" "fixed 192.168.1.60" "fixed address: noted"
  expect "$(grep -c 192.168.1.41 $root/ip.calls)" 0 "fixed address: lease address never used"
  : > $root/ip.calls
  lease eth0 192.168.1.41 192.168.1.1 "9.9.9.9" renew
  expect "$(grep -c addr $root/ip.calls)" 0 "fixed address: a renewal leaves the address alone"
}

test_fixed_address_outside_the_network() {
  setup
  carrier 1
  fixed eth0=192.168.1.60
  lease eth0 10.0.0.41 10.0.0.1 "10.0.0.1"
  expect_address eth0 10.0.0.41/24 "another network"
  expect "$(cat $root/dhcp/eth0/choice)" "outside 192.168.1.60" "another network: noted"
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  expect_address eth0 192.168.1.60/24 "back in the first network"
}

test_fixed_address_that_is_reserved() {
  local wanted
  for wanted in 192.168.1.0 192.168.1.255 192.168.1.1; do
    setup
    carrier 1
    fixed eth0=$wanted
    lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
    expect_address eth0 192.168.1.41/24 "reserved $wanted"
  done
}

test_fixed_address_follows_the_network_size() {
  expect_size 22 10.0.4.41 10.0.7.200 10.0.7.200
  expect_size 22 10.0.4.41 10.0.8.1 10.0.4.41
  expect_size 22 10.0.4.41 10.0.5.0 10.0.5.0
  expect_size 22 10.0.4.41 10.0.7.255 10.0.4.41
  expect_size 25 192.168.1.41 192.168.1.126 192.168.1.126
  expect_size 25 192.168.1.41 192.168.1.130 192.168.1.41
  expect_size 8 10.0.0.41 10.200.3.4 10.200.3.4
  expect_size 31 10.0.0.41 10.0.0.40 10.0.0.41
}

expect_size() {
  setup
  carrier 1
  fixed eth0=$3
  size=$1
  lease eth0 $2 ${2%.*}.1 "9.9.9.9"
  size=24
  expect_address eth0 $4/$1 "size $1, $3 wanted"
}

test_fixed_address_taken_by_another_device() {
  setup
  carrier 1
  fixed eth0=192.168.1.60
  mkdir -p $root/taken
  echo 192.168.1.60 > $root/taken/eth0
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  expect_address eth0 192.168.1.41/24 "taken"
  expect "$(cat $root/dhcp/eth0/choice)" "taken 192.168.1.60" "taken: noted"
  fixed eth0=192.168.1.61
  reapply eth0
  expect_address eth0 192.168.1.61/24 "another address after a taken one"
}

test_fixed_address_taken_by_the_other_link() {
  setup
  carrier 1
  lease wlan0 192.168.1.60 192.168.1.1 "192.168.1.1"
  fixed eth0=192.168.1.60
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  expect_address eth0 192.168.1.41/24 "address of the Wi-Fi link"
}

test_links_have_their_own_fixed_address() {
  setup
  carrier 1
  fixed "eth0=192.168.1.60\nwlan0=192.168.1.61"
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  lease wlan0 192.168.1.51 192.168.1.1 "192.168.1.1"
  expect_address eth0 192.168.1.60/24 "Ethernet"
  expect_address wlan0 192.168.1.61/24 "Wi-Fi"
  expect "$(cat $root/lan-address)" 192.168.1.60/24 "both fixed: Ethernet is the LAN address"
}

test_trial_wins_and_ends() {
  setup
  carrier 1
  fixed eth0=192.168.1.60
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  mkdir -p $root/trial
  echo 192.168.1.70 > $root/trial/eth0
  reapply eth0
  expect_address eth0 192.168.1.70/24 "trial"
  rm $root/trial/eth0
  reapply eth0
  expect_address eth0 192.168.1.60/24 "after the trial"
  rm $root/fixed.conf
  reapply eth0
  expect_address eth0 192.168.1.41/24 "back to automatic"
}

test_damaged_settings_fall_back() {
  local text
  for text in "eth0=" "eth0=192.168.1" "eth0=192.168.1.600" "eth0=192.168.1.060" 'eth0=$(reboot)' \
    "eth0=1.2.3.4.5" "eth0=*" "garbage" "eth0=192.168..60" "eth0=192.168.1.60 x"; do
    setup
    carrier 1
    fixed "$text"
    lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
    expect_address eth0 192.168.1.41/24 "damaged setting $text"
    expect "$(cat $root/dhcp/eth0/choice)" automatic "damaged setting $text: automatic"
  done
}

test_address_that_cannot_be_added_falls_back() {
  setup
  carrier 1
  printf '#!/bin/sh\necho "$*" >> %s/ip.calls\ncase "$*" in *"addr add 192.168.1.60"*) exit 2 ;; esac\n' \
    $root > $root/bin/ip
  fixed eth0=192.168.1.60
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  expect_address eth0 192.168.1.41/24 "address refused by ip"
  expect "$(cat $root/dhcp/eth0/choice)" "failed 192.168.1.60" "address refused by ip: noted"
}

test_reapply_after_an_older_script() {
  setup
  carrier 1
  mkdir -p $root/dhcp/eth0
  echo 192.168.1.41/24 > $root/dhcp/eth0/address
  echo 192.168.1.1 > $root/dhcp/eth0/router
  printf 'nameserver 9.9.9.9\nnameserver 8.8.8.8\nsearch lan\n' > $root/dhcp/eth0/resolv.conf
  cp $root/dhcp/eth0/resolv.conf $root/before
  fixed eth0=192.168.1.60
  reapply eth0
  expect_address eth0 192.168.1.60/24 "state of the older script"
  expect "$(cat $root/resolv.conf)" "$(cat $root/before)" "state of the older script: DNS kept"
  setup
  reapply eth0
  expect "$(cat $root/ip.calls 2>/dev/null)" "" "reapply with no lease does nothing"
}

test_self_check() {
  setup
  expect "$(sh $dhcp_script self-check)" "udhcpc.script ok" "self-check"
  expect "$(ls $root/dhcp)" "" "self-check: nothing made"
}

test_cable_out_and_in_with_a_fixed_address() {
  setup
  carrier 1
  fixed eth0=192.168.1.60
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1"
  carrier 0
  wifi_up_run release_ethernet
  expect "$(grep -c 'addr del 192.168.1.60/24 dev eth0' $root/ip.calls)" 1 "cable out: address gone"
  carrier 1
  lease eth0 192.168.1.41 192.168.1.1 "192.168.1.1" renew
  expect_address eth0 192.168.1.60/24 "cable in"
}

test_requested_address() {
  local starter part text
  setup
  sed -n '/^requested_address() {/,/^}/p' $wifi_up > $root/wanted.part
  for starter in $repo/boot-hook/boot.sh $repo/freetvboxd/start-freetvboxd.sh $wifi_up; do
    part=$root/$(basename $starter).part
    sed -n '/^requested_address() {/,/^}/p' $starter > $part
    cmp -s $part $root/wanted.part
    expect $? 0 "$(basename $starter): the same requested_address"
    expect "$(grep -c 'requested_address [ew]' $starter)" 1 "$(basename $starter): udhcpc asks for it"
  done
  fixed "eth0=192.168.1.60\nwlan0=192.168.1.61"
  expect "$(. $root/wanted.part; requested_address eth0)" "-r 192.168.1.60" "Ethernet asks"
  expect "$(. $root/wanted.part; requested_address wlan0)" "-r 192.168.1.61" "Wi-Fi asks"
  for text in "eth0=" "eth0=1.2.3.4.5" "eth0=1.2.3" "eth0=999.1.1.1" "eth0=1.2.3.4 -q" "eth0=1..2.3"; do
    fixed "$text"
    expect "$(. $root/wanted.part; requested_address eth0)" "" "damaged setting $text: not asked for"
  done
  rm $root/fixed.conf
  expect "$(. $root/wanted.part; requested_address eth0)" "" "no setting: not asked for"
}

setup() {
  root=$(mktemp -d)
  mkdir -p $root/bin $root/data/alpine/etc $root/dhcp
  ln -s $root/data/alpine $root/alpine
  printf '#!/bin/sh\necho "$*" >> %s/ip.calls\n' $root > $root/bin/ip
  printf '#!/bin/sh\necho "$*" >> %s/wl.calls\n' $root > $root/bin/wl
  chmod +x $root/bin/ip $root/bin/wl
  export PATH=$root/bin:$PATH
  export FREETVBOX_DHCP_ROOT=$root/dhcp FREETVBOX_RESOLV=$root/resolv.conf
  export FREETVBOX_ALPINE_RESOLV=$root/data/alpine/etc/resolv.conf
  export FREETVBOX_LAN_ADDRESS=$root/lan-address FREETVBOX_ETH0_CARRIER=$root/carrier
  export FREETVBOX_DHCP_LOG=$root/dhcp.log FREETVBOX_DATA=$root/data
  export FREETVBOX_FIXED_CONF=$root/fixed.conf FREETVBOX_FIXED_TRIAL=$root/trial
  export FREETVBOX_FIXED_TAKEN=$root/taken
  export FREETVBOX_FETCH_WIFI=$root/fetch.ini FREETVBOX_WL=$root/bin/wl
}

carrier() { echo $1 > $root/carrier; }

lease() {
  interface=$1 ip=$2 router=$3 dns=$4 domain= mask=${size:-24} sh $dhcp_script ${5:-bound}
}

reapply() { interface=$1 sh $dhcp_script reapply; }

fixed() { printf "$1\n" > $root/fixed.conf; }

expect_address() { expect "$(cat $root/dhcp/$1/address)" $2 "$3"; }

wifi_conf() { printf "$1" > $root/data/wifi.conf; }

wifi_up_run() {
  WIFI_UP_FUNCTIONS_ONLY=1 sh -c ". $wifi_up; log() { echo \"\$*\"; }; $1"
}

fetch_security() {
  WIFI_UP_FUNCTIONS_ONLY=1 sh -c ". $wifi_up; echo \"\$(security_of '$1' '$3') \$(cipher_of '$2')\""
}

expect() {
  [ "$1" = "$2" ] && return 0
  failures=$((failures + 1))
  echo "FAIL $3: got \"$1\", wanted \"$2\""
}

main "$@"
