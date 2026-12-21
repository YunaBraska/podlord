# Podlord

> Rule your clusters before they rule you.

[![Snapshot](https://github.com/YunaBraska/podlord/actions/workflows/build-merge.yml/badge.svg?branch=main)](https://github.com/YunaBraska/podlord/actions/workflows/build-merge.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

A cache-first Kubernetes console with an RTS-inspired map, resource tables,
filters, an inspector, AI analysis, container files, a terminal and port forwarding.

PodLord is built with C++ and Qt Quick. Native release validation is in progress.

**[Product site and user documentation](https://yunabraska.github.io/podlord/)**

## Start Developing

Follow the [native build and launch instructions](native/README.md) for the
pinned toolchain. On macOS, use `make build`, `make test`, `make run`, `make check` (full local checks) or `make package` (local package only). The launch target uses a separate development profile.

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
- [Architecture decisions](doc/adr/0015-cpp-rewrite-for-performance-and-device-coverage.md)
- [Roadmap](doc/ROADMAP.md)

## Test

```sh
make check
sh scripts/test-native-kubernetes.sh
```

The first command builds and runs native tests, benchmarks and coverage reports.
The second exercises real, disposable local Kubernetes and requires the Docker
CLI with a compatible local runtime. Owned test containers and data are cleaned up.

Native qualification targets 95% line and 85% branch coverage overall, plus
90% branch coverage for named critical components. A miss produces a warning.
Basic and Fusion style runs check the same behavior under different UI styles.

## Qualification and Release

Merging app changes to `main` starts a [snapshot](.github/workflows/build-merge.yml)
for TestFlight, not a public release or App Review. Website-only changes skip the app build.

- [Distribution channels and release checks](docs/release-channels.md)
- [Published downloads](https://github.com/YunaBraska/podlord/releases)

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
