#!/bin/zsh
set -eu
cd "${0:A:h}"
if command -v glisk >/dev/null; then
  pager=$(command -v glisk)
elif [[ -x "$HOME/.cargo/bin/glisk" ]]; then
  pager="$HOME/.cargo/bin/glisk"
else
  pager="../../../../../glisk/target/release/glisk"
fi
exec "$pager" review.html --review orchard.review.json
