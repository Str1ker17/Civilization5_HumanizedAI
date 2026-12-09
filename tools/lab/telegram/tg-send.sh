#!/bin/sh
set -u
MSG=${1:?usage: tg-send.sh MESSAGE_FILE}
conf() {
	sed -n "s/^$1=//p" "$2" | head -n 1 | sed 's/^["'\'']//; s/["'\'']$//'
}
BOT_TOKEN=$(conf BOT_TOKEN "$HOME/.config/infra-mon/telegram.env")
CHAT_ID=$(conf CHAT_ID "$HOME/.config/infra-mon/telegram.env")
PROXY_AUTH=$(conf PROXY_AUTH "$HOME/.config/infra-mon/proxy.env")
PROXIES=$(conf PROXIES "$HOME/.config/infra-mon/proxy.env")
cfg() {
	printf 'url = "https://api.telegram.org/bot%s/sendMessage"\n' "$BOT_TOKEN"
	printf 'data-urlencode = "chat_id=%s"\n' "$CHAT_ID"
	printf 'data-urlencode = "text@%s"\n' "$MSG"
	printf 'data = "disable_web_page_preview=true"\n'
	if [ -n "${1:-}" ]; then
		printf 'proxy = "%s"\n' "$1"
		printf 'proxy-user = "%s"\n' "$PROXY_AUTH"
	fi
}
sent() {
	case $1 in
	*'"ok":true'*) return 0 ;;
	esac
	return 1
}
out=$(cfg | curl -sS --max-time 20 -K - 2>&1)
if sent "$out"; then
	echo "sent direct"
	exit 0
fi
echo "failed direct"
out=$(cfg | curl -sS --max-time 20 --resolve api.telegram.org:443:149.154.167.220 -K - 2>&1)
if sent "$out"; then
	echo "sent via 149.154.167.220"
	exit 0
fi
echo "failed via 149.154.167.220"
for p in $PROXIES; do
	out=$(cfg "$p" | curl -sS --max-time 20 -K - 2>&1)
	if sent "$out"; then
		echo "sent via proxy $p"
		exit 0
	fi
	echo "failed via proxy $p"
done
exit 1
