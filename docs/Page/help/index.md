---
layout: default
help: true
title: Podlord help
description: Open contexts, follow resource problems, use AI and browse container files.
---

# PodLord help

## Open a context

Open or drop a kubeconfig into Podlord, or paste its contents. The original file stays unchanged. Each context gets its own card. Choose a card to open it and connect.

The overview uses saved map previews. It does not sign in to every cluster. Frequently used contexts appear first when you return to the overview. Use a card's menu to rename it locally, open another tab or window, or remove it.

Treat kubeconfigs as sensitive. Podlord does not send them to a hosted Podlord service.

### Mac App Store edition

Choose an individual file or paste a kubeconfig. The Store edition does not scan folders or run external login programs. Use a supported built-in sign-in flow, embedded credentials or an explicit supported key import.

## Explore resources

<a id="explore"></a>

Use Map for the cluster's namespace islands, or Resources for a sortable table. Namespace and cluster filters narrow the same resource set in the table and radar. Problems and Activity help focus the view. Save useful filters to reuse them for that context.

Click Map again to return to All Contexts. Context settings are shared when you open the same context elsewhere. Selection, camera position and running connections belong to each tab.

![Resource table, minimap and filters]({{ '/assets/screenshots/native-resources.png' | relative_url }})

## Radar

Radar groups the container images, Kubelet versions and API kinds found in the current context's loaded resources. Each point shows the number of resources using that technology. Its border reflects the most severe problem among those resources.

Search the alphabetical list or select a point on the rings to inspect its versions and resources. Use the Map or Resources action beside a resource to find it in another view. Drag to pan and use the mouse wheel or zoom buttons to change scale. When the observed stack changes, a short sweep highlights the changed points. Sound follows the existing audio setting.

Switch to Matrix to compare software or API kinds across open tabs in this window. Each row is a context and each column a technology. A cell shows the observed versions and resource count, with a border for the worst resource problem. Select a cell to inspect its resources and open one in the Map or Resources table. "Loading" means that context's first resource sync is incomplete. "Sign in" and "Unavailable" identify blocked contexts. A dash means no observation in a completed context. Matrix uses the existing resource cache and makes no additional cluster requests.

![Radar with technologies from a disposable test cluster]({{ '/assets/screenshots/native-radar.png' | relative_url }})

## Inspect and act

Select a resource to inspect its details, events, YAML, logs and supported actions. ConfigMap and Secret keys are listed separately. Secret values stay hidden until you explicitly reveal or copy them.

The map highlights linked resources when the inspector is open. The highlight fades with each relationship. Links lists the selected resource first, then related resources with their known problems and messages. Open a row to inspect that resource.

Wait for current YAML before editing. Applying YAML and deleting resources require confirmation. Changing a filter or column does not change the cluster.

![YAML inspector for the selected resource]({{ '/assets/screenshots/native-inspector-yaml.png' | relative_url }})

## AI analysis

On desktop, choose a model in **Settings → AI**. The list groups models under connected ChatGPT, Claude API and OpenRouter accounts or local Ollama. PodLord never changes your selected model when you connect another provider. Enable **Auto** once to analyze new problems in every open context with the selected model. The AI tab appears only when a provider is available.

The report separates **Observation**, **Possible cause** and **Next check**. Known resource names in the answer open those resources in the inspector. **Request** shows the instructions and resource facts that would be sent. Auto makes at most one attempt per cluster, namespace, known workload, error code and resource type within 90 days. Pod replacements under that workload, changed messages or metrics, and model or language changes do not repeat it. The refresh icon requests a new answer immediately, including after a failed attempt. The copyable `kubectl` command is a read-only suggestion. PodLord does not run it or require `kubectl` locally.

The model can receive names, statuses, selected Warning Events and linked Pod, Node, volume and other resource facts. Secret values, kubeconfigs, full logs, file contents and full YAML are not included. Event and status messages are masked on a best-effort basis. Review **Request** before enabling AI for sensitive clusters. [Privacy details]({{ '/privacy.html' | relative_url }}) explain the data flow.

![Illustrative AI report for a fictional Pod, claim, Node and warning Event]({{ '/assets/screenshots/demo-ai.svg' | relative_url }})

*Illustrative UI example. All resource names and values above are fictional.*

## Container files

Open **Files** on a supported Pod or workload. Choose the Pod and container, open a directory, then select a file to preview it. The preview accepts readable UTF-8, ASCII and BOM-marked UTF-16 files up to 64 KiB. Use **Download** to save a local copy, including files without a preview. Select a folder to download it as a `.tar` archive when the container has `tar`.

For a listed UTF-8 text file up to 64 KiB, choose **Edit**, change the text, then **Save** or **Discard**. PodLord checks the original content before saving. If another process changed the file, PodLord keeps your draft and does not overwrite that change. Leaving with unsaved edits asks whether to discard them. UTF-16, binary, symlink and larger files cannot be edited. Changes to a container's writable layer may disappear when it restarts. Update the workload source or a mounted volume for lasting configuration.

PodLord talks directly to Kubernetes. Browsing and editing require Pod exec permission and `/bin/sh` inside the container. Preview needs `dd`, download needs `cat`, and editing needs standard file tools and write access to the file's directory. Downloads are limited to 32 MiB. If those requirements are missing, the action shows an error and leaves any edit draft intact.

![Illustrative file browser for a fictional checkout container]({{ '/assets/screenshots/demo-files.svg' | relative_url }})

*Illustrative UI example. The paths and filenames above are fictional.*

![Native editor for a text file in a local Kubernetes test fixture]({{ '/assets/screenshots/native-files-editor.png' | relative_url }})

*Native editor with disposable test data. No user cluster data.*

## Open a container shell

<a id="terminal"></a>

Open Terminal in a Pod's inspector, choose the container and connect. The shell supports ANSI colors, keyboard input and interactive programs. Podlord does not need kubectl to connect.

Use Connections to return to an open shell or stop a port forward. Closing its tab stops those connections.

![Connected container terminal with colored shell output]({{ '/assets/screenshots/native-terminal.png' | relative_url }})

## Alerts and audio

Use **Settings → Alerts** for built-in or custom resource warnings. Focus a matching resource on the map or play an alert sound when a new problem appears. Music is optional and has its own volume control. Muting alerts does not remove the visual warning.

Temporary connection failures play one alert sound per short burst. The sound obeys the alert mute and volume settings.

## Resolve a connection problem

Errors identify the affected context or resource. Authentication failures do not trigger automatic sign-in attempts. Choose Sign in when you want to retry. Access to resources, logs and metrics depends on the cluster's permissions and installed APIs. Missing measurements are not reported as zero usage.

PodLord slows refreshes for unchanged resource kinds and checks related resources when a new problem appears. Temporary read failures are retried without restarting the app. **Settings → Diagnostics** shows request times, results and calls in the past minute. Manual refresh skips the passive interval but still respects server backoff.
