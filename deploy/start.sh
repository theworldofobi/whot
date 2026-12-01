#!/bin/sh
# Start Whot server in background, then Nginx on PORT (the platform sets PORT).
set -e
export PORT="${PORT:-8080}"
export WHOT_WS_PORT="${WHOT_WS_PORT:-8082}"
mkdir -p /app/logs

# If WHOT_DB_PATH points at a mounted volume (e.g. a Fly.io volume at /data),
# make sure the directory exists before the server tries to open it.
if [ -n "$WHOT_DB_PATH" ]; then
  mkdir -p "$(dirname "$WHOT_DB_PATH")"
fi

# Optional: inject API/WS URLs for frontend (set PUBLIC_URL, or API_BASE/WS_URL directly)
if [ -n "$PUBLIC_URL" ]; then
  [ -z "$API_BASE" ] && export API_BASE="$(echo "$PUBLIC_URL" | sed 's#/$##')"
  [ -z "$WS_URL" ] && export WS_URL="wss://$(echo "$PUBLIC_URL" | sed -e 's#^https\?://##' -e 's#/$##')/ws"
fi
if [ -n "$API_BASE" ] || [ -n "$WS_URL" ]; then
  export API_BASE="${API_BASE:-}"
  export WS_URL="${WS_URL:-}"
  envsubst '${API_BASE} ${WS_URL}' < /app/runtime-config.injected.js.template > /app/web/js/runtime-config.js
fi

cd /app && /app/whot_server --http-port 8081 --ws-port "${WHOT_WS_PORT}" --static-path /app/web &
WHOT_PID=$!

# Substitute PORT into Nginx config and run Nginx in the background (not
# exec'd) so this script stays PID 1 and can supervise both processes.
envsubst '${PORT}' < /app/nginx.conf.template > /tmp/nginx.conf
nginx -c /tmp/nginx.conf -g 'daemon off;' &
NGINX_PID=$!

# The platform signals PID 1 to stop the container. Forward that to both
# children -- previously nginx was exec'd as PID 1 directly, so only nginx
# ever got signaled; whot_server kept running and held its SQLite file on
# the mounted volume open, which blocked the platform's unmount and forced
# a hard VM reboot (and filesystem journal recovery) on every stop.
shutdown() {
  kill -TERM "$NGINX_PID" "$WHOT_PID" 2>/dev/null || true
  wait "$NGINX_PID" 2>/dev/null || true
  wait "$WHOT_PID" 2>/dev/null || true
  exit 0
}
trap shutdown TERM INT

wait "$NGINX_PID" || true
shutdown
