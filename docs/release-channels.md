# PodLord distribution channels

This document answers one question: what does each delivery channel do, and
what must exist before it can publish?

## Shared CI/CD policy

Pull requests and merges to `main` run the native qualification workflow.
Pages-only pushes are excluded from the main snapshot. Qualified snapshots
upload a signed Universal2 macOS package and one signed IPA for iPhone and iPad
to App Store Connect for TestFlight. They create no tag or GitHub Release and
do not submit an app or a beta for review. Manual snapshots can only run on `main`.

Snapshot marketing versions follow the UTC date as `YYYY.M.D` without leading
zeroes. Stable releases and snapshots share an ordered delivery queue. Both
Apple platforms use the same workflow run ID from the shared app-version action.
The iOS signing path uses
the latest stable Xcode on the runner and requires iOS SDK 27 or later. Apple must process
uploads before they appear in TestFlight. Tester access is managed there.

The weekly release dispatcher can start `release.yml` only when production
sources changed since the latest stable tag. The manual release workflow can
also be forced for a deliberate unchanged release.

The stable workflow passes one UTC date from the shared `app-version` action to all native packages. The latest tag identifies changes, not the next version. It reuses
only artifacts created for the same commit. A failed qualification, package,
signature or notarization stops before tag and GitHub Release creation.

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

The first hosted stable workflow run is the remaining proof for this path. It
is not safe to infer a successful notarization from local configuration.

## Snap Store qualification

The [Snap package workflow](../.github/workflows/snap.yml) wraps the checksum-verified
Linux archives from one stable GitHub release. The Snap version is that release's
tag. The workflow checks the installed strict snap on x64 and arm64 under X11
and Wayland before retaining it as an artifact. It does not publish to the Snap Store.

Snap owns updates and PodLord keeps its profile in the snap's shared user data
directory across revisions. The pilot covers kubeconfig files selected from
readable paths. Import from hidden host paths, use of the host password manager,
and host authentication helpers are not qualified in this package.

## Mac App Store

The same stable workflow prepares a Universal2 signed `Podlord.pkg`. It uses
the stored App Store application certificate, installer certificate and
provisioning profile. The Store sandbox requests only selected-file read access
and outbound network access. It does not request incoming network access.

The snapshot and stable workflows use the same pinned upload workflow. It
validates and uploads the signed artifact retained for that run without
rebuilding or submitting to App Review. Retrying a failed upload reuses the
same signed artifact. If a newer package has already uploaded, dispatch a new
snapshot on `main` instead of retrying the older package.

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
