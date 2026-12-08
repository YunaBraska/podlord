# Podlord

> Rule your clusters before they rule you.

[![CI](https://github.com/YunaBraska/podlord/actions/workflows/ci.yml/badge.svg)](https://github.com/YunaBraska/podlord/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A cache-first Kubernetes console with an RTS-inspired map, resource tables,
filters, an inspector, AI analysis, container files, a terminal and port forwarding.

PodLord is built with C++ and Qt Quick. Native release validation is in progress.

**[Product site and user documentation](https://yunabraska.github.io/podlord/)**

## Start Developing

Follow the [native build and launch instructions](native/README.md) for the
pinned toolchain and a separate application profile. From the repository root,
with that toolchain configured:

```sh
cmake -S native -B ../podlord-native-build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build ../podlord-native-build --target podlord-native --parallel 4
```

The native guide includes platform launch paths. Kubeconfigs are explicitly
imported into immutable, app-owned snapshots. Normal use does not modify the
original file or require `kubectl`, Docker or a browser frontend. Confirmed
browser authentication opens the system browser.

## Product And Platform Contract

The first complete native release targets macOS, Windows, Linux, Android and
iOS. A passing desktop build alone does not establish that release. Packages
must include their application runtimes and pass the applicable installation,
function, visual and performance checks.

- [Operational specification](doc/spec/podlord-operational-spec.md)
- [Public behavior, Kubernetes scenarios and current evidence](doc/spec/k3d-test-map.md)
- [Native release gates and reference policy](doc/adr/0035-native-preflight-gates-before-release.md)
- [Distribution channels and publisher prerequisites](docs/release-channels.md)
- [Architecture decisions](doc/adr/0015-cpp-rewrite-for-performance-and-device-coverage.md)
- [Roadmap](doc/ROADMAP.md)

## Test

```sh
sh scripts/test-native.sh
sh scripts/test-native-kubernetes.sh
```

The first command builds and runs native tests, benchmarks and coverage reports.
The second exercises real, disposable local Kubernetes and requires the Docker
CLI with a compatible local runtime. Owned test containers and data are cleaned up.

Native qualification requires 95% line and 85% branch coverage overall, plus
90% branch coverage for named critical components. A miss fails qualification.
Basic and Fusion style runs check the same behavior under different UI styles.

## Qualification and Release

Every pull request and merge to `main` runs the same native qualification.
Merges do not create a tag, GitHub Release or published snapshot. The
[native qualification workflow](.github/workflows/native-qualify.yml) can also
be started manually to collect checked artifacts. The [Store preparation
workflow](.github/workflows/app-store.yml) prepares native macOS packaging
without uploading to the Store.

Existing [published releases](https://github.com/YunaBraska/podlord/releases)
and installation channels may predate this source tree. Native distribution names start
with `podlord-native-`. Final platform support and remaining blockers belong in
the linked specification and test map, not an inferred download promise.

Stable releases package the qualified artifacts separately. Direct macOS ZIP
and DMG assets are Developer ID signed and notarized. The native Mac App Store
package is prepared in the same release. Uploading that package is a separate,
explicit workflow until the first Store delivery is accepted.

## Native Screenshots

[![C++ context map](docs/Page/assets/screenshots/native-map.png)](docs/Page/assets/screenshots/native-map.png)

The [resource explorer](docs/Page/assets/screenshots/native-resources.png) and
[YAML inspector](docs/Page/assets/screenshots/native-inspector-yaml.png) also
show the C++ application against disposable local Kubernetes data. The
[container file editor](docs/Page/assets/screenshots/native-files-editor.png)
uses a local Kubernetes test fixture. The [AI report](docs/Page/assets/screenshots/demo-ai.svg)
and [file browser](docs/Page/assets/screenshots/demo-files.svg) are illustrative
examples with fictional resources.

## Contributing And Security

See [CONTRIBUTING.md](CONTRIBUTING.md), [Code of Conduct](CODE_OF_CONDUCT.md)
and [SECURITY.md](SECURITY.md). Keep behavior explicit, protect credentials and
Secrets, and use the owned Kubernetes request queue.

Bugs and ideas belong in the [issue tracker](https://github.com/YunaBraska/podlord/issues/new).
Support is welcome through [GitHub Sponsors](https://github.com/sponsors/YunaBraska),
[Buy Me a Coffee](https://buymeacoffee.com/YunaBraska),
[Ko-fi](https://ko-fi.com/YunaBraska) or [Liberapay](https://liberapay.com/YunaBraska).

## License

Project code is [MIT licensed](LICENSE). Bundled libraries retain their own
[licenses and notices](native/licenses/THIRD-PARTY-NOTICES.txt).
