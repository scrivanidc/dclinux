#!/bin/bash
#
# DREAMPI-NFS.sh - prepare a DreamPi (Raspberry Pi) or a Debian machine as
# the NFS server of DODCL+, the way /usr/bin/nfsdreampi on the Dreamcast
# expects it.
#
# Run it on the DreamPi, with the Dreamcast turned off:
#
#     sudo bash DREAMPI-NFS.sh
#
# What the Dreamcast mounts at boot (nfsdreampi):
#
#     dreampi:/srv/netfs/dreamcast/linux   -> /netfs  (swap file: /netfs/swapfile)
#     dreampi:/srv/netfs/dreamcast/tmp     -> /tmp
#
# Running it again is safe: existing exports and the swap file are kept.
#
# Part of DODCL+ (Dusted-off Dreamcast Linux +), by Scrivani DC.

set -e

BASE=/srv/netfs/dreamcast
SWAP_MB=128                             # swap over NFS; 0 = no swap file
EXPORT_OPTS="*(rw,sync,no_subtree_check,no_root_squash)"

if [ "$(id -u)" -ne 0 ]; then
    exec sudo bash "$0" "$@"
fi

# 1. NFS server
echo ">> Installing nfs-kernel-server"
apt update
apt install -y nfs-kernel-server

# 2. Directories
echo ">> Creating $BASE"
mkdir -p "$BASE/linux" "$BASE/linux/tmp" "$BASE/tmp"
chown -R nobody:nogroup /srv/netfs
chmod -R 775 /srv/netfs

# 3. Swap file (the Dreamcast runs mkswap and nfsswap.sh on it at boot)
SWAPFILE="$BASE/linux/swapfile"
if [ "$SWAP_MB" -gt 0 ]; then
    if [ -f "$SWAPFILE" ]; then
        echo ">> Swap file already exists: kept ($(du -m "$SWAPFILE" | cut -f1) MB)"
        echo "   (delete it and run this script again to recreate it with $SWAP_MB MB)"
    else
        echo ">> Creating a $SWAP_MB MB swap file (takes a while on an SD card)"
        dd if=/dev/zero of="$SWAPFILE" bs=1M count="$SWAP_MB"
    fi
    chmod 755 "$SWAPFILE"
fi

# 4. Exports
echo ">> /etc/exports"
touch /etc/exports
for dir in "$BASE/linux" "$BASE/linux/tmp" "$BASE/tmp"; do
    if grep -q "^$dir[[:space:]]" /etc/exports; then
        echo "   already exported: $dir"
    else
        echo "$dir  $EXPORT_OPTS" >> /etc/exports
        echo "   added: $dir"
    fi
done

exportfs -a
systemctl restart nfs-kernel-server

# 5. Check
echo ">> showmount -e localhost"
showmount -e localhost

echo ">> Done. Boot the Dreamcast: nfsdreampi mounts /netfs and /tmp and turns on swap."
