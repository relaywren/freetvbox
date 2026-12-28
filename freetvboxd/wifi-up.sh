#!/bin/sh
base=${FREETVBOX_DATA:-/tmp/sda1/freetvbox}
conf=$base/wifi.conf
unconfirmed_backup=$base/wifi.conf.previous
fetch_conf=${FREETVBOX_FETCH_WIFI:-/root/hybroad_wifi.ini}
wl=${FREETVBOX_WL:-/home/hybroad/bin/wl}
dhcp_script=/root/freetvbox/udhcpc.script
dhcp_pid=/tmp/freetvbox-udhcpc-wlan0.pid
ethernet_pid=/tmp/freetvbox-udhcpc.pid
vendor_dhcp_pid=/tmp/udhcpc.wlan0.pid
dhcp_root=${FREETVBOX_DHCP_ROOT:-/tmp/freetvbox-dhcp}
ethernet_state=$dhcp_root/eth0
wifi_state=$dhcp_root/wlan0
resolv=${FREETVBOX_RESOLV:-/etc/resolv.conf}
alpine_resolv=$base/alpine/etc/resolv.conf
eth0_carrier=${FREETVBOX_ETH0_CARRIER:-/sys/class/net/eth0/carrier}
rejoin_request=/tmp/freetvbox-wifi-rejoin
power_save_switch=/tmp/freetvbox-wifi-power-save
power_save_applied=0
check_seconds=3
rejoin_after_checks=5

log() { echo "$(date +%H:%M:%S) $*"; }
setting() { sed -n "s/^$1=//p" "$2" | tr -d '\r' | head -n 1; }

restore_unconfirmed_settings() {
  [ -f $unconfirmed_backup ] || return 0
  if [ -s $unconfirmed_backup ]; then
    mv -f $unconfirmed_backup $conf
  else
    rm -f $conf $unconfirmed_backup
  fi
  log "RESTORED Wi-Fi settings from before an unconfirmed join"
}

import_fetch_settings() {
  [ -f $conf ] && return 0
  [ -f $fetch_conf ] || return 1
  local psk security
  psk=$(setting passwd $fetch_conf)
  security=$(security_of "$(setting authmode $fetch_conf)" "$psk")
  umask 077
  printf 'ssid=%s\npsk=%s\nsecurity=%s\ncipher=%s\n' "$(setting ssid $fetch_conf)" "$psk" \
    "$security" "$(cipher_of "$(setting encrypttype $fetch_conf)")" > $conf
  log "IMPORTED Fetch Wi-Fi settings security=$security"
}

security_of() {
  local mode
  mode=$(echo "$1" | tr 'a-z' 'A-Z' | tr -d ' _-')
  case "$mode" in
    *WPA2*) echo wpa2 ;;
    *WPA*DISABLED*|NONE|OPEN) echo open ;;
    *WPA*) echo wpa ;;
    *WEP*|*SHARED*) echo wep ;;
    '') [ -n "$2" ] && echo wpa2 || echo open ;;
    *) echo "$mode" ;;
  esac
}

cipher_of() {
  local type
  type=$(echo "$1" | tr 'a-z' 'A-Z')
  case "$type" in
    *TKIP*AES*|*AES*TKIP*) echo both ;;
    *TKIP*) echo tkip ;;
    *AES*|*CCMP*) echo aes ;;
    *) echo "" ;;
  esac
}

wsec_for() {
  case "$2" in
    both) echo 6 ;;
    tkip) echo 2 ;;
    aes) echo 4 ;;
    *) [ "$1" = wpa ] && echo 6 || echo 4 ;;
  esac
}

answer_arp_per_interface() {
  echo 1 > /proc/sys/net/ipv4/conf/all/arp_ignore
  echo 2 > /proc/sys/net/ipv4/conf/all/arp_announce
}

announce_wifi_address() {
  local cidr
  cidr=$(cat $wifi_state/address 2>/dev/null)
  [ -n "$cidr" ] && chroot $base/alpine /bin/busybox arping -U -c 2 -I wlan0 "${cidr%/*}" \
    >/dev/null 2>&1
}

radio_up() {
  $wl -i wlan0 mpc 0
  $wl -i wlan0 country AU
  $wl -i wlan0 up
}

associated() {
  $wl -i wlan0 bssid 2>/dev/null | grep -qv '00:00:00:00:00:00'
}

join() {
  local ssid security cipher
  ssid=$(setting ssid $conf)
  security=$(setting security $conf)
  cipher=$(setting cipher $conf)
  [ -n "$ssid" ] || return 1
  case "${security:-wpa2}" in
    open|wpa|wpa2) ;;
    *) log "UNSUPPORTED Wi-Fi security $security"; return 1 ;;
  esac
  $wl -i wlan0 disassoc
  $wl -i wlan0 infra 1
  $wl -i wlan0 auth 0
  case "${security:-wpa2}" in
    open) join_open "$ssid" ;;
    wpa) join_with_password "$ssid" "$(wsec_for wpa "$cipher")" 4 wpapsk ;;
    wpa2) join_with_password "$ssid" "$(wsec_for wpa2 "$cipher")" 128 wpa2psk ;;
  esac
  log "JOIN requested security=${security:-wpa2}"
}

join_open() {
  $wl -i wlan0 wsec 0
  $wl -i wlan0 wpa_auth 0
  $wl -i wlan0 sup_wpa 0
  $wl -i wlan0 join "$1" imode bss amode open
}

join_with_password() {
  $wl -i wlan0 wsec "$2"
  $wl -i wlan0 wpa_auth "$3"
  $wl -i wlan0 sup_wpa 1
  $wl -i wlan0 set_pmk "$(setting psk $conf)"
  $wl -i wlan0 join "$1" imode bss amode "$4"
}

requested_address() {
  sed -n "s/^$1=//p" "${FREETVBOX_FIXED_CONF:-/root/freetvbox/fixed-address.conf}" 2>/dev/null |
    awk -F. 'NR == 1 { if (NF != 4) exit
      for (i = 1; i <= 4; i++) if ($i !~ /^[0-9]+$/ || $i > 255) exit
      print "-r " $0 }'
}

start_dhcp() {
  [ -f $vendor_dhcp_pid ] && kill "$(cat $vendor_dhcp_pid)" 2>/dev/null
  [ -f $dhcp_pid ] && kill "$(cat $dhcp_pid)" 2>/dev/null
  udhcpc -i wlan0 -b -t 5 -T 3 -A 30 -s $dhcp_script \
    -x "hostname:$(hostname)" $(requested_address wlan0) -p $dhcp_pid
}

ethernet_up() {
  [ "$(cat $eth0_carrier 2>/dev/null)" = 1 ] && [ -f $ethernet_state/address ]
}

wifi_dns() {
  if [ -s $wifi_state/resolv.conf ]; then
    cat $wifi_state/resolv.conf
  elif [ -s $wifi_state/router ]; then
    echo "nameserver $(cat $wifi_state/router)"
  fi
}

keep_wifi_dns_without_ethernet() {
  ethernet_up && return 0
  [ -f $wifi_state/address ] || return 0
  local wanted
  wanted=$(wifi_dns)
  [ -n "$wanted" ] || return 0
  [ "$wanted" = "$(cat $resolv 2>/dev/null)" ] && return 0
  echo "$wanted" > $resolv
  [ -d $base/alpine/etc ] && echo "$wanted" > $alpine_resolv
  log "DNS from Wi-Fi"
}

release_ethernet() {
  [ -f $ethernet_state/router ] && \
    ip route del default via "$(cat $ethernet_state/router)" dev eth0 metric 0 2>/dev/null
  [ -f $ethernet_state/address ] && ip addr del "$(cat $ethernet_state/address)" dev eth0 2>/dev/null
  rm -f $ethernet_state/router $ethernet_state/address
}

preferred_address() {
  local carrier
  carrier=$(cat /sys/class/net/eth0/carrier 2>/dev/null)
  if [ "$carrier" = 1 ] && [ -f $ethernet_state/address ]; then
    cat $ethernet_state/address
  elif [ -f $wifi_state/address ]; then
    cat $wifi_state/address
  fi
}

apply_power_save() {
  local wanted=0
  [ "$1" = 1 ] && [ -f $power_save_switch ] && wanted=2
  [ "$wanted" = "$power_save_applied" ] && return 0
  $wl -i wlan0 PM $wanted && power_save_applied=$wanted
  log "WI-FI POWER_SAVE PM=$wanted ETHERNET=$1 NOW=$($wl -i wlan0 PM 2>/dev/null)"
}

watch_links() {
  local last_carrier="" carrier missed=0
  while true; do
    if [ -f $rejoin_request ]; then
      rm -f $rejoin_request
      log "REJOIN requested by settings"
      join && start_dhcp
      missed=0
    fi
    carrier=$(cat /sys/class/net/eth0/carrier 2>/dev/null)
    if [ "$carrier" != "$last_carrier" ]; then
      if [ "$carrier" = 1 ]; then
        log "ETHERNET connected"
        [ -f $ethernet_pid ] && kill -USR1 "$(cat $ethernet_pid)" 2>/dev/null
      else
        log "ETHERNET disconnected"
        release_ethernet
        announce_wifi_address
      fi
      last_carrier=$carrier
    fi
    apply_power_save "$carrier"
    keep_wifi_dns_without_ethernet
    address=$(preferred_address)
    [ -n "$address" ] && [ "$address" != "$(cat /tmp/freetvbox-lan-address 2>/dev/null)" ] && \
      echo "$address" > /tmp/freetvbox-lan-address
    if associated; then
      missed=0
    else
      missed=$((missed + 1))
      [ $missed -ge $rejoin_after_checks ] && { join; missed=0; }
    fi
    sleep $check_seconds
  done
}

wait_for_settings() {
  import_fetch_settings && return 0
  log "NO Wi-Fi settings yet"
  until import_fetch_settings; do sleep $check_seconds; done
  rm -f $rejoin_request
}

wait_for_interface() {
  local waited=0
  while [ ! -e /sys/class/net/wlan0 ]; do
    [ $waited -ge 120 ] && return 1
    sleep 2
    waited=$((waited + 2))
  done
}

main() {
  restore_unconfirmed_settings
  [ -f $base/wifi.enabled ] || [ -f $base/wifi.attempt ] || exit 0
  wait_for_interface || { log "NO wlan0 after 120 s"; exit 0; }
  answer_arp_per_interface
  radio_up
  wait_for_settings
  join
  start_dhcp
  watch_links
}

[ -n "${WIFI_UP_FUNCTIONS_ONLY:-}" ] || main
