export const DRIVE_FUNCTIONS = String.raw`fetch_disk() {
  [ -b /dev/sda1 ] && echo /dev/sda1 && return 0
  whole_disk && echo /dev/sda
}

whole_disk() {
  internal_disk || return 1
  dd if=/dev/sda bs=512 count=1 2> /dev/null | od -v -b | awk '
    $1 == "0000000" { xfs = $2 $3 $4 $5 == "130106123102" }
    $1 == "0000760" { table = $16 $17 == "125252" }
    END { exit xfs && table == 0 ? 0 : 1 }'
}

internal_disk() {
  local link=$(readlink /sys/block/sda) port
  case "$link" in
    */usb*) return 1 ;;
    */ata[0-9]*/host*/block/sda) ;;
    *) return 1 ;;
  esac
  port=$(echo "$link" | sed 's|.*/ata\([0-9]*\)/.*|\1|')
  set -- $(ls "/sys/block/$(echo "$link" | sed 's|/ata[0-9].*||')" |
    sed -n 's/^ata\([0-9]*\)$/\1/p' | sort -n)
  [ $# -eq 2 ] && [ "$1" = "$port" ]
}
`

export const wholeDiskCommand = () => `${DRIVE_FUNCTIONS}whole_disk && echo WHOLE_DISK; true`

export const mountCommand = (mountPoint) => `${DRIVE_FUNCTIONS}mkdir -p ${mountPoint}; ` +
  `grep -q ' ${mountPoint} ' /proc/mounts || ` +
  `{ disk=$(fetch_disk) && mount -t xfs $disk ${mountPoint}; }`
