#!/bin/bash
# remove-devfixed.sh - run by the operator: sudo bash ./remove-devfixed.sh
# Tears down any DEV-FIXED device, then removes the copy and the sudoers line
# install-devfixed.sh put in place.
set -eu
[ "$(id -u)" = 0 ] || { echo "run with sudo" >&2; exit 1; }
[ -x /usr/local/sbin/kds-devfixed ] && /usr/local/sbin/kds-devfixed down || true
rm -f /etc/sudoers.d/zz-kds-devfixed /usr/local/sbin/kds-devfixed
rmdir /mnt/kds-devfixed 2>/dev/null || true
visudo -c
echo "removed kds-devfixed and its sudoers line"
