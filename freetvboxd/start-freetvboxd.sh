#!/bin/sh
base=/tmp/sda1/freetvbox
if ls -l /proc/[0-9]*/exe 2>/dev/null | grep -q eWindow; then echo "STOP: eWindow running"; exit 1; fi
box_hostname() {
  local mac=$(echo "${1:-$(cat /sys/class/net/eth0/address 2>/dev/null)}" | tr -d ':' |
    tr 'A-F' 'a-f')
  local suffix=${mac#${mac%????}}
  case "$suffix" in
    [0-9a-f][0-9a-f][0-9a-f][0-9a-f]) echo "freetvbox-$suffix" ;;
    *) echo freetvbox ;;
  esac
}
ethernet_dhcp_pid=/tmp/freetvbox-udhcpc.pid
ethernet_dhcp_log=/root/freetvbox/dhcp.log
requested_address() {
  sed -n "s/^$1=//p" "${FREETVBOX_FIXED_CONF:-/root/freetvbox/fixed-address.conf}" 2>/dev/null |
    awk -F. 'NR == 1 { if (NF != 4) exit
      for (i = 1; i <= 4; i++) if ($i !~ /^[0-9]+$/ || $i > 255) exit
      print "-r " $0 }'
}
restart_ethernet_dhcp() {
  local pid=$(cat $ethernet_dhcp_pid 2>/dev/null)
  [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null || return 0
  kill "$pid"
  for _ in 1 2 3; do kill -0 "$pid" 2>/dev/null || break; sleep 1; done
  udhcpc -i eth0 -b -t 5 -T 3 -A 30 -s /root/freetvbox/udhcpc.script -x "hostname:$1" \
    $(requested_address eth0) -p $ethernet_dhcp_pid >> $ethernet_dhcp_log 2>&1 &
  echo "ETHERNET_DHCP restarted as $1"
}
use_box_hostname() {
  local name=$(box_hostname)
  [ "$(hostname)" = "$name" ] && return 0
  hostname "$name" || return 0
  echo "HOSTNAME $name"
  restart_ethernet_dhcp "$name"
}
use_box_hostname
cd /home/hybroad/bin
export LD_LIBRARY_PATH=/lib:/usr/lib:/home/hybroad/lib
export B_REFSW_BOXMODE=2
export bmem=970m@2099m
[ -f $base/display.enabled ] && export FREETVBOX_DISPLAY=1
[ -f $base/ui.disabled ] && export FREETVBOX_UI=0
zone=$(cat $base/alpine/etc/timezone 2>/dev/null)
zone_file=$base/alpine/usr/share/zoneinfo/$zone
[ -n "$zone" ] && [ -f $zone_file ] && export TZ="$(tail -n 1 $zone_file)"
[ -f $base/log-cap.sh ] && setsid sh $base/log-cap.sh loop < /dev/null > /dev/null 2>&1 &
[ -f $base/wifi-up.sh ] && setsid sh $base/wifi-up.sh < /dev/null >> $base/wifi.log 2>&1 &
bluetooth_enabled() { [ ! -f $base/bluetooth.disabled ] && [ -d /home/hybroad/share/bluetooth ]; }
start_bluetooth() {
  bluetooth_enabled && ln -sf freetvboxd $base/freetvbox-bt || return 0
  if watched; then
    local pid=$(start_watched freetvbox-bt $base/freetvbox-bt.log $base/freetvbox-bt)
    echo "BLUETOOTH PID=$pid WATCHDOG"
    return 0
  fi
  [ -f $base/freetvbox-bt.log ] && mv $base/freetvbox-bt.log $base/freetvbox-bt.previous.log
  setsid $base/freetvbox-bt < /dev/null >> $base/freetvbox-bt.log 2>&1 &
  echo "BLUETOOTH PID=$!"
}
web_app_enabled() { [ -f $base/freetvbox-web.enabled ] || [ -f $base/phone-web.enabled ]; }
watched() { [ -f $base/watchdog.sh ] && [ ! -f $base/watchdog.disabled ]; }
start_watched() { sh $base/watchdog.sh start "$@"; }
if web_app_enabled && [ -x $base/freetvbox-web ]; then
  if watched; then
    echo "WEB_APP PID=$(start_watched freetvbox-web $base/freetvbox-web.log $base/freetvbox-web) WATCHDOG"
  else
    [ -f $base/freetvbox-web.log ] && mv $base/freetvbox-web.log $base/freetvbox-web.previous.log
    setsid $base/freetvbox-web < /dev/null >> $base/freetvbox-web.log 2>&1 &
    echo "WEB_APP PID=$!"
  fi
fi
if watched; then
  echo "STARTED PID=$(start_watched freetvboxd $base/freetvboxd.log $base/freetvboxd) WATCHDOG"
  start_bluetooth
  exit 0
fi
[ -f $base/freetvboxd.log ] && mv $base/freetvboxd.log $base/freetvboxd.previous.log
setsid $base/freetvboxd < /dev/null >> $base/freetvboxd.log 2>&1 &
echo "STARTED PID=$!"
start_bluetooth
