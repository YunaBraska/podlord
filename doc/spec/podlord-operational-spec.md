# Podlord Operational Spec

## Purpose

Podlord is a desktop Kubernetes operations console for people who need to understand cluster state quickly without trusting shell context, stale views, or namespace-first navigation.

It turns Kubernetes from scattered YAML and terminal state into one cache-backed, multi-context control surface.

## Problems Solved

- Wrong-context risk: every view, tab, radar, action, and port forward is bound to an explicit source/session.
- Slow navigation: resources are shown across the selected scope first, then filtered down.
- Stale UI state: Kubernetes data is cached, refreshed in the background, and marked by sync state.
- Tool dependency: core resource loading, metrics, YAML, secrets, and port-forwarding use Kubernetes APIs instead of requiring `kubectl`.
- Operational noise: filters, alerts, radar colors, sounds, and animations surface important changes without alerting on every normal update.

## Core Capabilities

- Import standard Kubernetes kubeconfigs from files, folders, pasted YAML and default locations. Configurations exported by local Kubernetes tools use the same import paths.
- K3d belongs only to local/CI Kubernetes test infrastructure. The native product has no K3d discovery command, importer, executable lookup or installation requirement. Historical stored source identities remain readable without invoking a generator.
- Store app-owned kubeconfig snapshots with content hashes to avoid duplicates.
- Reimport changed kubeconfigs as new snapshots. Manual file and folder imports review matching context names before updating or adding them. The explicit source refresh updates matching same-path tabs.
- Open contexts in tabs or detached windows while sharing context preferences and the same cache.
- Keep each actual tab in one window. A context may be open in several tabs or windows.
- List Kubernetes resources in a flat, sortable, filterable table.
- Filter by kind, namespace, status, name, image, node, owner, age, restarts, CPU, memory, storage, problems, and activity.
- Inspect resources with overview data, YAML, events, links, logs, values, and actions.
- Reveal ConfigMap and Secret key/value data with secret values hidden by default.
- Edit and apply YAML through Kubernetes API paths.
- Start native Kubernetes port-forwards for supported running Pods and Services.
- Show live API request diagnostics, audit rows, cache telemetry, and process memory diagnostics.
- Render a deterministic radar map of resources and relationships.
- Show a separate Radar of observed container images, tags, digests, Kubernetes API kinds, Node-reported Kubelet versions, and their usage counts.
- Apply rule-based alerts to radar and resource rows.
- Play local bundled alert sounds without opening a browser.

### Radar topology with discovered resource types

The Radar uses every listable resource kind returned by Kubernetes discovery,
including kinds outside the common built-in catalog. All kinds share
one deterministic island layout: adding or removing a discovered kind may move
other resources. Do not freeze a subset or maintain a
second topology to preserve old coordinates. With the same resource set and
context identity, the island remains deterministic across sessions; filters change membership,
not the full-cache terrain. Real Namespace resources stay selectable.

### Radar from observed resources

Radar uses the selected context's cached resource snapshot. It adds no
Kubernetes requests. Pod image declarations include regular, init and ephemeral
containers. Image frequency is the number of distinct observed Pods using an
image repository. Multiple containers with the same image in one Pod
count once. Controller templates do not add another running use. The full
repository identifies an image, so equal short names from different registries
stay separate. Tags and digests are shown as observed. They do not prove the
software version inside an image.

The API-kind view counts observed resource identities by API group and kind and
shows their exact API versions. The Kubelet view counts the versions reported by
observed Nodes. This is not the Kubernetes API server version. The radar orders
items by count and places more frequent items nearer the center. The chart and
searchable list show every item. The chart supports pan and zoom. Opening an item
shows exact image or API versions and linked resource names. Text in the list
and detail is selectable. A resource opens in the inspector, while its map icon
highlights all observed matching resources and labels the active focus.
The map and Radar share the alert sound and music controls in their side panels.
An inventory change sends one brief sweep from the center. Changed items and
items with a warning or error brighten when the sweep reaches them. The sweep
sound follows the existing alert audio setting.
Projection runs with the existing background snapshot preparation and updates
when that context's cache changes. Unchanged projections stay visible during
refresh. Empty and still-indexing states are distinct.

## Operational Model

Podlord is cache-first.

The UI reads local snapshots. Background sync fills and refreshes the cache through a rate-limited request queue. User-focused actions can request fresher data, but still respect throttling and backoff.

Each source/session has independent request telemetry and selection state. Switching sessions should be instant when cache exists, and visible when data is still loading.

## Specification Interview Progress

Session lifecycle, naming, usage ordering, port-forward ownership, pod logs, and most inspector/YAML behavior have confirmed requirements below. Implementation conformance remains unreviewed.

The remaining interview uses `Question x/y` numbering, initially estimated at 12 topic blocks and expanded to 14 on 2026-10-02 after the requested C++ rewrite introduced platform and framework/distribution decisions. This is not a retrospective count of earlier questions. Group related decisions; do not turn every acceptance case into another interview question. If an answer adds or removes a necessary block, explain the changed total. Proposed behavior remains unconfirmed until explicitly accepted.

| Question | Remaining topic | Status |
| --- | --- | --- |
| 1/14 | YAML apply failures, uncertain outcomes, and retries | Confirmed; INS-023 through INS-028 |
| 2/14 | Secrets and sensitive-data presentation/copying | Confirmed; SEC-001 through SEC-008 |
| 3/14 | Supported resource actions and destructive-action safeguards | Delete safeguards confirmed; ACT-001 through ACT-010. Supported-action inventory remains for scope reconciliation. |
| 4/14 | Shared table behavior: sorting, columns, colors, copying, and overflow | Confirmed; TBL-001 through TBL-012 and INS-001 through INS-003 |
| 5/14 | Filters, radar scope, and state isolation when switching tabs | Confirmed; FLT-001 through FLT-010 |
| 6/14 | CPU, memory, and storage presentation, including missing metrics | Confirmed; MET-001 through MET-011 |
| 7/14 | Background synchronization, cache freshness, and request priority | Confirmed; SYN-001 through SYN-013 |
| 8/14 | Connection, authorization, rate-limit, and recovery feedback | Confirmed; ERR-001 through ERR-014, including user-confirmed authentication retry |
| 9/14 | Startup, workspace restoration, and settings persistence | Confirmed; STR-001 through STR-010, SYN-001, and ERR-013 through ERR-014 |
| 10/14 | Keyboard operation, focus, and accessible feedback | Confirmed; ACC-001 through ACC-010 |
| 11/14 | Measurable responsiveness and resource-use acceptance criteria | Confirmed and tightened by question 13; PER-001 through PER-013. Infrastructure latency does not authorize request cancellation. |
| 12/14 | Required device/platform coverage for the C++ rewrite | Confirmed; RWT-004 through RWT-008. Qt accepted; browser application excluded. |
| 13/14 | UI/framework and distribution constraints; tightened cached interaction budget | Confirmed; Qt Quick with thin QML presentation, RWT-006, and PER-001 through PER-013. Module/distribution evidence remains required. |
| 14/14 | Final scope and test review | Native public behavior and release evidence remain required for each claimed platform. |

Questions 1 through 3 were confirmed on 2026-10-01; questions 4 through 14 were confirmed on 2026-10-02. This interview round is complete. Their owning requirements are referenced in the table above. Question 13 confirms Qt Quick with thin QML presentation and the tightened performance contract. Question 14 confirms the native release evidence requirement. Concrete module and distribution obligations, exact tested OS and architecture support, supported actions, and outstanding behavior remain explicit evidence work. Current priorities are in [the roadmap](../ROADMAP.md); verification entrypoints are in [the test map](k3d-test-map.md).

## Context model clarification (2026-11-13)

The user-facing model is contexts with settings and actual open tabs. Saved
sessions, independently named session copies and their selection list are removed.
This supersedes the saved-session naming, replacement and ranking behavior in
SES-004 through SES-019. SES-001 through SES-003 retain their source-snapshot
invariants. SES-020 through SES-028 continue to govern actual tab lifetimes,
streams, cached data and accessible tab presentation.

| ID | Required observable behavior |
|---|---|
| CTX-001 | Podlord MUST present contexts and actual tabs, not a separate saved-session or saved-view catalog. Context aliases MUST label every tab displaying that context. |
| CTX-002 | Changing a context's filters or sort order MUST immediately update all tabs/windows displaying that context. Other contexts, inspector selections, cameras, drafts and live connections MUST remain independent. |
| CTX-003 | Closing the last tab for a context MUST preserve its settings. Reopening it MUST restore those settings without restoring old terminals or port-forwards. |
| CTX-004 | Explicit new-tab or new-window actions MUST open a separate tab for the chosen context. Moving an existing tab MUST retain its identity and streams. Unsaved-draft confirmation MUST retain the requested navigation action. |
| CTX-005 | The positive context catalog MUST be the sole membership authority. Unlisted source files MUST NOT be rediscovered. Explicit import may re-register contexts. No removed-context list is maintained. |
| CTX-006 | Native pre-release formats MUST NOT be migrated or backed up automatically. Current tabs, context settings, filter presets, read settings, table layouts and alert rules use only their current formats. Old files remain untouched. This supersedes historical native-format upgrade implementation notes below. Explicit supported imports and immutable kubeconfig or credential formats remain separately scoped. |
| CTX-007 | Locked, malformed or unwritable current metadata MUST fail explicitly without resetting existing files. Removing catalog membership MUST prevent access even if dependent cleanup fails. |
| CTX-008 | Removing a context MUST remove its current preference record and close its owned tabs/connections. Late preference writes MUST NOT recreate a removed context. Original kubeconfig files remain unchanged. |
| CTX-009 | The context overview MUST sort by last-use time descending, then usage count for equal times. Opening a context from the overview or switching to another context tab counts. Re-selecting a context already displayed in the active tab, restoring tabs and background refresh MUST NOT count. These are current per-context totals, not old saved-session histories. |
| CTX-010 | The overview MUST freeze the order of existing cards while visible, including uses in other windows. It MUST apply updated ranking only when opened again. Imports may add cards and removal may remove cards without reshuffling the surviving cards. Equal usage and timestamps MUST preserve the existing deterministic source/context order. |
| CTX-011 | Context usage MUST persist locally without credentials, resource data or per-use history. Removing membership MUST remove its usage record. A pending use MUST NOT recreate a removed context. Opening the overview MUST NOT contact clusters or read storage synchronously. |
| CTX-012 | An asynchronous catalog read started before a committed source import, edit or removal MUST NOT republish its superseded membership or usage in another window. It MUST read the current local catalog before publishing, without starting cluster requests or authentication on behalf of the overview. |

The persistence decision is owned by [ADR 0027](../adr/0027-session-filter-and-sort-persistence.md).
The source snapshot, credential and tab-stream decisions remain in their existing
owners. The [test map](k3d-test-map.md) records executed evidence rather than
assuming that legacy saved-session tests prove this new contract.

## Confirmed Source And Session Requirements

These requirements were confirmed on 2026-09-30. Confirmation establishes required behavior; implementation conformance has not yet been reviewed. Snapshot rationale is owned by [ADR 0004](../adr/0004-content-addressed-kubeconfig-snapshots.md).

| ID | Required observable behavior |
|---|---|
| SES-001 | When an imported kubeconfig file changes, Podlord MUST preserve the previously imported snapshot and import the changed content as a new snapshot. |
| SES-002 | An external source-file change MUST NOT alter an open tab until import or source refresh. Manual file and folder imports MUST review matching context names before updating a selected target or adding a distinct context. The explicit source refresh updates same-path tabs with the new endpoint and credentials. A tab whose context name was removed MUST stop using its old credentials and show an error. |
| SES-003 | Re-importing unchanged current content from the same source path MUST NOT create duplicate snapshots or sessions, change import recency, or open a conflict dialog. |
| SES-004 | Session selection MUST prioritize frequently used sessions so obsolete, rarely used sessions move out of the prominent part of the list. This ordering MUST NOT delete sessions or their snapshots. |
| SES-005 | Explicitly created replacement sessions inherit the predecessor's base display name with a numeric suffix, whether that base name was assigned automatically or by the user. Source reimport under SES-002 reconnects the existing tab instead. Numbering follows SES-007, SES-017, and SES-018. |
| SES-006 | Creating a replacement session MUST preserve the names of all existing sessions. |
| SES-007 | Successive replacements MUST use numeric suffixes starting at 2: `Production`, `Production 2`, `Production 3`, or `dev`, `dev 2`, `dev 3`. The suffix MUST NOT accumulate into names such as `Production 2 2`. Deletion and name collisions follow SES-017 and SES-018. |
| SES-008 | Explicitly opening a session or switching to it MUST count as usage. Background synchronization MUST NOT count as usage. |
| SES-009 | Session selection MUST sort by usage count within the preceding 30 days, highest count first. Older usage MUST NOT contribute to that count. |
| SES-010 | Sessions with equal usage counts in the 30-day window MUST be ordered by their most recent usage, most recent first. |
| SES-011 | A replacement session created from changed configuration MUST start with its own usage history and MUST NOT inherit usage from its predecessor. Creating the replacement MUST preserve the predecessor's history. Explicitly opening or switching to the replacement counts under SES-008. |
| SES-012 | Activating an already active session MUST NOT increment its usage count or update its last-use timestamp. |
| SES-013 | Sessions with no recorded usage MUST appear after sessions with recorded usage. Among never-used sessions, newer sessions MUST appear first. |
| SES-014 | Sessions with equal usage count and last-use timestamp, or equal creation timestamps among never-used sessions, MUST use session ID ascending as the final stable ordering key. |
| SES-015 | Usage ordering MUST apply to the session-selection list. Changes in usage rank MUST NOT reorder already open session tabs. |
| SES-016 | Switching sessions or synchronizing in the background MUST preserve the order of already open session tabs. |
| SES-017 | Within the same replacement-session sequence, the next generated suffix MUST be one greater than the highest suffix among remaining sessions, starting at 2 when no numbered replacement remains. Gaps below the highest remaining suffix MUST NOT be filled. A deleted suffix MAY be reused when no higher-numbered successor remains, subject to SES-018. |
| SES-018 | When the next generated replacement name is already occupied by an existing session, Podlord MUST skip it and advance to the next available number without renaming the existing session. |
| SES-019 | When the user manually renames a numbered replacement, the assigned name MUST become its new base display name and begin a separate naming sequence for future replacements. Renaming `Production 2` to `Payments` MUST cause the next replacement to be named `Payments 2`, subject to SES-017 and SES-018. Existing sessions MUST retain their names. |
| SES-020 | Every port-forward MUST belong to its owning session tab. Closing that tab MUST stop all of its port-forwards and release their local listening ports. |
| SES-021 | Closing one session tab MUST NOT stop port-forwards belonging to another open session tab. |
| SES-022 | Closing a session tab MUST preserve its cached data subject to the existing cache TTL. Closing the tab MUST NOT extend or reset that TTL. |
| SES-023 | Moving a session tab to a detached window MUST preserve the same session and its running port-forwards. Moving the tab MUST NOT stop or recreate those forwards. |
| SES-024 | Closing a detached window that owns a session MUST stop that session's port-forwards and release their local listening ports. Port-forwards in other open tabs or windows MUST remain unaffected. |
| SES-025 | Switching between open session tabs MUST preserve their running port-forwards. A tab switch MUST NOT stop or recreate those forwards. |
| SES-026 | While a log view is not visible, Podlord MUST pause polling for that view. Switching away from its session tab MUST pause its log polling. |
| SES-027 | When returning to a visible log view, Podlord MUST show available cached logs immediately and resume their refresh unless the user has paused that view. Cache availability remains subject to the existing TTL rules. |
| SES-028 | Open sessions MUST be presented as one genuine, accessible tab strip with a clear selected tab, horizontal overflow, keyboard switching, full-name tooltips and grouped close/window actions. When the strip and header controls fit, center it in the free header space. Otherwise place it in a second row. Tab creation, restoration and model changes MUST NOT activate sessions or start connections. Deliberate activation MUST use the existing session and unsaved-YAML guards. Existing tab order and actions MUST be preserved. |

### What is currently proven for native session-owned port forwards?

The native Pod/Service forwarding increment follows SES-020, SES-021 and
SES-025 through real QML controls, the existing request owner and actual local
TCP traffic. Pod and named-Service forwarding, stopping and port reuse also
pass against an owned local Kubernetes cluster. [ADR 0030](../adr/0030-native-port-forward-transport-and-session-ownership.md)
owns transport/lifecycle decisions; [the test map](k3d-test-map.md)
owns execution evidence and remaining gaps. Native detached windows now share
the same transport owner and preserve active shells and forward endpoints.
The owned real Kubernetes window-transfer lane verifies SES-023/024 with two
independent sessions, live TCP traffic and a retained remote shell variable.
[ADR 0044](../adr/0044-shared-native-window-ownership.md) owns window placement;
[the window test map](k3d-test-map.md)
records public UI, close-failure and shared-preference coverage. Complete upgrade
error classification, installed-app task-table parity and physical multiwindow
presentation remain open. These scoped results do not establish full migration
or release readiness.

### How Must The Native Ports Table Behave?

Ports uses the shared virtualized table and column editor: seven model-owned
columns for local endpoint, name, kind, namespace, requested port, resolved port
and status. Headers cycle typed ASC/DESC/NONE sorting; visibility, order, widths
and pinning persist per table type. Whole-row click or Enter opens the existing
inspector. Context-menu and keyboard copy use the visible cell value; truncated
values use the existing plain-text popup. Kind, namespace and status use the
same theme/identity color owner as Resources, never a second color algorithm.

Search and sorting are shared per context and cannot stop any tab's
forwards. Column layouts are global per table type. Endpoint copy, explicit
HTTP/HTTPS opening and stopping remain available in the toolbar and context
menu; stale or foreign-session tokens cannot operate another session's forward.
Filtering, sorting, copying, hovering and column editing make no Kubernetes
requests. Explicit inspection retains the accepted cache-first detail contract.
Table snapshots identify each row by its forward token, not the resource path.
Loading older valid layouts is read-only; the next explicit save upgrades the
layout document to version 4 without discarding Resources/Events preferences.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| SES-001, SES-002 | Open a session, change its source kubeconfig endpoint, and refresh the source. | A new snapshot becomes available; the open session continues to address its original endpoint. | Planned check; implementation review pending. |
| SES-002 | Explicitly open the session associated with the replacement snapshot. | Operations in that session use the replacement configuration. | Planned check; implementation review pending. |
| SES-003 | Import the same file twice without changing its content. | The second import creates no duplicate snapshot or session. | Planned check; implementation review pending. |
| SES-004, SES-008, SES-009 | Repeatedly open or switch to one session while leaving another unused, then open session selection. | The frequently used session is prioritized; the unused session remains accessible. | Planned check; implementation review pending. |
| SES-008 | Synchronize an inactive session in the background without opening or switching to it. | Background synchronization does not improve its usage rank. | Planned check; implementation review pending. |
| SES-009 | Compare a session with many uses older than 30 days and none within the window against a session used within the window. | The recently used session ranks above the historically frequent session. | Planned check; implementation review pending. |
| SES-010 | Use two sessions equally often within the window, with one used more recently. | The more recently used session ranks first. | Planned check; implementation review pending. |
| SES-011 | Create `Production 2` from a frequently used `Production` session without opening the replacement. | The replacement has no usage; the predecessor retains its history and can initially rank higher. | Planned check; implementation review pending. |
| SES-008, SES-011 | Explicitly open the replacement for the first time. | Its own usage count increases without changing the predecessor's history. | Planned check; implementation review pending. |
| SES-012 | Repeatedly activate the already active session, then open session selection. | Its usage count and last-use timestamp remain unchanged; those activations do not improve its rank. | Planned check; implementation review pending. |
| SES-013 | Compare previously used sessions and two never-used sessions with different creation timestamps. | Previously used sessions appear first; the newer never-used session precedes the older one. | Planned check; implementation review pending. |
| SES-014 | Reopen session selection when all preceding ordering keys are equal. | The tied sessions retain a deterministic order by session ID ascending. | Planned check; implementation review pending. |
| SES-015, SES-016 | Open multiple session tabs, switch between them until usage ranks change, and synchronize in the background. | Session selection follows the usage rules; already open tabs retain their order. | Planned check; implementation review pending. |
| SES-017 | Retain replacements numbered 2, 4, 5, and 6, then import another changed configuration in the same sequence. | The new replacement uses suffix 7; the gap at 3 remains. | Planned check; implementation review pending. |
| SES-017 | Retain only replacements numbered 2 and 4, then import another changed configuration in the same sequence. | The new replacement uses suffix 5; the gap at 3 remains. | Planned check; implementation review pending. |
| SES-017 | Create replacements through `Production 3`, delete `Production 3`, then import another changed configuration in the same sequence. | The new replacement is `Production 3`; the deleted highest suffix is reused because no higher-numbered successor remains. | Planned check; implementation review pending. |
| SES-017 | Delete all numbered replacements while retaining the original session, then import another changed configuration. | Numbering restarts at 2, subject to occupied-name handling in SES-018. | Planned check; implementation review pending. |
| SES-018 | Reach `Production 3` while another existing session is named `Production 4`, then import another changed configuration. | The replacement is `Production 5`; the existing `Production 4` keeps its name. | Planned check; implementation review pending. |
| SES-019 | Rename `Production 2` to `Payments`, change the source configuration, and refresh the source. | The replacement is `Payments 2`; `Payments` and earlier `Production` sessions retain their names. | Planned check; implementation review pending. |
| SES-020 | Start multiple port-forwards in a session tab, then close that tab. | All of its forwards stop; their local ports no longer accept forwarded connections and are available for reuse. | Planned check; implementation review pending. |
| SES-020, SES-021 | Start a forward in each of two session tabs, then close only one tab. | The closed tab's forward stops; the other tab's forward continues to serve connections. | Planned check; implementation review pending. |
| SES-022 | Warm a session cache, close its tab, and reopen it before cache expiry. | The cached data remains available according to the existing freshness and display TTL rules. | Planned check; implementation review pending. |
| SES-022 | Close and reopen a session tab after its existing cache TTL expires. | Reopening does not revive expired cache data or renew its lifetime merely because the tab was closed. | Planned check; implementation review pending. |
| SES-023 | Start a port-forward in a session tab, move that tab to a detached window, and use the same local endpoint. | The forward remains running with the same local endpoint; moving the tab does not stop or recreate it. | Passing native `window.forward` Basic/Fusion and owned real Kubernetes `window-host-test real_transfer`; physical installed-app presentation remains open. |
| SES-021, SES-024 | Run forwards in a detached session window and another open session, then close the detached window. | Only the closed window's session forwards stop and release their local ports; the other session's forwards continue. | Passing native `window.close_isolation` Basic/Fusion and owned real Kubernetes `real_transfer`, including released-port bind and other-session HTTP traffic. |
| SES-025 | Start forwards in two session tabs and switch between the tabs without closing either. | Both forwards remain running at their existing local endpoints. | Planned check; implementation review pending. |
| SES-026 | Open a polling log view, then switch to another session tab or hide the log view. | No further polling requests are initiated for the hidden view while it remains hidden. | Planned check; implementation review pending. |
| SES-027 | Return to a log view with available cached logs while the next refresh is delayed. | Cached logs appear immediately, before the refresh returns; polling resumes while the view is visible. | Planned check; implementation review pending. |
| SES-002 | Rename a session to `Production`, change its source configuration, and explicitly reimport the source. | The same tab remains named `Production` and uses the new credentials. | Planned check; implementation review pending. |
| SES-002 | Keep an automatically assigned name `dev`, change its source configuration, and explicitly reimport twice. | The same tab remains named `dev` and each successful import replaces its active connection. | Planned check; implementation review pending. |
| SES-002 | Remove the active context name from a reimported source file, then repair and reimport it. | The tab remains visible and stops using old credentials while invalid. It reconnects with the repaired credentials. | Passing native `management.source_manage_refresh_removed` and `ui.shell_source_rebind_invalid` Basic/Fusion. |
| SES-002 | Reimport changed credentials while matching tabs are open in two windows. | Both windows keep their tabs and use the new credentials for further requests. | Passing native `window.source_rebind_windows` Basic/Fusion. |
| SES-003 | Reimport unchanged source content. | No new snapshot or session is created. | Passing native `management.source_manage_refresh_repeat` Basic/Fusion. |

### Open Decisions

Remaining specification decisions are tracked in the Specification Interview Progress section above.

## Confirmed Pod Log Requirements

These requirements are confirmed product behavior. Implementation conformance has not yet been reviewed.

| ID | Required observable behavior |
|---|---|
| LOG-001 | For a Pod with one container, opening logs MUST load that container's logs directly. |
| LOG-002 | For a Pod with multiple containers and no retained selection, the container selector MUST default to `all` and show logs from all of that Pod's containers. The selector MUST also allow choosing one individual container. |
| LOG-003 | Podlord MUST retain the selected container or `all` separately for each Pod and session. Opening another Pod or session MUST NOT overwrite that selection. |
| LOG-004 | Each container log request MUST explicitly identify the actual container being requested. `all` is a selector option for the set of containers, not a literal container name sent to the API. |
| LOG-005 | With `all` selected, Podlord MUST present the containers' log entries in one combined view ordered chronologically by their log timestamps. |
| LOG-006 | Each entry in the combined `all` view MUST visibly identify its originating container. |
| LOG-007 | When some containers fail to return logs with `all` selected, Podlord MUST continue showing and refreshing logs from the containers that remain available. A partial failure MUST NOT replace the entire log view with an error. |
| LOG-008 | A container log failure in the combined `all` view MUST be visible with the name of the affected container. |
| LOG-009 | While the log view is visible and not paused by the user, automatic refresh MUST normally run every 3 seconds. Automatic refresh cycles MUST NOT start more frequently than once every 3 seconds; an ongoing refresh or API backoff may lengthen the interval. |
| LOG-010 | Each refresh with `all` selected MUST request logs separately for the actual containers in that selection. |
| LOG-011 | A log view MUST NOT start another automatic refresh cycle while its previous cycle is still running. |
| LOG-012 | Automatic log refresh MUST respect API backoff, extending the refresh interval while backoff applies. |
| LOG-013 | Opening logs or changing the selected container MUST immediately display available cached logs for the selected Pod, session, and container selection. |
| LOG-014 | Opening logs or changing the selected container MUST request fresh logs with foreground priority without waiting for the next automatic 3-second refresh tick. |
| LOG-015 | Foreground log refresh MUST continue to respect request limits and API backoff. Foreground priority MUST NOT bypass those constraints. |
| LOG-016 | Pausing the log view MUST stop automatic log requests and keep the displayed logs unchanged by background updates. |
| LOG-017 | Resuming a visible paused log view MUST immediately request fresh logs with foreground priority, subject to LOG-015, then resume the automatic 3-second cadence. |
| LOG-018 | While the user is at the end of the log, the view MUST automatically follow newly arriving entries. |
| LOG-019 | When the user scrolls up to read earlier log entries, refresh MUST preserve the reading position while the entry being read remains retained and MUST NOT force the view back to the end. Scrolling up MUST NOT pause log requests. If size-limit eviction removes that entry, LOG-028 through LOG-030 apply. |
| LOG-020 | The log view MUST provide a visible `Live follow` control that returns to the end and resumes following new entries. |
| LOG-021 | Podlord MUST provide a user-configurable retained-log size limit in Settings, expressed in MB, with a default of 5 MB. |
| LOG-022 | The configured size limit MUST apply separately to each Pod log view. With `all` selected, all containers MUST share that view's size budget. |
| LOG-023 | When a Pod log view exceeds its configured size budget, Podlord MUST remove its oldest log entries until the retained history fits within that budget. |
| LOG-024 | When log entries are removed because of the size limit, the log view MUST visibly indicate that its history has been limited. |
| LOG-025 | A change to the configured log-size limit MUST take effect immediately for existing Pod log views. Lowering the limit MUST immediately trim any existing history that exceeds the new budget under LOG-023. |
| LOG-026 | The configured log-size limit MUST persist across application restarts. |
| LOG-027 | Raising the log-size limit MUST immediately increase the budget available for further log entries in existing Pod log views. |
| LOG-028 | If size-limit eviction removes the entry currently being read, the log view MUST position the user at the oldest remaining entry. |
| LOG-029 | When size-limit eviction removes the entry currently being read, the log view MUST visibly explain that the section being read was removed by the limit. |
| LOG-030 | Losing the current reading position through size-limit eviction MUST NOT turn automatic live following back on. |
| LOG-031 | The configurable log-size limit MUST accept only positive whole numbers of MB. Zero MUST NOT mean unlimited retention; fractional values MUST NOT be silently rounded. |
| LOG-032 | Zero, negative, empty, fractional, or otherwise invalid log-size input MUST produce an understandable validation error and MUST leave the previously valid setting effective and unchanged. |
| LOG-033 | When a change of container, Pod, or session selection or hiding the log view makes queued log requests obsolete, Podlord MUST remove those requests if they have not yet been sent. |
| LOG-034 | A selection change or hiding the log view MUST NOT cancel a log request already sent to the API. That request MUST be allowed to complete. |
| LOG-035 | Responses from already sent log requests MUST still be processed for their originating Pod, container, and session, including cache updates and failure handling. Existing cache TTL and log-size limits continue to apply. |
| LOG-036 | A late response MUST NOT change the displayed logs or errors of a different selection, nor update a hidden log view. Processing that response MUST NOT resume polling for the hidden view. |

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| LOG-001, LOG-004 | Open logs for a Pod with one container. | Its logs load directly; the request explicitly names that container. | Planned check; implementation review pending. |
| LOG-002, LOG-004 | Open logs for a Pod with multiple containers and no previous selection. | `all` is selected; logs are requested for each actual container without requesting a container literally named `all`. | Planned check; implementation review pending. |
| LOG-002 | Choose one container from `all`. | The log view shows only the chosen container's logs. | Planned check; implementation review pending. |
| LOG-003 | Select one container, inspect another Pod or session, then return to the original Pod and session. | The original selection is restored. | Planned check; implementation review pending. |
| LOG-003 | Select `all`, inspect another Pod or session, then return. | `all` remains selected for the original Pod and session. | Planned check; implementation review pending. |
| LOG-005, LOG-006 | Return interleaved timestamped entries from multiple containers while `all` is selected. | One combined view shows the entries in chronological order; each entry visibly identifies its originating container. | Planned check; implementation review pending. |
| LOG-007, LOG-008 | Select `all` for a three-container Pod; two containers return logs and the third fails. | The available logs remain visible and continue refreshing; the failure identifies the third container without replacing the whole view. | Planned check; implementation review pending. |
| SES-026, LOG-009, LOG-010 | Observe automatic refresh for a visible multi-container log view with `all` selected, then hide the view. | Refresh cycles occur normally every 3 seconds and request each container separately; hiding the view pauses polling. | Planned check; implementation review pending. |
| LOG-011 | Keep one refresh cycle in flight longer than 3 seconds. | No overlapping automatic refresh cycle starts while the first remains in flight. | Planned check; implementation review pending. |
| LOG-012 | Make API backoff extend beyond the normal 3-second interval. | Automatic refresh waits for the applicable backoff rather than continuing at the normal cadence. | Planned check; implementation review pending. |
| LOG-013, LOG-014 | Open logs or change the selected container between automatic refresh ticks while the matching cache is available and the fresh response is delayed. | Matching cached logs appear immediately; a foreground refresh is requested without waiting for the next tick. | Planned check; implementation review pending. |
| LOG-014, LOG-015 | Open logs while background work is queued and the request gate is available. | Foreground log requests take priority over queued background work. | Planned check; implementation review pending. |
| LOG-015 | Open logs or change the selected container while a request limit or API backoff prevents dispatch. | Cached logs remain available under their TTL; the foreground request respects the active constraint instead of bypassing it. | Planned check; implementation review pending. |
| LOG-016 | Pause a visible log view, allow background data to change, and wait across automatic refresh ticks. | No new automatic log requests start; background updates do not change the displayed logs. | Planned check; implementation review pending. |
| SES-027, LOG-016 | Pause a log view, switch to another session tab, and return to the paused view. | Returning does not resume automatic log requests or apply background changes to the paused display. | Planned check; implementation review pending. |
| LOG-017 | Resume a visible paused log view between automatic refresh ticks. | A fresh foreground request is initiated immediately, subject to request limits and backoff; automatic refresh subsequently resumes at its normal cadence. | Planned check; implementation review pending. |
| LOG-018 | Remain at the end of a refreshing log view while new entries arrive. | The view follows the new entries automatically. | Planned check; implementation review pending. |
| LOG-019 | Scroll up in a refreshing log view and allow more entries to arrive. | The reading position remains stable while log requests continue. | Planned check; implementation review pending. |
| LOG-020 | Scroll up, then activate `Live follow`. | The view returns to the end and follows subsequent entries. | Planned check; implementation review pending. |
| LOG-021 | Open Settings without having changed the retained-log size setting. | The setting displays a default of 5 MB and allows the user to change it. | Planned check; implementation review pending. |
| LOG-022 | Open log views for two Pods with `all` selected and multiple containers producing entries. | Each Pod view has its own size budget; entries from its containers count toward one shared budget. | Planned check; implementation review pending. |
| LOG-023, LOG-024 | Continue receiving log entries until a Pod view exceeds the configured size budget. | The oldest entries are removed, retained history fits within the budget, and a visible indication explains that the history was limited. | Planned check; implementation review pending. |
| LOG-025 | Lower the size limit below the retained history size in an existing Pod log view. | Its oldest entries are trimmed immediately to fit the new budget, with the visible limit indication. | Planned check; implementation review pending. |
| LOG-026 | Change the configured size limit and restart Podlord. | Settings and Pod log views use the saved limit rather than resetting to the default. | Planned check; implementation review pending. |
| LOG-027 | Raise the size limit while a Pod log view is open, then receive more entries. | The view immediately uses the larger budget for further entries. | Planned check; implementation review pending. |
| LOG-028, LOG-029, LOG-030 | Scroll up to read an earlier entry, then receive enough new entries or lower the size limit so the entry being read is removed. | The view positions the user at the oldest remaining entry, explains why the section disappeared, and keeps automatic live following off. | Planned check; implementation review pending. |
| LOG-031 | Set the retained-log size limit to a valid positive whole number. | Settings accept and apply the exact value without rounding. | Planned check; implementation review pending. |
| LOG-032 | Enter zero, a negative value, an empty value, a fraction, or nonnumeric text after a valid setting. | Each invalid input shows an understandable error; the prior valid setting remains effective and unchanged. | Planned check; implementation review pending. |
| LOG-033 | Queue a log request behind other work, then change the selected container, Pod, or session or hide the log view before dispatch. | The obsolete queued request is removed and never sent to the API. | Planned check; implementation review pending. |
| LOG-034, LOG-035, LOG-036 | Send a log request, delay its response, and switch to a different selection before the response arrives. | The original request completes without selection-triggered cancellation; its response is processed for its original scope, and the current selection's logs and errors remain unchanged. | Planned check; implementation review pending. |
| LOG-034, LOG-035, LOG-036 | Send a log request, hide its view, then return a success or failure. | The response is processed for its originating scope without updating the hidden view or restarting its polling. | Planned check; implementation review pending. |
| LOG-035 | Complete an earlier request while its log view is hidden, then reopen the original selection within its cache TTL. | Successfully cached entries from that response are available under the existing log-size limit. | Planned check; implementation review pending. |

## Confirmed Inspector Requirements

These requirements are confirmed product behavior. Implementation conformance has not yet been reviewed.

| ID | Required observable behavior |
|---|---|
| INS-001 | Clicking a resource row MUST open that resource in the inspector. |
| INS-002 | The resource-row context menu MUST provide an `Open in inspector` action that opens that resource. |
| INS-003 | Activating a cell action such as copying a value MUST NOT additionally open the inspector. |
| INS-004 | When opening a resource, the inspector MUST display available cached data immediately and request fresh details with foreground priority. Entering the YAML view after its detail cache has expired MUST request fresh details with the same priority when no editing draft exists. Re-selecting the already active YAML view MUST NOT enqueue another read. While the app is active, a visible read-only Overview, YAML or Values page MUST renew its selected resource details through the existing background scheduler, targeting 30 seconds before the five-minute expiry. Hidden pages and YAML drafts MUST withdraw unsent passive renewals. Already dispatched reads MUST finish normally. Passive renewal MUST NOT initiate authentication, write resources, extend cache retention or bypass request limits. |
| INS-005 | When no cache is available, the inspector MUST immediately display the resource name and a loading state while fresh details are requested. |
| INS-006 | If a fresh-detail request fails, the inspector MUST retain available cached data and visibly indicate both the failure and the data's freshness. |
| INS-007 | When fresh data replaces cached data for the same inspected resource, the inspector MUST preserve the user's scroll position. |
| INS-008 | Cached YAML MUST be viewable before fresh YAML arrives, but MUST remain read-only. YAML editing MUST become available only after a fresh YAML request for the currently inspected resource completes successfully. The enabled Edit action and retrieval time indicate readiness without routine success/help prose. Clean editing likewise needs no success message. Unapplied-draft, stale-version, credential, validation and apply warnings MUST remain visible. |
| INS-009 | A failed fresh YAML request MUST leave YAML editing unavailable while keeping available cached YAML viewable. |
| INS-010 | After the user begins editing freshly loaded YAML, subsequent refresh results MUST NOT overwrite the user's draft. |
| INS-011 | When a newer server version is detected during YAML editing, the inspector MUST visibly indicate that a newer version exists while preserving the user's draft. |
| INS-012 | When changing the inspected resource or closing the inspector, session tab, or window would discard unapplied YAML changes, Podlord MUST first ask whether to discard the changes or stay. |
| INS-013 | Without explicit confirmation to discard, Podlord MUST preserve the draft and MUST NOT complete the action that would discard it. |
| INS-014 | After explicit confirmation to discard, Podlord MUST perform the originally requested resource change or close action without applying the discarded draft to the server. |
| INS-015 | Leaving or closing an inspector MUST NOT automatically apply YAML changes. |
| INS-016 | If the server resource changed after the YAML editing baseline was loaded, applying the draft MUST report a conflict instead of blindly overwriting the newer server version. |
| INS-017 | An apply conflict MUST preserve the user's YAML draft. |
| INS-018 | After an apply conflict, Podlord MUST allow the user to compare the draft with the current server version and consciously reconcile the changes. |
| INS-019 | Before applying edited YAML, Podlord MUST present a change preview containing a diff. |
| INS-020 | The apply preview MUST identify the target cluster, namespace, and resource name. |
| INS-021 | Podlord MUST send the YAML change to Kubernetes only after explicit confirmation in the apply preview. |
| INS-022 | Cancelling the apply preview MUST preserve the draft and MUST NOT send the YAML change to Kubernetes. |
| INS-023 | If applying YAML fails or its outcome is uncertain, Podlord MUST preserve the user's draft. |
| INS-024 | After a timeout or response loss that leaves a dispatched YAML change's outcome unknown, Podlord MUST visibly identify the outcome as uncertain rather than reporting a definite failure or success. |
| INS-025 | After an uncertain YAML apply outcome, Podlord MUST request the current resource from the originating Kubernetes target to inspect its observed state. |
| INS-026 | An uncertain YAML apply outcome MUST NOT trigger automatic retransmission of the write. |
| INS-027 | If a fresh read-back shows the requested changes present, Podlord MUST report that the desired state is observed without claiming that the original request executed exactly once or sending another write. |
| INS-028 | If read-back fails or does not show the requested changes, Podlord MUST retain the uncertainty about the original write's outcome rather than treating that observation as proof that the write failed. |

The overview MUST expose available cluster, readiness, restart, and owner metadata alongside resource identity, status, node, and image. Readiness MUST preserve its count and denominator: a Pod with known desired containers but no reported ready containers shows `0/N`, not a missing value. Full, partial, and absent readiness remain distinguishable; a zero desired replica count is neutral rather than a fabricated healthy measurement. Missing restart observations MUST NOT be replaced with zero. Custom resources MUST NOT acquire Pod/workload readiness merely because their kind name resembles a built-in resource.

Foreground requests remain subject to the request limits and API backoff described in the operational model and ADR 0002. Opening YAML MUST NOT overwrite or automatically refresh an editing draft. Authentication rejection still requires the suspension and explicit recovery action defined in ERR-004 and ERR-005; changing inspector views does not authorize a login or retry.

Any renewed apply after an uncertain outcome remains subject to the existing preview, explicit confirmation, and conflict protection in INS-016 through INS-021. Read-back does not authorize replacing the editing baseline or overwriting concurrent changes.

The rationale for the YAML editing safeguards is recorded in [ADR 0008](../adr/0008-protect-yaml-editing-and-apply.md). The requirements above remain the owning behavioral contract.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| INS-001 | Click a resource row. | The inspector opens the resource represented by that row. | Planned check; implementation review pending. |
| INS-002 | Right-click a resource row and choose `Open in inspector`, even when a different row was selected previously. | The inspector opens the resource whose context menu was invoked. | Planned check; implementation review pending. |
| INS-003 | Activate the copy-value action in a resource cell. | The value is copied without additionally opening or changing the inspector. | Planned check; implementation review pending. |
| INS-004 | Open a resource with cached detail while delaying the fresh response. | Cached detail appears before the response; fresh details are requested with foreground priority. | Planned check; implementation review pending. |
| INS-004, INS-008, INS-010 | Let the detail cache expire, then enter YAML; separately repeat the scenario while an editing draft exists. | Without a draft, a foreground read reloads YAML and editing remains unavailable until it succeeds. With a draft, switching views preserves its contents and does not initiate another read. | Native public UI regressions and real local Kubernetes desktop evidence: see the unlocked comparison section in [the test map](k3d-test-map.md). |
| INS-005 | Open a resource without cached detail while delaying the fresh response. | Its name and loading state appear before the response. | Planned check; implementation review pending. |
| INS-006 | Open a resource with cached detail and fail the fresh request. | Cached detail remains visible with a failure indication and freshness information. | Planned check; implementation review pending. |
| INS-007 | Open cached detail, scroll within it, and then deliver fresh data for the same resource. | The fresh data becomes visible without resetting the user's scroll position. | Planned check; implementation review pending. |
| INS-008 | Open cached YAML while delaying the fresh YAML response and attempt to start editing. | Cached YAML is visible but cannot be edited; successful fresh YAML loading enables editing. | Planned check; implementation review pending. |
| INS-009 | Open cached YAML and fail the fresh YAML request. | Cached YAML remains viewable and editing remains unavailable. | Planned check; implementation review pending. |
| INS-010, INS-011 | Begin editing freshly loaded YAML, then deliver a refresh containing a newer server version. | The draft remains unchanged and the inspector indicates that a newer server version exists. | Planned check; implementation review pending. |
| INS-012 | Edit YAML without applying it, then attempt a resource change or close the inspector, session tab, or window. | A discard-or-stay prompt appears before any draft would be lost. | Planned check; implementation review pending. |
| INS-013 | Choose to stay or dismiss the discard prompt. | The draft and current view remain; the action that would discard the draft is not completed. | Planned check; implementation review pending. |
| INS-014, INS-015 | Confirm discarding an unapplied draft after requesting a resource change or close action. | The requested action completes without applying the discarded draft to the server. | Planned check; implementation review pending. |
| INS-016, INS-017, INS-018 | Load fresh YAML, edit it, change the same resource on the server, and then attempt to apply the draft. | Apply reports a conflict without overwriting the newer server version; the draft remains available for comparison and conscious reconciliation. | Planned check; implementation review pending. |
| INS-019, INS-020, INS-021 | Request to apply edited YAML without yet confirming the preview. | A diff and the target cluster, namespace, and resource name are visible; no YAML change has been sent. | Planned check; implementation review pending. |
| INS-021 | Explicitly confirm the apply preview. | The previewed change is sent to its identified Kubernetes target. | Planned check; implementation review pending. |
| INS-022 | Cancel the apply preview. | The draft remains available and no YAML change is sent. | Planned check; implementation review pending. |
| INS-023 | Submit an edited draft and receive a definite validation or authorization rejection. | The failure is visible and the draft remains available. | Planned check; implementation review pending. |
| INS-023, INS-024, INS-025, INS-026 | Dispatch a confirmed apply and lose its response while delaying read-back. | The draft remains available, the outcome is visibly uncertain, a read is requested for the original target, and no automatic second write is sent. | Planned check; implementation review pending. |
| INS-027 | Apply the requested changes on the server, lose the write response, and return a fresh read showing those changes. | Podlord reports the observed desired state without claiming exactly-once execution or sending another write. | Planned check; implementation review pending. |
| INS-028 | Lose an apply response, then fail the read-back or return a resource without the requested changes. | The original write remains explicitly uncertain; the draft is retained and no automatic retransmission occurs. | Planned check; implementation review pending. |
| INS-016, INS-019, INS-020, INS-021, INS-026 | After an uncertain apply, observe concurrent server changes and explicitly request another attempt. | A new preview and confirmation are required; read-back does not silently rebase the draft or bypass conflict protection. | Planned check; implementation review pending. |

## Confirmed Secret Presentation Requirements

These requirements were confirmed on 2026-10-01. Implementation conformance has not yet been reviewed. Presentation safeguards do not grant Kubernetes access beyond the session's permissions. Decision rationale is owned by [ADR 0009](../adr/0009-explicit-secret-reveal-and-copy.md).

| ID | Required observable behavior |
|---|---|
| SEC-001 | Podlord MUST hide Secret values by default, including their representation in Secret YAML and change diffs. Base64-encoded values MUST be treated as sensitive values, not as redaction. |
| SEC-002 | Revealing a Secret value MUST require an explicit user action for that individual value. Revealing one value MUST NOT reveal other values. |
| SEC-003 | Copying a Secret value MUST require an explicit user copy action for that individual value. Revealing a value MUST NOT automatically copy it. |
| SEC-004 | Changing the inspected resource or session, or closing the inspector, MUST reset revealed Secret values to hidden presentation. |
| SEC-005 | Refreshing Secret data MUST NOT reveal a previously hidden value without an explicit reveal action under SEC-002. |
| SEC-006 | Podlord-generated diagnostic and audit output MUST NOT contain Secret values, whether decoded or base64-encoded, including values carried in request bodies, responses, or errors. |
| SEC-007 | Ordinary ConfigMap values MUST remain directly viewable without Secret reveal actions. |
| SEC-008 | Presentation redaction MUST NOT replace actual Secret values in an apply payload. Editing and applying other fields MUST preserve untouched Secret values rather than submitting masking placeholders or erasing those values. |

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| SEC-001 | Open a Secret's values, YAML, and change preview without revealing values. | Neither decoded nor base64-encoded Secret values are exposed in those surfaces. | Planned check; implementation review pending. |
| SEC-002 | Explicitly reveal one of several Secret values. | Only the requested value becomes visible. | Planned check; implementation review pending. |
| SEC-003, INS-003 | Reveal a value, then separately invoke its copy action. | Reveal does not change the clipboard; the copy action copies only the requested value without opening another inspector. | Planned check; implementation review pending. |
| SEC-004 | Reveal a value, then change resource or session or close and reopen the inspector. | The subsequent Secret presentation starts with its values hidden. | Planned check; implementation review pending. |
| SEC-005 | Keep values hidden and deliver fresh Secret data. | The updated values remain hidden. | Planned check; implementation review pending. |
| SEC-006 | Read, reveal, copy, or apply Secret values and inspect Podlord diagnostics and audit output, including operation failures. | Neither decoded nor encoded values appear in app-generated diagnostics or audit records. | Planned check; implementation review pending. |
| SEC-007 | Open an ordinary ConfigMap. | Its values are directly visible without Secret-specific reveal actions. | Planned check; implementation review pending. |
| SEC-001, SEC-008, INS-008 | Load fresh Secret YAML, edit an unrelated field while Secret values remain hidden, and confirm apply. | The preview keeps values hidden; the server retains untouched Secret values, with no masking placeholders submitted. | Planned check; implementation review pending. |

## Confirmed Resource Deletion Requirements

These safeguards were confirmed on 2026-10-01. They apply to supported resource deletion operations and do not introduce additional resource actions. Implementation conformance has not yet been reviewed.

| ID | Required observable behavior |
|---|---|
| ACT-001 | Before sending a resource deletion request, Podlord MUST require explicit confirmation identifying the target cluster, namespace, resource type, and resource name. Cluster-scoped targets MUST be identified as cluster-scoped rather than assigned an invented namespace. |
| ACT-002 | For deletion of multiple selected resources, the confirmation MUST show the number of targets and identify the affected resources and their scopes. |
| ACT-003 | Cancelling a deletion confirmation MUST NOT send a deletion request. |
| ACT-004 | Confirming deletion MUST authorize only the targets displayed in that confirmation. Subsequent selection or session changes MUST NOT retarget the authorized operation. |
| ACT-005 | Podlord MUST NOT automatically escalate a deletion to force-delete. |
| ACT-006 | A deletion failure MUST be visibly reported rather than presented as a successful deletion. |
| ACT-007 | A timeout or response loss leaving a dispatched deletion's outcome unknown MUST be presented as uncertain, not as definite success or failure. |
| ACT-008 | After an uncertain deletion outcome, Podlord MUST read the target's current server state before considering another deletion attempt. |
| ACT-009 | An uncertain deletion outcome MUST NOT trigger automatic retransmission of the deletion request. A renewed attempt MUST require confirmation under ACT-001 and ACT-002. |
| ACT-010 | Deleting a single resource MUST be confirmable without requiring the user to type its name. |

Read-back establishes observed state, not proof that the original request executed exactly once. Absence, continued presence, or read-back failure must not be used to claim knowledge of the original request's execution. Read-back does not authorize deleting a different resource created under the same name. The rationale is recorded in [ADR 0008](../adr/0008-protect-yaml-editing-and-apply.md).

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| ACT-001, ACT-010 | Request deletion of one supported namespaced resource. | The confirmation identifies cluster, namespace, type, and name; no request is sent before confirmation, and no name typing is required. | Planned check; implementation review pending. |
| ACT-001 | Request deletion of a supported cluster-scoped resource. | Confirmation identifies the cluster, type, name, and cluster-scoped status without inventing a namespace. | Planned check; implementation review pending. |
| ACT-002 | Request deletion of multiple supported resources. | Confirmation shows the target count and identifies each affected resource and scope. | Planned check; implementation review pending. |
| ACT-003 | Cancel the single-resource or multiple-resource confirmation. | No deletion request is sent. | Planned check; implementation review pending. |
| ACT-004 | Display a deletion confirmation, then change selection or session before dispatch. | Confirmation cannot cause a request for a target other than those displayed. | Planned check; implementation review pending. |
| ACT-005, ACT-006 | Reject or delay ordinary deletion so that automatic force deletion might otherwise be considered. | No automatic force-delete request is sent; an actual rejection is reported as failure. | Planned check; implementation review pending. |
| ACT-007, ACT-008, ACT-009 | Dispatch a confirmed deletion and lose its response. | The outcome is visibly uncertain; Podlord requests current state for the original target without automatically sending another deletion. | Planned check; implementation review pending. |
| ACT-007, ACT-008 | After losing a deletion response, return absence, continued presence, or a read failure. | Podlord distinguishes observed state from the unknown execution outcome and does not assert exactly-once execution. | Planned check; implementation review pending. |
| ACT-001, ACT-002, ACT-009 | Explicitly request another deletion after an uncertain outcome. | A renewed confirmation is required before any further deletion request. | Planned check; implementation review pending. |

## Confirmed Shared Table Requirements

These requirements were confirmed on 2026-10-02 and apply to all data tables. Implementation conformance has not yet been reviewed. Resource-row inspector interactions remain owned by INS-001 through INS-003; non-resource tables do not acquire inspector navigation. Decision rationale is owned by [ADR 0010](../adr/0010-consistent-table-interaction-and-layout.md).

| ID | Required observable behavior |
|---|---|
| TBL-001 | Activating a sortable column MUST cycle through ascending, descending, and no user sort (`ASC`, `DESC`, `NONE`). |
| TBL-002 | Numeric values, quantities such as resource sizes, and temporal values MUST be sorted according to their underlying meaning rather than their formatted display strings. |
| TBL-003 | Selecting `NONE` MUST restore the table's stable default ordering. |
| TBL-004 | Users MUST be able to show and hide table columns. Resource tables automatically hide entirely empty Namespace, Node, Image, CPU, Memory, Storage, Ready, Restarts and Owner columns, matching the reference behavior. Availability follows the displayed filtered, sorted and limited rows. Genuine numeric zero and a real namespace named `cluster` are present values. Pinned columns remain visible and manually hidden columns remain hidden. Automatic visibility is derived, never saved over the user's preference. At least one configured column remains displayed. Other table types retain their configured visibility. |
| TBL-005 | Users MUST be able to reorder table columns. |
| TBL-006 | Users MUST be able to pin columns so they remain visible while scrolling horizontally. |
| TBL-007 | Column layout, including visibility, ordering, pinning, and widths, MUST be saved per table type and restored across app restarts. The editor uses one compact aligned row per column when space permits, otherwise two compact rows. Visibility, pinning, numeric width, ordering, reset, save, cancel, keyboard order and accessible names remain available. Width fields retain the same minimum touch height as the other controls. The dialog remains inside system SafeArea bounds. Defaults and Save share its standard footer so the controls remain reachable in flat landscape. |
| TBL-008 | The same image, cluster, namespace, status, resource type, or node MUST have consistent identifying colors wherever that category is presented. |
| TBL-009 | Colored identities and statuses MUST retain textual identification; color MUST NOT be their only identifying information. |
| TBL-010 | Users MUST be able to copy cell values. |
| TBL-011 | Truncated cell content MUST be available in full through both hover and keyboard interaction without triggering a network request. |
| TBL-012 | Data refresh MUST preserve selection and the user's reading position when the corresponding resource or record remains in the displayed table. |

The default order for each table and any genuine non-sortable columns remain to be identified in the later scope and implementation review. Confirmation of the common interaction does not claim that every existing table already conforms.

### Which Resource Values Must The Native Table Preserve?

The resource data-column inventory is Name, Kind, Namespace, Status, Node, Image,
Cluster, CPU, Memory, Storage, Age, Ready, Restarts and Owner. Issue provides the
native cache's textual problem explanation in addition to Status. This records the
existing data-column baseline; it does not close
the separate Port Forward action or advanced-filter migration.

CPU and byte quantities use canonical measured values for sorting, not their
display units. Missing measurements remain unavailable rather than being replaced
by a request, limit or capacity. Zero measurements remain visible as zero; partial
and stale measurements retain their qualifiers. Age sorts by elapsed time rather
than its compact label. Missing values sort after known values in either direction;
equal values retain the stable resource-path order. NONE restores that path order.

Workload images retain the full image identity, including registry and tag. Pod
fields require core v1 Pod identity; Deployment, ReplicaSet, StatefulSet and
DaemonSet templates require apps/v1 identity; Job and CronJob templates require
batch/v1 identity. A custom resource with the same kind name must not inherit
these Kubernetes-specific interpretations. Ready is available for Pods and the
three replica-based workloads; the latter use readyReplicas and desired replicas,
including the API's default of one and an explicit zero. Non-Pod restarts are
unavailable, not an invented zero. Event Owner identifies involvedObject/regarding
when both kind and name exist. Core Node and apps/v1 Deployment/ReplicaSet status
derive from their actual conditions and replica counts, not an Observed placeholder.

New columns must not discard an existing native six-column layout. Reading that
valid older layout preserves order, visibility, pinning and widths, appends new
columns, and does not rewrite the saved file. An explicit successful save upgrades
the file. Malformed or unsupported layouts fail without replacing stored bytes.
Numeric values, ages and empty cells must not acquire arbitrary identity colors.

Native-table evidence belongs to the [existing test map](k3d-test-map.md). Component
and offscreen UI checks do not establish parity for every table, theme or device.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| TBL-001, TBL-003 | Activate a sortable header three times from `NONE`. | The table changes to ascending, descending, and then its stable default ordering. | Planned check; implementation review pending. |
| TBL-002 | Sort columns containing numeric, size, and temporal values whose display-string order differs from their semantic order. | Ascending and descending results follow the underlying values, not formatted text. | Planned check; implementation review pending. |
| TBL-003 | Select `NONE`, refresh unchanged records, and switch away and back. | The same default relative order is retained. | Planned check; implementation review pending. |
| TBL-004, TBL-005, TBL-006 | Hide and restore a column, reorder columns, pin a column, and scroll horizontally. | The requested layout changes are visible and the pinned column remains visible during horizontal scrolling. | Planned check; implementation review pending. |
| TBL-007 | Change column visibility, order, pinning, and widths, then reopen the same table type and restart the app. | The saved layout is restored for that table type rather than lost or applied to unrelated table types. | Planned check; implementation review pending. |
| TBL-008, TBL-009 | Display matching image, cluster, namespace, status, type, and node identities in different applicable table surfaces. | Corresponding identities use consistent colors and remain identifiable by text. | Planned check; implementation review pending. |
| TBL-010, INS-003 | Copy a resource table cell value. | The value is copied without also opening or changing the inspector. | Planned check; implementation review pending. |
| TBL-011 | Hover over truncated content, then access the same content using only the keyboard while observing API traffic. | The full content is available through either interaction; neither triggers a network request. | Planned check; implementation review pending. |
| TBL-012 | Select a record, scroll within a table, and deliver refreshed records while the selected and reading-position records remain displayed. | Selection and reading position are retained rather than reset to the first row. | Planned check; implementation review pending. |

## Confirmed Filter And Session Presentation Requirements

Presentation refinement, confirmed on 2026-11-06:

- Map history and camera controls MUST overlay the drawing surface, not occupy
  an extra layout section or column. The visible Reset radar view button is
  removed. Existing keyboard camera navigation remains available.
- Pointer-hover resource details MUST disappear when the pointer leaves the
  radar/map. Keyboard focus and touch dismissal remain usable. Dismissing an
  overlay because its owner scrolls MUST NOT steal focus from another control.
- Resource-field selectors and saved-filter selection MUST expand inline beneath
  their controls and toggle closed on repeat activation. Opening a field takes
  a fresh snapshot from the existing cache, without Kubernetes requests. The
  snapshot remains stable while open. There is no Reload values button or
  periodic refresh timer. Existing expressions, selection, presets, validation,
  accessibility, copying and session isolation remain supported.
- As confirmed on 2026-11-07, Settings uses a gear and filter disclosure a funnel.
  Saved filters have one inline disclosure, not a separate actions popup.
  Save remains directly reachable and reveals Name only when used. The expanded
  area lists named presets with rename and delete on the selected row. It has no
  routine reload or file import/export actions. Collapsing it
  reserves no action/list space and releases hidden keyboard focus. Escape
  returns focus to disclosure. The protected default, validation, existing
  persistence and active-session-only application rules remain unchanged.
  Keyboard-priority layout MUST NOT hide its own active filter input or preset
  rename dialog. The existing scroll surface reveals the focused name field
  when available height shrinks, without creating another editor or screen.
  The retained rename dialog positions its input above the software keyboard
  using the window's existing keyboard-free area. Its confirmation actions
  remain available after keyboard dismissal.
- Normal Close actions MUST use a top-right X with an accessible name and
  tooltip. Destructive decisions such as closing without saving MUST retain
  explicit labels. Save actions MUST show the shared floppy-disk symbol.
- Session, inspector and wide Settings tab controls MUST share a consistent
  tab appearance and spacing. A session tab strip MUST be hidden when it has
  fewer than two tabs. Opening, closing, renaming and separate-window actions
  remain reachable without that strip.
- Session configuration management belongs in Settings / Workspace, not in the
  resource filters. Its editor MUST prioritize fields and concise actions while
  preserving immutable snapshots, independent copies and explicit error feedback.
- The empty Map overview MUST have one primary kubeconfig-opening action, not
  simultaneous duplicate import controls. Existing file, paste, folder and
  provider-import capabilities remain available through their owning surfaces.

Namespace scope choice, confirmed on 2026-11-06: the Namespace picker MUST expose
an independently labelled `Cluster-wide` option (`Clusterweit` in German) for
cached resources without a namespace. It MUST remain distinct from any real
namespace named `cluster`. Selecting both is an OR within the Namespace field.
The option uses the existing exact empty-string filter, not a fabricated
namespace or a new expression syntax. Ordinary picker snapshot, selected-value
retention, per-session state and saved-filter behavior apply unchanged. The
option MUST be searchable and accessible through its translated label. It is
not invented for a cache that contains neither such resources nor a retained
explicit selection. Opening or selecting it MUST NOT issue Kubernetes requests.

These requirements were confirmed on 2026-10-02. Implementation conformance has not yet been reviewed. Per-table-type column layout remains owned by TBL-007; filter and sort state below is context-owned as confirmed on 2026-11-13. Decision rationale is owned by [ADR 0011](../adr/0011-session-scoped-filtered-resource-presentation.md).

| ID | Required observable behavior |
|---|---|
| FLT-001 | Filters MUST be retained per context and shared immediately by all tabs and windows displaying that context. Returning to a context MUST restore its filters. |
| FLT-002 | Sort state MUST be retained per context and table type, shared by its open tabs/windows and restored when returning to that context and table type. |
| FLT-003 | The resource table, radar, and corresponding match counts MUST represent the same filtered resource set. The radar and counts MUST NOT be limited to the currently visible or rendered table rows. |
| FLT-004 | Changing filters MUST evaluate available cached data without initiating an API request because of the filter change. |
| FLT-005 | Filter changes MUST update the visible table, radar, and match counts immediately from available cached data rather than waiting for background synchronization. |
| FLT-006 | Filters MUST restrict presentation without restricting background synchronization of resources in the session's configured scope. |
| FLT-007 | Switching sessions MUST NOT present the previous session's resources or filters as belonging to the newly active session. |
| FLT-008 | Responses arriving after a session switch MUST remain associated with their originating session and MUST NOT populate another session's visible resources or filter state. |
| FLT-009 | Switching session tabs MUST NOT replay notifications for already known alarms merely because a tab became active. |
| FLT-010 | When no resources match, the resource table and radar MUST show a clear empty state and provide a way to reset the filters. |
| FLT-011 | Within each field or global search, expression alternatives MUST be combined with OR. Different field expressions and global search MUST all match the resource. |
| FLT-012 | A field value picker MUST read the complete current session cache. Its open option snapshot MUST stay stable until an explicit reload, preserve selected values absent from a refreshed cache, and close on a session change. |
| FLT-013 | CPU, memory and storage quantity filters MUST compare actual cached measurements only. Missing measurements MUST NOT match a numeric comparison or be substituted with zero, requests, limits or capacity. References remain separate from measured usage. |
| FLT-014 | Wide-window sidebar fields MUST open a nonmodal, viewport-bounded flyout at the selected field, leaving workspace navigation operable. Escape, outside presses, session changes and an anchor leaving or being reused in the list MUST close it. The complete field picker and narrow-window selection MUST remain centered and operable. Checkbox state, borders and keyboard focus MUST remain visible in the selected theme. |
| FLT-015 | The resource table MUST present matching rows in pages of 512 after filtering and sorting. Paging MUST NOT limit discovery, synchronization, match counts, Radar, field-picker values or alarms. Changing pages MUST NOT initiate a Kubernetes request or replay alerts. There is no user row-limit control. |
| FLT-016 | Paging MUST follow the current filtered and sorted set. If that set shrinks, the selected page MUST move to the last available page. The current preset format retains its validated legacy limit field for compatibility, but that field MUST NOT control page size. |

Filter and sort retention across app restarts is governed by STR-003 and STR-004,
with the native storage boundary recorded in [ADR 0027](../adr/0027-session-filter-and-sort-persistence.md).
Quantitative responsiveness is governed by the confirmed performance requirements.
Alarm evaluation uses the complete session cache under ALT-001; presentation
filters must not hide alarms. FLT-009 establishes non-replay on tab switches.

### Which Existing Search Expressions Must Remain Available?

Under the retained filter capability LEG-012 through LEG-014, resource and Event
searches accept case-insensitive substring terms, space-separated alternatives,
quoted exact values, `=value` exact text, `~prefix`, `suffix~`, `/regular expression/`
and integer comparisons (`>`, `<`, `>=`, `<=`, `=>`, `=<`, `=`). Search alternatives
match any applicable cached displayed value; they do not require every term to
match the same row. Quoted values can contain spaces and escaped quotes. Regex
escapes remain intact, including character classes; escaped delimiter slashes
are supported. Empty or whitespace-only searches clear the restriction.

Malformed expressions are visibly reported without dispatching a request, losing
the expression, or silently presenting an unfiltered result. Regex evaluation
uses the existing native alert match/depth budgets and reports exhaustion rather
than blocking the UI indefinitely. Invalid-search presentation remains scoped to
the resource or Event search that produced it. Resource search membership is
shared by the table, radar and match count; Event search does not overwrite the
resource search. Persisted search strings use the same existing session view
record. The initial global-search increment kept version 1; the field-filter
increment extends that same record to version 2 under
[ADR 0031](../adr/0031-cached-field-filters-and-measurement-semantics.md).
The implemented text-field picker covers Name, Kind, Namespace, Status, Node,
Image, Cluster, Owner, Issue and Ready. Ready matches its displayed fraction as
text, not a silently inferred percentage. Restarts uses the shared integer/text
grammar: alternatives, including numeric comparisons, use OR. Native currently
treats missing restart observations as unavailable; the legacy integer default
is zero. That compatibility difference needs an explicit decision before
Restarts is accepted as equivalent. FLT-013 applies to CPU, Memory and Storage,
not an inferred change to other counters. These quantities use actual measurements
under FLT-013; quantity ranges use AND and exact numeric alternatives use OR.
Display-text filters can explicitly match unavailable and incomplete labels
without inventing a measurement. Problems/Activity and native saved presets now
have the scoped contracts below. Age and UID have
public-boundary coverage. The resource table uses paging under FLT-015/016;
installed-process migration and complete paired presentation
remain separate gates. Implementation and public-boundary evidence
are tracked independently in the [test map](k3d-test-map.md).

### How Must Radar Present Arriving Resources And New Problems?

Radar MUST be a deterministic RTS-style resource island, not a rectangular list
of resources. Cluster grouping, namespace districts, dependency rank and stable
identity remain the inputs. Under the confirmed October 30 layout revision,
actual resource tiles MUST grow as compact, connected districts rather than
sparse spokes. No invented filler resource or corridor may create that connection.
Caption lengths and font metrics MUST NOT determine resource coordinates. Identical cached
identities and topology MUST produce identical world positions independent of
table sorting, filters, health changes and resource versions. Incoming accepted
cache collections progressively extend the map. Cluster/namespace decorations
are cache-derived context, not invented Kubernetes resources or alarm matches.

While Radar is focused, arrow keys and WASD pan in both axes; plus/minus zoom,
zero resets, and Home/End focus the first/last filtered resource. Enter inspects
the focused resource. These keys MUST NOT control Radar while a filter or another
input is focused. Left-button dragging pans without opening an inspector; a
resource click does inspect. Mouse-wheel and trackpad scrolling zoom around the
pointer without a modifier; scrolling MUST NOT pan. The user-approved zoom range
is 0.01 through 3.4. After the first load completes, Radar MUST fit the complete
cached island once, when it has a visible viewport and no saved session camera.
An existing or explicitly chosen camera MUST NOT be overwritten. Reset and zero
MUST restore 100% at the original origin, not trigger another automatic fit.
Each open session retains its own two-dimensional camera during
view/tab switches. Filtering MUST NOT move the camera or rearrange surviving
resources. Input objects MUST remain bounded to shared hover/focus targets rather than grow
with the resource count. Spatial hit testing, mouse/touch inspection, virtual
Tab/Backtab traversal, cached detail access and accessible inspect actions MUST be preserved.
Radar labels MUST reach 4.5:1 contrast over their dark backing in all themes,
including dimmed labels. Other terrain and resource colors remain unchanged.
Labels MUST be outside resource point bounds, have an opaque contrasting backing
and be drawn after points and alarm effects. Colliding names may be decluttered
under the existing zoom rules instead of being painted through resource points.
Hover/focus details MUST present structured quick information, not an
unstructured text wall: resource type, status, concrete errors/reasons, and
available measured resource consumption with the existing request/limit reference
markers. Existing missing, stale and incomplete measurement semantics under
MET-001 through MET-011 and Secret masking remain unchanged. Requests, limits
and capacity MUST NOT substitute for measured usage. All existing metrics,
references and measurement timestamps MUST remain reachable by scrolling.
On Radar and Map, these details MUST overlay the visible filter area and reserve
no extra layout space. If filters are hidden, the small Radar MUST prefer a
floating reader beside it on the available workspace. This reader is an overlay,
not a reserved column. Where neither a visible filter area nor sufficient adjacent
space exists, details MAY temporarily overlay the lower map edge. These fallback
placements were confirmed on 2026-11-03. The overlay MUST include an explicit X
close action, particularly for touch, and preserve existing keyboard and focus
access. Closing it restores access to the underlying controls without losing the
resource selection. The resource title and X MUST remain fixed outside the
scrollable details so the close action remains reachable on touch devices.
Only the approved no-space fallback may cover map points.
This supersedes the fixed readers below or beside the drawing, including the
short-landscape exception. This remains responsive layout, not a separate mobile
implementation. Showing details MUST NOT resize the canvas.
In compact landscape, a loaded map with collapsed filters reserves only the
filter toggle's icon rail, padding and health strip beside the map. Opening
filters restores their usable width without adding a reserved navigation row.
Navigation placement follows RAD-VIEW-01. The redundant Radar focus-reticle button is removed as confirmed on 2026-11-07. Pointer interaction and keyboard traversal still focus the drawing surface without switching workspace as a side effect. All retained navigation actions MUST
remain reachable. Camera, selection and cached data remain unchanged when
filters open or close. The Resources table and its small Radar remain available.
Portrait, larger windows and the context overview retain their other layout.

As confirmed on 2026-11-07, Map and the small Radar omit the numerical zoom
percentage. Existing zoom buttons, wheel/trackpad and keyboard interaction,
and the retained camera remain unchanged.
Pointer, keyboard and touch interaction with those details MUST NOT freeze later
resource hover, panning, zooming or inspection. These paths read cached data only
and MUST NOT perform API or storage I/O.
The last valid details MUST remain available while the pointer travels to the
external reader. Another hovered/focused resource replaces them. Invalid,
filtered-out, offscreen, hidden-map or previous-session details MUST be cleared.
Keyboard focus MUST retain resource identity, not a proxy row number;
if filtering hides it, Enter MUST NOT inspect its replacement row. The user must
explicitly select another resource. Empty membership stays empty; context decoration cannot become a
selectable fake resource. No idle screensaver or unrelated decorative motion is introduced.

Radar MUST render accepted cache fragments while synchronization continues; it
MUST NOT wait for every collection or cluster. Its session health bar and counts
MUST grow from those same accepted fragments. Loading remains explicit without
inventing a completion percentage while discovery is incomplete. Rendering,
hover, filtering and automatic focus MUST NOT request Kubernetes data.

The three retained built-in alarm rules remain authoritative. A recent-change
highlight is green (`#7DFFC3`), a problem classified as a warning is yellow
(`#FFE866`), and a severe failure is red (`#FF5C5C`). Restart outliers use the
existing session population threshold, not another Radar threshold. Health
severity is classified alongside canonical cache problem state; the UI consumes
it rather than recomputing Kubernetes health. Custom alarm colors, disabled rules,
finite effect expiry and reduced motion retain their existing contracts.
Resource names and warning/error labels MUST expose meaning without color alone.

When a focus-enabled rule observes a newly matching or changed problem, Radar
MUST focus that newly affected filtered resource, not an unchanged older match.
Within a batch, the most recently observed change wins; simultaneous changes
prefer severe failures, then deterministic resource-path order. An unchanged
refresh MUST NOT replay focus. A filtered-out resource MUST NOT be selected or
reintroduced, although its alarm still evaluates under ALT-001. Focus MUST NOT
open the inspector or change the active session.

The native release MUST NOT include the idle Radar screensaver. This explicit
user decision on 2026-10-05 supersedes preservation of that legacy effect in
LEG-026. It does not remove resource highlights or authorize dropping the spatial
map, pan, zoom, reset or other retained Radar interactions.

Background water remains required; Event-local waves MUST NOT be drawn. A populated
Radar retains the reference's fixed deep-blue base `#061621` in every theme and
variant, including when water motion is disabled or its speed is zero. The theme's
glass color is not the water base. An empty Radar does not animate idle water.
Healthy terrain colors MUST match the
reference: stone `#6B7378`, forest `#2E5941`, grass `#4E6A43`, dirt `#665A3F`,
sand `#7D7048`, shallow network water `#286473`, deep Event water `#1B4357`.
Solid resource tiles form the island; invented filled corridors are not part of
the reference. Unknown kinds use grass. Retained alert colors override terrain,
without an additional health classifier. Tiny tiles remain solid; at least 9
pixels of tile width enables a dark-filled, terrain/alert-stroked kind glyph.

Appearance settings MUST expose one whole-number water speed from 0 through 100,
default 5. Zero disables waves. There is no separate enable switch. Previously
disabled settings display zero, and increasing the speed enables waves again.
The 18-pixel water pattern and activity-dependent drift are retained. Events retain ordinary
terrain/alert tiles without additional water effects. The background MUST NOT
traverse resources or trigger API requests.
One water clock MUST serve the visible viewport, stop while hidden, minimized,
detached, disabled, dragging or in reduced motion, and defer movement during
camera interaction. Reduced motion keeps a static water pattern. Water work MUST
not rebuild resource geometry or keep per-Event timers alive.

### Which Radar Presentation Has Executable Evidence?

The navigation overlays and cache-only structured resource reader confirmed on
2026-11-03 are implemented. The test map owns their current functional, installed
desktop, simulator and theme evidence, including the limits of each capture.
Those checks do not establish complete release readiness. The close-action
visibility after scrolling, current native performance and remaining device
checks must be resolved through the open evidence entries there.

The native radar retains the resource glyph catalog: 24 known Kubernetes kinds and a diamond for unknown or empty kinds.
Related kinds use their existing shared shapes. Geometry is immutable and reused;
painting reads the current kind and color without network, storage or refresh
timers. Accessible resource names, keyboard inspection, alert effects, selection
and the shared filtered resource model remain authoritative.

Home/End navigation must continue reaching the first/last resource after repeated
navigation through a population larger than the viewport. Positioning an indexed
resource resolves its cached world coordinate rather than estimating a list
scroll offset. The hidden native radar releases visible resource delegates and
reattaches the same authoritative filtered cache on opening. The initial visible
population and reopening at the retained position need rendered-resource evidence;
a matching count alone does not prove either behavior. Hidden movement and hover
state must not overwrite the visible session position or expose a tooltip.
Glyph coverage and filtered membership alone do not establish spatial, input,
visual or performance parity. The current scoped evidence and remaining gaps
are recorded in the test map; they do not establish whole-product release readiness.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| FLT-001, FLT-002 | Set different filters and sort states in two sessions, including different table types, then switch between them. | Each session restores its own filters and each session/table-type pair restores its own sort state. | Planned check; implementation review pending. |
| FLT-003 | Filter a cached resource set containing more matches than the table viewport can display, then scroll the table. | Table membership, radar membership, and match counts agree; scrolling does not change radar membership or counts. | Planned check; implementation review pending. |
| FLT-004, FLT-005 | Change filters while fresh API responses are delayed and observe outgoing requests. | All applicable visible surfaces reflect the matching cached set without waiting for those responses or issuing a filter-triggered API request. | Planned check; implementation review pending. |
| FLT-006 | Filter out a resource, update it through normal background synchronization, then remove the filter. | The resource's synchronized data is available despite having been hidden by the filter. | Planned check; implementation review pending. |
| FLT-007 | Switch from a populated session to another with no available cached data while its response is delayed. | No resources or filters from the previous session are presented as the new session's data. | Planned check; implementation review pending. |
| FLT-008 | Dispatch a refresh for one session, switch to another, then deliver the original response. | The response remains scoped to its originating session and does not change the active session's resources or filters. | Planned check; implementation review pending. |
| FLT-009 | Receive an alarm notification, switch away from its session, and return without a new alarm event. | Returning does not replay the known notification. | Planned check; implementation review pending. |
| FLT-010 | Apply filters with no matches, then activate the reset control. | Both table and radar show a clear empty state before reset and show the unfiltered available resource set after reset. | Planned check; implementation review pending. |

## Confirmed Resource Metric Presentation Requirements

These requirements were confirmed on 2026-10-02. Implementation conformance has not yet been reviewed. They distinguish observed usage from configuration, capacity, and recommendations; they do not introduce a metrics provider or a recommendation engine. Decision rationale is owned by [ADR 0012](../adr/0012-distinguish-metric-usage-and-reference-values.md).

| ID | Required observable behavior |
|---|---|
| MET-001 | Resource presentations MUST distinguish observed usage, configured requests, and configured limits rather than presenting them as interchangeable values. |
| MET-002 | Displayed values MUST identify their units, and applicable resource visualizations MUST include labeled reference markers for available requests and limits. |
| MET-003 | A displayed percentage MUST identify its reference quantity, such as request, limit, or capacity. |
| MET-004 | Values above 100 percent of the stated reference MUST remain observable rather than silently clipped to 100 percent. |
| MET-005 | Absent configured requests or limits MUST be identified as not set. |
| MET-006 | Missing observed metrics MUST be identified as unavailable rather than replaced with zero. |
| MET-007 | Retained measurements MUST keep their original timestamp. Detailed metric views show that timestamp or age without a routine stale label. Retrieval failures remain visible separately. |
| MET-008 | Aggregated metrics MUST be identified as incomplete when constituent container measurements are missing. Missing measurements MUST NOT be silently treated as observed zero usage. |
| MET-009 | Storage presentations MUST distinguish requested size, provisioned capacity, and actual measured usage. Capacity MUST NOT be presented as measured usage. |
| MET-010 | A recommendation marker MUST be shown only when a substantiated recommendation is available; it MUST NOT be generated from an invented estimate. |
| MET-011 | A displayed recommendation MUST identify its source and remain distinguishable from observed usage and configured request or limit values. |

Applicable metric sources, reference quantities, aggregation membership, freshness thresholds, and any existing recommendation sources remain to be inventoried in the later implementation and scope review. A missing storage-usage source means usage is unavailable, not that an additional provider must be installed. These requirements do not authorize paint-time or hover-triggered fetching.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| MET-001, MET-002 | Display resource usage with configured requests and limits that differ from the observed value. | Usage, request, and limit are separately labeled with units; applicable visualizations show labeled reference markers. | Planned check; implementation review pending. |
| MET-003, MET-004 | Display observed usage exceeding a configured request while remaining below a different limit. | Percentages identify their denominator; the value exceeding 100 percent of the request remains observable. | Planned check; implementation review pending. |
| MET-005 | Display a resource without a configured request or limit. | Each absent setting is identified as not set rather than represented as a measured zero. | Planned check; implementation review pending. |
| MET-006 | Withhold an observed metric or make its source unavailable, then separately return a valid zero measurement. | Missing data is marked unavailable; a genuine observed zero remains distinguishable from missing data. | Planned check; implementation review pending. |
| MET-007 | Retain an older measurement while fresh retrieval is delayed or fails. | The retained value keeps its original measurement timestamp or age. A failed retrieval has separate error feedback. | Planned check; implementation review pending. |
| MET-008 | Display an aggregate whose contributing containers include both available and missing measurements. | The aggregate is marked incomplete and missing measurements are not presented as observed zero usage. | Planned check; implementation review pending. |
| MET-009 | Display storage with requested size and provisioned capacity but no usage measurement. | Requested size and capacity are separately identified; actual usage is unavailable rather than inferred from either value. | Planned check; implementation review pending. |
| MET-009 | Display storage with a real usage measurement different from its requested size and capacity. | All available quantities retain their distinct meaning and labels. | Planned check; implementation review pending. |
| MET-010, MET-011 | Display resource metrics with no substantiated recommendation, then with an available sourced recommendation. | No invented recommendation marker appears in the first case; the second shows an explicitly sourced recommendation distinct from usage and configured values. | Planned check; implementation review pending. |

## Confirmed Cache And Request Scheduling Requirements

These requirements were confirmed on 2026-10-02. Implementation conformance has not yet been reviewed. Existing inspector and log requirements remain authoritative for their specific interactions. Request-steering rationale is owned by [ADR 0002](../adr/0002-cache-first-rate-limited-kubernetes-requests.md).

| ID | Required observable behavior |
|---|---|
| SYN-001 | Views MUST display available cached data immediately without waiting for a fresh response, authentication completion, or other clusters. This applies throughout app use, not only startup. Cache availability remains subject to the existing retention and TTL rules. |
| SYN-002 | Fresh data retrieval MUST run asynchronously without blocking presentation of available cached data. |
| SYN-003 | Views MUST make loading state and the age of displayed data discernible. |
| SYN-004 | Inspector and explicit manual refresh requests MUST take priority over queued background work while respecting applicable request limits and backoff. This priority MUST NOT require interrupting already dispatched work. |
| SYN-005 | Concurrent equivalent read requests for the same originating session, target context, and request parameters MUST share a request rather than dispatch duplicate parallel reads. Sharing MUST NOT cross session or authorization boundaries. |
| SYN-006 | Obsolete read or refresh requests that have not yet been dispatched MUST be removed without sending them. |
| SYN-007 | A request already dispatched MUST NOT be cancelled merely because its originating view became hidden or its selection changed. Its result MUST be processed in its original context without updating an unrelated view or restarting hidden refresh work. |
| SYN-008 | Hover, scrolling, and layout MUST NOT trigger API requests. |
| SYN-009 | Hidden surfaces MUST NOT run their own refresh loops. |
| SYN-010 | Session synchronization MUST have central ownership rather than be independently driven by each visible or hidden surface. Log-view visibility and pause behavior remain governed by SES-026, SES-027, and LOG-016 through LOG-017. |
| SYN-011 | Settings MUST present a stable snapshot refreshed through explicit user action or bounded TTL refresh, rather than continuously rebuilding large lists. |
| SYN-012 | Discovery metadata MUST have a longer cache freshness TTL than live measurements. |
| SYN-013 | A refresh failure MUST preserve available cached presentation, retain the last successful update time, and report the failure separately rather than clear the view. |
| SYN-014 | Switching tabs or windows MUST NOT abandon another open context's initial collection load. Once initialized, an inactive context follows a positive configured background cadence. Existing profiles with zero use the 15-minute default. Waiting contexts MUST continue to receive request slots. The configured requests-per-minute limit and server Retry-After apply per context. The global 400 ms start spacing and four-slot ceiling still apply across all contexts. |
| SYN-CACHE-01 | Resource collection retention MUST default to 24 hours and be configurable in Sync settings as positive whole hours. Changing retention MUST use the existing atomic settings owner and MUST NOT initiate requests. Sync settings MUST show a captured estimate of cached payload size alongside this setting, not label it as allocated process memory. Detail freshness, metrics, logs and credential lifetimes remain governed by their existing policies. Persistent visual map previews do not extend resource retention. |

Read coalescing does not authorize coalescing writes. Cancellation rules above concern changes in view relevance, not transport failure handling or application shutdown. Discovery membership, sync cadence, and the existing request-limit configuration remain for later scope reconciliation. SYN-013 does not extend cache retention or override its existing TTL rules.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| SYN-001, SYN-002, SYN-003 | Open a view with available cache while delaying its fresh response. | Cached content appears before the response, interaction remains available, and loading state and data age are discernible. | Planned check; implementation review pending. |
| SYN-001, ERR-014 | Open cached content while login is active or another cluster remains unavailable. | The matching cache appears immediately and remains usable; the existing status indicator reflects active authentication without blocking presentation. | Planned check; implementation review pending. |
| SYN-004 | Queue background work, then open the inspector or request manual refresh while the request gate is available. | Foreground work is dispatched before waiting background work without cancelling an already dispatched request. | Planned check; implementation review pending. |
| SYN-004 | Request a foreground refresh during an active request limit or backoff period. | The foreground request respects that constraint rather than bypassing it. | Planned check; implementation review pending. |
| SYN-005 | Concurrently request the same read through two public consumers in the same session and delay the response. | One API request serves both consumers with the originating scope preserved. | Planned check; implementation review pending. |
| SYN-005 | Request different parameters or the same apparent resource through distinct sessions or authorization contexts. | Non-equivalent reads are not incorrectly merged across their boundaries. | Planned check; implementation review pending. |
| SYN-006 | Queue a refresh, then make all consumers of that refresh obsolete before dispatch. | The obsolete request is removed and never sent. A read still needed by another coalesced consumer is not treated as wholly obsolete. | Planned check; implementation review pending. |
| SYN-007 | Dispatch a read, hide its view or change selection, then deliver a success or failure. | The request finishes without relevance-triggered cancellation; its outcome stays in its original context without changing unrelated presentation or restarting hidden work. | Planned check; implementation review pending. |
| SYN-008 | Hover, scroll, and resize a cached view while observing outgoing API requests. | Those interactions do not cause API calls. | Planned check; implementation review pending. |
| SYN-009, SYN-010 | Hide surfaces while central session synchronization continues. | Hidden surfaces do not issue their own periodic refresh requests; central session sync retains ownership, and hidden log polling remains paused. | Planned check; implementation review pending. |
| SYN-011 | Open Settings, leave its snapshot unchanged while background data changes, and then explicitly refresh or reach the applicable refresh TTL. | Large lists are not continuously rebuilt; an authorized bounded refresh updates the snapshot. | Planned check; implementation review pending. |
| SYN-012 | Observe discovery metadata and live measurements across their configured freshness intervals. | Discovery metadata has a longer freshness TTL than live measurements. | Planned check; implementation review pending. |
| SYN-013 | Fail a fresh request while the view's cached content remains available. | The content and its last successful update time remain available. The refresh error is shown separately. | Planned check; implementation review pending. |
| SYN-014, LOAD-002 | Switch between two large contexts before either initial load finishes, then revisit both. | Both loads finish, both health strips reach full height only after their own collections finish, and later refreshes do not shrink them. | Native UI and read-boundary regression tests. |
| SYN-014, LOAD-004 | Apply a per-minute limit or a 429 response while two contexts are open, including duplicate tabs for one context. | Distinct contexts share the global start spacing but not their configured limit or server backoff. Duplicate tabs share both constraints. | Native read-boundary regression tests. |

## Confirmed Error And Recovery Requirements

These requirements were confirmed on 2026-10-02. Implementation conformance has not yet been reviewed. Authentication failures require user-confirmed recovery because another credential attempt may launch an interactive browser login. Scheduling rationale is owned by [ADR 0002](../adr/0002-cache-first-rate-limited-kubernetes-requests.md).

| ID | Required observable behavior |
|---|---|
| ERR-001 | Podlord MUST distinguish connection failures, authentication failures, authorization failures, validation failures, and rate limits in understandable user feedback. |
| ERR-002 | Error feedback MUST identify the affected session and operation without exposing credentials or Secret values. |
| ERR-003 | Transient connection failures during reads or synchronization MAY be retried automatically only under a bounded backoff policy and applicable rate limits. Authentication, authorization, and validation failures MUST NOT be treated as transient connection failures. |
| ERR-004 | After an authentication failure, including an expired token, Podlord MUST suspend automatic authentication attempts for the affected session and credential context. Timers, queued work, tab activation, inspector opening, and ordinary refresh MUST NOT bypass that suspension. |
| ERR-005 | Retrying authentication after a known authentication failure MUST require explicit user confirmation identifying the affected session and stating that the attempt may open an interactive login. |
| ERR-006 | One user-confirmed authentication retry MUST NOT authorize an automatic sequence of further authentication attempts after another failure or cancelled login. Further attempts MUST require renewed confirmation. |
| ERR-007 | Authorization and validation failures MUST NOT cause endless automatic retries. Functions unaffected by the failure MUST remain usable. |
| ERR-008 | Repeated equivalent failures MUST be represented by persistent status rather than generate a new toast for every refresh attempt. |
| ERR-009 | An explicit retry control MUST be available and MUST respect request limits and backoff. For authentication failures it MUST use the confirmation required by ERR-005 rather than immediately re-executing authentication. |
| ERR-010 | Successful recovery MUST update data without losing selection or reading position where the corresponding record remains displayed. |
| ERR-011 | Failure status MUST be cleared only after an actual successful check of the affected operation or authentication context, not merely because a retry was requested or a login browser opened. |
| ERR-012 | Automatic recovery of reads or synchronization MUST NOT automatically replay writes. YAML apply and deletion retain their existing confirmation and uncertain-outcome contracts. |
| ERR-013 | When a session needs authentication and its authentication mechanism supports renewed login, Podlord MUST provide a clearly visible, session-specific reauthentication button. Activating it MUST require explicit confirmation before starting the authentication attempt, including browser-based login. |
| ERR-014 | While authentication is active, the existing health/energy/loading indicator MUST visibly reflect the authentication state and available progress. Login activity MUST NOT block cached presentation or imply successful recovery before the successful check required by ERR-011. |

The authentication suspension is specific to the affected credential context: unrelated sessions must not be blocked. Duplicate queued or shared consumers do not each gain authority to re-execute authentication. Initial interactive authentication during workspace restoration is additionally governed by STR-005. The indicator reports known authentication state or available progress, not invented completion percentages. Concrete backoff bounds and failure-classification evidence remain for later scope reconciliation.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| ERR-001, ERR-002 | Produce connection, authentication, authorization, validation, and rate-limit failures through public operations. | Feedback distinguishes each failure and identifies its session and operation without exposing credentials or Secret values. | Planned check; implementation review pending. |
| ERR-003 | Temporarily fail a read with a connection error, then restore service. | Recovery uses the bounded backoff policy and applicable request limits rather than immediate repeated calls. | Planned check; implementation review pending. |
| ERR-004 | Fail authentication for an expired token, then allow sync ticks, queued reads, tab activation, inspector opening, and ordinary refresh to occur. | No automatic credential retry or additional login-browser invocation occurs for the suspended context; available cached presentation remains usable. | Planned check; implementation review pending. |
| ERR-004, ERR-007 | Fail authentication in one session while another session has working independent credentials. | Only the affected credential context is suspended; the independent session remains usable. | Planned check; implementation review pending. |
| ERR-005, ERR-009 | Request authentication retry, then cancel or dismiss its confirmation. | The prompt identifies the session and possible interactive login; no authentication attempt starts without confirmation. | Planned check; implementation review pending. |
| ERR-005, ERR-006 | Confirm one authentication retry and fail or cancel the resulting login while background work remains queued. | The confirmed attempt may invoke login, but no further attempt or browser launch occurs without renewed confirmation. | Planned check; implementation review pending. |
| ERR-005, ERR-006 | Multiple consumers request recovery for the same suspended credential context and one retry is confirmed. | Consumers do not independently launch duplicate authentication attempts under that single confirmation. | Planned check; implementation review pending. |
| ERR-007 | Reject an operation for authorization or validation while unrelated operations remain available. | The rejected operation does not endlessly retry; unrelated functions remain usable. | Planned check; implementation review pending. |
| ERR-008 | Return the same failure across multiple permitted refresh attempts. | A persistent error status remains visible without a toast for each occurrence. | Planned check; implementation review pending. |
| ERR-009 | Activate retry during a rate-limit or backoff period. | The explicit request respects the active constraint. | Planned check; implementation review pending. |
| ERR-010, ERR-011 | Restore a failed service or complete a user-confirmed login, then successfully check the affected operation. | Data refresh preserves applicable selection and reading position; the failure clears only after that successful check. | Planned check; implementation review pending. |
| ERR-011 | Start a retry or open a login browser without completing a successful check. | The affected failure is not falsely presented as resolved. | Planned check; implementation review pending. |
| ERR-012 | Recover read connectivity after an earlier uncertain apply or deletion. | Recovery does not resend the earlier write. | Planned check; implementation review pending. |
| ERR-013 | Expire credentials for a session supporting browser-based renewed login and view its status. | A clearly visible reauthentication button is available for that session; it leads to confirmation rather than immediately opening the browser. | Planned check; implementation review pending. |
| ERR-014, ERR-011 | Start a confirmed login, leave it awaiting browser interaction, then complete or fail authentication. | The existing health/energy/loading indicator shows the known authentication state or available progress; it does not invent completion percentages or declare recovery merely because the browser opened. | Planned check; implementation review pending. |

## Confirmed Startup And Workspace Restoration Requirements

These requirements were confirmed on 2026-10-02. Implementation conformance has not yet been reviewed. Immediate cache presentation at startup and throughout app use remains owned by SYN-001, not a startup-only exception. Authentication controls and feedback remain owned by ERR-004 through ERR-006 and ERR-013 through ERR-014.

| ID | Required observable behavior |
|---|---|
| STR-001 | Workspace restoration MUST default to enabled. When enabled, restart MUST restore actual open context tabs, their order and active selection. Users MUST be able to disable restoration for the next launch without closing current tabs or connections or deleting context preferences. With restoration disabled, the next launch MUST open no context tab. Imported contexts and their settings remain available. |
| STR-002 | When workspace restoration is enabled, restart MUST restore the saved separate windows with their owning session tabs, each window's saved position and size, and its maximized state. After monitor changes, restored windows MUST remain within a visible workspace insofar as the platform supports it. Restored tabs MUST retain their existing session identities and follow metadata-only startup under STR-005. These user clarifications were confirmed on 2026-11-03. |
| STR-003 | Context filters MUST persist across restarts and be restored when that context is explicitly opened. |
| STR-004 | Context/table-type sort state MUST persist across restarts and be restored for its owning context. |
| STR-005 | Workspace restoration MUST restore tab metadata without initiating cluster requests, synchronization or authentication. Startup shows the context-card overview. The first explicit opening of a context or resource-facing saved tab MUST use the ordinary loading and authentication flow. Opening Settings or browsing the overview MUST NOT connect restored tabs. If login is needed and supported, it MUST be available through the visible, confirmation-gated action in ERR-013. This user clarification on 2026-10-29 supersedes automatic loading of the restored active session. |
| STR-006 | Restarting Podlord MUST NOT automatically recreate port-forwards. |
| STR-007 | Restarting or restoring the workspace MUST NOT automatically apply YAML changes. |
| STR-008 | Settings MUST persist across app restarts. |
| STR-009 | Settings input MUST be validated before adoption. Invalid input MUST leave the previously valid effective value unchanged. |
| STR-010 | Saved sessions that are no longer reachable MUST remain visible with understandable status rather than be silently deleted. |

Column layout persistence remains owned by TBL-007. These requirements do not introduce disk persistence for resource caches or unapplied YAML drafts; whether usable cached content survives a process restart must be established from the existing cache lifecycle during the later review. Restoration is not authorization to replay operational side effects.

For STR-003 and STR-004, Resources and Events retain independent session-owned
filters and stable-column sort IDs, including NONE. The native persistence boundary
is described in [ADR 0027](../adr/0027-session-filter-and-sort-persistence.md).
Unavailable or invalid saved preferences MUST remain visibly failed rather than be
silently overwritten. Cached interaction remains usable; reloading saved views is
an explicit action that replaces local filters and sorts. Closing waits for pending
saves; on failure the user may stay or explicitly close without saving. Neither
restoration nor preference saving authorizes a Kubernetes write or login.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| STR-001, STR-002 | Save a workspace across separate windows with their owning session tabs, a non-default tab order and active session, saved window positions, sizes and maximized states, then restart with restoration enabled using unchanged and changed monitor configurations. | The saved sessions, open tabs, order and active session are restored, with tabs in their owning separate windows and each window's saved position, size and maximized state. After monitor changes, restored windows remain within a visible workspace insofar as the platform supports it. Existing session identities are retained. Startup remains metadata-only under STR-005, without forward or YAML-write restoration under STR-006 and STR-007. | Native separate-window restoration is implemented. Public window/storage cases cover offscreen placement, maximized focus, disabled restoration, ownership, failed persistence and repeat use. The test map owns their latest results. Installed-app restart/monitor evidence and the new restoration-logic coverage gate remain open. |
| STR-001, STR-008, STR-009 | Disable restoration, continue using current tabs, restart, explicitly reopen a retained session, then enable restoration and restart again. Also submit malformed or conflicting saved settings. | Disabling applies only to the next launch; identities/history/configuration and view preferences are retained. Explicit reopen remains possible. Reenabled restoration resumes normal open-tab restoration. Invalid/conflicting settings are not silently overwritten. | `native.workspace_restore.*` covers retained catalog data, next-launch placement, explicit reopen, reenabling, malformed input, locks/conflicts, repeat use, actual checkbox, keyboard and narrow window. Saved view retention and full installed-app restart remain separate checks. |
| STR-003, STR-004 | Set different filters and table sort states in different sessions, restart, and return to each context. | Each context restores its own saved filters and sort state. | Planned check; implementation review pending. |
| SYN-001 | Restore a workspace while one cluster is slow or unavailable and another context has usable cached content. | Available cached content appears without waiting for all clusters; absent cache is not fabricated. | Planned check; implementation review pending. |
| STR-005, ERR-013, ERR-014 | Restore a session requiring browser-based login, then explicitly confirm its visible reauthentication action. | Startup does not automatically launch login; the confirmed action may start it, with authentication state visible in the existing indicator. | Planned check; implementation review pending. |
| STR-006 | Run a port-forward, close the app, and restart its saved workspace. | No local listening port is reopened automatically by restoration. | Planned check; implementation review pending. |
| STR-007 | Leave an unapplied YAML change and restore a workspace after restart. | Restoration sends no apply request. | Planned check; implementation review pending. |
| STR-008 | Change a valid setting, restart, and reopen Settings. | The saved value remains effective and visible. | Planned check; implementation review pending. |
| STR-009 | Submit invalid input for a setting that already has a valid effective value. | The invalid value is not adopted and the previous valid setting remains unchanged. | Planned check; implementation review pending. |
| STR-010 | Restore a saved session whose endpoint is no longer reachable. | The session remains visible with understandable failure status, without blocking usable contexts. | Planned check; implementation review pending. |

## Confirmed Keyboard And Accessibility Requirements

These requirements were confirmed on 2026-10-02. Implementation conformance has not yet been reviewed. They apply across the desktop UI, not just tables. Decision rationale is owned by [ADR 0013](../adr/0013-keyboard-and-accessible-desktop-interaction.md).

| ID | Required observable behavior |
|---|---|
| ACC-001 | Core operations MUST be reachable and executable using only the keyboard, including table interactions, inspector access, copying, and authentication actions. |
| ACC-002 | Keyboard focus MUST be clearly visible. |
| ACC-003 | Keyboard navigation MUST follow a comprehensible order through the current surface's controls. |
| ACC-004 | Opening a dialog MUST move focus into it; closing the dialog MUST return focus to its initiating control where that control still exists. |
| ACC-005 | `Escape` MUST cancel dismissible interactions without applying changes or silently discarding an unapplied YAML draft. Existing draft-discard protection remains governed by INS-012 through INS-015. |
| ACC-006 | Buttons, status indicators, and errors MUST expose understandable accessible names or descriptions to screen readers. |
| ACC-007 | Information MUST remain understandable without distinguishing colors. Textual identity requirements in TBL-009 remain authoritative for colored table content. As confirmed on 2026-11-10, identity and status foregrounds in every light theme MUST reach at least 4.5:1 against the applicable app, panel, raised, inset, hover and selection backgrounds. The legacy identity hash and status classification remain unchanged. Dark foregrounds, source palette values, terrain and semantic fill colors remain unchanged. Prepared foregrounds are derived once per appearance, not recalculated during painting. The numerical criterion follows the same [normal-text contrast definition](https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html) as UI-INSP-05, without claiming complete application accessibility conformance. |
| ACC-008 | Reduced-motion operation MUST disable non-essential animations without suppressing the information they communicate. |
| ACC-009 | With enlarged text or a small window, content and actions MUST remain reachable rather than be irretrievably clipped or hidden. System text preferences MUST apply on initial launch and subsequent changes, including Android 200% text and iOS accessibility Dynamic Type sizes. Android text uses the platform SP conversion, not a linear `fontScale` multiplier. Mobile captions MUST start at 11 logical points or larger. Tables, terminal text and radar labels participate. Text-bearing controls and rows grow or reflow, with existing overflow navigation retaining every action. No separate app text-size setting is introduced. |
| ACC-010 | The radar MUST expose a named overview with its matching resource count and navigation guidance. Only focused or hovered radar targets need individual accessible nodes; the resource table and filters remain the complete accessible list. This MUST NOT remove visible resources, pointer hit targets, keyboard navigation or inspector activation. See ADR 0045. |

Exact platform/assistive-technology coverage, enlarged-text settings, and minimum supported window dimensions remain to be established during scope reconciliation and the later public-UI review. These confirmed behaviors do not constitute a legal-compliance or platform-certification claim.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| ACC-001, ACC-002, ACC-003 | Use only the keyboard to navigate a resource table, open the inspector, copy a value, and reach the session authentication action. | Each operation is reachable and executable with visible focus and comprehensible navigation order; authentication still requires confirmation. | Planned check; implementation review pending. |
| ACC-004 | Open and close an apply, deletion, or authentication confirmation while its initiating control remains present. | Focus enters the dialog and returns to the initiating control when it closes. | Planned check; implementation review pending. |
| ACC-005, INS-012, INS-013 | Use `Escape` to dismiss a preview or a discard-or-stay prompt while an unapplied YAML draft exists. | No change is applied, the draft is preserved, and a dismissal does not silently complete an action that would discard it. | Planned check; implementation review pending. |
| ACC-006 | Inspect buttons, the health/energy/loading indicator, authentication state, and errors using a supported screen reader. | Their purpose and state are understandable through accessible names or descriptions without requiring visual inspection. | Planned check; implementation review pending. |
| ACC-007, TBL-009 | Inspect statuses and identities without relying on color distinctions. | Their meaning remains available through text or other non-color identification. | Planned check; implementation review pending. |
| ACC-008 | Enable reduced motion and trigger normally animated status or alert presentation. | Non-essential animation is disabled while the relevant status or alert remains understandable. | Planned check; implementation review pending. |
| ACC-009 | Increase text size or reduce the window size and operate tables, Settings, the inspector, and confirmations. | Content and required actions remain reachable through the supported layout and navigation rather than inaccessible clipping. | Planned check; implementation review pending. |
| ACC-010 | Load 1,001 resources, inspect the public accessibility tree, then use Home and End in the radar. | A named grouping reports the complete count; the focused resource remains individually accessible without publishing every map tile. No additional Kubernetes requests are made. | Basic/Fusion regression cases cover overview and first/last targets. The grouping assertion failed in all four cases before the role fix. The packaged Cocoa app also exposed a named 1,842-resource overview against local K3d; Home/End exposed the first/last target and Enter opened the last target in the inspector. This is not a screen-reader certification. |

## Confirmed Performance Acceptance Requirements

These targets were confirmed and tightened on 2026-10-02. On 2026-11-06 the user clarified that our own size and performance figures are guidelines, not identical hard release limits across operating systems and architectures. Numeric target misses MUST remain visible with their measured values and profile, but MUST NOT alone fail CI or block a release. Missing or invalid evidence, functional errors, continuing leaks, coverage gates, security boundaries and actual platform requirements remain separate. Historical reports retain their original verdicts. Decision rationale is owned by [ADR 0014](../adr/0014-separate-ui-performance-budgets-from-infrastructure-latency.md).

| ID | Required observable behavior |
|---|---|
| PER-001 | Cached filtering and sorting SHOULD produce a visible response within 100 ms at the 95th percentile across repeated runs. Cached tab-switch timing is owned by PER-010. |
| PER-002 | Opening an inspector with available cached content SHOULD make that content visible within 50 ms at the 95th percentile across repeated runs. |
| PER-003 | In the agreed reference profile, the first installed-app launch SHOULD become interactive within 1.5 seconds and each repeat launch within 1.0 second, without waiting for cluster connections or login. See ADR 0049. |
| PER-004 | Scrolling and interactions SHOULD avoid reproducible UI stalls longer than 100 ms in the recorded profile. |
| PER-005 | Idle CPU use, with no synchronization in progress, SHOULD average no more than 2 percent of one CPU core. A valid idle measurement MUST cover 60 seconds of nonsync operation. |
| PER-006 | Process resident memory (RSS) SHOULD remain at or below the 310 MB (310,000,000 bytes) reference target for the agreed macOS desktop profile. 250 MB remains the optimization goal. Other OS/architecture profiles MUST record their actual footprint rather than inherit a universal memory ceiling. See ADR 0046. |
| PER-007 | Repeated opening and closing after warm-up MUST NOT cause continuing process-memory growth. |
| PER-008 | UI performance acceptance MUST distinguish local cached presentation from infrastructure response latency. Slow Kubernetes or custom-resource responses MUST NOT be counted as cached-rendering latency or used to prevent immediate cached presentation. |
| PER-009 | Exceeding a UI performance target MUST NOT cause an infrastructure request to be cancelled or impose that target as a request deadline. Dispatched-request handling remains governed by SYN-007. |
| PER-010 | Cached tab switching SHOULD produce a visible response within 50 ms at the 95th percentile across repeated runs. |
| PER-011 | Local UI processing per frame SHOULD take no more than 20 ms at the 95th percentile for discrete filtering, sorting, cached-session tab switches and cached-inspector opening in the agreed reference profile. Scrolling and other frame-work cases retain an 8 ms p95 target. These are profile-specific reference figures, distinct from action-to-visible-content latency and external waiting time. |
| PER-012 | A release download SHOULD aim for 50 MB per platform/architecture, with 80 MB (80,000,000 bytes) as the combined Universal2 Mac Store PKG target. Measurement MUST include all required Qt/runtime dependencies and transparently exclude only separately distributed debug symbols. The approved private Android download is a ZIP containing the complete signed APK, extracted before installation. See ADR 0035 and ADR 0051. |
| PER-013 | The installed release footprint SHOULD aim for 100 MB per platform/architecture, with 200 MB (200,000,000 bytes) as the combined Universal2 Mac Store target. Measurement MUST include provisioning, final signatures and all required runtime dependencies, excluding separately distributed debug symbols. These are optimization guidelines, not OS/architecture-independent installation limits. See ADR 0051. |

The original 200 ms target measured the whole cached-inspector opening interaction, not only painting. Its replacement is the 50 ms p95 action-to-visible-content reference target. Local UI frame work has the separate interaction-specific budget in PER-011 and must not be mislabeled as whole-interaction latency. The 2026-11-06 clarification changes numerical enforcement, not recorded values or sampling. Meaningful regressions still require review. It does not permit hiding dependencies, treating missing frames as slow-but-valid samples, suppressing errors, weakening configured resource/security limits or cancelling requests to fit a budget.

### Measurement Profile And Boundaries

Use a release build on the user's Mac with three sessions containing 5,000 cached resources in total and one visible log view using the configured default 5 MB retention limit. Record hardware, operating system, app version, actual resource composition, and cache state with benchmark evidence; absent measurements must not be replaced with invented figures. The profile describes the target workload, not an assertion that it has already been provisioned.

Measure interaction response from public user action to visible response, not dispatch of a task or a private helper returning. Use repeated runs and the 95th percentile for PER-001, PER-002, and PER-010. Measure PER-011 during real public UI interactions with frame profiling; it is the local processing budget, not the time spent waiting for the next display refresh. Startup is measured to the usable UI, not full cluster synchronization. CPU percentages are normalized to one core; RSS is process resident memory, not only managed allocations. Account for UI/background work separately from external API latency rather than silently omitting local contention.

Other device groups require explicitly recorded performance profiles rather than an unsupported claim that Mac measurements prove equivalent performance everywhere. Package-size targets are guidelines evaluated in the recorded platform/architecture profile, not identical mandatory ceilings. Measurements include every dependency actually needed on that target; moving a required library to a separately downloaded prerequisite must not hide its footprint. Record artifact compression, measurement units, and installed-footprint method with size evidence. A target miss is an advisory, while an invalid or unavailable measurement remains a failure.

Warm-up duration, repeat count, percentile calculation, the operational definition of a reproducible stall, and memory-growth tolerance must be recorded in the repeatable benchmark protocol before claiming a pass. PER-007 concerns continuing growth after warm-up, not a claim that every allocation immediately reduces RSS on close. The CPU idle check excludes active sync but must not hide unintended refresh activity by labeling a busy app idle.

Infrastructure calls may legitimately take longer, including discovery or retrieval of custom resources. These UI budgets neither introduce transport timeouts nor remove independently justified transport failure handling. Authentication suspension and uncertain write-outcome safeguards remain unchanged.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| PER-001 | Repeatedly change filters and sort states in the agreed profile. | Public-action-to-visible-response p95 is at most 100 ms for each interaction class. | 2026-10-09 Cocoa/Metal Release run: filter 43.16 ms, sort 33.02 ms. Scoped pass; see the current [measurement ledger](k3d-test-map.md). |
| PER-002 | Repeatedly open cached inspector content in the agreed profile. | Public-action-to-visible-content p95 is at most 50 ms. | Same run: 34.22 ms. Scoped pass, not all-device clearance. |
| PER-003 | Start the release app while cluster connections or login are delayed. | Settings is interactive within 1.5 seconds on the first launch and within 1.0 second on each of nine repeat launches, without waiting for infrastructure readiness. | [ADR 0049](../adr/0049-separate-first-and-repeat-startup-budgets.md) owns the confirmed split budgets. Historical measurements remain historical. The current package and delayed-authentication case still require their own evidence. |
| PER-004 | Scroll and operate the public UI repeatedly in the agreed profile. | No UI stall longer than 100 ms is reproducible under the recorded protocol. | Planned benchmark; not measured. |
| PER-005 | Observe the app for 60 seconds after settling, without active synchronization. | Mean process CPU is no more than 2 percent of one core. | Same run: 60.001 seconds, 1.62 percent of one core, foreground retained. Scoped pass. Earlier interrupted windows are not accepted idle evidence. |
| PER-006, PER-007 | Warm the agreed workload and repeatedly open and close views while recording process RSS. | Record valid macOS profile measurements against the 310,000,000-byte advisory target and report any miss. Other profiles record their actual footprint. Continuing growth and invalid evidence remain failures under the confirmed 2026-11-06 policy. | Historical runs against earlier 250 and 275 MB gates remain unchanged. The 2026-10-10 Cocoa run passed its 275 MB gate at 261,799,936 bytes. Repeated 2026-10-11 runs of the same 5,000-resource profile measured 286,392,320, 290,832,384 and 286,883,840 bytes in the current build, and 287,522,816 bytes in an older native build on the same Mac; each failed the then-current 275 MB gate while warm growth stayed under 5,000,000 bytes. Current qualification requires fresh valid evidence, not a newly imposed numeric gate. Broader leak/lifecycle evidence remains separate. |
| PER-008, PER-009, SYN-001 | Delay a dispatched Kubernetes custom-resource response beyond the UI budgets while usable cached content exists, then eventually return the response. | Cached presentation remains responsive; the request is not cancelled because of the UI budget and its eventual response is processed in its original context. | Planned check; implementation review pending. |
| PER-010 | Repeatedly switch between cached sessions in the agreed profile. | Public-action-to-visible-response p95 is at most 50 ms. | The earlier Cocoa run measured 49.82 ms. The 2026-10-12 5,000-resource headless software runs measured 49.20 and 52.50 ms after warm-up; the latter fails. Neither headless result replaces foreground Metal evidence, and the 50 ms gate is unchanged. |
| PER-011 | Profile frames while scrolling, switching views, and operating the actual public UI in the agreed profile. | Frame-CPU p95 is at most 20 ms for the four named discrete actions and 8 ms for scrolling and other frame-work cases, with the profiling method and external/display waiting distinguished. | Current public-boundary measurements and remaining gates are tracked in the [test map](k3d-test-map.md). |
| PER-012, PER-013 | Package and install a release for each claimed platform/architecture target, counting required runtime dependencies. | Download is at most 50 MB and installed footprint is at most 100 MB. Only combined Universal2 Mac Store output allows an 80 MB signed PKG and 200 MB installed application. Separately distributed debug symbols are excluded transparently. | 2026-10-12 macOS arm64 private package: ZIP 32,720,920 bytes; installed regular-file logical sum 86,705,157 bytes. Dependency closure, macOS 13 floor and local ad-hoc signature pass for this artifact only; other targets and clean-device use remain open. The later Universal2 exception needs its own final signed-package evidence. |

## Confirmed C++ Rewrite Direction

This direction was requested on 2026-10-02. It changes the intended implementation language, not the already confirmed product behavior. Rationale and unresolved architecture choices are owned by [ADR 0015](../adr/0015-cpp-rewrite-for-performance-and-device-coverage.md).

| ID | Required direction |
|---|---|
| RWT-001 | After completing the specification interview, Podlord MUST be rewritten in C++. This direction does not authorize starting implementation before the remaining architecture and scope decisions are settled. |
| RWT-002 | The rewrite MUST aim for broad device coverage with minimal platform-specific wrappers. Platform families and Qt are confirmed in RWT-004 through RWT-006; exact OS/architecture combinations and the Qt UI approach remain to be established. |
| RWT-003 | The rewrite MUST retain the confirmed product contracts and establish actual public-boundary correctness and performance evidence rather than assume that changing language proves conformance. |
| RWT-004 | The target platform families MUST include macOS, Windows, Linux, Android, and iOS, covering desktop computers, phones, and tablets with the broadest practically supportable device coverage. Exact OS-version and CPU-architecture support MUST be documented and evidenced before release claims. |
| RWT-005 | Podlord MUST be a locally installed application, not a browser application. Its application UI MUST NOT depend on embedded browser rendering, Qt WebEngine, Qt WebView, or Chromium. Opening an external browser for explicitly confirmed authentication remains permitted under ERR-005 and ERR-013. |
| RWT-006 | The replacement application MUST use C++ and Qt Quick with a thin QML presentation layer. Data models, cache, Kubernetes integration, and business logic MUST be owned by C++, not duplicated as a second application implementation in QML. |
| RWT-007 | The distributed application MUST run without an external companion service for core behavior. |
| RWT-008 | Release packages MUST include only the runtime modules, plugins, and resources justified by supported features. Package size MUST be measured per target rather than inferred from the implementation language. |
| RWT-016 | Visual equivalence is part of functional equivalence. Every retained workspace, inspector page and Settings section MUST remain reachable and usable with every shipped theme's dark/light variants. Theme selector and palette tests alone MUST NOT establish this requirement. Review populated screenshots, keyboard operation, readable overflow and responsive layout. |
| RWT-017 | Every native regression or missing required capability MUST be mapped to its owning requirement, fixed and verified at a public boundary before a release claim. |
| RWT-020 | The first complete C++ release MUST include macOS, Windows, Linux, Android, and iOS. A desktop-only package is an intermediate artifact, not the agreed release. Platform-specific omissions require explicit approval and a recorded requirement change; neither implementation difficulty nor a passing desktop suite waives mobile acceptance. |

Linux portable archives target x86_64 and ARM64 with a shared Ubuntu 24.04
build ABI baseline, not distribution-name checks. They bundle Qt and required
application runtimes. Ordinary operating-system, display, font and driver
libraries remain the desktop's responsibility. Each candidate MUST execute
without installed Qt on current Ubuntu and Debian runtime-only environments.
The actual ELF symbol requirements and tested OS versions belong to its package
evidence. Compatibility with an older, untested distribution MUST NOT be inferred
from a successful build. This records the user's delegated Linux compatibility
decision of 2026-11-04 without changing package-size or functional gates.

The Linux SDK may omit ICU. The user accepted short time-zone labels such as
`UTC` on 2026-11-04, provided dates, times, product languages, Unicode and
resource sorting remain correct. Byte-identical long time-zone wording is not
required. This does not authorize unrelated behavior or compatibility changes.

Linux standalone packages use Qt/Desktop Portal file dialogs and FFmpeg without
additional GTK or GStreamer fallback runtimes. File import, audio, themes, X11
and Wayland remain required. The user approved this dependency boundary on
2026-11-04 without changing functional or package-size gates.

Windows standalone packages use the embedded OpenSSL 3 TLS backend, retaining
strict certificate verification and Windows system trust. Explicit Kubernetes
CAs and EC client certificates must work without installed authentication or
TLS tools. The confirmed rationale and test-store safety boundary are recorded
in [ADR 0052](../adr/0052-embedded-windows-tls-backend.md).

Windows package-smoke checks wait for a completed renderer frame and a live
public application window instead of sleeping for a fixed startup interval.
The user approved a 60-second hang watchdog on 2026-11-04. It is not a startup
performance allowance and does not replace or change the performance gates.
Every probe must stop its owned process tree and drain its diagnostic streams.

The C++/Qt application is the maintained product and publication target. All five native platform families are accepted for the first complete release. Platform-specific differences require explicit approval rather than inference. Authentication integration, deployment obligations and migration still require evidence. No browser version or browser backend is in scope.

### Local error notifications on every platform

| ID | Requirement |
|---|---|
| NOT-001 | macOS, Windows, Linux, Android and iOS MUST offer the same global notification setting when the operating system can deliver actionable local notifications. Enabling it MUST request permission where required. A rejected or unavailable permission MUST leave the setting off. |
| NOT-002 | A newly observed error MUST name its error and the newest affected resource, show the count of affected resources, and open that exact resource in its owning inspector when the notification is activated. A notification from a closed context or a previous app process MUST reopen its context before navigating. Switching tabs, scaling a workload or replacing a crashing Pod MUST NOT replay the same incident within its 24-hour deduplication window. The first complete load establishes a silent baseline. |
| NOT-003 | Notification delivery MUST use only locally observed cluster data. Mobile delivery while the app is suspended is subject to operating-system execution limits. It MUST NOT be described as guaranteed background monitoring or as requiring a server for notifications created while Podlord is running. |
| NOT-004 | Each platform's package MUST build with its native notification adapter. Release evidence MUST include permission, denial, delivery, activation and repeated-error behavior on the actual operating system or a representative simulator. A compiler-only result MUST NOT be reported as a successful notification journey. |

The system password store is a separate platform gate. Android uses an app-private
encrypted store with its key in Android Keystore. iOS uses Keychain Services.
Neither mobile platform may silently use the Linux Secret Service path or store
credentials as plaintext.

Every supported target must exercise the applicable public behavior against this specification and its platform capability matrix. A preserved artifact alone is not reproducible evidence: record its toolchain, dependencies and build/run commands.

Test cleanup is mandatory on success, failure, interruption, and partial setup. Stop and remove task-owned ephemeral containers and other temporary resources without pruning unrelated resources; retain at most the latest task-owned test image where needed. Coverage gates are 95 percent lines and 85 percent branches overall, with at least 90 percent branch coverage for newly introduced native logic. The current AWS/OIDC implementation is gated per owning source file. Hierarchical Radar/Map logic has an explicit 90-percent aggregate branch gate across RadarIsland synchronization, layout, painting and text-color updates, Workspace view selection, and their local functions. All five owners must be present in the report. Future new logic must be added to an equally explicit gate. Percentage gates do not replace behavioral parity evidence.

### What Must Be Closed Before Native Release?

RWT-016/017 record the visual/functional completion contract requested on
2026-10-03. The populated desktop comparison exposed omissions below; none is
an approved scope reduction. The capability inventory owns legacy routes; the
[test map](k3d-test-map.md)
owns captures, build identities, executed outcomes and remaining verification.

| Required completion | Owning contract/capability | Acceptance boundary |
| --- | --- | --- |
| Tables: semantic sorting, saved hide/reorder/pin/width controls, full-value access and stable refresh | TBL-001 through TBL-012; LEG-015 | Operate each applicable table, restart its layout, refresh while reading and copy without opening the inspector. |
| Filters, presets, searches and per-session state | FLT-001 through FLT-010, STR-003/004; LEG-012 through LEG-014 | Exercise retained filter operators on populated cache; switch/restart sessions without leaking filters or selection. |
| Radar selection, pointer/keyboard navigation, pan/zoom/reset and filtered membership | FLT-003 through FLT-010, ACC; LEG-025/026 | Table/radar/counts agree beyond viewport size, including no matches; navigate cached identities. Retained effects require reduced-motion and hidden-work checks. |
| Structured inspector, readable YAML/values/logs, Events, Links and history | INS, SEC, LOG, ACC; LEG-017/020/021/022 | Real long content, nonempty relations and Events; preserve reading position, fresh-only editing and Secret masking. |
| Events workspace and event-to-resource navigation | INS, TBL, FLT; LEG-016 | Show real Events and navigate actual targets without guessing a replacement resource by name. |
| Confirmed operational actions and live session-owned port-forwards | ACT, SES-020 through SES-025, ERR; LEG-019/023 | Actual writes/traffic, failures/uncertain outcomes, tab/window close and independent port release. Empty Ports screenshots are insufficient. |
| CPU/memory/storage usage and reference visualization | MET-001 through MET-011; LEG-024 | Real source values and labeled markers; missing/stale/incomplete usage and recommendations are not invented. |
| Alerts, sounds and mute | ALT-001/002 below, FLT-009, ACC-008; LEG-027 through LEG-030 | CRUD, matcher evaluation, real local playback, no tab-switch replay, reduced motion and hidden-work ownership. |
| Appearance, synchronization, Alerts, Diagnostics, Graphics, Privacy, Sources, Workspace and About Settings | STR-008/009, SYN-011, RWT-016; LEG-031 through LEG-035 | Operate each retained section with populated data in every theme; validation, failed saves and restart preserve valid values. |
| Source/session management, import channels, windows and restoration | SES, STR; LEG-001 through LEG-010/032 | Public workflows, changed snapshots, independent windows, lifecycle and restart; no silent interactive login. |
| Localization, command palette, shortcuts, update checking and links | ACC, STR, ERR; LEG-033 through LEG-037 | Retained routes/options, language fallback, safe commands, failure states and deliberate external actions. |
| Cache/request lifecycle, performance, migration/rollback, packaging and device coverage | SYN, ERR, PER, RWT-004 through RWT-008, RWT-016, RWT-017 | Public-boundary measurements, enforced coverage gates, clean-device install/run and OS/architecture/license/signing evidence per claimed target. |

All 19 themes and their dark/light variants remain required. Theme intensity
was explicitly removed on 2026-10-08, as recorded in ADR 0024. The retained themes
are not replaced by a new visual direction. Kubernetes operation must not
be disguised as a `kubectl` wrapper. Test tools are not shipped prerequisites.
Mobile support is not established by a macOS build or toolkit support. Graph
is the approved complete removal, not a native workspace or retained dead code.

### Which Resources Do Alert Rules Evaluate?

Confirmed on 2026-10-03 in supplementary question 1/3:

- **ALT-001:** Alert rules MUST evaluate all available resources in their owning
  session's configured synchronization scope, independently of presentation
  filters. Applying or clearing a table/radar filter MUST NOT suppress an alarm.
- **ALT-002:** Filtered radar/table presentation remains governed by FLT-003.
  Whole-session alert evaluation MUST NOT insert nonmatching resources into that
  presentation, leak alarms across sessions or replay known alarms on tab switch.

Acceptance: create matching healthy/problem resources in one session, filter
the problem resource out, and change its state through normal synchronization.
Its rule still evaluates and reports an alarm; table/radar/counts retain only
filter matches. Switching sessions does not replay the existing notification.
Rule operators, defaults, sound attribution and remaining alert semantics must
still be reconciled with LEG-027 through LEG-030 before their implementation.

### Acceptance And Evidence

| Requirement | Public scenario | Expected result | Evidence status |
|---|---|---|---|
| RWT-003, RWT-004 | Build, install, and exercise the agreed public workflows on each claimed OS/architecture target. | Release claims match tested platform support and confirmed behavior; unverified targets are not presented as supported. | Required for each release. |
| RWT-005, RWT-007 | Install and run a replacement release artifact on a clean supported device. | The local UI works without embedded browser rendering or an external companion service. Explicitly confirmed external authentication remains available where supported. | Required for each release. |
| RWT-008, PER-012, PER-013 | Inspect and measure release artifacts per target. | Only necessary runtime dependencies are included; actual download and installed sizes satisfy the confirmed per-target limits. | Required for each release package. |

## Safety Model

### Inspector History Migration Evidence

The native inspector now provides session-local Back/Forward controls, native
keyboard bindings, a 32-visit bound, consecutive deduplication and a retained forward branch. Navigation uses current collection-cache
membership independently of display filters; old detail-only entries are not
treated as current resources. The existing YAML discard decision binds the
exact target, and fresh reads remain subject to the confirmed request/auth rules.
See [ADR 0013](../adr/0013-keyboard-and-accessible-desktop-interaction.md#how-does-inspector-history-preserve-its-target)
and the inspector-history entry in the test map. This records a scoped migration
increment, not complete Inspector, accessibility or release parity.

- Never silently acts on a different session than the visible one.
- Never depends on the user's current shell kube context.
- Does not mutate original kubeconfig files during import.
- Stores kubeconfig copies as app-managed snapshots.
- Applies the confirmed Secret presentation requirements above.
- Uses the confirmed deletion safeguards above for supported resource deletion operations; other destructive actions still require explicit user actions.
- Keeps diagnostics useful without dumping sensitive kubeconfig content.

## Audit Trail: What Happens And Why

| Action | What Podlord Does | Why |
|---|---|---|
| Import kubeconfig | Validates, snapshots, hashes, deduplicates, creates sessions | Stable app-owned sources without changing user files |
| Source file changes | An explicit import creates a new snapshot and reconnects matching open tabs | Keep old bytes for history without using old credentials after reimport |
| Select session | Restores cached rows, filters, radar state, and open tab state | Fast context switching without losing work |
| Refresh data | Queues Kubernetes API calls with pacing, TTL, and backoff | Avoid API spam while keeping data current |
| Display resources | Reads from cache and applies local filters immediately | UI stays responsive during sync |
| Open resource | Shows cached detail first, then requests fresh detail if needed | Immediate feedback with better accuracy shortly after |
| Open logs | Fetches logs only for log-capable resources and active log views | Avoid hidden background work |
| Port forward | Uses native Kubernetes port-forward stream handling | Cross-platform behavior without `kubectl` dependency |
| Trigger alert | Matches resource state, applies color/animation/sound/zoom rules | Make important changes visible without manual scanning |
| Switch tabs | Preserves alert state per session and avoids replaying old alerts | Context switches should not create false activity |
| Show diagnostics | Records request status, timing, queue state, cache size, and memory | Explain what the app is doing when users need proof |

## Non-Goals

- Not a namespace tree browser.
- Not a shell wrapper.
- Not a Grafana clone.
- Not a Helm or GitOps manager yet.
- Not a multi-user control plane.

## Product Principle

Podlord should make the operator feel:

- I know which cluster I am touching.
- I know what changed.
- I know what is unhealthy.
- I know what data is cached or loading.
- I can act faster without becoming more dangerous.

### Local YAML bounds and user-entered Secret values

- **INS-029:** Settings provides a positive whole-number MiB limit for local YAML documents, expanded JSON and prepared patches, default **3 MiB**. Oversized input fails explicitly before dispatch. This limit does not authorize cancellation of requests already sent.
- **SEC-009:** Secret values explicitly entered by the user may be visible in the local YAML draft. Secret values in YAML loaded from Kubernetes, all comparisons and all diff previews remain masked. Fresh YAML shown after successful Apply is masked again. Unchanged masked values retain their original bytes; a new placeholder without an original value is rejected. Explicit individual reveal/copy in the values surface remains governed by the existing Secret rules.

Secret `stringData` follows the [Kubernetes API contract](https://kubernetes.io/docs/reference/kubernetes-api/core/secret-v1/): UTF-8 values override matching `data` keys and are written in canonical base64 form. Read-back verifies the canonical values without requiring the write-only `stringData` field to be returned.

### How Are Event API Aliases Presented?

- **RWT-018**: Core `v1/Event` and `events.k8s.io/v1/Event` representations with the same Event UID, namespace and name represent one resource in the session presentation. Prefer the modern representation when both are cached; retain the core representation when it is the only available one. Preserve each API path in the authoritative cache for explicit detail access. Different Event UIDs remain distinct, even when they concern the same resource. Tables, radar, related Events and session-wide alarm evaluation consume the same canonical resource projection.

- **RWT-019**: Passive synchronization must not move workspace navigation, filters or resource content when the loading indicator appears or disappears. Keep the indicator's layout allocation stable and disable indeterminate animation when there is no work. A loading state is not permission to change the user's click target.

Event normalization reads `series.lastObservedTime`, then the API's last-timestamp compatibility field, then `eventTime`, then its first-timestamp compatibility field. Empty or null fields do not suppress a later available timestamp. This covers modern Event representations produced from older Core Events; see the [Kubernetes Event API](https://kubernetes.io/docs/reference/kubernetes-api/events/event-v1/).

## Which table and release requirements have executable evidence?

As of 2026-10-03, TBL-004 through TBL-007 have scoped native implementation and
public-entrypoint evidence for the Resources and Events tables: show/hide, pin,
order, width, reset, independent persisted layouts, atomic asynchronous Save and
explicit conflict/validation/lock errors. This is partial fulfillment of the
all-table requirements, not completion of those requirements across the product.
The persisted schema uses each real table model's stable header IDs. At least one
column remains visible; a pinned column must also be visible. Invalid or newer
stored documents are reported and preserved rather than silently overwritten.

The [test map](k3d-test-map.md)
records the exact public scenarios, failures, remaining gaps, complete-suite run,
coverage gate and packaged-binary screenshot identities. All 19 themes have
scoped dark/light screenshots for Resources, Events and both column dialogs;
that evidence does not waive all-view, all-intensity, accessibility, function or
platform requirements. CLI catalog timings are not UI-rendering measurements.

The release definition is unchanged. A passing test count does not satisfy the
90% branch gate, package size, full capability parity, mobile authentication,
platform/device verification, licensing or distribution/signing requirements.
The earlier Homebrew-based macOS package exceeded the 100,000,000-byte limit.
The 2026-10-06 portable startup-import candidate measures 80,742,424 installed
regular-file bytes and 31,322,650 ZIP bytes; its identity and scoped evidence are
recorded in the test map. All nineteen themes remain present. This size result
does not close signing, runtime-license/source delivery, clean-device or mobile
distribution gates. ALT-001/ALT-002 still require alarm evaluation over the entire
session cache independently of display filters; table/theme evidence alone does
not establish that behavior.

Source-import success information is available when Sources is expanded or an
empty workspace needs onboarding; it does not permanently occupy an active
collapsed workspace. Per-file import failures remain visible with their details
action even when Sources is collapsed. A direct invalid-path failure remains a
direct error, not a fabricated per-file import report. This is scoped evidence for
the disclosure behavior in ADR 0026, not completion of all Sources settings.

### Which Native Radar Animation And Hover Lifecycles Are Established?

Radar presentation uses the existing filtered session snapshot. Its kind glyph,
selection, status color and alarm membership are unchanged by presentation
suspension. A delegate outside the viewport must stop
its local blink, pulse and sweep work; returning it to the viewport resumes an
applicable effect. Static outline and no-animation modes must not schedule
continuing frames. Sweep runs only while its own effect is visible, not merely
while the containing resource item exists. Reduced-motion handling remains in
the same presentation owner; background alarm evaluation still covers the whole
session under ALT-001.

The shared external Radar details reader reuses the inspector/dashboard metric gauge.
As confirmed on 2026-11-04, Radar omits a metric section entirely when neither an
observed value nor a configured reference or configuration error exists. Missing
usage, requests, limits and capacity MUST NOT produce `Unavailable`, `not set`,
empty bars or explanatory missing-measurement paragraphs. Genuine observed and
configured zero values remain visible. Present request/limit/capacity markers,
denominator labels, invalid/incomplete references and stale annotations remain.
Reference-only bars MUST NOT expose a fabricated observed zero to screen readers.
Measurement source/time/window appear only for observed values and only where
those metadata exist. Inspector and Dashboard retain their detailed presentation.
Long usage labels wrap within the available width; the bar occupies its own
flexible row instead of competing with labels. Gauges exist only while cached
details are shown and have actual content.
Placement and dismissal follow the fixed external reader contract above,
including the confirmed short-landscape exception. The reader MUST NOT cover
the map, zoom, reset or workspace actions. Its cached details stay available
while the user hovers or focuses the scroll surface. Existing context,
filtering and hidden-surface dismissal rules remain in force.
When its full content exceeds the reader, a native vertical scroll surface
retains all cached details instead of truncating them or covering other controls.
Hover, focus, scrolling and painting do not request measurements. An absent
storage usage value remains unknown, not zero, and has no Radar placeholder.
Configured references are not presented
as recommendations; MET-010 and MET-011 still require a substantiated source for
any recommendation marker.

Public regression and real local Kubernetes evidence, including its boundary and
remaining parity/performance gaps, are owned by the existing
[test map](k3d-test-map.md). This establishes the described presentation increment,
not spatial Radar parity, all-theme comparison or release readiness.

### Which Boundary Establishes Automatic Log Cadence?

LOG-009 measures automatic cycle admission at the local request scheduler, using
its existing monotonic clock and unchanged 3,000 ms guard. Public `requestStarted`
metadata exposes originating session, canonical API path and that timestamp, not
query parameters, authorization or payload. This event does not fetch, persist or
retry anything. Server ingress may have different transport/event-loop delays;
it is not the scheduler clock. The public log scenario still verifies real HTTP
requests and visible retained contents. This is diagnostic-boundary clarification,
not authorization for faster polling or a claim of a complete request-audit UI.
Rationale is owned by [ADR 0029](../adr/0029-measure-request-cadence-at-local-admission.md).

An unavailable quantity must not inherit a timestamp/window from another observed
quantity on the same resource. A genuine observed zero retains its own measurement
metadata. This is owned by the common metric formatter, so Radar, Inspector and
Dashboard use the same distinction between configured references and observed
measurements. The gauge's configuration-source caption describes references;
measurement-provider parity remains separate from that caption.

### Which Native Resource Deletion Boundary Is Established?

Native single-resource deletion implements ACT-001, ACT-003 through ACT-010 at
the inspector. The confirmation freezes cluster, session, namespace or explicit
cluster scope, API kind/name and UID. Cancel is initially focused; no name typing
is required. Discovery must advertise `delete`, and a listed UID is required.
Server RBAC remains authoritative. An active local YAML draft disables deletion.

A confirmed ordinary DELETE carries a UID precondition. It neither force-deletes
nor changes grace periods, propagation defaults or finalizers. Selection changes
cancel unsent confirmation; navigation cancels a queued deletion. A dispatched
deletion and its read-back finish in their originating scope, including after
inspector or session-tab closure. No request is automatically replayed.

Acknowledgement, observed absence, continued presence, termination, replacement
UID and unavailable observation are separate results. Lost or malformed replies
and server failures remain explicitly uncertain even if absence is later observed.
A read failure blocks another deletion until a successful current-target read;
changing inspected resources cannot erase this guard. Retrying is an explicit
new confirmation, not a retry button that reuses old authorization.

Confirmed absence removes older retained generations at the exact originating
path, using the observation's monotonic request-admission time. It must not
resurrect a still-older same-name row or erase newer observations or other paths.
Render and hover paths remain cache-only; deletion and read-back are explicit
operational actions. The existing request queue owns priority, rate control, TLS,
manual authentication recovery and cleanup.

Multi-resource selection/deletion (ACT-002) remains an open native capability.
This boundary is not a claim of complete action, inspector or release parity.
Evidence and outstanding gates remain in the existing Kubernetes test map.

## How do native source dialogs preserve file identity?

File/folder dialog results cross the source-import boundary as file URLs, without
presentation-side prefix stripping or percent decoding. The source owner converts
them once to local filesystem paths. The resulting snapshot identity, import
report, authentication behavior and ownership rules are identical to importing
that path directly. Invalid URL metadata must fail explicitly instead of silently
selecting another file. Focused macOS CLI and visible-UI evidence is recorded in
[the test map](k3d-test-map.md);
OS-native chooser interaction and actual additional-platform proof remain open.
Desktop folder selection and drag/drop use this same import path. The selected folder
is level zero. Files through eight nested folder levels are considered. Deeper
folders are skipped with one reported issue. The scan skips unrelated files by
content, including when they share a common kubeconfig filename extension.
Conflicting context names across files in one import batch are reviewed together
before any source is saved. Each match shows its source and server. An Update
keeps the selected target's display name and open tabs. An Add gives the new
context a distinct label. Repeated current file content is a no-op.

## What is required of the shared native application shell?

Confirmed direction: match the existing application layout first, then complete
functions in individually evidenced increments. Layout alone does not close a
capability or release gate. [ADR 0033](../adr/0033-native-reference-shell-and-cache-summary.md)
records presentation ownership and non-duplicated cache summary semantics.

| ID | Observable requirement |
| --- | --- |
| SHL-001 | Primary navigation starts with Map. Resources, Events and Connections are shown only after a context is opened. Settings remains available without a context. Alerts belong to Settings; usage details open from header cards. No separate Radar workspace or dead navigation route remains. |
| SHL-002 | Wide windows retain one right-hand Radar/filter sidebar while changing the central workspace. Narrow windows expose that same surface through an accessible drawer, without duplicating camera or filter ownership. |
| SHL-003 | CPU, Memory, Storage, Pods and Nodes summarize the filtered cached snapshot. Header cards omit missing observed measurements and zero Pod/Node counts. Genuine observed zero usage remains visible and capacity never substitutes for usage. Node/Pod and claim/volume quantities are not double-counted. Measurement time and partial coverage remain disclosed in accessible details, without routine staleness suffixes or explanatory text walls. Refresh failures appear as errors while retaining observed values. Distinct symbols identify metric types while full names remain accessible. Cards have equal widths measured from their values and current font, display values and units without truncation on one line, remain right-aligned, and move to the existing workspace menu when the header cannot fit them. Detailed metric views retain their explicit missing-data presentation. |
| SHL-004 | Source/session controls, explicit authentication, table controls and the resource inspector retain their real producers and existing safeguards. Navigation, hover, scroll and painting do not perform Kubernetes requests. |
| SHL-005 | Missing functions are explicitly disabled and explained, not simulated. Settings navigation remains reachable when the inspector narrows the central pane. |
| SHL-006 | Ports lists only forwards owned by the active session. Search and copying are cache-only. Inspect targets the owned resource; Stop releases the selected forward. Unknown/inactive tokens cannot overwrite the clipboard. Closing the owner still stops its forwards. |
| SHL-007 | The inspector MUST dock below the primary workspace in sufficiently large windows, preserving its available column width and the right-hand Radar/filter sidebar. Its docked height MUST be adjustable through a native split handle. As approved on 2026-10-27, windows below the existing 600-logical-pixel compact breakpoint and compact landscape windows temporarily give the primary workspace area to the open inspector. Closing it MUST restore the table, retained query and session without resetting cached filters or requesting resources. Resizing between compact and docked layouts MUST preserve the selected resource, draft and Radar pose. Unsaved drafts retain the existing stay/discard confirmation before closing. Narrow windows MUST retain reachable inspector actions through wrapping controls. Moving the dock MUST NOT change authentication, Secret masking, fresh-only YAML editing, write confirmation or port-forward ownership. |
| SHL-008 | Resource, Event and Port search fields are revealed on demand. Closing search or pressing Escape retains the cached query and its results; the search toggle indicates a retained active query. Hidden search fields MUST release input focus. Queued focus work MUST NOT reactivate a search field after it closes. Queries remain independent across workspaces and sessions. |
| SHL-009 | Routine synchronization remains automatic. Redundant global Refresh and Commands entries are not shown. Existing command shortcuts remain available. Filter reset, retained camera controls and table tools use vector icons with accessible names, visible focus and tooltips. Authentication and real error recovery remain explicit and reachable. |
| SHL-010 | The shell footer is one fixed-height line; long names/statuses elide rather than wrapping or increasing height. It is hidden below 600 logical pixels in either dimension to prioritize functional content. At 320/390 logical pixels primary icon actions have at least 44-by-44 touch targets and overflow menu rows retain at least 44-pixel height. The same Radar stays above a scrollable filter surface in the narrow drawer. Phone-sized Qt rendering does not establish an iOS/Android release. |
| SHL-011 | The tab strip exposes a quick file-open action and an anchored dropdown for usage-ranked saved sessions and imported contexts. File acceptance depends on kubeconfig content, not a suffix. Invalid, missing and unreadable files do not import or change the selected session, cache, filters or notices. Valid import never implicitly activates a context, executes a credential command or opens authentication. Profile/write failures remain visible. Session/context selection retains the existing draft-discard and authentication safeguards. |
| SHL-012 | Compact landscape windows (at least 600 logical pixels wide and less than 600 high) retain the shared single-line icon navigation, with 44-pixel targets. The former separate left-hand navigation rail is superseded by the confirmed automatic workspace-menu overflow. The small Radar is automatically hidden and closed filters occupy only the narrow filter icon rail. Filters can be expanded without clearing active filters; the full Map remains available. Returning to a larger layout restores the same Radar and its camera without extra synchronization or a new renderer. Rotation and disclosure preserve session, query, cache and Radar pose without issuing requests. Portrait retains the drawer; no orientation lock or second UI is introduced. Header metrics follow SHL-003. With search and a validation error visible, at least one complete resource row remains operable above the horizontal scrollbar. Android input keeps the app visible instead of replacing it with a fullscreen keyboard editor. The normal system keyboard remains available. Automatic small-Radar hiding and the collapsed filter rail remain unchanged. |
| SHL-014 | Primary shell navigation MUST remain one row at every supported size. Icon actions which no longer fit MUST move into the existing hamburger menu, using the same actions, enabled state and selected indication. Activating the already selected workspace MUST NOT clear its selected indication, either in the toolbar or overflow menu. Resizing MUST restore fitting icons automatically, without resetting the session, filters, camera or draft or issuing requests. Tooltip and accessibility labels MUST retain the full action names. Navigation and metric overflow MUST NOT create a second row or duplicate action behavior. Confirmed on 2026-11-08. |
| SHL-013 | The single-line footer shows visible/cached resource counts and admitted API requests in the preceding minute for the selected session. It does not show a "Synced" age. The session Map labels and counts all filter matches against the cache total, independently of table pagination. Table and other workspace counts remain unchanged. Enqueued requests and rejected local operations are not counted. Errors remain visible separately, with full accessible text and a tooltip. Footer rendering does not schedule transport. |

Normal empty, loading and connection feedback uses user-facing resource/context terms rather than cache, snapshot or queue implementation details. Routine successful imports produce no log-style notice. An import with failed inputs retains a concise warning and reachable failure details. An unavailable metric remains omitted in the compact summary.

Map and Radar empty feedback distinguishes no available resources from available resources with no filter matches. Filter-reset guidance requires cached resources to exist. Existing loading and connection errors remain separate. This correction reads the existing snapshot counts without adding requests, timers or another cache.

With an on-screen keyboard and insufficient landscape height, SHL-012 prioritizes
the focused input or container shell and its connection status. Passive health
and information bars, navigation/session tabs and extra terminal controls may hide
temporarily. Dismissing the keyboard restores them without changing the session,
query, draft, Radar pose or existing terminal connection. The shared Qt layout
reserves the reported docked keyboard rectangle and respects system safe areas.
Android must not additionally pan the window. Hardware-keyboard operation keeps
the normal controls. This behavior was confirmed on 2026-10-28.

The current implementation does not establish complete mobile layouts, complete
Settings or all-theme visual equivalence. Existing broad portability and release
gates remain unchanged. Matching every pixel is not a reason to reintroduce
incorrect unknown-as-zero or duplicated cluster usage calculations.

### How Does Loading Affect Health, Activity And Alerts?

The initial session sync establishes a silent baseline. Loading does not produce
new-resource effects, sounds or automatic alarm focus. Once loading finishes,
existing problems are shown with their normal severity, without announcing the
initial population. Subsequent additions and changes may trigger the enabled
rules. Partial cached resources remain usable while collections arrive.

| ID | Requirement |
| --- | --- |
| LOAD-001 | Collection loading MUST suppress alert effects, notification sounds and automatic alarm focus. The first completed sync MUST establish a silent baseline rather than classify the initial population as new. |
| LOAD-002 | The health strip MUST fill from bottom to top only during a session's initial collection load, monotonically until admitted collection work and its discovery/pagination follow-ups have completed. After that baseline it MUST retain full height through passive sync, explicit refresh, cached reopen and authentication retry; only cached health proportions adjust. An uninitialized session or its incomplete/failed authentication MUST NOT claim completion. Authentication/loading status remains separately visible; retained full height is not proof that a later login succeeded. |
| LOAD-003 | Health segments MUST be ordered critical red at the top, warning yellow below it, and healthy green at the bottom. Their proportions use the complete session cache, independent of presentation filters. Unknown health before resources arrive MUST be neutral, not fabricated green health. |
| LOAD-004 | Independent reads MAY overlap within four active slots. Admission MUST retain the global minimum start spacing. The configured hard limit and Retry-After apply per context. Writes and port-forward handshakes remain exclusive; dispatched work is never interrupted to prioritize another request. |
| FLT-014 | Problems and Activity MUST be mutually exclusive and combine with search and field expressions. Switching modes and resetting MUST operate entirely on the session cache and update table, radar and counts together. |
| FLT-015 | Activity MUST follow the reference statuses and recent change/creation semantics (15 minutes). Events use five minutes for normal/success activity and thirty minutes for warnings; future, Observed and Historical events are not activity. |
| FLT-016 | Named resource filter presets MUST be shared within the profile, while applying a preset affects only the active session. Save/overwrite, load, rename and delete MUST be reachable controls. The protected default is accessed through reset and cannot be changed, renamed or deleted. Presets load automatically from the profile. |
| FLT-017 | Presets and per-session mode state MUST survive restart. Atomic private persistence MUST detect conflicting writers and retain malformed/newer documents instead of replacing them with defaults. |

Native presets capture search, implemented field expressions and Problems/Activity,
not table sort or radar camera. Session views version 5 preserve older supported
documents on read and upgrade only when a view actually changes. The sidebar
does not import or export saved-filter files.

### How Must Saved-Filter Compatibility Behave?

- FLT-018: The private profile is the only preset source. Supported older records MUST be read automatically without rewriting their bytes.
- FLT-019: Malformed fields, conflicting modes, unsupported fields and case-insensitive name collisions MUST fail without partial replacement.
- FLT-020: Loading and saving MUST use the existing asynchronous preset owner. Failure MUST preserve existing presets and report an error without exposing document contents. Applying a preset MUST NOT initiate Kubernetes requests.

The sidebar has no saved-filter file import or export. Compatibility and rollback
are owned by ADR 0031.

### How Must The Values Inspector Apply The Shared Table Contract?

- VAL-TBL-001: Values MUST provide Key, Encoding, Value, Copy and Reveal columns. Key, Encoding and displayed Value MUST cycle ASC/DESC/NONE. Copy and Reveal are action columns, not sortable controls.
- VAL-TBL-002: KEY and VALUE MUST remain direct copy actions; encoded values MUST also offer RAW and DEC. Invalid decoding MUST leave the clipboard unchanged and show an explicit error. Secret access and reveal rules remain authoritative for every representation.
- VAL-TBL-003: Sorting, table Find and overflow presentation MUST read the masked displayed projection. Concealed Secret values MUST NOT become searchable or appear in tooltips. Layout and sort persistence MUST NOT contain resource values.
- VAL-TBL-004: Values MUST reuse hide, reorder, pin, width, keyboard copy and full-value access under TBL-004 through TBL-012. Refresh in the same inspector scope MUST preserve reading position. Changing scope MUST dismiss stale menus and overflow presentation.

## How Must Filtered Radar Terrain And Native Settings Match The Reference?

- RAD-FLT-01: A view filter preserves the complete cached island. Nonmatching resources remain dim grey at the same world coordinates; removed resources disappear. Only matching resources have delegates, tooltips, selection, inspector actions, alert animation and automatic focus.
- RAD-FLT-02: Filtering does not change pan, zoom or deterministic layout and does not cause transport. Dim terrain is drawn from cached, viewport-bucketed geometry rather than allocating delegates for every excluded resource.
- UI-TBL-01: New resource layouts follow Status, Kind, Name, Namespace, Cluster, CPU, Memory, Storage, Age, Ready, Restarts, Node, Image and Owner. Issue remains an optional hidden column. Reference-sized columns, flat glyph headers, compact rows and deterministic identity text replace uniform-width columns and color strips. CPU, Memory and Storage display reuse the existing compact metric formatter without changing numeric sort/filter semantics, full-value copy or qualifiers. Saved layouts retain their ordering, widths, visibility and pins. Reset uses the same authoritative defaults as initial load.
- UI-TBL-03: Resource tables retain the same desktop default column order at every window width, including below 600 logical pixels. There is no automatic Name-first rearrangement. Custom ordering, widths, visibility and pins remain unchanged. Resizing must not save a layout, trigger sign-in or request Kubernetes data. This decision supersedes the earlier narrow-window Name-first approval on 2026-10-27.
- UI-SET-01: Settings retain the reference section order: Alerts, Appearance, Diagnostics, Graphics, Privacy, Sources, Sync, Workspace, About. Existing native appearance, water, reduced-motion, synchronization, retention, YAML-limit, source-import and column-layout capabilities are directly accessible. Narrow windows stack setting labels above controls.
- UI-SET-02: Diagnostics capture an explicit stable snapshot on opening or Refresh. There are no Settings refresh timers. Request audit derives live queued/running entries from the scheduler and retains at most 200 completed request metadata records in memory. It is session-scoped and excludes credentials, headers, response bodies and query parameters.
- UI-SET-03: Appearance, Graphics, Sync and Privacy edit their existing settings directly. There are no duplicate Appearance or synchronization dialogs, routes or hidden selector states. Theme, variant, water, reduced motion, request policy, retained logs and YAML limits keep the existing atomic persistence and validation owner. Leaving unchanged settings does not save; failures retain the accepted configuration and show an error. Native slider keyboard tests use supported arrow-key interaction.
- FLT-PROB-01: StatefulSet readiness deficits, failed Jobs and terminating Pods must appear in Problems; ready StatefulSets, successful Jobs and transient starting Pods do not. Filtering remains cache-only. Raw counts from different synchronization times and resource catalogs are not parity evidence.

Implementation boundary: these requirements do not declare complete Settings capability parity. Native source/context rename and removal, diagnostic table tools, and About update/support links have implementations and scoped public tests. The current paired Settings captures cover normal populated states, not all dialogs, failures, persistence or localization. The source-only inspector, owned-copy YAML editor and User column are confirmed for native implementation under UI-SRC below. Optional workspace restoration and native multiwindow placement have scoped public checks; complete installed-app restart/reference comparison remains open. The reference uses a fixed resource-kind catalog, while native discovery also lists additional Kubernetes kinds; their total counts are therefore not required to be identical.

### Sources Inspector And Immutable Editing

Confirmed on 2026-11-02. The existing source-import and immutable-snapshot
contracts remain authoritative. This is distinct from editing Kubernetes resource
YAML and its configurable patch limit.

| ID | Required behavior |
| --- | --- |
| UI-SRC-01 | Sources includes the canonical kubeconfig user-entry name in a sortable, copyable User column. This metadata never substitutes a token, password or private key. Existing saved column layouts migrate without losing their order, widths, visibility or pins. |
| UI-SRC-02 | Activating a Sources row opens its source-only inspector, not a context connection. Overview and YAML use the existing inspector area, including the confirmed narrow-window takeover. Viewing, editing and applying a source do not activate sessions, contact clusters or initiate authentication. |
| UI-SRC-03 | YAML comes only from the validated app-owned snapshot for the inspected context. Reads run outside the UI thread. Missing, damaged, symlinked, removed or unrelated copies fail explicitly, without falling back to an original file. UI getters read cached editor state only. |
| UI-SRC-04 | Source YAML is initially read-only. Explicit Edit becomes available only after the owned copy loads successfully. The local draft uses the existing Stay/Discard protection for close and navigation. Raw kubeconfig contents are confined to this explicitly selected editor, not table metadata, error messages or logs. |
| UI-SRC-05 | Apply validates and imports edited YAML with its existing owned origin, including supported mobile document origins. Changed content creates a new immutable snapshot. Identical content retains snapshot and context identities without changing import recency. Original files and prior snapshot contents remain unchanged. Matching open tabs reconnect with the new configuration through the existing authentication flow. |
| UI-SRC-06 | Rejected Apply preserves the local draft and presents a safe error. Discard returns to the valid owned baseline and permits editing again. A failed baseline read never permits editing. Existing source-import size and UTF-8 validation remain enforced. |
| UI-SRC-07 | Confirmed removal cannot discard another window's open source editor. While removal is in flight, the same context cannot enter editing elsewhere. Successful removal clears matching inspectors. Closing clears the editor buffers, and a late read completion cannot reopen the inspector. Removing a source still requires the existing explicit context/session cascade confirmation. Applying an edit never performs that cascade. |
| UI-SRC-08 | While editing Source YAML with the on-screen keyboard and less than 480 logical pixels of usable height, the existing input-priority layout also applies in portrait. It temporarily hides headers, tabs and toolbars without changing the draft, session or connection. Dismissing the keyboard restores those controls. This reuses the shared layout behavior, not a separate portrait editor. Other inspectors retain their existing landscape rule. Confirmed on 2026-11-03. |

UI-TBL-02: Status text follows reference semantics with the selected theme's healthy, warning, critical or unknown color. Event types in both the Events workspace and the resource inspector follow the same semantic mapping: Normal is healthy, Warning is warning, unrecognized nonempty types are unknown, and missing types use ordinary text. Kind, namespace, cluster, node and image retain deterministic identity colors. Status and Event types must not be assigned an identity-hash color.

## How Are Cluster Islands And Resource Map Views Deterministic?

- RAD-DET-01: Given the same immutable resource projection and imported context identity, native world coordinates and terrain colors MUST be deterministic across independently created sessions and tabs. The seed MUST use the existing immutable context ID, not a session ID, tab ID or local display alias. Topology inputs remain cluster, namespace scope, kind, name, owner and Kubernetes UID. Separated cluster islands and namespace districts replace exact historical world-coordinate equality. Districts retain identity-seeded resource branches rather than invented land. Their actual resources MUST form recognizable silhouettes, not one shared round template differentiated only by colors or labels. Stable coastline guidance and resource families determine the occupied outline. Time, health, metrics, theme and presentation order MUST NOT reseed that outline. Cameras, filters and selection remain session-owned. All discovered resource kinds participate in the same geometry.
- RAD-DET-02: Cluster islands MUST have nonoverlapping bounds and visible water separation, with recognizable, nonoverlapping namespace districts grouped within each cluster. As clarified on 2026-10-28, artificial connector strokes MUST NOT join districts or imply Kubernetes relationships. Cluster-scoped resources, including Nodes and PersistentVolumes, MUST occupy a separate cluster-resource district, not a synthetic Namespace. Placement retains the seven-unit lattice, kind terrain palette and stable identity seed. Unlisted kinds retain their existing grass-color fallback.
- RAD-DET-03: Actual Namespace resources MUST remain selectable at their district anchor. Decorative cluster/district labels MUST NOT become synthetic Kubernetes resources or change resource counts.
- RAD-DET-04: Input enumeration, table sorting, presentation filters and camera changes MUST NOT change world coordinates. Filtering retains noninteractive grey excluded terrain. Geometry, projection and painting read public cache models and MUST NOT initiate transport.
- RAD-DET-05: Exact native geometry comparisons MUST use the same recorded cache projection, context identity and camera settings. Visual comparisons retain behavior, colors and controls while recording approved geometry differences. Comparing changing API snapshots or aggregate counts is insufficient. Isolated renderer captures MUST identify their boundary and MUST NOT be presented as full installed-window, water, animation, every-theme or release-parity evidence.
- RAD-VIEW-01: Map MUST be the first primary workspace tab and selected by default, not an additional session tab. Resources, Events and Connections are offered when the open session has corresponding unfiltered data. An already selected destination stays visible if it becomes empty. The small context Radar MUST remain available outside Map except in the compact landscape layout governed by SHL-012. Automatic hiding MUST preserve the session, query, cache and camera, release its keyboard focus and stop its visual effects. The full Map remains reachable. An opened context map MUST share the existing session cache, filters, selection, inspector, camera and alarm behavior. Selecting a context MUST reuse the ordinary context-opening flow, not a parallel loading or authentication path. Switching workspace tabs with an already loaded session MUST NOT itself fetch resources, authenticate, clear drafts or duplicate the Radar renderer. The first explicit opening of a metadata-only restored tab follows STR-005. The context Map MUST offer All Contexts beside the zoom controls, without map history buttons. Changing sessions retains the existing dirty-YAML Stay/Discard protection. Map and small Radar controls MUST overlay the drawing area rather than reserve a separate section. Keyboard, touch and focus access MUST remain available. This replaces the earlier menu-only, Table-default target.
- RAD-VIEW-02: Cluster names MUST be visible at overview scale; namespace labels appear when zooming in; existing resource glyphs and interactive details remain available at closer scales. Label work MUST be viewport-bounded, theme-aware and decluttered. Existing wheel/trackpad zoom, drag, focused arrow keys, selection and alert focus remain unchanged. This increment adds no per-cluster status/age panel. Guidance for selection hidden by filters is lower priority, not part of this increment.

## What Does The Approved Context Overview Read?

The context-card overview is distinct from each opened context's live map.

- RAD-CTX-01: The overview MUST show one card per context across all imported kubeconfig files and retain its latest visual map preview across application restarts, based on the last visit or successful update. Three contexts in one file produce three cards. Card captions show the local context alias and referenced cluster name. Contexts remain locally renameable without modifying their source kubeconfig or preview identity. Preview pixels contain only map surfaces and colored points, with no resource, namespace, cluster or context text, Kubernetes objects, YAML or Secret contents. The runtime resource cache remains separate under SYN-CACHE-01. Several contexts may reference the same cluster and MUST NOT be merged.
- RAD-CTX-02: Opening, scrolling or rendering the overview MUST NOT open sessions, schedule synchronization or trigger authentication. Only visible previews need to be loaded. Entries without a saved preview MUST show a question mark, not invented resource data. An explicit context selection uses the existing context-opening flow. Saved previews are not live health or alarm evidence. Additional per-cluster age/connection panels remain outside this increment.
- RAD-CTX-03: When the corresponding catalog entry is removed, its saved preview MUST also be removed. Startup/catalog reload MAY reconcile orphaned previews after the authoritative catalog has loaded successfully; a transient read, import or authentication failure MUST NOT be treated as deletion.
- RAD-CTX-04: The overview MUST show contexts from the most recently imported snapshot of each normalized source origin. Older immutable snapshots remain available to their saved sessions. A version explicitly retained through Add also has its own card and credentials. Unchanged current content does not change import recency. Explicitly updating to earlier content may make it current again. Removing every context from the current snapshot MUST NOT promote unselected historical versions back into the overview.
- RAD-CTX-05: If source records cannot be read, remaining readable versions MAY remain openable, with a visible warning that cards may represent older versions. A failed whole-catalog read retains the last readable cards with the same warning. A successful complete catalog reload MUST clear the warning. These user-confirmed failure semantics do not authorize preview deletion, automatic connection or authentication.

Different namespace scopes MUST NOT be silently merged or treated as complete
cluster snapshots. The persisted preview is private visual history, not a second
source of resource data. Failed refreshes and retention expiry MUST NOT replace a
previously accepted preview with an empty or fabricated map.

## How Does The Native Alert Editor Match The Reference Layout?

- UI-ALT-01: Settings section selectors use flat labels and a persistent active underline. Selecting an already active section does not clear its indication. The Alerts section has a compact, scrollable rule table above its action toolbar and editor, rather than a separate left-hand rule-button pane. The first available rule is selected on initial opening.
- UI-ALT-02: The rule table presents activation, active match count, name, matcher summary, action summary and attributed sound. Active counts derive from the existing whole-session alarm evaluation. Sortable columns cycle ascending, descending and stable catalog order; equal values retain catalog order and sorting preserves the selected rule identity. Keyboard Up/Down/Home/End select rows. Long values use plain-text hover previews and explicit local copy.
- UI-ALT-03: Built-in definitions remain locked except for activation; duplication creates an editable definition. Criteria are AND within a group and groups are OR. Users can add criteria to a specific group and remove criteria or complete groups. The last criterion in a group and the last group cannot be removed; saved groups remain contiguous and nonempty.
- UI-ALT-04: Existing asynchronous validation, optimistic persistence and private-store bounds remain authoritative. Failed saves and failed activation retain the saved catalog and visible draft. The local clipboard bridge rejects input exceeding 65536 characters and preserves the previous clipboard on rejection. No read request, extra timer or second alarm evaluator is introduced. Hidden Alerts presentation does not rebuild its derived table; it updates on becoming visible.
- UI-ALT-07: Incomplete custom matchers may be saved as disabled drafts, including when editing a previously complete enabled or disabled custom rule. Drafts survive restart, never evaluate and never produce sound, focus or visual effects. Explicitly enabling a stored draft requires valid complete matchers. Structural/action/sound validation and locked built-ins remain strict. The rule table distinguishes Enabled, Disabled and Draft from Triggered, Not triggered and Not evaluated. Closing a dirty editor offers Keep editing or Discard. App-wide audio and motion preferences are labeled as app-wide.

- UI-ALT-05: Sound selection for built-ins remains locked, but an existing nonempty sound can be previewed. Mute disables preview. The existing engine owns playback and its failures.

- UI-ALT-06: Radar zoom preview evaluates the current editor draft against the existing session cache, without saving or playing sound. It focuses the first visible matching resource, otherwise the first visible resource, with a minimum zoom of 100 percent. Manual preview remains available when automatic focus is off and for read-only built-in rules. Only the zoom setting is hidden when automatic focus is off. A disabled rule can be previewed without enabling it. No session, initial loading, invalid criteria, bounded-regex failure or an empty visible projection reports an inline error. Results from a changed session or cache cannot move the current camera. Explicit preview reveals the Radar sidebar, including its narrow-screen drawer, without navigating away from the draft.

This increment aligns the Alerts arrangement and reachable editing controls. It does not certify all Settings capabilities, populated framebuffer equality or release readiness. Native default descriptions explain the three retained rules; recent changes explicitly describe the agreed green highlight rather than the reference's outdated cyan description. Matcher summaries use the selected language's existing field labels rather than persistence identifiers; language changes update presentation without changing evaluation or saved criteria. The editor groups color and hold mode, then animation and hold mode, in two columns on desktop and one column in narrow panes. Sound-source and zoom-preview controls have executable focused evidence; installed visual and assistive-technology evidence remain separate. The existing real-cache alarm tests continue to govern behavior independently of this layout.

## How Does The Resource Inspector Preserve The Reference Presentation?

- UI-INSP-01: Previous and Next, the elided Kind/name title, refresh, review-deletion and close actions share one stable header. Actions use the established glyph control with accessible names, visible keyboard focus and touch-sized narrow targets. Delete uses the reference Trash glyph, not the Close glyph. Port forwarding is offered only for supported targets. Existing confirmation and request-priority owners remain unchanged.
- UI-INSP-02: Inspector tabs retain native TabBar selection and keyboard behavior, compact theme-aware backgrounds and a persistent active indication. Narrow tabs remain horizontally reachable and use at least 44 logical-pixel targets. Optional Values, Logs and Terminal tabs retain their existing availability rules. Resource-document cache/freshness status appears on Overview, YAML and Values only. Events, Links, Logs and Terminal retain their own data, connection and error presentation without an unrelated document-cache status line.
- UI-INSP-03: Overview presents Field, Value and optional Metric columns in one aligned list. Filter actions align at the right edge of every row. CPU, memory and storage use the same rows as other fields. A metric row appears only when a measurement or configured reference is available. A usage bar requires measured usage and at least one numeric request, limit or capacity. Reference markers share that bar. With only one number, show the number without a bar. Values remain selectable. The list retains cache-first refresh and scroll position without new transport, timers or a second overview model.
- UI-INSP-04: YAML copy and terminal expansion are contextual icon actions. Fresh-only YAML editing, Secret masking, draft/discard handling, deletion read-back and terminal/session ownership remain governed by their existing specifications. Captioned controls do not display duplicate caption tooltips; icon-only controls retain explanatory tooltips.
- UI-INSP-05: YAML retains the reference syntax colors in dark variants. As confirmed on 2026-10-26, light variants use darker complementary syntax colors instead of the low-contrast reference palette. Every syntax role must reach at least 4.5:1 against each shipped light variant's editor background. Theme changes recolor the existing document without changing its text, selection, scroll position or edit state. YAML retains synchronized line numbers and selectable plain text. Formatting must not change copied bytes, initiate transport, reveal masked Secrets or enable editing stale data. Line-number painting is bounded to the visible viewport, including after scroll and refresh; hidden YAML has no formatting or painting loop. The numerical syntax-color check follows [W3C's normal-text contrast criterion](https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html), not a claim of complete application accessibility conformance.
- UI-INSP-06: Nonempty, supported metadata values expose an accessible exact-match field-filter action without changing the global search or inspected target. Values retain the theme's existing deterministic identity/status colors. Missing values and unsupported metadata have no filter action. Filtering uses the existing cache, escaping, persistence and Radar projection owners, without transport.
- UI-INSP-07: YAML, Events, Links, Values and Logs UI pages are created on their first visit and retained until the Inspector closes. Within the same session/resource scope, page switches preserve selection, scroll position, YAML drafts and the log source, anchor and follow state. Closing releases these UI pages. Existing cache, freshness, Secret masking and request owners remain authoritative. The Terminal retains its existing single inline-or-expanded owner. Page creation adds no transport, timer or resource cache.

## How Does Cached Diagnostic Guidance Lead To Investigation?

Known status evidence exposes read-only Events and YAML shortcuts in its
expanded diagnostic card. Pod cards additionally expose Pod logs; non-Pod cards
do not. These actions use the existing Inspector navigation and log owner.
Events and already accepted YAML open from cache without a request. Explicit
log opening may start the existing container-scoped log cadence; leaving Logs
stops its visible polling. Returning to Overview retains expanded guidance.
No diagnostic action applies a patch, changes limits or restarts a workload.

Official documentation opens only on explicit action. A failed external browser
handoff stays visible in the card, preserves guidance and allows explicit retry;
there is no automatic browser retry or Kubernetes request. Hover and rendering
remain cache-only. These investigation shortcuts do not establish embedded
terminal or mutating quick-fix support.

## How Does Inspector Value Copying Preserve Masking?

Inspector value copying preserves the existing individual-copy authorization:
the primary action copies the preferred representation; its native menu offers
the key, exact stored value and decoded text. Secret values remain masked unless
separately revealed. Empty text is copyable. Non-text binary values reject the
decoded action with a visible explanation and leave the clipboard unchanged;
the raw action remains available. Unknown keys/representations and a closed
Inspector cannot overwrite the clipboard. These actions read only the active
cached document and neither refresh nor save it. The complete values-table
toolbox and installed visual parity remain separate acceptance gates.
The Overview shows a compact key/value list for ConfigMaps and Secrets. Its
copy action uses the same preferred representation and masking rules as the
Values tab. The compact list omits table search and column controls.

### Welche Import- und Session-Aktionen sind im nativen Client ergänzt?

Ergänzung 2026-10-05, akzeptierter Migrationsumfang:

- Kubeconfig-Paste verwendet denselben Parser und denselben geschützten, inhaltsadressierten Store wie Dateiimporte. Der Benutzer benennt einen Origin-Pfad; relative Zertifikats-, Token- und Plugin-Pfade beziehen sich darauf. Der Origin wird nicht als Datei geschrieben.
- Paste-Entwürfe werden bei erfolgreicher Speicherung und bei Abbruch aus dem Dialog gelöscht. Speicher- und Validierungsfehler bleiben inline sichtbar und erhalten den bearbeitbaren Entwurf. Import führt weder Anmeldung noch Clusterverbindung aus.
- Ein expliziter Home-Import liest ausschließlich `~/.kube/config`. Es gibt weiterhin keinen automatischen Import beim Start.
- „Refresh source files“ liest die bekannten Origin-Dateien erneut. Unveränderte Inhalte werden dedupliziert, Änderungen erzeugen weitere unveränderliche Snapshots. Nicht mehr lesbare Dateien werden einzeln gemeldet; vorhandene Quellen und Sessions bleiben erhalten. Das bloße Neuladen der Quellenliste ist davon getrennt.
- Quelldokumente sind vor Parsing und Speicherung auf 16 MiB UTF-8 begrenzt; gespeicherte JSON-Umschläge auf 32 MiB. Diese lokale Importgrenze ist unabhängig vom einstellbaren 3-MiB-Default für Ressourcen-YAML und Patches.
- Der Session-Manager zeigt gespeicherte Sessions aus dem Katalog, ohne sie zu aktivieren. Kontext- oder Namespace-Änderungen erzeugen geschlossene Konfigurations-Snapshots derselben Serie. Unveränderte oder bereits vorhandene Konfigurationen erzeugen kein weiteres Duplikat.
- Unabhängige Kopien übernehmen die gespeicherte Originalkonfiguration, nicht ungespeicherte Eingaben des Managers. Sie erhalten eine neue Serienidentität und keine Nutzungshistorie. Ein leerer Kopienname nutzt die bestehende Unnamed-Nummerierung.
- Speichern und Kopieren lassen aktive Session, YAML-Entwurf und Port-Forwards unverändert. Öffnen erfolgt ausdrücklich über die gespeicherten Sessions. Ungültige Namespaces, fehlende Kontexte/Sessions und gesperrte Stores scheitern ohne Teiländerungen.

### Wie werden Anzeige-Aliase importierter Kontexte bearbeitet?

Ein expliziter Rename-Dialog bearbeitet den Anzeigenamen eines einzelnen bereits importierten Kontexts. Leere Eingabe stellt den kanonischen Namen wieder her. Abbruch verändert nichts; Validierungs-, Lock- und Schreibfehler erhalten den Entwurf und zeigen einen Fehler. Der bestehende private Quellenstore speichert den Alias am unveränderlichen Snapshot. Ein erneuter Import identischer Inhalte behält ihn; ein neuer Inhalt erzeugt einen unabhängigen Snapshot ohne übernommene Aliase.

Kontextidentität, Original-YAML, Credentials, Sessionnamen, Session-Konfigurationen und Aktivierung bleiben unverändert. Insbesondere benennt ein Quellen-Alias keine bereits unabhängig benannte oder automatisch nummerierte Session um. Anzeige-Aliase sind auf 512 Zeichen ohne Steuerzeichen begrenzt. Entfernen und Quellen-Filterzuordnung sind separate offene Migrationspunkte; die Löschwirkung auf gebundene Sessions benötigt eine bestätigte Entscheidung.

### Wie helfen bekannte Fehlerhinweise im Inspector?

- Der Overview zeigt eine standardmäßig eingeklappte Diagnosegruppe, ausschließlich abgeleitet aus dem bereits akzeptierten Detail-Cache. Aufklappen, Hover und Textauswahl lösen keine Requests aus. Frische und Lesefehler bleiben über den bestehenden Inspector-Status sichtbar.
- Erkannt werden Image-Pull-/Container-Erstellungsfehler, Restart-Backoff, aktuelles und ausdrücklich historisches OOMKilled, Evicted/Unschedulable, Node-Readiness/-Pressure, Pending/Lost-Volume-Claims und überschrittene Deployment-Fortschrittsfristen. Die Regeln prüfen die tatsächliche API-Version und Kind; gleichnamige Custom Resources werden nicht nach Core-Semantik interpretiert.
- Ein Hinweis enthält den beobachteten Statuscode, den Container/Objekt-Scope, eine Erklärung, nächste lesende Prüfschritte und einen ausdrücklich anklickbaren Link zur offiziellen Kubernetes-Dokumentation. Freie Statusmeldungen, Secret-Inhalte und eine behauptete Root Cause werden nicht übernommen.
- Historische OOM-Terminierungen bleiben gelbe historische Hinweise, auch wenn der Container inzwischen läuft. Fehlende oder unbekannte Statusdaten liefern keinen Gesundheitsbeweis.
- Es werden höchstens acht Hinweise angezeigt. Eingeklappte oder ausgeblendete Diagnoseinhalte instanziieren keine Detail-Controls und besitzen weder Timer noch Transport.
- Diagnose sendet keine Writes. Geführte mutierende Quick Fixes bleiben ein gesonderter, noch offener Implementierungspunkt und müssen vor dem Senden den vorhandenen frischen YAML-/Diff-/Bestätigungsweg durchlaufen.

## Native Age/UID And Explicit External Links (2026-10-06)

- Age and UID are cache-only field filters. Age numeric comparisons use cached creation timestamps, not rounded display labels; bare values mean seconds. Whole-number ms/s/m/h/d/w units, reference aliases and compound durations are accepted. Ranges require all comparisons; numeric exact alternatives require one match. Quoted display text, prefix/suffix and bounded regex remain available. Invalid numeric expressions report errors; missing, malformed or future timestamps never match numeric terms. No filter starts a Kubernetes request or a new refresh timer.
- UID is available to global search, field selection, copying, sorting and the existing column toolbox. It is hidden by default. Layout-v2 migration retains all fifteen prior columns and their user settings, appends hidden UID, and does not rewrite storage until an explicit save. Schema-v3 saving retains the existing conflict/locking behavior.
- Opening a port-forward endpoint is an explicit user action. Only a Listening task owned by the active session can be opened. The URL is constructed from the locally assigned port and literal IPv4 loopback host; callers cannot supply an arbitrary URL. HTTP and HTTPS are separate choices. The action does not authenticate or retry Kubernetes requests and does not claim the remote server supports the chosen protocol. Closed, foreign-session and unknown tasks fail visibly.
- About preserves the six project/support destinations, exposes the actual shipped sound sources/licenses and displays the complete bundled Podlord MIT license without network access. External links open only after a user action, never by visiting About. Browser-launch acceptance is distinct from actual browser availability and network success. Library notices and corresponding source distribution remain a separate release gate.

### Native Command-Line And Package Boundary Checks (2026-10-06)

- `--help` and `--version` are explicit non-operational actions. They MUST exit
  successfully without importing ambient kubeconfig, running its authentication
  provider, contacting Kubernetes, creating a profile, or changing an invalid
  profile supplied alongside the metadata option.
- Unknown command-line options MUST fail explicitly with a nonzero exit and
  understandable feedback, without importing ambient credentials.
- The application, About presentation, and macOS bundle version MUST use the
  CMake project version. Package verification compares command-line output with
  the actual bundle version rather than maintaining another literal.
- The macOS dependency gate MUST resolve executable-relative, loader-relative,
  rpath-relative and symlink paths before accepting their application boundary.
  Existing system-library exceptions remain explicit. External runtime plugins
  MUST NOT evade the check just because their link is loaded dynamically.
- Internal relative aliases remain supported. Symlink traversal is bounded to
  forty links and unresolved links fail explicitly. Tests mutate private copies
  of actual packages and preserve the original relative alias targets.
- Native preflight CI retains dependency-boundary and packaged-startup evidence
  separately. These checks do not establish Metal rendering, visual parity,
  signing/notarization, license compliance, or other-platform support.
- Native release coverage gates are 95% lines, 85% branches overall and 90% branches for new logic. The
  explicit new-logic file gates in [ADR 0035](../adr/0035-native-preflight-gates-before-release.md) must be updated
  when new production logic is added. Lower historical thresholds and excluded legacy UI files do not establish release
  readiness. Coverage requires a complete, isolated instrumented execution.
  CI reports coverage and performance target misses diagnostically; functional
  failures remain authoritative CI failures. A successful CI status does not waive
  unmet release coverage or performance requirements.
- Desktop comparisons MUST select each bundle's declared executable before
  starting Kubernetes. An exited comparison process MUST fail the comparison and
  trigger owned cleanup, never an automatic application relaunch outside its
  isolated profile. Screenshots from mismatched resource snapshots MUST identify
  that limitation rather than claim exact Radar parity.

### When is a mutation result trustworthy?

A non-streaming HTTP response with a declared content length must complete that transfer before its body can establish an acknowledgement or absence. Automatically decompressed replies use Qt's current response metadata; decoded bytes must not be compared with a removed original compressed length. Valid complete chunked or gzip responses remain supported. The local byte cap on log streams is not interpreted as a mutation transfer failure.

A fresh resource returned after a write must retain the original UID before an acknowledged outcome may clear the original draft. A replacement object with the same API path or matching desired values is a different resource: preserve the draft, report the identity conflict, and never automatically write it to the replacement. Unavailable, malformed or mismatched read-back data cannot prove success. Authentication recovery and further write attempts remain explicit user actions.

A confirmed YAML mutation must also use the API version of its current cached target. Matching UID, kind, name and namespace do not permit a draft prepared against a different API version to enter the write queue. Reject it before sending; refresh and prepare a target-correct preview explicitly.

Session configuration keeps its X Close action in the fixed upper-right header, outside scrollable fields. At a narrow viewport, labels wrap and Close remains mouse- and keyboard-accessible without scrolling. Responsive evidence is captured after the real Qt Quick scene reaches the requested size, not before resizing. A component rendering at phone-sized dimensions does not establish an iOS or Android release.

### How are the native alert sounds selected and packaged?

The native release bundles twenty original short cues and ten original instrumental tracks. Removed reference sounds map to suitable original cues when existing rules load. Rules retain their identity and activation state. No third-party sound samples or sound credits remain. Dependency license notices remain available. User-provided audio import is deferred. Music uses one Play/Pause toggle in navigation with automatic shuffle and no selection menu. It never starts on launch, continues in the background after explicit Play and remains paused after Pause. Audio selection and preview never download media or contact Kubernetes. The local catalog is built once and reused.

Global settings provide separate music and alert volume sliders from 0 through 100 percent. Preferences persist in the existing private settings file and synchronize between windows. Older settings retain the previous effective gains of 35 percent for music and 100 percent for alerts without an implicit write. Adjusting either slider updates that channel and, after release or settled keyboard adjustment, plays one short original cue at its saved level. Rapid adjustments coalesce for 250 ms. Sliders remain responsive during saving and preserve the latest input for both channels, including when the user leaves Appearance immediately. A failed write restores the saved values and reports the failure without an automatic retry loop. Opening settings, restoring preferences and changing pages do not play feedback. Leaving Appearance cancels pending feedback, not pending preference saves. Global mute and zero volume remain silent. Preview does not resume paused music, change its track or replace its playback position.

The compact sound chooser lists the twenty original cues without a separate search field or credit block. Only explicit selection changes an alert's chosen sound. Saving an unrelated edit retains that choice. Locked built-in definitions remain locked, and muted preferences disable preview.

Audio release evidence uses real embedded assets and the actual platform backend. All forty original assets decode completely to valid PCM without an audio output device. Separate muted device checks complete representative mono/stereo repeats, original music playback and a source switch on the same player. A device failure remains a failure, not a skipped check. Device checks retain their existing deadlines. An offscreen backend timeout or an advertised codec list alone does not prove native playback. Silent automated playback is not a claim of human-observed audibility.

### Can referenced credential files block context resolution?

Token, CA, client-certificate and private-key references share the existing 16 MiB external configuration budget per file. Resolve relative paths against the original configuration's directory. Reject missing, empty, non-regular and oversized files explicitly without leaking contents. Follow symlinks only when they resolve to a regular file, and bound the actual read even after the size check. Importing metadata never executes a provider or contacts a cluster. The resource YAML apply limit remains separately configurable.

### Which legacy provider credentials can the native app use without running a provider?

When reading cached provider tokens: when no explicit token or token-file value is selected, read `auth-provider.config.access-token`, falling back to `id-token` when absent or empty. Validate the chosen value with the shared bearer-token checks and never expose it in source metadata or errors. Malformed selected provider token/config types fail explicitly. Import and connection resolution remain network- and execution-free.

This is not a legacy provider refresh implementation. Without a cached token, report that the user must refresh externally and explicitly reimport. A 401 suspends automatic requests and does not launch a browser or executable. Reimported inline provider credentials create a new snapshot and matching open tabs use it. Referenced token files remain externally owned rather than becoming frozen copies. Mixed exec/provider configurations and unsupported impersonation, including `as-uid`, fail explicitly rather than silently changing identity.

### What must native mobile OIDC authentication prove before release?

Android and iOS releases require an explicitly confirmed native system-browser OpenID Connect login for supported OIDC contexts; cached provider tokens alone do not satisfy mobile authentication parity. Use Authorization Code with PKCE S256, unique state and nonce, a platform-registered redirect owned by the application, HTTPS issuer discovery and token exchange, and validation of the ID token's signature, issuer, audience, nonce and lifetime before sending it to Kubernetes. Reject unsupported issuers, algorithms, client types, redirects and malformed responses explicitly. Do not embed a client secret in the application or use an embedded browser. A 401 or expired credential suspends automatic work and requires the user to confirm another login; no browser opens from startup, refresh, paint or retry. Secrets and codes are not logged or written to ordinary profile files.

Device authorization alone does not satisfy the PKCE requirement for `auto` or `interactive`. An explicitly selected device-code grant remains device-code, as confirmed separately. Component or simulated-provider success is not evidence of an installed mobile browser-return flow.

The existing desktop `exec` confirmation remains separate. Mobile must natively support every actually used `exec` provider rather than silently reinterpret arbitrary plugins as OIDC. The current accessible kubeconfig inventory contains `kubectl oidc-login get-token` with issuer URL, client ID and extra scopes; mobile interprets this known configuration and rejects unknown commands or options explicitly without executing them. Re-inventory before release when user kubeconfigs change. Public-boundary tests need a local external OIDC/Kubernetes service for success, invalid discovery, state/nonce mismatch, invalid signature or claims, callback replay, cancellation, expired token, 401, concurrent tabs, network failure and cleanup; an installed iOS and Android application must also complete the browser-return flow on devices before those platforms can be claimed as released.

The first mobile release also includes native, standalone authentication for applicable AWS EKS, GKE, AKS and OCI contexts. It must not require `kubectl`, provider CLIs, an embedded browser or an external credential broker. Environment-bound VM/CI identities work only when Podlord runs in that environment; a phone must not claim those identities and must offer a supported personal sign-in where available. Each provider's accepted credential paths and unsupported cases need explicit specification and public-boundary/device evidence before release; listing a provider name alone does not establish support.

Explicitly imported OCI API keys and GKE service-account keys belong to one context, including their pending login and in-memory approval. Replacing such a credential or removing its context revokes those approvals and closes that context's existing container terminals and port-forwards. Other contexts remain connected. Resource rows remain cached and already-dispatched finite HTTP requests finish under their captured authority. A late completion or reimport must not silently restore authorization. Ready token connections must not retain the imported signing key. An explicitly imported GKE service-account key is used natively on desktop as well as mobile. Without an imported key, desktop GKE retains its confirmed exec behavior. Ordinary exec credentials retain their existing source/cluster/user sharing. Context removal must report a private-credential cleanup failure even when catalog deletion has already committed, and reconcile the UI with that committed deletion. Original files selected by the user remain untouched. Confirmed on 2026-10-27, with rationale in ADR 0019 and ADR 0050.

On Android, personal GKE login uses Google Play Services authorization with a Podlord-owned OAuth client registered for the release package name and signing-certificate SHA-1. Its access token must include the GKE-required email identity scope. Devices without Play Services use an explicitly imported Google service-account credential instead; Podlord must not claim a VM or CI identity on a phone. A successful installed-app flow and the OAuth client registration are release gates, not placeholders in the APK.

On iOS, personal GKE login uses a Podlord-owned Google OAuth client of type iOS registered for `berlin.yuna.podlord`, confirmed on 2026-10-26. The build derives the reverse-client-ID callback scheme from `PODLORD_GKE_IOS_CLIENT_ID` and registers it alongside the existing generic OIDC scheme. Authorization runs in the system browser with PKCE, state, nonce and verified Google identity claims. Kubernetes receives the cloud-platform access token with email identity scope, not the ID token. An absent registration must not be presented as a working personal login. An explicitly imported service-account credential remains a separate available path. The actual registration and installed browser-return/consent evidence remain release gates.

For AKS, a mobile `kubelogin get-token` configuration may use an imported tenant UUID, server application UUID and user-supplied public client UUID. Explicit `devicecode` keeps the device-code flow; `interactive` uses the system-browser PKCE flow and requires that the imported client registration permits Podlord's redirect URI. Only AzurePublicCloud and these two personal login modes are supported by this native path. Azure CLI, VM and CI identities are not silently converted on a phone; unsupported modes fail before a Kubernetes request. Desktop keeps its confirmed external-command behavior. Other cloud provider credential paths remain release blockers until separately specified and verified.

### May an appearance update reset unrelated settings inputs?

No. A successful or rejected theme update must preserve unsaved synchronization and YAML-limit inputs without saving them implicitly. Appearance notifications synchronize only the theme/variant controls. Opening a settings surface or explicitly changing its section may still initialize that section from saved values; this rule does not introduce settings-draft persistence.

### How does the native command palette preserve existing action safety?

Use the existing native Qt actions, not a second implementation of navigation, filtering or forwarding. Ctrl/Meta+K opens the modal palette. There is no redundant visible Commands entry. Focus starts in its search field; arrow keys select a command, Enter executes only an enabled selection, and Escape/Close dismiss it. Reopening starts with an empty query. Matching is case-insensitive, trimmed and based on command-word prefixes; searching Sources must not select Resources accidentally. Empty results and disabled actions remain explicit, without executing a fallback.

Opening and searching the palette use local action metadata and must not request Kubernetes data. Resource/Event/Settings navigation and Problems filtering continue through their cache-backed owners. Port-forward preparation targets the current eligible selection and still requires the existing separate start confirmation. Source navigation selects Sources settings without importing or opening a session. Keep palette controls and dismissal reachable at narrow widths.

The native catalog reuses the confirmed workspace commands. K3D and K3s cluster creation belong only to local and CI end-to-end fixtures. Production imports standard kubeconfig content without K3D detection, export commands or a K3D-specific action. Import neither changes the user's original kubeconfig nor opens a session or authentication implicitly. An embedded container terminal is a different capability.

## How Does Explicit Native Startup Import Work?

LEG-001 now exposes `--kubeconfig PATH` for one explicit file, local file URL or
folder. It enters the existing asynchronous source-import workflow after the
window is created and the workspace is ready. It does not import ambient
configuration, activate a session or run authentication. Empty/repeated options
fail before profile creation; help/version remain side-effect-free. Missing or
malformed source content uses the existing import error presentation rather than
terminating the application. [ADR 0040](../adr/0040-explicit-native-startup-source-import.md)
records this bounded migration and remaining startup-path/device evidence gaps;
[the test map](k3d-test-map.md)
owns executed results. No complete source-management parity is claimed.

## How Do Long Log Entries Remain Usable Without Heavy List Rendering?

The log list renders a bounded preview of at most 1,024 UTF-16 code units of the
entry body, without cutting a surrogate pair. This is a display bound, not a
retention or data-loss rule. The existing retained cache remains authoritative.
Open, double-click and Return/Enter expose the complete selected cached entry;
copy preserves its full text. Those actions MUST NOT schedule a log request.
Closing the full-entry dialog clears its hidden text. The existing 5 MB default,
user setting, pause/follow behavior and stable scroll-position rules still apply.

## How Are Native Dependency Notices Exposed?

About MUST provide explicit, local, read-only access to the bundled dependency
license texts as well as Podlord's own license. The existing dialog supports
selection/copy, Escape and keyboard opening, fits a 680x480 window and clears its
text when closed. Reopening Podlord's license MUST NOT retain dependency text.
Opening or copying notices MUST NOT authenticate, contact Kubernetes or launch a
browser. Original supplier texts are retained unchanged.

Portable package preflight MUST preserve those texts and the matching configured
Qt SDK's supplier SPDX documents. Missing required metadata is an explicit
packaging failure. Text presence is not proof of corresponding-source,
replacement/relinking, installation or distribution-term compliance; those
remain independently evidenced release gates.

## What Must An Embedded Container Terminal Support?

The confirmed terminal capability is a fully interactive container shell,
including PTY input, ANSI rendering, terminal resizing, and interactive
programs such as vi. A command-only output panel does not satisfy this
requirement. The implementation must use the Kubernetes streaming API
without requiring kubectl or a browser frontend.

The native inspector now implements this capability using the session-owned
transport and VT emulator in [ADR 0042](../adr/0042-native-container-terminal.md).
The test map distinguishes external-boundary UI checks from real local K3S
and Cocoa/Metal shell, vi read-back, interrupt and cleanup evidence. This does
not establish all-device support, an installed terminal workflow or complete
product parity.

The user explicitly chooses one declared regular container and a POSIX shell
path. No shell, protocol, authentication or connection is retried automatically.
The terminal retains its original target across inspector/session navigation;
session close and confirmed context removal close its stream. Paint and scroll
read its retained screen rather than fetching. Clipboard paste is explicitly
confirmed against a captured snapshot and the original terminal.

Confirmed on 2026-11-07: the existing Ports workspace is presented as Connections.
It MUST list the active session's port-forwards and its one retained shell in
the existing sortable, searchable table. Existing port column IDs and saved
layouts remain compatible. A terminal row MUST reopen its retained screen
without a new exec, authentication, resource read or Inspector dependency.
Shell and port actions MUST remain target- and session-specific. A shell row's
context menu offers one named Open terminal action, not an Inspector label or
duplicate opening entries. An ended
shell remains readable until explicitly dismissed. Session tabs show a small
derived indicator of existing forwards and active shell streams, without a
new connection cache or automatic reconnect.

The terminal MUST prioritize its screen over permanent toolbars and help.
A single compact header shows the Pod, one container label or selection,
connection state, contextual actions and, when expanded, a top-right X.
Container selection and Connect appear before starting, not as disabled form
fields during a running shell. Copy, paste, follow, disconnect, shell-path
editing and keyboard help remain available through the contextual menu.
Special keys are shown only on request. Closing the expanded view preserves
the stream; changing the active session closes that view rather than silently
retargeting terminal input. The shared keyboard-priority layout still applies.

Closing a stream MUST NOT be presented as proof that its remote processes have
terminated. The 2026-10-10 local K3d desktop check observed a remaining shell
after session closure. Current connection/disconnect guidance makes that limit
explicit. Controlled remote-process termination remains a separate pending
lifecycle decision, not an implicit command or an already verified capability.

## What Happens When An Imported Context Is Removed?

The native implementation uses the single catalog commit in
[ADR 0041](../adr/0041-atomic-imported-context-removal.md): a version 3 catalog
atomically removes the confirmed saved sessions and excludes the immutable
context identity from listing and connection resolution. Version 2 remains
readable. An explicit unchanged-source reimport restores availability, not
deleted sessions, and retains the existing snapshot import time. Shared owned
snapshot content and original kubeconfigs are not rewritten. A changed affected
session set invalidates confirmation. An owned unapplied YAML draft must be
saved or explicitly discarded first.

The confirmed 2026-10-06 behavior is explicit, confirmed cascade removal of the
selected imported context and its associated saved sessions. The confirmation
must identify the context and affected sessions before any persistent deletion.
Cancellation changes nothing. Other contexts, unrelated sessions, and the
original kubeconfig file remain untouched.

Affected open tabs and their session-owned streams/forwards must close on
successful removal. Already dispatched ordinary requests finish processing;
obsolete results must not reappear in another session. Retained resource cache
continues under its existing TTL rather than becoming another deletion owner.
Persistence failures must be explicit and must not masquerade as a successful
cascade or silently lose unrelated configuration. Implementation and executed
evidence are recorded in ADR 0041 and the test map; whole-product parity remains
separate.

## Which empty-state and search controls must match the reference?

- UI-EMPTY-01: Resources with no loaded or matching rows show the existing product logo, a localized state title and the actual empty/loading/filter explanation. The logo is bundled, non-interactive, proportionally scaled and bounded by the available space. It must not cover loaded rows or create a network request.
- UI-SEARCH-01: The on-demand Resources/Events global search includes Previous, Next and a current/total match label. Previous and Next loop in the current cached table order, select and reveal a row, and do not open the inspector or fetch data. Enter advances; Shift+Enter goes backwards. Editing the expression starts at the first matching row. Empty expressions, zero matches and invalid expressions have disabled navigation and a 0/0 label. Existing field filters remain effective. Table-local Find remains independent and does not alter global filters.
- UI-SEARCH-02: The Map reuses the same cached search and explicit Previous/Next/Enter navigation. As confirmed on 2026-10-30, typing or clearing an expression MUST retain its camera. Only explicit result navigation moves to a matching resource. It MUST NOT open the inspector or request data.
- UI-APPEAR-01: Theme intensity was explicitly removed on 2026-10-08. All 19 named palettes and dark/light remain. Remove the selector, runtime state, API argument, adjustable render branches and translation keys. Read old settings without implicit writes; the next explicit save discards only the obsolete field. ADR 0024 owns migration and rollback.

## How are native release updates discovered?

Confirmed on 2026-10-08: automatic checks are weekly, not daily. See [ADR 0043](../adr/0043-weekly-native-release-checks.md).

| ID | Requirement |
|---|---|
| UPD-001 | The native application MUST check the latest stable release anonymously at most once per seven days by default, including across restarts and simultaneous windows/processes. Explicit Check for updates MUST bypass the time interval, but MUST NOT duplicate an in-flight request. |
| UPD-002 | About MUST render cached status without network activity caused by displaying, scrolling or hovering. It MUST expose an accessible explicit check action and verified release/download actions when applicable. |
| UPD-003 | A download MUST be offered only for a newer stable version with an uploaded native package matching the running OS and architecture, within the distribution size budget. Unrelated packages and guessed cross-platform installers MUST NOT be offered. |
| UPD-004 | Release/download URLs MUST exactly match the repository and validated version/asset. Redirects MUST NOT be followed. Opening a URL requires deliberate user input; automatic installation and browser login MUST NOT occur. |
| UPD-005 | Checks MUST have one lifecycle owner, a bounded metadata response and a 10-second metadata deadline. Failures, malformed metadata, authentication failures and rate limits MUST surface a readable error without immediate retries or upstream response-body disclosure. Existing verified update information MUST survive failed checks. |
| UPD-006 | Attempts/results MUST be stored atomically in a private operational cache without overwriting settings, sessions or sources. Invalid, unsupported or symlinked cache/lock paths MUST fail explicitly without destroying existing data. |
| UPD-007 | Startup MUST NOT wait for release HTTP before opening the workspace. A running application MUST schedule the next due weekly check. Application activation MUST NOT bypass the interval. `PODLORD_DISABLE_UPDATE_CHECK=1` MUST suppress automatic and explicit checks. |
| UPD-008 | Public behavior MUST be tested through HTTP and actual About controls, including weekly boundaries, failure retention, concurrency, invalid metadata, incompatible assets and deliberate safe browser handoff. Published native assets and current desktop/mobile visual proof remain separate release evidence. |
| UPD-009 | In signed direct macOS packages, a deliberate download action opens Sparkle instead of a browser. The feed and package must be signed for this app and processor. The weekly metadata check remains the only scheduled check. Installation requires confirmation. Store builds must not contain Sparkle. |

### Native EKS credential boundary
On mobile, `aws eks get-token` with an explicit cluster name or ID and region may use AWS access key, secret key, and optional session token supplied in the imported kubeconfig `exec.env` (or local process environment). Podlord creates the short-lived, cluster-bound SigV4 token itself; it never launches the AWS CLI. Missing, malformed, or unsupported credential options fail before a Kubernetes request. AWS profiles and Identity Center sessions require explicit selected-file import through the native AWS path below. Machine/workload identities are not silently translated to device credentials.

### Native OKE API-key credential boundary
On mobile, `oci ce cluster generate-token` may use a complete imported `exec.env` containing `OCI_CLI_REGION`, `OCI_CLI_USER`, `OCI_CLI_TENANCY`, `OCI_CLI_FINGERPRINT` and Oracle's supported `OCI_CLI_KEY_CONTENT` PEM value, or a config profile and unencrypted PEM key explicitly selected through Sources for that owned context. Podlord validates and stores the selected credential privately, never displays its key, and deletes it when the context is removed. It signs a cluster-bound four-minute token locally after confirmation; it never runs OCI CLI or kubectl. Missing values, unknown options, unimported key-file references, encrypted keys and environment-bound identities fail before Kubernetes traffic. The default Oracle kubeconfig alone lacks the region and key, so it is not sufficient without the explicit import. See [ADR 0050](../adr/0050-native-oke-api-key-tokens.md). Installed-device and live-tenancy evidence remain separate release requirements.

### Native Mac App Store channel, confirmed 2026-10-31

| ID | Acceptance |
|---|---|
| MACSTORE-001 | `PODLORD_MAC_APP_STORE=ON` is a macOS-only compile-time channel. It imports individual system-picker files or pasted YAML into private owned snapshots. Removing/changing the original file MUST NOT change the imported connection. |
| MACSTORE-002 | Folder/home imports, typed-path controls, original-file refresh and external certificate/token references MUST be unavailable. Referenced credential material MUST fail explicitly before external file I/O. Existing owned snapshots remain available. |
| MACSTORE-003 | Confirmed native authentication and explicit cloud-key imports MUST remain available. Unknown `exec` providers MUST fail explicitly and MUST NOT start a process. Direct-download authentication remains unchanged. |
| MACSTORE-004 | Mac, iPhone and iPad Store builds, including TestFlight, MUST omit the direct updater, its GitHub feed and the donation links and prompts. Apple supplies updates. Direct desktop downloads keep their existing update and support features. |
| MACSTORE-005 | The app MUST carry only sandbox, user-selected read-only file and outbound network-client entitlements. It MUST NOT carry a network-server entitlement because it does not listen for incoming connections. Ad-hoc preflight MUST NOT be described as distribution signing or Store approval. |
| PRIV-NATIVE-001 | About MUST expose the same public privacy-policy URL as the reference. The policy MUST distinguish native identity-provider connections, private imported keys, RAM caches and persisted map previews. Desktop uninstall MUST NOT be described as guaranteed profile deletion. |
| PERF-HANDOFF-001 | Switching cached sessions MUST publish each table snapshot atomically, without an intermediate empty model caused by removing the outgoing rows before inserting incoming rows. Existing canonical client snapshots remain the only resource cache. Filters, selection, camera, scroll behavior and fresh-YAML edit protection remain session-owned. Performance limits are unchanged. |
| PERF-LOG-HANDOFF-001 | Cached log-source changes MAY reuse existing list slots instead of rebuilding all visible rows. Selection, scroll position and live-follow MUST remain owned by the session, Pod identity and container selection. An outgoing pointer gesture MUST NOT select a different incoming entry. The change MUST introduce neither another resource cache nor additional requests. Adoption requires a measured CPU benefit and valid memory/lifecycle evidence against the unchanged recorded target. Numeric misses follow the confirmed 2026-11-06 advisory policy, without changing historical adoption verdicts. |

### Native Store package architecture

- `MACSTORE-006`: The macOS Store application is Universal2. Its executable and every shipped Mach-O dependency contain native `arm64` and `x86_64` code. Both thin inputs come from the same revision, preserve the `berlin.yuna.podlord` identity and retain the Store-specific authentication and file-access boundary. Neither architecture may silently fall back to emulation.
- `MACSTORE-007`: Universal2 composition rejects mismatched resource trees, unsafe archive paths, bundle symlinks escaping the application and an existing output destination. The merged unsigned application is not a distributable release. Signing, package checks and the agreed size gates still apply.
- `REL-CPP-001`: Native release and Store packaging workflows prepare the C++ application. A prepared candidate is not evidence of full platform, UI, performance or Store readiness and does not itself publish a tag, release or upload.

- `MACSTORE-008`: Pasted kubeconfigs retain an app-owned private origin in the Store channel. The paste dialog does not offer an external origin-path field there. Direct-download origin entry remains available. Import alone starts neither a Kubernetes request nor an authentication command.

### Native authentication confirmation layout

Authentication confirmation preserves its captured session and explicit-consent guard when resized. Its prompt and actions fit the supported viewport. Long tokens wrap and long content remains vertically scrollable instead of expanding beyond the window. The existing 320-pixel portrait support applies to this dialog too. Resizing or cancelling never starts authentication.

### Radar water exposure lifecycle

An unexposed window does not advance or repaint the water animation, including before its first display and after a view moves to an unexposed window. Requested playback, speed and camera settings remain intact. Animation resumes automatically when the current window is exposed again. Detaching or destroying the view stops its animation work and releases the former window binding. This specializes the existing hidden-surface work rule and does not change visible animation speed or the foreground performance gates.

## AWS selected-profile import and Device Code

AWS selected-file profile import and native IAM Identity Center/SSO Device Code have the following required behavior. Explicit unsupported paths below describe candidate limits, not approved scope exclusions.

- The public Sources Settings dialog imports explicitly selected AWS config/credentials files only. There are no home-directory scans. Selected credentials override matching keys from the selected config.
- Profile selection uses explicit `--profile`, then exec `AWS_DEFAULT_PROFILE`, then exec `AWS_PROFILE`, then `default`. The environment alias order follows [Botocore's profile provider](https://github.com/boto/botocore/blob/develop/botocore/configprovider.py). There is no ambient profile scan, and a missing required import for the selected profile must not silently fall back to environment keys.
- Modern `sso_session` references and legacy direct SSO fields are supported. Role profiles using `role_arn`/`source_profile`, including MFA, are required before release. Resolve only their transitive source-profile dependencies from the explicitly selected files. Reject cycles, missing profiles and invalid role settings before replacing an existing import. `credential_source`, `credential_process`, `web_identity_token_file`, and `endpoint_url` remain outside this increment. Arbitrary AWS profile compatibility is not claimed.
- Selected imported static AWS access-key IDs, secret access keys and optional session tokens are persisted privately, like OCI/GKE material, at `kubeconfigs/aws-<context-hash>.cred` with mode `0600`. Imported identities use the existing identity/revocation framework. Replacement/removal follows the existing context-scoped revocation and stream-closure policy.
- Native Device Code uses the system default browser with shared desktop/Android/iOS behavior. The exchange covers RegisterClient, DeviceAuthorization, Token and GetRoleCredentials, followed by the existing EKS SigV4 path. RegisterClient performs dynamic public-client registration through the official AWS endpoint. There is no AWS CLI, embedded browser, broker, or manual publisher-console registration.
- Native EKS executable recognition covers Windows `aws.exe` and backslash paths. This recognition does not add an AWS CLI execution dependency.
- SSO registration secrets, device codes, SSO access tokens and exchanged role credentials remain memory-only. This does not prohibit the private persistence of selected static AWS keys and session tokens described above. Ready EKS connections have signing fields scrubbed.
- AssumeRole uses native signed HTTPS requests. Preserve configured role session names, external IDs, duration and MFA device identifiers. Temporary role credentials and MFA codes are never persisted or logged. The MFA form accepts six ASCII digits and binds submission to both the current context and the current challenge. Switching context, cancellation, credential replacement and completion clear the form. A stale or repeated submission must not send a request. Server denial requires an explicit new authentication attempt, without automatic browser reopening or code retries. Existing version-1 private AWS imports remain readable.
- The Sources import dialog shows the context caption and sizes to its content. The source-actions popup has bounded, scrollable content on narrow layouts.

Desktop GKE service-account import and native selection are available through both public Main and Settings click routes. They are not limited to mobile/store builds.

The [roadmap](../ROADMAP.md) owns status and unresolved scope decisions. The [test map](k3d-test-map.md) owns exact proofs and source boundaries.

## How do native acceptance fixes keep the delivered app usable?

Confirmed on 2026-11-09:

- The delivered app must use its embedded OpenSSL runtime for supported client-certificate connections. A missing TLS runtime fails explicitly before creating a workspace, rather than silently selecting a backend that cannot use the configured key. Transport failure details reach the bounded request audit without authorization values, URL credentials, query strings or fragments. The compact error identifies the affected context and a concise cause. Auth failures still require the existing explicit recovery.
- Drag-and-drop, positional files and OS document-open events use the existing content-based asynchronous importer. Multiple documents are deduplicated and imports wait while that importer is busy. Invalid input is quiet in quick-open paths. Profile, lock and write failures remain actionable. Import never opens a context, runs an exec plugin or authenticates. OAuth callback URLs retain their separate owner.
- Context cards retain their existing click-to-open loader and expose adjacent tab/window choices. The duplicate inline source-management form is removed. File/paste and credential-management capabilities remain in quick-open and Sources settings. Saved views preserve independent session configuration and names.
- The existing reset action clears resource filters. The protected default is not duplicated in the named-filter list. Existing saved presets are not silently overwritten.
- Modal tasks visibly dim blocked content and provide one consistent top-right close action, respecting busy and dirty-state safeguards. Save actions use the existing vector glyph. Single-tab strips remain hidden under the existing layout rule.
- Diagnostics refreshes on entry and at a five-second cadence only while its section and window are visible. It stops when hidden. Its timer belongs to the Settings surface and adds no Kubernetes requests. Dates are stored unchanged as UTC and displayed using the system locale and local time with a short date/time format. No timezone or Snapshot prefix is required in ordinary chrome.

The alert document version becomes 2 only when saved. Version 1 loads with draft=false. Older executables may reject version 2 and must not overwrite it. This is an explicit persistence change, not a claim of bidirectional downgrade compatibility. These accepted fixes reopen qualification for the changed application sources. Historical platform/image/performance runs remain historical evidence.

### Acceptance clarifications, 2026-11-09

- Resource-dependent navigation, the small Radar/filter sidebar, its drawer and its toggle are absent without an opened context, including Settings. Settings and the context-map landing remain available. Empty resource counts do not themselves hide a valid opened context.
- Source and Event table timestamps display and copy the system-local short date/time. Canonical stored timestamps and sorting remain independent of presentation. Raw YAML and log content remain unchanged.
- Alert editor dismissal uses a close glyph at the upper-right edge. It preserves the confirmed clean/dirty draft guard. Missing context and no-match states use concise translated text without cache terminology.
- The complete standalone package owns its TLS backend. A missing bundled OpenSSL backend stops startup clearly instead of silently changing TLS implementation. No certificate-validation bypass is authorized. Native file events reuse batch import. Unsupported web/auth callback URLs are left to the platform handler, not imported as sources.

### Compact workspace controls and metric presentation

The main navigation owns the music toggle. The sidebar session label opens
Rename and shares its row with Reset Filters and alert mute. Connection
actions require a selected connection. Settings groups graphics and tab restore
under Appearance, and groups Privacy with Diagnostics under the single localized
label "Diagnostics". Table columns are edited
at their tables. Valid Sync edits are saved automatically after a short pause.
An invalid or failed save keeps the last valid settings and reports the error.

Diagnostics does not present fixed telemetry, Secret-masking or request-audit
retention rules as settings. Removing those informational rows does not enable
telemetry, weaken masking or change the existing in-memory request-audit retention.

### iOS privacy metadata

The iOS app carries its required-reason API declarations at the bundle root.
File timestamps are used for app-owned and explicitly selected files, and
preferences remain app-local. The pinned Qt Core, Qt Gui and OpenSSL manifests
are preserved unchanged in separate resource bundles for the static SDKs.
Each embedded FFmpeg framework carries its own manifest before Xcode embeds
and signs it. Its file-timestamp declarations cover bundled audio files only.
There is no tracking or developer-side data collection. This records existing
behavior, not a new permission or a relaxation of the privacy policy.

The static Qt Multimedia runtime supplies playback for alarms and music and
also links video-capture APIs into the iOS executable. The final iPhone and
iPad bundle declares that Podlord does not access the camera. Do not remove
that purpose string until a packaged build no longer links those APIs.

The source-built iOS SDK cache includes this metadata and is invalidated when
its installation inputs change. Package qualification checks the actual built
application, including missing, malformed and unexpected declarations, rather
than accepting checked-in templates alone. Local checks do not establish App
Store acceptance or replace final signing and App Store privacy disclosures.

Table accessibility names include the existing row identity, column title and
displayed value. Concealed Secret cells expose only the masked projection.
Explicit reveal and subsequent concealment update that same accessible value.

A metric surface must distinguish a missing measurement from a measured zero.
Keep internal measurement times and freshness state without labeling routine
metric values "stale". Hide empty measurements and bars with only one numeric
value. Show rounded values, configured references and visible reference markers
when measured usage and a numeric reference are both present. Use a short local date and time where the measurement
timestamp is shown. Radar quick details show a shared timestamp once and
truncate long ancillary fields. Full values remain available in the inspector.

### Contextual connection feedback and terminal hints

Confirmed on 2026-11-13. Each connection row provides its own stop or disconnect
action. Copy and endpoint actions remain available through the row context menu.
A failed terminal attempt must not block another Pod. Its feedback clears when
the resource changes or the Inspector closes, without a Dismiss action. An active
shell remains attached to its original tab and Pod.

The normal live terminal may add lightweight display hints for quoted strings,
ASCII shell variables and standalone Error/Err/Warning/Warn words. Single-quoted
variables remain string literals. Explicit ANSI colors, selection, input bytes
and alternate-screen applications take precedence. These are display hints, not
a shell parser. Scrollback retains the remote ANSI presentation.

Terminal feedback uses the actual outcome. A successful exit has no warning
indicator. Failed negotiation, invalid input, protocol errors and nonzero exits
remain visible as contextual failures. A connected shell does not add a redundant
status-message row beneath its header. Starting another attempt clears the prior
local validation message before publishing its connecting state.

## AI evidence and local YAML checks

The selected model receives the resource kind, a recognized problem code, safe
status and event reasons, and bounded facts from resources connected through the
current graph. Available creation and Event times, per-container state, conditions,
Pod QoS and configured limits can provide context. Warning Event, container-state
and condition messages are sent after best-effort redaction. Arbitrary messages
can still contain private data after screening. Full resource and Secret objects,
logs, YAML content and credentials are excluded. The answer explains the resource role in one short
sentence, distinguishes observed facts from possible causes, and gives a
read-only next check in the selected UI language.

Checking an edited YAML draft is local. If that check fails and automatic
analysis is enabled for the context, the AI receives only the fixed check reason
and, for syntax errors, its line and column. The raw draft is never part of the
AI request. The result must identify this as a local draft check, not a response
from the Kubernetes API server. Editing or discarding the draft clears this
extra evidence. An explicit analysis refresh can analyze the selected resource
without enabling automatic analysis.
