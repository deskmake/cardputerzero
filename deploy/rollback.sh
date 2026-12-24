#!/bin/bash
# rollback.sh — restore the vendor hangul-ime preload + restart APPLaunch.
set -e
DROPIN="$HOME/.config/systemd/user/APPLaunch.service.d/90-hangul-ime.conf"
BAK="$HOME/czime-deploy/90-hangul-ime.conf.bak"

[ -f "$BAK" ] || { echo "ERROR: backup $BAK missing"; exit 1; }
cp "$BAK" "$DROPIN"
systemctl --user daemon-reload
systemctl --user restart APPLaunch.service
echo "[rollback] vendor hangul-ime preload restored ; APPLaunch restarted."