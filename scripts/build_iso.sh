#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(pwd)"
WORKDIR="$ROOT_DIR/iso-build"

rm -rf "$WORKDIR"
mkdir -p "$WORKDIR"
cd "$WORKDIR"

lb config \
  --distribution bookworm \
  --architectures amd64 \
  --linux-flavours amd64 \
  --binary-images iso-hybrid \
  --bootloader syslinux \
  --archive-areas "main contrib non-free-firmware" \
  --iso-application "SL510 Sampler OS" \
  --iso-volume "SL510_SAMPLER" \
  --bootappend-live "boot=live components quiet loglevel=3 fastboot threadirqs"

mkdir -p config/package-lists
cat > config/package-lists/sampler.list.chroot <<'EOF'
alsa-utils
libasound2
libsdl2-2.0-0
libdrm2
libgbm1
usbutils
dosfstools
exfatprogs
EOF

mkdir -p config/includes.chroot/opt/sampler/samples
cp "$ROOT_DIR/sl510-sampler" config/includes.chroot/opt/sampler/sl510-sampler
chmod +x config/includes.chroot/opt/sampler/sl510-sampler

mkdir -p config/includes.chroot/etc/systemd/system/getty@tty1.service.d
cat > config/includes.chroot/etc/systemd/system/getty@tty1.service.d/override.conf <<'EOF'
[Service]
ExecStart=
ExecStart=-/bin/sh -c 'export SDL_VIDEODRIVER=kmsdrm; export SDL_AUDIODRIVER=alsa; cd /opt/sampler && exec ./sl510-sampler'
StandardInput=tty
StandardOutput=tty
TTYPath=/dev/tty1
TTYReset=yes
TTYVHangup=yes
Restart=always
RestartSec=1
EOF

mkdir -p config/hooks/normal
cat > config/hooks/normal/0100-audio-unmute.hook.chroot <<'EOF'
#!/bin/sh
set -e

systemctl disable NetworkManager-wait-online.service 2>/dev/null || true
systemctl disable systemd-networkd-wait-online.service 2>/dev/null || true

cat > /etc/systemd/system/alsa-unmute.service <<'UNIT'
[Unit]
Description=Unmute ALSA channels
After=sound.target

[Service]
Type=oneshot
ExecStart=/bin/sh -c 'amixer sset Master 90% unmute 2>/dev/null || true; amixer sset PCM 100% unmute 2>/dev/null || true; amixer sset Speaker 90% unmute 2>/dev/null || true'
RemainAfterExit=yes

[Install]
WantedBy=multi-user.target
UNIT
systemctl enable alsa-unmute.service
EOF
chmod +x config/hooks/normal/0100-audio-unmute.hook.chroot

sudo lb build
mv live-image-amd64.hybrid.iso "$ROOT_DIR/sl510-sampler-os.iso"
echo "ISO ready: $ROOT_DIR/sl510-sampler-os.iso"
