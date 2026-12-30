# PodLord distribution channels

## Shared CI/CD policy

| Trigger | Result |
|---|---|
| [Pull request](../.github/workflows/build-pr.yml) | Drafts check syntax. Ready PRs check the affected app or website, or both. |
| [Snapshot on main](../.github/workflows/build-merge.yml) | After qualification, upload signed macOS and iPhone/iPad packages to TestFlight. No tag or GitHub Release. Website-only pushes skip this workflow. |
| [Release](../.github/workflows/release.yml) with `macos_preflight` | Sign and notarize direct Mac downloads without TestFlight, store submission or publication. |
| Weekly release | Publish only when product files changed since the last stable tag. A manual run can request an unchanged release with `force`. |

For artifacts without delivery, run [native qualification](../.github/workflows/native-qualify.yml)
or [Mac App Store packaging](../.github/workflows/app-store.yml) manually.

[Delivery](../.github/workflows/delivery.yml) queues snapshots and releases on `main`.
A matching PR supplies the desktop preview link. Both Store archives are
always built on `main`. Manual snapshots repeat all platform tests.
All platforms use one UTC date (`YYYY.M.D`). Both Apple packages use the GitHub
run ID as their build number. The iPhone and iPad IPA requires a stable Xcode
with iOS SDK 27 or later. Apple processes uploads before testers can access them.
These workflows do not submit builds for beta or public review.

For each Apple platform, a stable release reuses an eligible TestFlight build
from a successful snapshot of the same commit and version. If none matches,
it signs the verified Store archives and uploads the result. Pending processing or missing export information
on a matching build stops delivery when no eligible alternative exists.
Native tests and signing and notarization of direct downloads precede tagging.
Store signing and uploads are separate from publication.
After publication, [Distribution](../.github/workflows/distribution.yml) runs macOS,
iPhone/iPad, Chocolatey and Snap publication independently. To retry one destination
on main, select the released version and its target. Apple reuses a signed package from distribution or signs the original native
archives from the release run. Both expire after 14 days. Missing inputs stop
that destination without rebuilding a different revision.

## GitHub Releases and direct downloads

The stable workflow creates the GitHub Release only after native qualification.
It publishes Windows, Linux, and two direct macOS assets per architecture:
`podlord-native-macos-arm64.zip`, `podlord-native-macos-arm64.dmg`,
`podlord-native-macos-x64.zip`, and `podlord-native-macos-x64.dmg`.

The macOS ZIP and DMG contain an app signed with the existing Developer ID
certificate. CI signs and submits the DMG once per architecture. It requires
Apple to accept the image and validates the notarization tickets for both the
DMG and the identical signed app before creating the update ZIP. Direct releases
include a signed Sparkle feed for each ZIP, `appcast-macos-arm64.xml` and
`appcast-macos-x64.xml`. Configure the matching repository variable
`MACOS_UPDATE_PUBLIC_KEY` and the following secrets:

- `MACOS_SIGNING_CERTIFICATE`
- `MACOS_SIGNING_CERTIFICATE_PASSWORD`
- `MACOS_NOTARY_ISSUER_ID`
- `MACOS_NOTARY_KEY`
- `MACOS_NOTARY_KEY_ID`
- `MACOS_UPDATE_PRIVATE_KEY`

Run `macos_preflight` to verify signing and notarization before publishing.
Install the first Sparkle build manually, then verify the next update on both Mac architectures.

## Snap Store qualification

The [Snap package workflow](../.github/workflows/snap.yml) wraps the checksum-verified
Linux archives from one stable GitHub release. The Snap version is that release's
tag. The workflow checks the installed strict snap on x64 and arm64 under X11
and Wayland. Only Distribution publishes the verified packages to the stable
channel using `SNAPCRAFT_STORE_CREDENTIALS`. PRs and standalone builds only test.

Snap owns updates and PodLord keeps its profile in the snap's shared user data
directory across revisions. The pilot covers kubeconfig files selected from
readable paths. Import from hidden host paths, use of the host password manager,
and host authentication helpers are not qualified in this package.

## Mac App Store

The same stable workflow prepares a Universal2 signed `Podlord.pkg`. It uses
the stored App Store application certificate, installer certificate and
provisioning profile. The Store sandbox requests only selected-file read access
and outbound network access. It does not request incoming network access.

Retry a failed upload job with its retained signed artifact. If a newer build
has already uploaded, start a new snapshot on `main` instead.

Required repository secrets already exist:

- `MACOS_APP_STORE_APPLICATION_CERTIFICATE`
- `MACOS_APP_STORE_CERTIFICATE_PASSWORD`
- `MACOS_APP_STORE_INSTALLER_CERTIFICATE`
- `MACOS_APP_STORE_PROFILE`

## Google Play

PodLord already uses the permanent Android package identifier
`berlin.yuna.podlord`. Google Play requires a Play Console developer account,
an app record with that exact package identifier, Play App Signing, a signed
Android App Bundle, and a strictly increasing Android `versionCode`. None of
those publisher credentials are stored in this repository today.

The Android package derives `versionCode` from the same three-part release
version as every other PodLord package: `major * 1,000,000 + minor * 1,000 +
patch`. This keeps `2026.10.27` as code `2026010027` and makes Google reject an
accidental downgrade before any upload is attempted.

Before CI can upload, create the Play app and store only these release-specific
values as repository secrets:

- `ANDROID_UPLOAD_KEYSTORE`
- `ANDROID_UPLOAD_KEYSTORE_PASSWORD`
- `ANDROID_UPLOAD_KEY_ALIAS`
- `ANDROID_UPLOAD_KEY_PASSWORD`
- `GOOGLE_PLAY_SERVICE_ACCOUNT_JSON`

The service account must have release access only to PodLord. The first target
should be internal testing. If the Play developer account is personal and was
created after 2023-11-13, Google requires a closed test with 12 opted-in testers
for 14 days before production access.

No upload workflow is installed yet because a workflow without the Play account,
app record, signing key, and service account would only create permanent failed
runs. The Android build remains available through the pinned native Android
instructions in `native/README.md`.

## Setapp

The direct macOS output provides the required Developer ID signing,
notarization, arm64/x86_64 support and a clean ZIP. It is not a Setapp archive.
Setapp additionally requires developer acceptance, an approved bundle
identifier, its update security policy and icon layout, plus Framework or
Vendor API integration. It also forbids the direct channel's proprietary
updater and licensing behavior.

Do not upload a direct GitHub package to Setapp. After Setapp accepts PodLord,
add their assigned identifier and integration settings as repository secrets,
then add a separate signed Setapp build. Its first upload must follow the
Setapp portal flow. This keeps the Store, direct, and Setapp channels honest
about their different update and entitlement rules.
