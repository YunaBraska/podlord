---
layout: default
title: Get PodLord
description: Install PodLord with Homebrew on macOS and Linux or download a platform archive.
planned_channels: [apple-store, chocolatey, fdroid, flathub, google-play, microsoft-store, winget]
---

<header class="page-heading">
  <p class="eyebrow">Get PodLord</p>
  <h1>Install PodLord on macOS, Windows or Linux.</h1>
  <p>Install with Homebrew on macOS or Linux, or download a package for macOS, Linux or Windows.</p>
</header>

<section id="homebrew" class="install-step">
  <h2>{% include distribution-icon.html channel="homebrew" %} Homebrew</h2>
  <h3>macOS</h3>
  <pre><code>brew install --cask yunabraska/tap/podlord</code></pre>
  <h3>Linux</h3>
  <p>PodLord uses your system's OpenGL libraries. On Ubuntu or Debian, install <code>libopengl0</code> if your desktop does not already provide it.</p>
  <pre><code>brew install --formula yunabraska/tap/podlord</code></pre>
</section>

<section class="install-step">
  <h2>{% include distribution-icon.html channel="github" %} GitHub downloads</h2>
  <p>Choose the package for your operating system and processor from a stable release. Use the DMG on macOS, the archive on Linux or the ZIP on Windows.</p>
  <p><a class="button" href="https://github.com/YunaBraska/podlord/releases">Browse stable releases</a></p>
</section>

<section id="opendmg" class="install-step">
  <h2>{% include distribution-icon.html channel="opendmg" %} OpenDMG for macOS</h2>
  <p>On macOS 14 or later, open OpenDMG, search for <strong>PodLord</strong>, and choose Get. OpenDMG installs the published GitHub release.</p>
  <p><a class="button" href="https://opendmg.app/#get">Get OpenDMG</a></p>
</section>

{% include distribution-plans.html %}
