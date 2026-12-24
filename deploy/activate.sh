#!/bin/bash
# activate.sh — point the APPLaunch preload drop-in at libczime + restart.
# User-level only (the drop-in is user-owned); no root needed.
set -e
DROPIN="$HOME/.config/systemd/user/APPLaunch.service.d/90-hangul-ime.conf"
DEPLOY="$HOME/czime-deploy"
BAK="$DEPLOY/90-hangul-ime.conf.bak"

[ -f "$DEPLOY/libczime.so" ] || { echo "ERROR: $DEPLOY/libczime.so missing"; exit 1; }
[ -f "$BAK" ] || cp "$DROPIN" "$BAK"

cat > "$DROPIN" <<EOF
# libczime multilingual IME (activated by cardputer agent)
[Service]
Environment=LD_PRELOAD=$DEPLOY/libczime.so
EOF

systemctl --user daemon-reload
systemctl --user restart APPLaunch.service
echo "[activate] LD_PRELOAD -> $DEPLOY/libczime.so ; APPLaunch restarted."
echo "[activate] verify: systemctl --user show APPLaunch.service -p Environment"