---
layout: default
title: Get PodLord
description: Install PodLord from the Microsoft Store on Windows, with Homebrew on macOS and Linux, from the Snap Store on Linux, or from GitHub.
planned_channels: [apple-store, fdroid, flathub, google-play, winget]
---

<header class="page-heading">
  <p class="eyebrow">Get PodLord</p>
  <h1>Install PodLord on macOS, Windows or Linux.</h1>
  <p>Use the Microsoft Store, Scoop or Chocolatey on Windows, Homebrew on macOS and Linux, or the Snap Store on Linux.</p>
  <p>Stores may offer an earlier version. For the latest desktop release, <a href="{{ site.repository }}/releases/latest">download PodLord from GitHub</a>.</p>
</header>

<section id="microsoft-store" class="install-step">
  <h2>{% include distribution-icon.html channel="microsoft-store" %} Microsoft Store for Windows</h2>
  <p><a class="button" href="{{ site.microsoft_store_url }}">Get PodLord from the Microsoft Store</a></p>
</section>

<section id="scoop" class="install-step">
  <h2>Scoop for Windows</h2>
  <p>In PowerShell with <a href="https://scoop.sh/">Scoop</a> installed, add the <a href="https://github.com/YunaBraska/scoop-bucket">NanoNative bucket</a> once:</p>
  <pre><code>scoop bucket add nanonative https://github.com/YunaBraska/scoop-bucket
scoop install nanonative/podlord</code></pre>
  <p>Already added the bucket? Run <code>scoop update</code> instead of adding it again. To update PodLord, run <code>scoop update podlord</code>.</p>
</section>

<section id="chocolatey" class="install-step">
  <h2>{% include distribution-icon.html channel="chocolatey" %} Chocolatey for Windows</h2>
  <p>In an administrator PowerShell window with Chocolatey installed, run:</p>
  <pre><code>choco install podlord</code></pre>
  <p><a class="button" href="https://community.chocolatey.org/packages/podlord">View PodLord on Chocolatey</a></p>
</section>

<section id="homebrew" class="install-step">
  <h2>{% include distribution-icon.html channel="homebrew" %} Homebrew</h2>
  <h3>macOS</h3>
  <pre><code>brew install --cask yunabraska/tap/podlord</code></pre>
  <h3>Linux</h3>
  <p>For a single command, use <a href="#snap-store">Snap</a>. With <a href="https://docs.brew.sh/Homebrew-on-Linux">Homebrew on Ubuntu 26.04</a>, install the desktop libraries first.</p>
  <details>
    <summary>First install: Ubuntu 26.04 prerequisites</summary>
    <pre><code>sudo apt update
sudo apt install --no-install-recommends build-essential libegl1 \
  libfontconfig1 libgl1 libopengl0 libpulse0 libxkbcommon-x11-0 \
  libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-shape0 \
  libx11-xcb1 libxcb-xinerama0 libxcb-randr0 libxi6 libsm6 \
  libxrandr2 libwayland-cursor0 libwayland-egl1</code></pre>
  </details>
  <pre><code>brew install --formula yunabraska/tap/podlord</code></pre>
  <p>Can’t find the app? <a href="https://github.com/YunaBraska/homebrew-tap#homebrew-cannot-find-the-app">Check which package list Homebrew uses</a>.</p>
</section>

<section id="snap-store" class="install-step">
  <h2>Snap Store for Linux</h2>
  <p>On a Linux system with Snap installed, run:</p>
  <pre><code>sudo snap install podlord</code></pre>
  <p><a class="button" href="https://snapcraft.io/podlord">View PodLord in the Snap Store</a></p>
</section>

<section class="install-step">
  <h2>{% include distribution-icon.html channel="github" %} GitHub downloads</h2>
  <p>Choose the package for your operating system and processor from a stable release. Use the DMG on macOS, the archive on Linux or the ZIP on Windows.</p>
  <p>On Mac, open <strong>About → Check for updates</strong>. If your version opens a browser, install the first release with Sparkle manually or upgrade with Homebrew. Later versions can show the signed update in the app. You decide when to install it.</p>
  <p><a class="button" href="https://github.com/YunaBraska/podlord/releases">Browse stable releases</a></p>
</section>

<section id="opendmg" class="install-step">
  <h2>{% include distribution-icon.html channel="opendmg" %} OpenDMG for macOS</h2>
  <p>Use OpenDMG on macOS 14 or later to install PodLord from its official GitHub release.</p>
  <p><a class="button" href="{{ site.opendmg_url }}">View PodLord on OpenDMG</a></p>
</section>

{% include distribution-plans.html %}
