---
layout: default
title: Download PodLord
description: Get PodLord for macOS, Windows or Linux.
cask: podlord
macos: "13"
chocolatey: podlord
scoop: podlord
snap: podlord
archives:
  arm: podlord-native-macos-arm64.zip
  intel: podlord-native-macos-x64.zip
  windows: podlord-native-win-x64.zip
linux_dependencies: |-
  sudo apt update
  sudo apt install --no-install-recommends build-essential libegl1 \
    libfontconfig1 libgl1 libopengl0 libpulse0 libxkbcommon-x11-0 \
    libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-shape0 \
    libx11-xcb1 libxcb-xinerama0 libxcb-randr0 libxi6 libsm6 \
    libxrandr2 libwayland-cursor0 libwayland-egl1
pending:
  - { channel: apple-store, platform: "macOS, iPhone, iPad", status: In preparation }
  - { channel: fdroid, platform: "Android", status: Not listed }
  - { channel: flathub, platform: "Linux", status: Not listed }
  - { channel: google-play, platform: "Android", status: Verification pending }
---

{% include downloads.html %}
