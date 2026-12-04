#!/bin/bash
# install-devfixed.sh - run once by the operator: sudo bash ./install-devfixed.sh
# WAL-AB-002-Q4 as revised (the order's section 5): DEV-FIXED's device is made new for every
# cell (R2), and making it needs root. This puts a root-owned copy of devfixed.sh at
# /usr/local/sbin/kds-devfixed and one sudoers line letting user ukjin run that copy - and
# nothing else - without a password. The copy takes no path or size from its caller.
# The rule is checked by visudo before it is installed; a failed check installs nothing.
# Undo: sudo bash ./remove-devfixed.sh
set -eu
[ "$(id -u)" = 0 ] || { echo "run with sudo" >&2; exit 1; }
here=$(cd "$(dirname "$0")" && pwd)
bin=/usr/local/sbin/kds-devfixed
rule=/etc/sudoers.d/zz-kds-devfixed
install -o root -g root -m 0755 "$here/devfixed.sh" "$bin"
install -d -o root -g root -m 0755 /mnt/kds-devfixed
tmp=$(mktemp)
trap 'rm -f "$tmp"' EXIT
cat > "$tmp" <<EOF
# DEV-FIXED rig of WAL-AB-002 (2026-12-03). Remove with remove-devfixed.sh.
ukjin ALL=(root) NOPASSWD: $bin
EOF
visudo -cf "$tmp"
install -o root -g root -m 0440 "$tmp" "$rule"
visudo -c
echo "installed $bin and $rule"
sha256sum "$bin"
if sudo -u ukjin sudo -n "$bin" status; then
  echo "TEST OK: ukjin runs kds-devfixed without a password"
else
  echo "TEST FAILED: still asks for a password"
fi
