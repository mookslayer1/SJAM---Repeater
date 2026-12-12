#!/bin/bash
# Sets up this Mac as the build machine for Grim Repeater (a GitHub Actions self-hosted runner).
# Usage (in Terminal):
#   curl -fsSL https://raw.githubusercontent.com/mookslayer1/SJAM---Repeater/main/scripts/setup-mac-runner.sh | bash -s -- YOUR_TOKEN
# Get YOUR_TOKEN from: https://github.com/mookslayer1/SJAM---Repeater/settings/actions/runners/new
# (the long code after --token on that page; it expires after an hour).
set -e

TOKEN="$1"
if [ -z "$TOKEN" ]; then
  echo "Missing token. Copy it from https://github.com/mookslayer1/SJAM---Repeater/settings/actions/runners/new"
  exit 1
fi

DIR="$HOME/actions-runner-grim-repeater"
mkdir -p "$DIR"
cd "$DIR"

if [ ! -f ./config.sh ]; then
  ARCH=$(uname -m); [ "$ARCH" = "arm64" ] && PKG=osx-arm64 || PKG=osx-x64
  VERSION=$(curl -fsSL https://api.github.com/repos/actions/runner/releases/latest | sed -n 's/.*"tag_name": *"v\([^"]*\)".*/\1/p' | head -1)
  echo "Downloading GitHub Actions runner $VERSION ($PKG)..."
  curl -fsSL -o runner.tar.gz "https://github.com/actions/runner/releases/download/v${VERSION}/actions-runner-${PKG}-${VERSION}.tar.gz"
  tar xzf runner.tar.gz
  rm runner.tar.gz
fi

./config.sh --unattended --replace \
  --url https://github.com/mookslayer1/SJAM---Repeater \
  --token "$TOKEN" \
  --name "grim-repeater-$(scutil --get LocalHostName 2>/dev/null || hostname -s)" \
  --labels grim-repeater

# Run in the background and start at login
./svc.sh install
./svc.sh start

echo ""
echo "Done. This Mac now builds Grim Repeater in the background and installs each build"
echo "into ~/Library/Audio/Plug-Ins. Check it under Settings > Actions > Runners on GitHub."
