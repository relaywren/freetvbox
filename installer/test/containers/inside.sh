#!/bin/sh
set -eu
export BOX_ADDRESS=10.204.236.90 SECOND_ADDRESS=10.204.236.91

in_space() { space=$1; shift; ip netns exec "$space" "$@"; }

plug_in() {
  ip netns add "$1"
  ip link add "$1-port" type veth peer name eth0 netns "$1" ${2:+address "$2"}
  ip link set "$1-port" master home up
  in_space "$1" sh -c 'echo 0 | tee /proc/sys/net/ipv6/conf/*/disable_ipv6 > /dev/null'
  in_space "$1" ip link set lo up
  in_space "$1" ip link set eth0 up
}

ip link add home type bridge
ip link set home up
plug_in router
plug_in computer
plug_in box 0c:56:5c:00:1a:2b
plug_in box2 0c:56:5c:00:3c:4d
in_space box2 ip link set eth0 down

in_space router ip addr add 192.168.1.1/24 dev eth0
in_space computer ip addr add 192.168.1.20/24 dev eth0
in_space computer ip route add default via 192.168.1.1
in_space box ip addr add $BOX_ADDRESS/8 dev eth0

cat > /box/login.sh <<'LOGIN'
#!/bin/sh
printf 'M616T login: '
read -r name
PS1='# ' exec /bin/sh -i
LOGIN
chmod 755 /box/login.sh
cp -a /box /box2
for root in box box2; do
  for folder in proc sys dev; do mount --rbind /$folder /$root/$folder; done
  in_space $root sh -c "mount -t sysfs sysfs /$root/sys &&
    chroot /$root /bin/busybox telnetd -p 23 -l /login.sh"
done

mkdir -p /var/lib/misc /run
touch /var/lib/misc/udhcpd.leases
cat > /run/udhcpd.conf <<'DHCP'
start 192.168.1.57
end 192.168.1.57
interface eth0
lease_file /var/lib/misc/udhcpd.leases
opt subnet 255.255.255.0
opt router 192.168.1.1
DHCP
sed 's/^end .*/end 192.168.1.60/' /run/udhcpd.conf > /run/udhcpd-two.conf
sleep 2
exec node --test --test-concurrency=1 --test-reporter=spec ${ONLY:+--test-name-pattern="$ONLY"} \
  /installer/test/containers/${FILES:-reach.container.mjs /installer/test/containers/hidden.container.mjs}
