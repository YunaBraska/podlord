# 0055 Container Files

## Status

Accepted on 2026-11-19.

## Context

The inspector has a direct Kubernetes terminal, but users need to inspect and download files from running Pod containers without installing `kubectl`. Kubernetes has no general file listing or download endpoint. Its exec stream can read files with tools present in the container.

## Decision

The Files inspector tab is available on a Pod or workload with a linked running Pod. The user chooses a Pod and container. A directory listing starts when the tab opens. Download starts only when the user selects a listed regular file or folder, then the platform save dialog chooses its local destination. Podlord uses the existing Kubernetes request scheduler, credentials, TLS rules and rate limit to verify the Pod identity and declared container immediately before each exec. The WebSocket negotiates `v5.channel.k8s.io` or `v4.channel.k8s.io`. Fixed shell commands list directory entries, stream one file or create a `.tar` archive for a selected folder. Paths are arguments, not command text. No `kubectl` process is used.

Listings are limited to 1 MiB and 1,000 entries. File and folder downloads are limited to 32 MiB in memory and saved atomically where the platform supports local files. Folder export needs `tar` in the container, uses one asynchronous exec, and fails clearly when it is absent. A tar archive may contain symlink entries, but the command never follows them. Symlinks cannot be selected for direct download or browsing. Exec stderr is discarded. File bytes, names and paths are not sent to AI or written to application logs. Closing the tab cancels its pending operation. Missing exec permission, Pod replacement, missing container tools and failed streams produce a short error without retries.

A listed regular UTF-8 text file of at most 64 KiB can be edited directly in the running container. The user explicitly starts editing and saves or discards the draft. Podlord retains the original bytes and uses one Kubernetes exec stream with stdin to send the original and edited bytes. The fixed shell command reads the declared byte lengths, writes to a temporary file in the same directory, checks that the current file still equals the original, and renames the complete file into place. A changed target, missing tools, interrupted stream, read-only target or replaced Pod leaves the draft visible and does not overwrite the target. UTF-16, binary, symlink and larger files remain preview or download only. Unsaved drafts block navigation until saved or discarded.

The inspector presents an outline of folders opened in this tab. Expanding one folder reads only that folder and keeps its listing in memory until the tab closes. Collapsing and reopening a cached folder does not trigger another request; Refresh reads the selected folder again. A best-effort `stat` in the same exec command adds file size and modification time. If the container has no compatible `stat`, those cells stay empty. The outline never follows symlinks or recursively scans the container.

## Consequences

Listing requires `/bin/sh` and its `printf` and test commands. File download also requires `cat`; folder download requires `tar`. Distroless containers may not support browsing. A running Pod can still change after verification, so the UI never claims the saved copy is a stable cluster snapshot. The selected Pod and container remain visible above the listing.

Direct edits change only the running container's filesystem. A container restart can discard changes in its writable layer. Persistent configuration belongs in the workload source or a mounted volume. The editor is for quick operational changes, not deployment management.

## Reference

- [Kubernetes exec streaming](https://kubernetes.io/blog/2024/08/20/websockets-transition/)
