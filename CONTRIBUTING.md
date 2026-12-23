# Contributing

PodLord is a C++ and Qt Quick application. See [native/README.md](native/README.md)
for supported toolchains, platform builds and local launch instructions.

## Test

From the repository root:

```sh
sh scripts/test-native.sh
sh scripts/test-native-kubernetes.sh
```

The Kubernetes suite uses an owned, disposable local cluster. Check its cleanup
result before relying on the evidence. For a smaller change, run the relevant
CTest scenario in your configured native build directory.

Use `native.<area>.<feature>_<scenario>` for new CTest cases. For example,
`native.ui.radar_compact_controls_Basic` belongs to UI, then radar. Keep each
leaf independent and runnable in its own process. Group related scenarios by
name and use CTest's case-level parallelism. Share setup with a CTest fixture
only when its measured cost matters and each case can still restore its own
state. Do not make one test depend on another test's result or data.

`scripts/test-native.sh` selects test workers from the available CPUs and memory.
Set `PODLORD_TEST_JOBS` to a positive integer only when benchmarking a specific
worker count. The generated `coverage/test-plan.json` records the worker budget
and a summary of the CTest tree. Features with fewer than ten cases are grouped
under `other` in this report only. For a focused run, use CTest's name filter:

```sh
ctest --test-dir "${PODLORD_NATIVE_BUILD_DIR:-${XDG_CACHE_HOME:-$HOME/.cache}/podlord/native-build}" \
    --tests-regex '^native\.ui\.radar_'
```

## Change rules

- Keep Kubernetes requests inside the native client and its request queue.
- Never log kubeconfig content, tokens, certificates or Secret values.
- Add a behavior test for reproducible fixes and run the affected UI journey.
- Keep UI controls keyboard accessible and translated.
- Update the applicable specification or decision when behavior changes.
- Keep generated packages, profiles and local credentials out of git.

Use concise Conventional Commits such as `fix: preserve selection after refresh`.
