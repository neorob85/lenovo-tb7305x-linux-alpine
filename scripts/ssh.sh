#!/bin/bash
# SSH to the tablet over USB. Usage: ssh.sh [command]   (SSH_ID=~/.ssh/other to choose the private key)
. "$(dirname "$0")/common.sh"
"$ROOT/scripts/usb-network.sh"
# ServerAlive: do not hang when the tablet restarts
# the host key changes at every start from RAM, and this is a direct USB cable: it is not checked
exec ssh ${SSH_ID:+-i "$SSH_ID" -o IdentitiesOnly=yes} -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null \
	-o LogLevel=ERROR -o ConnectTimeout=5 -o ServerAliveInterval=5 -o ServerAliveCountMax=3 "root@$TABLET_IP" "$@"
