#!/bin/sh
echo reboot >> /pretend/reboots
setsid sh -c '
for folder in /proc/[0-9]*; do
  pid=${folder#/proc/}
  [ $pid = $$ ] && continue
  case "$(tr "\000" " " < $folder/cmdline 2>/dev/null)" in
    *silent.container.mjs*) ;;
    *update.sh* | *watchdog.sh* | *freetvbox/freetvboxd* | "sh -c sleep 90"* | *silent/sshd.mjs*) kill -9 $pid ;;
  esac
done
exec sh /v/installer/test/containers/silent/start-box.sh 2' < /dev/null > /dev/null 2>&1 &
