---
layout: default
title: Download PodLord
description: Get PodLord for macOS, Windows or Linux.
---

<header class="page-heading">
  <h1>Download PodLord</h1>
  <div class="actions">
    <a class="button" href="{{ site.repository }}/releases/latest">{% include distribution-icon.html channel="github" %} GitHub</a>
    <a id="opendmg" class="button secondary" href="{{ site.opendmg_url }}">{% include distribution-icon.html channel="opendmg" %} OpenDMG</a>
    <a id="microsoft-store" class="button secondary" href="{{ site.microsoft_store_url }}">{% include distribution-icon.html channel="microsoft-store" %} Microsoft Store</a>
    <a id="snap-store" class="button secondary" href="https://snapcraft.io/podlord">Snap Store</a>
  </div>
</header>

<section class="install-step" id="homebrew">
  <h2>{% include distribution-icon.html channel="homebrew" %} Homebrew <small>macOS 13+</small></h2>
  <pre><code>brew install --cask yunabraska/tap/podlord</code></pre>
  <details>
    <summary>Homebrew not working? Fix an old tap or formula</summary>
    <p>Use <code>--cask</code> on Mac. The formula is for Linux. Check your tap:</p>
    <pre><code>brew tap-info yunabraska/tap</code></pre>
    <p><strong>From</strong> points to an old folder? Switch to the <a href="https://github.com/YunaBraska/homebrew-tap">public tap</a> below. Already using it? Run only <code>brew update</code>.</p>
    <pre><code>brew tap --custom-remote yunabraska/tap https://github.com/YunaBraska/homebrew-tap.git
brew update</code></pre>
    <p>Untrusted tap? If you trust this app, allow just its cask:</p>
    <pre><code>brew trust --cask yunabraska/tap/podlord</code></pre>
    <p>Retry the install command above.</p>
  </details>
</section>

<section class="install-step">
  <h2>Windows</h2>
  <details id="chocolatey">
    <summary>{% include distribution-icon.html channel="chocolatey" %} Chocolatey · Administrator PowerShell</summary>
    <pre><code>choco install podlord</code></pre>
    <a href="https://community.chocolatey.org/packages/podlord">View package</a>
  </details>
  <details id="scoop">
    <summary>Scoop · PowerShell</summary>
    <p>Add missing buckets once:</p>
    <pre><code>scoop bucket add nanonative https://github.com/YunaBraska/scoop-bucket</code></pre>
    <pre><code>scoop install nanonative/podlord</code></pre>
  </details>
</section>

<section class="install-step">
  <h2>Linux</h2>
  <pre><code>sudo snap install podlord</code></pre>
  <details>
    <summary>{% include distribution-icon.html channel="homebrew" %} Homebrew · Ubuntu 26.04</summary>
    <pre><code>sudo apt update
sudo apt install --no-install-recommends build-essential libegl1 \
  libfontconfig1 libgl1 libopengl0 libpulse0 libxkbcommon-x11-0 \
  libxcb-cursor0 libxcb-icccm4 libxcb-keysyms1 libxcb-shape0 \
  libx11-xcb1 libxcb-xinerama0 libxcb-randr0 libxi6 libsm6 \
  libxrandr2 libwayland-cursor0 libwayland-egl1</code></pre>
    <pre><code>brew install --formula yunabraska/tap/podlord</code></pre>
  </details>
</section>
