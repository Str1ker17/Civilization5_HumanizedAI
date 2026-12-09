#!/bin/sh
set -eu
F=${1:?usage: civ5-share-upload.sh FILE}
HOST=${SHARE_HOST:?set SHARE_HOST=user@host}
PORT=${SHARE_PORT:?set SHARE_PORT=ssh port}
[ -f "$F" ] || { echo "no file $F" >&2; exit 1; }
NAME=$(basename -- "$F")
scp -P "$PORT" -i "$HOME/.ssh/id_ed25519" -- "$F" "$HOST:web/share/$NAME"
LOCAL=$(md5sum < "$F" | cut -c1-32)
REMOTE=$(ssh -p "$PORT" -i "$HOME/.ssh/id_ed25519" "$HOST" "md5sum web/share/$NAME" | cut -c1-32)
echo "local  $LOCAL"
echo "remote $REMOTE"
[ "$LOCAL" = "$REMOTE" ] || { echo "md5 differs" >&2; exit 1; }
echo "https://${HOST#*@}/share/$NAME"
