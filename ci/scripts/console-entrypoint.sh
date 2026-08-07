#!/bin/sh
# Renders the nginx config template and starts nginx in the foreground.
#
# Runs non-root against a possibly read-only rootfs, so everything nginx needs
# to write lives under /tmp. `--test` renders and validates without serving,
# which is what verify:console uses.
set -eu

: "${AEGIS_API_UPSTREAM:=host.docker.internal:8420}"

TEMPLATE=/etc/nginx/console.conf.template
RENDERED=/tmp/nginx/console.conf

mkdir -p /tmp/nginx/client /tmp/nginx/proxy /tmp/nginx/fastcgi /tmp/nginx/uwsgi /tmp/nginx/scgi

sed "s|@AEGIS_API_UPSTREAM@|${AEGIS_API_UPSTREAM}|g" "${TEMPLATE}" > "${RENDERED}"

if [ "${1:-}" = "--test" ]; then
    exec nginx -t -c "${RENDERED}"
fi

exec nginx -c "${RENDERED}" -g 'daemon off;'
