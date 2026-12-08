#!/bin/sh
# Build MINEBOY. Needs python3. GBDK-2020 is used from GBDK_HOME, ./tools/gbdk,
# or downloaded for the current platform when neither is present.
set -e
cd "$(dirname "$0")"

GBDK_VERSION=4.6.0

if [ -n "$GBDK_HOME" ]; then
  if [ ! -x "$GBDK_HOME/bin/lcc" ]; then
    echo "GBDK_HOME=$GBDK_HOME ne contient pas bin/lcc" >&2
    exit 1
  fi
else
  for candidate in \
    "$PWD/tools/gbdk" \
    "$HOME/.local/share/gbdk" \
    /opt/homebrew/opt/gbdk \
    /usr/local/opt/gbdk \
    /opt/gbdk \
    /usr/local/gbdk \
    /home/claude/tools/gbdk
  do
    if [ -x "$candidate/bin/lcc" ]; then
      GBDK_HOME=$candidate
      break
    fi
  done
fi

if [ -z "$GBDK_HOME" ]; then
  os=$(uname -s)
  arch=$(uname -m)
  case "$os-$arch" in
    Darwin-arm64) asset=gbdk-macos-arm64.tar.gz ;;
    Darwin-x86_64) asset=gbdk-macos.tar.gz ;;
    Linux-aarch64|Linux-arm64) asset=gbdk-linux-arm64.tar.gz ;;
    Linux-x86_64) asset=gbdk-linux64.tar.gz ;;
    *)
      echo "Pas de binaire GBDK-2020 pour $os $arch." >&2
      echo "Installe GBDK puis exporte GBDK_HOME : https://github.com/gbdk-2020/gbdk-2020/releases" >&2
      exit 1
      ;;
  esac
  url="https://github.com/gbdk-2020/gbdk-2020/releases/download/${GBDK_VERSION}/${asset}"
  echo "GBDK introuvable, téléchargement de ${asset} (${GBDK_VERSION})..."
  mkdir -p tools
  tmp=$(mktemp -d)
  curl -fL --retry 3 -o "$tmp/gbdk.tar.gz" "$url"
  rm -rf tools/gbdk
  tar -xzf "$tmp/gbdk.tar.gz" -C tools
  rm -rf "$tmp"
  if [ "$os" = Darwin ]; then
    xattr -dr com.apple.quarantine tools/gbdk 2>/dev/null || true
  fi
  GBDK_HOME="$PWD/tools/gbdk"
fi

if [ ! -x "$GBDK_HOME/bin/lcc" ]; then
  echo "lcc introuvable dans $GBDK_HOME/bin" >&2
  exit 1
fi

python3 gen_gfx.py
"$GBDK_HOME/bin/lcc" -Wm-yc -Wm-yt0x1B -Wm-yo4 -Wm-ya4 -Wm-yn"MINEBOY" -Wl-m -Wl-j -o mineboy.gbc main.c gfx.c
ls -l mineboy.gbc
