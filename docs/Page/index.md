---
layout: default
title: Explore your Kubernetes clusters
description: Find a failing Kubernetes pod, inspect its events and read its container logs in one app.
---

<section class="hero">
  <div class="hero-copy">
    <p class="eyebrow">Kubernetes clusters</p>
    <h1>See what’s running in your cluster and what needs attention.</h1>
    <p class="lead">Import your kubeconfig, choose a namespace and select a workload on the map or in the list. Read its events and container logs without switching tools.</p>
    <p class="actions"><a class="button" href="install.html">Get PodLord</a><a class="button secondary" href="documentation.html">Read the documentation</a></p>
  </div>
  <figure class="hero-art">
    <a href="{{ '/assets/screenshots/native-map.png' | relative_url }}" aria-label="View the cluster map at full size"><img src="{{ '/assets/screenshots/native-map.png' | relative_url }}" width="1440" height="920" fetchpriority="high" alt="Cluster map with distinct namespace islands and highlighted problems"></a>
    <figcaption>Map from a disposable demo cluster with 1,845 generated resources. No user cluster data.</figcaption>
  </figure>
</section>

<section class="section radar-showcase" id="radar">
  <div class="showcase-copy">
    <p class="eyebrow">Radar</p>
    <h2>See the stack behind the cluster.</h2>
    <p>PodLord finds container images, Kubelet versions and API kinds in the resources it has loaded. The Radar groups them by technology, shows how often they occur and marks groups with resource problems.</p>
    <ul class="feature-list">
      <li>Search or select a point to see its version, image and affected resources.</li>
      <li>Jump from a technology to its resources in the Map or table.</li>
      <li>Pan and zoom through dense clusters. A brief sweep highlights changes as they arrive.</li>
    </ul>
    <a href="{{ '/help/index.html#radar' | relative_url }}">Explore the Radar</a>
  </div>
  <figure class="showcase-art">
    <a href="{{ '/assets/screenshots/native-radar.png' | relative_url }}" aria-label="View the Radar at full size"><img src="{{ '/assets/screenshots/native-radar.png' | relative_url }}" width="1920" height="1200" loading="lazy" alt="Radar with colored concentric rings, technology points and an image list from a disposable test cluster"></a>
    <figcaption>Radar from a disposable local test cluster. No user cluster data.</figcaption>
  </figure>
</section>

<section class="section">
  <h2>Trace a problem from the map to a pod.</h2>
  <p class="section-intro">Map, filters and inspector share the same resource selection.</p>
  <div class="feature-grid">
    <article class="feature"><h3>Keep the cluster in view</h3><p>Spot warnings on the map. Search and filter the same resources in a table.</p></article>
    <article class="feature"><h3>Follow the connections</h3><p>Linked Pods, Nodes, volumes and Events stay visible as you inspect a problem.</p></article>
    <article class="feature"><h3>Inspect in place</h3><p>Read YAML, logs, metrics, Events and links. Open a shell or port forward where supported.</p></article>
    <article class="feature"><h3>Stay in control</h3><p>Imported kubeconfigs leave the original file unchanged. Writes and deletions require confirmation.</p></article>
  </div>
</section>

<section class="section showcase" id="ai">
  <div class="showcase-copy">
    <p class="eyebrow">AI analysis</p>
    <h2>Investigate a warning across related resources.</h2>
    <p>On desktop, PodLord sends the selected resource and relevant linked facts to your chosen model. The answer separates observation, possible cause and next check.</p>
    <ul class="feature-list">
      <li>Open named resources directly from the answer.</li>
      <li>Preview the request and ask again only when needed. Answers are cached for up to 90 days.</li>
      <li>Choose a ChatGPT subscription, Claude API, OpenRouter or local Ollama model.</li>
    </ul>
    <a href="{{ '/help/index.html#ai-analysis' | relative_url }}">How AI analysis works</a>
  </div>
  <figure class="showcase-art">
    <a href="{{ '/assets/screenshots/demo-ai.svg' | relative_url }}" aria-label="View the synthetic AI example at full size"><img src="{{ '/assets/screenshots/demo-ai.svg' | relative_url }}" width="840" height="580" loading="lazy" alt="Illustrative AI inspector: a Pending checkout Pod, Pending claim, Ready Node and FailedMount warning lead to a possible storage cause and a read-only next check"></a>
    <figcaption>Illustrative report with fictional names and values. The model's answer depends on the real observations.</figcaption>
  </figure>
</section>

<section class="section showcase showcase-reverse" id="files">
  <div class="showcase-copy">
    <p class="eyebrow">Container files</p>
    <h2>Browse and edit files in a running container.</h2>
    <p>Open a Pod’s Files tab to browse directories, download files or folders, and edit small UTF-8 text files directly. Save checks whether the file changed since you opened it. If it did, your draft stays available.</p>
    <ul class="feature-list">
      <li>Edit files up to 64 KiB with Pod exec permission and standard file tools in the container.</li>
      <li>Download a folder as a <code>.tar</code> archive. No local <code>kubectl</code> is needed.</li>
      <li>Changes to the container’s writable layer may disappear after a restart.</li>
    </ul>
    <a href="{{ '/help/index.html#container-files' | relative_url }}">How container files work</a>
  </div>
  <figure class="showcase-art">
    <a href="{{ '/assets/screenshots/native-files-editor.png' | relative_url }}" aria-label="View the container file editor at full size"><img src="{{ '/assets/screenshots/native-files-editor.png' | relative_url }}" width="1030" height="420" loading="lazy" alt="PodLord Files inspector editing a short text file in a local Kubernetes test fixture, with Save and Discard actions"></a>
    <figcaption>Native editor with local test data. No user cluster data.</figcaption>
  </figure>
</section>

<section class="section">
  <h2>Inspect the detail. Keep your place.</h2>
  <p class="section-intro">These app captures use disposable local test data. Open an image for its full view.</p>
  <div class="screenshot-grid">
    <figure class="resource-shot"><a href="{{ '/assets/screenshots/native-resources.png' | relative_url }}" aria-label="View the resource explorer at full size"><img src="{{ '/assets/screenshots/native-resources.png' | relative_url }}" width="1440" height="920" loading="lazy" alt="Resource table with status, kind and namespace beside a minimap and filters in a disposable test cluster"></a><figcaption>Filter a dense resource set and retain the minimap.</figcaption></figure>
    <figure class="yaml-shot"><a href="{{ '/assets/screenshots/native-inspector-yaml.png' | relative_url }}" aria-label="View the YAML inspector at full size"><img src="{{ '/assets/screenshots/native-inspector-yaml.png' | relative_url }}" width="1440" height="920" loading="lazy" alt="YAML inspector for a test ConfigMap below its selected resource row"></a><figcaption>Read YAML alongside the selected resource.</figcaption></figure>
    <figure class="terminal-shot"><a href="{{ '/assets/screenshots/native-terminal.png' | relative_url }}" aria-label="View the container terminal at full size"><img src="{{ '/assets/screenshots/native-terminal.png' | relative_url }}" width="1440" height="920" loading="lazy" alt="Container terminal in a disposable local test cluster"></a><figcaption>Work in a container shell without a local kubectl dependency.</figcaption></figure>
  </div>
</section>

<section class="section">
  <h2>More than a single cluster view.</h2>
  <ul class="feature-list more-features">
    <li><strong>Move between contexts.</strong> Keep several clusters open. When a management cluster exposes its workload clusters, you can see them together.</li>
    <li><strong>Catch new problems.</strong> Customize alerts and optionally receive desktop notifications that open the affected resource.</li>
    <li><strong>Keep your tools close.</strong> Reuse saved filters, compare resource usage, browse container files and return to an open shell or port forward.</li>
  </ul>
  <p>Secret values stay hidden until you choose to reveal them. Music and alert sounds are optional.</p>
  <p class="section-link"><a href="{{ '/documentation.html' | relative_url }}">Explore the documentation</a> · <a href="{{ '/privacy.html' | relative_url }}">See what AI can receive</a></p>
</section>

<section class="section">
  <h2>Get PodLord your way.</h2>
  <p class="section-intro">Install the native desktop app on macOS, Linux or Windows. Choose the package that matches your system and processor.</p>
  <div class="install-options">
    <article class="install-option"><h3>{% include distribution-icon.html channel="opendmg" %} OpenDMG</h3><p>Install the Mac app from its published GitHub release.</p><a href="{{ site.opendmg_url }}">View PodLord on OpenDMG</a></article>
    <article class="install-option"><h3>{% include distribution-icon.html channel="microsoft-store" %} Microsoft Store</h3><p>Install PodLord on Windows.</p><a href="{{ site.microsoft_store_url }}">Get PodLord for Windows</a></article>
    <article class="install-option"><h3>Scoop</h3><p>Install PodLord on Windows from the NanoNative bucket.</p><a href="install.html#scoop">Install with Scoop</a></article>
    <article class="install-option"><h3>{% include distribution-icon.html channel="homebrew" %} Homebrew</h3><p>Install on macOS or Linux with the YunaBraska tap.</p><a href="install.html#homebrew">Install with Homebrew</a></article>
    <article class="install-option"><h3>Snap Store</h3><p>Install PodLord on Linux with Snap.</p><a href="install.html#snap-store">Install with Snap</a></article>
    <article class="install-option"><h3>{% include distribution-icon.html channel="github" %} GitHub downloads</h3><p>Find stable native packages for macOS, Linux and Windows.</p><a href="https://github.com/YunaBraska/podlord/releases">Browse stable releases</a></article>
  </div>
  <p><a href="install.html#planned-distribution">Planned distribution</a></p>
</section>
