#!/usr/bin/env bash
# Install the Strata Engine web build as a systemd service and publish it through
# the Cloudflare tunnel maker.   sudo bash Scripts/install-web.sh
set -euo pipefail
PORT=10540
HOSTNAME_CF=strataengine.canyonlakelabs.com
TUNNEL=strataweb
RUN_AS="${SUDO_USER:-nnewburg}"
MAKER="/home/$RUN_AS/cloudflared tunnel maker/cloudflared-tunnel-maker.sh"
APP="$(cd "$(dirname "$0")/.." && pwd)"
[ "$(id -u)" -eq 0 ] || { echo "run with sudo: sudo bash $0" >&2; exit 1; }
[ -f "$APP/dist/index.html" ] || { echo "no dist/ - build the web target first" >&2; exit 1; }
pkill -u "$RUN_AS" -f "node .*server.mjs --port=$PORT" 2>/dev/null || true
cat > /etc/systemd/system/strataweb.service <<UNIT
[Unit]
Description=Strata Engine - browser editor
After=network.target

[Service]
Type=simple
User=$RUN_AS
WorkingDirectory=$APP
ExecStart=$(command -v node) $APP/server.mjs --port=$PORT --root=dist
Restart=always
RestartSec=2
NoNewPrivileges=true
PrivateTmp=true
ProtectSystem=strict
ProtectHome=read-only
Environment=PORT=$PORT

[Install]
WantedBy=multi-user.target
UNIT
systemctl daemon-reload
systemctl enable --now strataweb.service
systemctl restart strataweb.service
for i in $(seq 1 20); do curl -fsS "http://127.0.0.1:$PORT/" >/dev/null 2>&1 && break; sleep 0.5; done
curl -fsS "http://127.0.0.1:$PORT/" >/dev/null || { echo "service did not answer: journalctl -u strataweb -n 40" >&2; exit 1; }
printf '%s\n%s\nhttp://127.0.0.1:%s\nn\n' "$TUNNEL" "$HOSTNAME_CF" "$PORT" \
  | HOME="/home/$RUN_AS" bash "$MAKER" || echo "tunnel maker reported a problem" >&2
echo "Strata Engine: https://$HOSTNAME_CF  (local http://127.0.0.1:$PORT)"
