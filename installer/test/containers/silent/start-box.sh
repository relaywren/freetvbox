#!/bin/sh
sleep ${1:-0}
echo start >> /pretend/starts
rm -rf /tmp/freetvbox-watchdog /tmp/freetvbox-nexus-opened
sh /root/freetvbox/update.sh boot
sh /root/freetvbox/update.sh data-ready
echo "STARTED PID=1" > /root/freetvbox/boot.log
sh /tmp/sda1/freetvbox/watchdog.sh start freetvboxd /tmp/sda1/freetvbox/freetvboxd.log \
  /tmp/sda1/freetvbox/freetvboxd > /dev/null
exec node /v/installer/test/containers/silent/sshd.mjs /pretend
