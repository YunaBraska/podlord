# 0056 Self-Contained Windows Notifications

## Status

Accepted on 2026-12-03. Windows package and activation verification remain required.

## Decision

Use the Windows App SDK AppNotificationManager for local Windows error notifications.
Pin the Foundation package to version 2.7.0 and the C++/WinRT build tools to
version 3.0.260818.1 in the native Visual Studio build. The latter generates
the C++ headers from the Foundation package's WinMD references.
Build the application with a self-contained Windows App SDK runtime and include
its files and supplier licenses in the extracted package. Do not require a
separate Windows App SDK installation.

Each notification carries the context ID and resource path. Activation opens
the owning inspector even when its tab was closed or the app was restarted.
The app registers the notification handler only from its normal startup path.
Test executables must not replace the app's Windows activation registration.

## Why

The former Shell notification disappears with its process and cannot route a
click after restart. A local notification remains useful only if it can reopen
the exact resource. The Windows App SDK supplies that activation path for
unpackaged desktop applications.

## Consequences

The Windows package grows by the app-local runtime and gains two pinned NuGet
dependencies, one of which is build-only. Windows CI must compile the adapter,
verify the extracted runtime, and exercise package launch. Before release, an
installed Windows build must also prove operating-system permission, delivery,
and notification activation after the app has exited. A compiler or package
smoke check cannot establish that behavior.
