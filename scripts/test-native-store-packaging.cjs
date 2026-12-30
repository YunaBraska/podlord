'use strict';
const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const os = require('node:os');
const path = require('node:path');
const {spawnSync} = require('node:child_process');
const root = path.resolve(__dirname, '..');
const packageScript = path.join(__dirname, 'package-app-store.sh');
const mergeScript = path.join(__dirname, 'merge-native-macos-apps.sh');
const mac = process.platform === 'darwin';

// Execute the owning report/publish phase without SDK builds, signing credentials or devices.
// Native package validity remains covered by the existing physical-package checks.
for (const platform of ['macos', 'linux']) {
    for (const [scenario, installed, download, dependencies, valid] of [
        ['below targets', '42', '43', 'pass', true],
        ['at targets', '100000000', '50000000', 'pass', true],
        ['over targets', '100000001', '50000001', 'pass', true],
        ['empty installed payload', '0', '43', 'pass', false],
        ['empty archive', '42', '0', 'pass', false],
        ['malformed installed measurement', 'NaN', '43', 'pass', false],
        ['malformed archive measurement', '42', 'NaN', 'pass', false],
        ['unavailable archive measurement', '42', 'unavailable', 'pass', false],
        ...(platform === 'macos' ? [['dependency failure over targets', '100000001', '50000001', 'fail', false]] : []),
    ]) {
        test(`${platform} package report preserves advisory evidence: ${scenario}`, async t => {
            const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-size-report-'));
            t.after(() => fs.rm(directory, {recursive: true, force: true}));
            const source = await fs.readFile(path.join(__dirname, `check-native-${platform}-package.sh`), 'utf8');
            const marker = platform === 'macos' ? 'DOWNLOAD=$(/usr/bin/stat' : 'find "$OUTPUT/podlord" -type f -printf';
            assert.ok(source.includes(marker));
            const bin = path.join(directory, 'bin'), work = path.join(directory, 'work'), output = path.join(directory, 'out');
            const evidence = platform === 'macos' ? path.join(work, 'evidence') : output;
            const app = path.join(evidence, platform === 'macos' ? 'podlord-native.app' : 'podlord');
            await fs.mkdir(path.join(app, 'Contents/MacOS'), {recursive: true});
            await fs.mkdir(bin);
            await fs.mkdir(work, {recursive: true});
            await fs.writeFile(path.join(app, 'Contents/MacOS/podlord-native'), 'retained payload');
            for (const file of ['podlord-native.zip', 'libraries.txt', 'runtime-dependencies.txt']) await fs.writeFile(path.join(evidence, file), 'retained evidence');
            // Only the external filesystem tools are controlled. Reporting and publication run unchanged.
            for (const [name, body] of [
                ['stat', 'if [ "$TEST_DOWNLOAD" = unavailable ]; then exit 29; fi; printf "%s\\n" "$TEST_DOWNLOAD"'],
                ['find', 'printf "%s\\n" "$TEST_INSTALLED"'],
                ['ldd', 'printf "fixture C library\\n"'],
                ['sha256sum', 'exec /usr/bin/shasum -a 256 "$@"'],
            ]) await fs.writeFile(path.join(bin, name), `#!/bin/sh\n${body}\n`, {mode: 0o700});
            const phase = source.slice(source.indexOf(marker));
            // macOS deliberately pins stat by absolute path. Bind that external command locally, not globally.
            const result = spawnSync('/bin/sh', ['-eu', '-c', `stat() { "${bin}/stat" "$@"; }\n${phase.replaceAll('/usr/bin/stat', 'stat')}`], {
                encoding: 'utf8', timeout: 10000,
                env: {...process.env, PATH: `${bin}:${process.env.PATH}`, WORK: work, OUTPUT: output, APP: app,
                    ARCH: platform === 'macos' ? 'arm64' : 'x64', STORE: 'OFF', DEPENDENCIES: dependencies,
                    TEST_INSTALLED: installed, TEST_DOWNLOAD: download},
            });
            assert.ifError(result.error);
            assert.equal(result.signal, null, result.stderr);
            assert.equal(result.status === 0, valid, result.stdout + result.stderr);
            if (valid || dependencies === 'fail') {
                const report = await fs.readFile(path.join(output, 'package-evidence.txt'), 'utf8');
                assert.match(report, /Advisory targets:/);
                assert.ok(report.includes(installed) && report.includes(download));
                assert.equal(await fs.readFile(path.join(output, platform === 'macos' ? 'podlord-native.app/Contents/MacOS/podlord-native' : 'podlord/Contents/MacOS/podlord-native'), 'utf8'), 'retained payload');
                assert.ok((await fs.stat(path.join(output, platform === 'macos' ? 'podlord-native.zip' : 'podlord-native-linux-x64.tar.gz'))).size > 0);
                if (scenario.includes('over targets')) {
                    for (const metric of ['installed', 'download']) assert.match(report, new RegExp(`WARNING: package-size advisory:.*metric=${metric} measured_bytes=\\d+ target_bytes=\\d+`));
                    assert.match(result.stderr, /WARNING: package-size advisory:/);
                } else assert.doesNotMatch(report, /WARNING:/);
            }
            if (dependencies === 'fail') assert.match(result.stderr, /Package gate failed/);
        });
    }
}

for (const [scenario, measurement, valid] of [
    ['below target', '42 /data/app/base.apk\n', true],
    ['at target', '100000000 /data/app/base.apk\n', true],
    ['over target', '100000001 /data/app/base.apk\n', true],
    ['empty measurement', '', false],
    ['empty installed payload', '0 /data/app/base.apk\n', false],
    ['negative measurement', '-1 /data/app/base.apk\n', false],
    ['malformed measurement', '1e8 /data/app/base.apk\n', false],
    ['unsafe total', '9007199254740991 /data/app/base.apk\n1 /data/app/extra\n', false],
    ['unavailable measurement', null, false],
]) {
    test(`Android public size report: ${scenario}`, async t => {
        const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-android-size-'));
        t.after(() => fs.rm(directory, {recursive: true, force: true}));
        const source = await fs.readFile(path.join(__dirname, 'test-native-android-device.sh'), 'utf8');
        const marker = 'node - "$out" <<\'NODE\'\n';
        assert.ok(source.includes(marker));
        const report = source.split(marker).at(-1).split('\nNODE')[0];
        if (measurement !== null) await fs.writeFile(path.join(directory, 'installed-regular-file-bytes.txt'), measurement);
        await fs.writeFile(path.join(directory, 'system-image.txt'), 'system-images;android-36;google_apis;arm64-v8a\n');
        await fs.writeFile(path.join(directory, 'page-size.txt'), '4096\n');
        const result = spawnSync(process.execPath, ['-', directory], {input: report, encoding: 'utf8', timeout: 10000});
        assert.ifError(result.error);
        assert.equal(result.status === 0, valid, result.stdout + result.stderr);
        if (valid) {
            const data = JSON.parse(await fs.readFile(path.join(directory, 'result.json'), 'utf8'));
            assert.equal(data.status, 'passed');
            assert.equal(data.sizePolicy, 'advisory');
            assert.equal(data.installedRegularFileBytes, Number(measurement.split(' ')[0]));
            assert.equal(data.installedLimitBytes, 100000000);
            assert.equal(data.sizeStatus, scenario === 'over target' ? 'advisory-exceeded' : 'within-target');
            if (scenario === 'over target') assert.match(result.stderr, /WARNING: package-size advisory:.*measured_bytes=100000001 target_bytes=100000000/);
            else assert.equal(data.warnings.length, 0);
        } else await assert.rejects(fs.access(path.join(directory, 'result.json')), {code: 'ENOENT'});
    });
}

for (const [scenario, bytes, valid, commandStatus = 0] of [
    ['over target', '50000001', true],
    ['empty', '0', false],
    ['missing', '', false],
    ['negative', '-1', false],
    ['fractional', '1.5', false],
    ['malformed', 'NaN', false],
    ['failed with partial output', '50000001', false, 29],
    ['failed without output', '', false, 31],
]) {
    test(`release collector keeps size advisory artifacts: ${scenario}`, async t => {
        const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-release-size-'));
        t.after(() => fs.rm(directory, {recursive: true, force: true}));
        const workflow = await fs.readFile(path.join(root, '.github/workflows/native-qualify.yml'), 'utf8');
        const step = ciStep(workflow, 'Collect verified native desktop candidates');
        const script = step.split('        run: |\n')[1].split('\n').map(line => line.replace(/^ {10}/, '')).join('\n');
        for (const relative of [
            'native-package-direct-macos-latest-source/native-package/podlord-native.zip',
            'native-package-direct-macos-15-intel-source/native-package/podlord-native.zip',
            'release-windows-x86_64/podlord-windows-x64.zip',
            'native-linux-trial-x64-source/package/podlord-native-linux-x64.tar.gz',
            'native-linux-trial-arm64-source/package/podlord-native-linux-arm64.tar.gz',
        ]) {
            const file = path.join(directory, 'native-input', relative);
            await fs.mkdir(path.dirname(file), {recursive: true});
            await fs.writeFile(file, 'retained candidate');
        }
        const bin = path.join(directory, 'bin'); await fs.mkdir(bin);
        await fs.writeFile(path.join(bin, 'wc'), '#!/bin/sh\nprintf "%s\\n" "$TEST_BYTES"\nexit "$TEST_WC_STATUS"\n', {mode: 0o700});
        await fs.writeFile(path.join(bin, 'sha256sum'), '#!/bin/sh\nexec /usr/bin/shasum -a 256 "$@"\n', {mode: 0o700});
        const result = spawnSync('/bin/sh', ['-eu', '-c', script], {cwd: directory, encoding: 'utf8', timeout: 10000,
            env: {...process.env, PATH: `${bin}:${process.env.PATH}`, SOURCE_COMMIT: 'source', TEST_BYTES: bytes, TEST_WC_STATUS: String(commandStatus)}});
        assert.ifError(result.error);
        assert.equal(result.status, valid ? 0 : commandStatus || 1, result.stdout + result.stderr);
        if (valid) {
            assert.equal(await fs.readFile(path.join(directory, 'native-candidate/podlord-native-win-x64.zip'), 'utf8'), 'retained candidate');
            assert.match(await fs.readFile(path.join(directory, 'native-candidate/size-evidence.txt'), 'utf8'), /measured_bytes=50000001 target_bytes=50000000/);
            assert.equal((await fs.readFile(path.join(directory, 'native-candidate/SHA256SUMS'), 'utf8')).trim().split('\n').length, 5);
            const release = await fs.readFile(path.join(root, '.github/workflows/delivery.yml'), 'utf8');
            const beforeSigning = ciJob(release, 'direct_macos').split('/apple-signing')[0];
            const verify = beforeSigning.match(/        run: \|\n((?:          .*\n)+)/)?.[1];
            assert.ok(verify, 'Verify the collected packages before preparing Sparkle or importing credentials');
            const check = (commit = 'source') => spawnSync('/bin/sh', ['-eu', '-c', verify], {
                cwd: directory, encoding: 'utf8', env: {PATH: process.env.PATH, GITHUB_SHA: commit}
            });
            assert.equal(check('other').status, 1);
            const intel = path.join(directory, 'native-candidate/podlord-native-macos-x64.zip');
            await fs.unlink(intel);
            assert.equal(check().status, 1);
            await fs.writeFile(intel, 'changed after qualification');
            assert.equal(check().status, 1);
            await fs.writeFile(intel, 'retained candidate');
            const verified = check();
            assert.equal(verified.status, 0, verified.stderr);
            assert.equal((await fs.readdir(path.join(directory, 'release-assets'))).length, 3);
        } else assert.match(result.stderr, commandStatus ? /Candidate download measurement failed/ : /Invalid candidate download measurement/);
    });
}

for (const [scenario, output, status] of [
    ['partial output', '42\n', 29],
    ['no output', '', 31],
]) {
    test(`Store installed measurement preserves command failure: ${scenario}`, async t => {
        const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-store-measurement-'));
        t.after(() => fs.rm(directory, {recursive: true, force: true}));
        const source = await fs.readFile(packageScript, 'utf8');
        const measurement = source.indexOf('find "$APP" -type f -exec /usr/bin/stat');
        assert.ok(measurement > 0);
        const script = source.slice(source.lastIndexOf('\n', measurement) + 1);
        const result = spawnSync('/bin/sh', ['-eu', '-c',
            `find() { printf '%s' "$TEST_OUTPUT"; return "$TEST_STATUS"; }\n${script}`], {
            encoding: 'utf8', timeout: 10000,
            env: {...process.env, APP: directory, DIST: directory, TEST_OUTPUT: output,
                TEST_STATUS: String(status), version: '1.2.3', build_number: '4.5.6'},
        });
        assert.ifError(result.error);
        assert.equal(result.status, status, result.stdout + result.stderr);
        await assert.rejects(fs.access(path.join(directory, 'native-build.txt')), {code: 'ENOENT'});
    });
}

for (const [scenario, bytes, valid] of [
    ['below target', '42', true],
    ['at target', '200000000', true],
    ['over target', '200000001', true],
    ['missing', '', false],
    ['empty payload', '0', false],
    ['negative', '-1', false],
    ['fractional', '1.5', false],
    ['malformed', 'NaN', false],
    ['out-of-range integer', '99999999999999999999999999', false],
]) {
    test(`Universal2 Store installed size advisory: ${scenario}`, async t => {
        const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-store-installed-size-'));
        t.after(() => fs.rm(directory, {recursive: true, force: true}));
        const source = await fs.readFile(packageScript, 'utf8');
        const marker = 'case "$INSTALLED" in';
        assert.ok(source.includes(marker));
        const script = source.slice(source.indexOf(marker));
        const app = path.join(directory, 'Podlord.app'); await fs.mkdir(app);
        await fs.writeFile(path.join(app, 'retained-payload'), 'signed input bytes');
        const result = spawnSync('/bin/sh', ['-eu', '-c', script], {encoding: 'utf8', timeout: 10000,
            env: {...process.env, DIST: directory, INSTALLED: bytes, version: '1.2.3', build_number: '4.5.6'}});
        assert.ifError(result.error);
        assert.equal(result.status, valid ? 0 : 1, result.stdout + result.stderr);
        assert.equal(await fs.readFile(path.join(app, 'retained-payload'), 'utf8'), 'signed input bytes');
        if (valid) {
            const evidence = await fs.readFile(path.join(directory, 'size-evidence.txt'), 'utf8');
            assert.ok(evidence.includes(`Universal2 Store installed bytes: ${bytes}\n`));
            assert.match(evidence, /Advisory installed target: 200000000/);
            assert.match(await fs.readFile(path.join(directory, 'native-build.txt'), 'utf8'), /architectures=arm64 x86_64/);
            if (scenario === 'over target') {
                assert.match(evidence, /WARNING: package-size advisory:.*metric=installed measured_bytes=200000001 target_bytes=200000000/);
                assert.match(result.stderr, /WARNING: package-size advisory:/);
            } else assert.doesNotMatch(evidence, /WARNING:/);
        } else {
            assert.match(result.stderr, /Invalid Universal2 Store installed measurement/);
            await assert.rejects(fs.access(path.join(directory, 'native-build.txt')), {code: 'ENOENT'});
        }
    });
}

for (const [name, args, expected] of [
    ['missing arguments', [], /Usage:/],
    ['invalid marketing version', ['1.0;exit', '1'], /Invalid marketing version/],
    ['leading-zero marketing version', ['01.0.0', '1'], /Invalid marketing version/],
    ['shared run ID reaches signing boundary', ['2026.12.20', '50623224176'], /APP_STORE_BUNDLE_ID/],
    ['too many build components', ['1.0.0', '1.2.3.4'], /Build number/],
    ['multiline build number', ['1.0.0', '123\ninvalid'], /Build number/],
    ['invalid build characters', ['1.0.0', '1;exit'], /Build number/],
    ['valid single-component build reaches signing boundary', ['1.0.0', '1'], /APP_STORE_BUNDLE_ID/],
    ['valid three-component build reaches signing boundary', ['1.0.0', '12.1.0'], /APP_STORE_BUNDLE_ID/],
]) {
    test(name, {skip: !mac}, () => {
        const env = {...process.env};
        delete env.APP_STORE_BUNDLE_ID;
        const result = spawnSync('/bin/sh', [packageScript, ...args], {cwd: root, env, encoding: 'utf8'});
        assert.notEqual(result.status, 0);
        assert.match(result.stderr, expected);
    });
}

for (const [stage, code, calls] of [
    ['configure', 17, ['configure']],
    ['build', 23, ['configure', 'build']],
    ['test', 8, ['configure', 'build', 'test']],
    ['none', 0, ['configure', 'build', 'test']],
]) {
    test(`Store CI preserves SDK arguments, logs and exit status: ${stage}`, {skip: !mac}, async t => {
        const workflow = await fs.readFile(path.join(root, '.github/workflows/native.yml'), 'utf8');
        const step = ciStep(workflow, 'Verify native Mac App Store boundaries');
        const body = step.split('        run: |\n')[1];
        assert.ok(body, 'Store workflow must expose its actual shell entrypoint');
        const script = body.split('\n').map(line => line.replace(/^ {10}/, '')).join('\n');
        const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-store-ci guard-'));
        t.after(() => fs.rm(directory, {recursive: true, force: true}));
        const bin = path.join(directory, 'bin');
        await fs.mkdir(bin);
        // Only external build tools are controlled. The owning workflow runs unchanged.
        await fs.writeFile(path.join(bin, 'cmake'), `#!/bin/sh
set -eu
stage=configure
[ "$1" != --build ] || stage=build
printf '%s\\n' "$stage" >> "$RUNNER_TEMP/calls"
if [ "$stage" = configure ]; then
    prefix=0; ssl=0
    for arg in "$@"; do
        [ "$arg" != "-DCMAKE_PREFIX_PATH=$CMAKE_PREFIX_PATH" ] || prefix=1
        [ "$arg" != "-DOPENSSL_ROOT_DIR=$OPENSSL_ROOT_DIR" ] || ssl=1
    done
    [ "$prefix" -eq 1 ] && [ "$ssl" -eq 1 ] || exit 31
fi
printf 'fixture-%s\\n' "$stage"
[ "$PODLORD_FAIL_STAGE" != "$stage" ] || exit "$PODLORD_FAIL_CODE"
`, {mode: 0o700});
        await fs.writeFile(path.join(bin, 'ctest'), `#!/bin/sh
printf 'test\\n' >> "$RUNNER_TEMP/calls"
printf 'fixture-test\\n'
[ "$PODLORD_FAIL_STAGE" != test ] || exit "$PODLORD_FAIL_CODE"
`, {mode: 0o700});
        const result = spawnSync('/bin/sh', ['-eu', '-c', script], {
            cwd: root, encoding: 'utf8', timeout: 10000,
            env: {...process.env, PATH: `${bin}:/usr/bin:/bin`, RUNNER_TEMP: directory,
                CMAKE_PREFIX_PATH: '/fixture/qt sdk;/fixture/yaml;/fixture/openssl', OPENSSL_ROOT_DIR: '/fixture/openssl',
                PODLORD_FAIL_STAGE: stage, PODLORD_FAIL_CODE: String(code)},
        });
        assert.ifError(result.error);
        assert.equal(result.status, code, result.stdout + result.stderr);
        assert.ok(result.stdout.includes(`fixture-${stage === 'none' ? 'test' : stage}`), 'Build/test output must remain visible on failure');
        assert.deepEqual((await fs.readFile(path.join(directory, 'calls'), 'utf8')).trim().split('\n'), calls);
    });
}

test('merger preserves an existing output', {skip: !mac}, async t => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-store-guard-'));
    t.after(() => fs.rm(directory, {recursive: true, force: true}));
    const output = path.join(directory, 'existing.app');
    await fs.mkdir(output);
    await fs.writeFile(path.join(output, 'owned-data'), 'keep');
    const result = spawnSync('/bin/sh', [mergeScript, 'missing-arm.zip', 'missing-x64.zip', output], {encoding: 'utf8'});
    assert.notEqual(result.status, 0);
    assert.match(result.stderr, /Output already exists/);
    assert.equal(await fs.readFile(path.join(output, 'owned-data'), 'utf8'), 'keep');
});

test('archive cannot write through an escaping symlink', {skip: !mac}, async t => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-store-archive-'));
    t.after(() => fs.rm(directory, {recursive: true, force: true}));
    const fixture = path.join(directory, 'fixture');
    const bundle = path.join(fixture, 'podlord-native.app');
    const outside = path.join(directory, 'outside');
    await fs.mkdir(bundle, {recursive: true});
    await fs.mkdir(outside);
    const link = path.join(bundle, 'escape');
    await fs.symlink(outside, link);
    const archive = path.join(directory, 'escape.zip');
    let zipped = spawnSync('/usr/bin/zip', ['-y', archive, 'podlord-native.app/escape'], {cwd: fixture});
    assert.equal(zipped.status, 0);
    await fs.unlink(link);
    await fs.mkdir(link);
    await fs.writeFile(path.join(link, 'written'), 'must not escape');
    zipped = spawnSync('/usr/bin/zip', [archive, 'podlord-native.app/escape/written'], {cwd: fixture});
    assert.equal(zipped.status, 0);
    const output = path.join(directory, 'merged.app');
    const result = spawnSync('/bin/sh', [mergeScript, archive, archive, output], {encoding: 'utf8'});
    assert.notEqual(result.status, 0);
    assert.deepEqual(await fs.readdir(outside), []);
    await assert.rejects(fs.access(output), {code: 'ENOENT'});
});

function ciStep(workflow, name) {
    const step = workflow.split('\n      - ').find(block =>
        block.replace(/^name: [^\w\s]+ /u, 'name: ').startsWith(`name: ${name}\n`));
    assert.ok(step, `Missing workflow step: ${name}`);
    return step;
}

function ciJob(workflow, name) {
    const heading = `\n  ${name}:\n`;
    assert.ok(workflow.includes(heading), `Required independent job is missing: ${name}`);
    return workflow.split(heading)[1].split(/\n  [a-z][a-z0-9_-]*:\n/)[0];
}

test('native packages never default to a placeholder version', async () => {
    for (const name of ['ci', 'app-store', 'native', 'native-qualify', 'native-linux-package']) {
        const flow = await fs.readFile(path.join(root, '.github/workflows', name + '.yml'), 'utf8');
        assert.doesNotMatch(flow, /0\.1\.0/, name);
        if (['ci', 'app-store'].includes(name)) {
            assert.match(ciJob(flow, 'version'), /workflows\/wc_app_version\.yml@[a-f0-9]{40}/);
            assert.match(ciJob(flow, 'version'), /version: \$\{\{ inputs.version \}\}/);
            assert.match(ciJob(flow, 'native-preflight'), /needs\.version\.outputs\.version/);
        } else {
            assert.match(flow, /version:\n +description:[^\n]+\n +required: true/);
        }
    }
});

test('pull requests and snapshots reuse the same native qualification', async () => {
    const workflow = await fs.readFile(path.join(root, '.github/workflows/ci.yml'), 'utf8');
    const request = await fs.readFile(path.join(root, '.github/workflows/build-pr.yml'), 'utf8');
    const snapshot = await fs.readFile(path.join(root, '.github/workflows/build-merge.yml'), 'utf8');
    const pullRequest = request.split('  pull_request:\n')[1].split('\n  workflow_dispatch:')[0];
    const snapshotPush = snapshot.split('  push:\n')[1].split('\n  workflow_dispatch:')[0];
    assert.doesNotMatch(pullRequest, /paths|branches|if:/);
    for (const path of ['README.md', 'docs/Page/**', 'docs/app-store/**', '.github/workflows/product-pages.yml'])
        assert.ok(snapshotPush.includes('      - ' + path));
    assert.match(ciJob(request, 'scope'), /wc_app_changes\.yml@[a-f0-9]{40}/);
    for (const name of ['build', 'windows', 'snap'])
        assert.ok(ciJob(request, name).includes("contains(fromJSON(needs.scope.outputs.required || '[]'), '" + name + "')"));
    assert.match(ciJob(request, 'ci'), /needs: \[scope, build, windows, snap\]/);
    assert.match(ciJob(request, 'ci'), /actions\/app-check@[a-f0-9]{40}/);
    const events = pullRequest.split('types:')[1].match(/\w+/g);
    assert.deepEqual(events.sort(), ['converted_to_draft', 'opened', 'ready_for_review', 'reopened', 'synchronize']);
    assert.doesNotMatch(request, /pages: write|id-token: write|wc_product_pages/);
    assert.match(ciJob(request, 'ci'), /always\(\) && github\.event\.pull_request\.draft != true/);
    assert.doesNotMatch(workflow, /  pull_request:|  push:/);
    assert.match(workflow, /  workflow_dispatch:/);
    assert.match(workflow, /  workflow_call:/);
    assert.match(ciJob(request, 'build'), /uses: \.\/\.github\/workflows\/ci\.yml/);
    const delivery = await fs.readFile(path.join(root, '.github/workflows/delivery.yml'), 'utf8');
    assert.match(ciJob(snapshot, 'snapshot'), /uses: \.\/\.github\/workflows\/delivery\.yml/);
    assert.match(ciJob(delivery, 'build'), /uses: \.\/\.github\/workflows\/ci\.yml/);
    assert.match(ciJob(workflow, 'native-preflight'), /uses: \.\/\.github\/workflows\/native-qualify\.yml/);
    assert.match(ciJob(workflow, 'build'), /if: always\(\) && !inputs\.preview_ios_build_number/);
    assert.match(ciJob(workflow, 'build'), /needs: native-preflight/);
});

test('a signed iOS preview builds only the device package without a Store upload', async () => {
    const workflow = await fs.readFile(path.join(root, '.github/workflows/ci.yml'), 'utf8');
    const preview = ciJob(workflow, 'ios-package');
    assert.match(preview, /if: inputs\.preview_ios_build_number/);
    assert.match(preview, /uses: \.\/\.github\/workflows\/native-ios\.yml/);
    const signing = ciJob(workflow, 'sign-preview');
    assert.match(signing, /needs: \[version, ios-package\]/);
    assert.match(signing, /wc_ios_app_store\.yml@/);
    assert.match(signing, /qualified_run: .*github.run_id/);
    assert.match(ciJob(workflow, 'native-preflight'), /if: \$\{\{ !cancelled\(\) && needs\.version\.result == 'success' && !inputs\.preview_ios_build_number \}\}/);
    assert.doesNotMatch(workflow, /app_store_upload|altool|upload-package/);
});

for (const result of ['success', 'failure', 'cancelled', 'skipped']) {
    test('required native build result: ' + result, async () => {
        const workflow = await fs.readFile(path.join(root, '.github/workflows/ci.yml'), 'utf8');
        const script = ciJob(workflow, 'build').split('        run: |\n')[1]
            .trimEnd().split('\n').map(line => line.replace(/^ {10}/, '')).join('\n');
        const actual = spawnSync('/bin/sh', ['-eu', '-c', script], {encoding: 'utf8', timeout: 10000,
            env: {...process.env, NATIVE_RESULT: result}});
        assert.ifError(actual.error);
        assert.equal(actual.status, result === 'success' ? 0 : 1, actual.stdout + actual.stderr);
    });
}

test('snapshots never create a GitHub release or release assets', async () => {
    const workflow = await fs.readFile(path.join(root, '.github/workflows/build-merge.yml'), 'utf8');
    assert.match(workflow, /push:\n    branches:\n      - main/);
    assert.match(ciJob(workflow, 'snapshot'), /mode: snapshot/);
    assert.doesNotMatch(workflow, /contents: write|release-assets|SNAPSHOT|semver-info-action/);
});

test('desktop release needs verified binaries but never Store signing or an upload', async () => {
    const delivery = await fs.readFile(path.join(root, '.github/workflows/delivery.yml'), 'utf8');
    assert.match(ciJob(delivery, 'delivery'), /needs: \[plan, build, direct_macos\]/);
    assert.doesNotMatch(delivery, /app_store_package|app-store\.yml/);
    const ios = await fs.readFile(path.join(root, '.github/workflows/native-ios.yml'), 'utf8');
    assert.doesNotMatch(ios, /secrets\.|apple-signing@|codesign --force/);
    assert.match(ios, /name: native-package-store-ios-/);
});

test('main snapshots pass the checked native inputs to independent Apple signing jobs', async () => {
    const snapshot = await fs.readFile(path.join(root, '.github/workflows/delivery.yml'), 'utf8');
    const ci = await fs.readFile(path.join(root, '.github/workflows/ci.yml'), 'utf8');
    const qualify = await fs.readFile(path.join(root, '.github/workflows/native-qualify.yml'), 'utf8');
    const native = await fs.readFile(path.join(root, '.github/workflows/native.yml'), 'utf8');
    assert.match(ciJob(snapshot, 'plan'), /wc_app_plan\.yml@[a-f0-9]{40}/);
    assert.match(ciJob(snapshot, 'build'), /needs: \[plan, updates\]/);
    assert.match(ciJob(snapshot, 'build'), /needs.plan.outputs.mode == 'snapshot' \|\| needs.updates.result == 'success'/);
    assert.match(ciJob(snapshot, 'build'), /version: \$\{\{ needs\.plan\.outputs\.version \}\}/);
    assert.match(ciJob(snapshot, 'build'), /ios_store_package: .*needs.plan.outputs.mode != 'preflight'/);
    assert.match(ciJob(ci, 'native-preflight'), /ios_store_build_number: .*inputs.ios_store_package && needs.version.outputs.build_number/);
    assert.match(ciJob(qualify, 'native-preflight'), /ios_store_build_number:/);
    assert.match(ciJob(snapshot, 'build'), /verified_run: .*needs.plan.outputs.verified_run/);
    for (const flow of [ci, qualify]) {
        assert.match(ciJob(flow, 'native-preflight'), /verified_run: .*inputs.verified_run/);
    }
    for (const platform of ['macos', 'linux', 'windows']) {
        assert.match(ciJob(native, platform), /if: .*inputs.verified_run/);
    }
    assert.match(ciJob(qualify, 'linux-package-preflight'), /if: .*inputs.verified_run/);
    for (const job of ['ios', 'macos-package']) {
        assert.doesNotMatch(ciJob(native, job).split('name:')[0], /verified_run/);
    }
    assert.match(ciJob(native, 'ios'), /build_number: .*inputs.ios_store_build_number/);
    for (const step of [ciJob(snapshot, 'build'), ciJob(ci, 'native-preflight'), ciJob(qualify, 'native-preflight'), ciJob(native, 'ios')]) {
        assert.doesNotMatch(step, /secrets:/);
    }
    const delivery = ciJob(snapshot, 'delivery');
    assert.match(delivery, /needs\.build\.result == 'success'/);
    assert.match(delivery, /qualified_inputs: true/);
    assert.match(delivery, /ios: true/);
    assert.doesNotMatch(snapshot, /gh release|git tag|submit.*review/i);
});

test('all Apple deliveries share a queue and use the same app-version build number', async () => {
    for (const name of ['build-merge.yml', 'release.yml']) {
        const workflow = await fs.readFile(path.join(root, '.github/workflows', name), 'utf8');
        assert.match(workflow, /concurrency:\n  group: app-delivery\n  queue: max/);
        assert.match(workflow, /uses: \.\/\.github\/workflows\/delivery\.yml/);
    }
    const store = await fs.readFile(path.join(root, '.github/workflows/app-store.yml'), 'utf8');
    assert.match(store, /wc_macos_app_store\.yml@[a-f0-9]{40}/);
    assert.match(store, /qualified_run: .*github.run_id/);
    assert.doesNotMatch(store, /GITHUB_RUN_NUMBER|GITHUB_RUN_ATTEMPT/);
});

test('direct Mac ZIPs ship signed update feeds for each architecture, never the Store build', async () => {
    const release = await fs.readFile(path.join(root, '.github/workflows/delivery.yml'), 'utf8');
    const direct = await fs.readFile(path.join(root, 'scripts/package-direct-macos.sh'), 'utf8');
    const store = await fs.readFile(path.join(root, 'scripts/package-app-store.sh'), 'utf8');
    const job = ciJob(release, 'direct_macos');
    assert.match(job, /appcast-macos-arm64\.xml appcast-macos-x64\.xml/);
    assert.match(job, /UPDATE_PRIVATE_KEY: .*secrets\.MACOS_UPDATE_PRIVATE_KEY/);
    assert.match(direct, /"\$SPARKLE_TOOL" embed "\$APP" --arch "\$ARCH"/);
    assert.match(job, /"\$SPARKLE_TOOL" feed .* --arch "\$arch"/);
    assert.doesNotMatch(store, /SPARKLE|appcast|UPDATE_PRIVATE_KEY/);
});

test('signed preflight requires direct packages but cannot trigger public distribution', async () => {
    const entry = await fs.readFile(path.join(root, '.github/workflows/release.yml'), 'utf8');
    const release = await fs.readFile(path.join(root, '.github/workflows/delivery.yml'), 'utf8');
    assert.match(entry, /# yuna-release: true/);
    assert.match(ciJob(entry, 'delivery'), /inputs.macos_preflight && 'preflight' \|\| 'release'/);
    assert.doesNotMatch(entry, /chocolatey|windows_store/);
    assert.match(ciJob(release, 'windows_store'), /needs.plan.outputs.mode == 'release'/);
    const channels = await fs.readFile(path.join(root, '.github/workflows/distribution.yml'), 'utf8');
    assert.match(channels, /types: \[published\]/);
    assert.match(ciJob(channels, 'chocolatey'), /inputs.target == 'chocolatey'/);
    assert.doesNotMatch(channels, /needs: delivery/);
    assert.match(ciJob(channels, 'apple'), /qualified_inputs: true/);
    assert.doesNotMatch(release, /semver_strategy|next_patch|next_minor|next_major|git tag --merged|git show-ref/);
    assert.match(ciJob(release, 'direct_macos'), /needs.plan.outputs.mode != 'snapshot'/);
    assert.match(ciJob(release, 'direct_macos'), /SOURCE_COMMIT/);
    assert.match(ciJob(release, 'direct_macos'), /Sign and notarize direct macOS packages/);
    assert.match(ciJob(release, 'direct_macos'), /shasum -a 256 .* > SHA256SUMS/);
    const delivery = ciJob(release, 'delivery');
    assert.match(delivery, /wc_app_delivery\.yml@[a-f0-9]{40}/);
    assert.match(delivery, /artifact_name: release-assets-podlord-\$\{\{ github\.sha \}\}/);
    assert.match(delivery, /needs.plan.outputs.mode == 'snapshot' \|\| needs.direct_macos.result == 'success'/);
    assert.doesNotMatch(release, /wc_github_create_release|wc_macos_app_store_upload/);
    await assert.rejects(fs.access(path.join(root, '.github/workflows/app-store-upload.yml')), {code: 'ENOENT'});
});

test('direct Mac downloads require one accepted signed image and both validated tickets', async t => {
    const source = await fs.readFile(path.join(root, 'scripts/package-direct-macos.sh'), 'utf8');
    assert.ok(source.includes('podlord-native-macos-$ARCH.dmg'));
    const phase = source.slice(source.indexOf('IMAGE_ROOT=')).replaceAll('/usr/bin/', '');
    const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-notary-'));
    t.after(() => fs.rm(dir, {recursive: true, force: true}));
    const boundary = `
        codesign() { echo "codesign $*" >&2; }
        hdiutil() { echo "hdiutil $*" >&2; }
        spctl() { echo "spctl $*" >&2; }
        ditto() { echo "ditto $*" >&2; }
        xcrun() {
            echo "$*" >&2
            if [ "$1" = notarytool ]; then printf '{"status":"%s"}\\n' "$STATUS"; fi
            test "$*" != "$FAIL"
        }
    `;
    for (const [status, fail] of [['Invalid', ''], ['Accepted', 'stapler validate Podlord.app'],
        ['Accepted', 'stapler validate Podlord.dmg'], ['Accepted', '']]) {
        const run = await fs.mkdtemp(path.join(dir, 'run-'));
        const result = spawnSync('/bin/sh', ['-eu', '-c', boundary + phase], {encoding: 'utf8', cwd: run,
            env: {PATH: process.env.PATH, RUN: run, STATUS: status, FAIL: fail, APP: 'Podlord.app', DMG: 'Podlord.dmg',
                ZIP: 'Podlord.zip', PROFILE: 'notary', IDENTITY: 'identity', ARCH: 'arm64'}});
        assert.equal(result.status === 0, status === 'Accepted' && !fail, result.stderr);
        assert.equal(result.stderr.match(/notarytool submit/g)?.length, 1);
        assert.match(result.stderr, /codesign --force .*Podlord\.dmg[\s\S]*notarytool submit Podlord\.dmg/);
        if (result.status !== 0) assert.doesNotMatch(result.stderr, /Podlord\.zip/);
        else {
            for (const target of ['Podlord.dmg', 'Podlord.app'])
                assert.ok(result.stderr.includes(`stapler staple ${target}\nstapler validate ${target}`), result.stderr);
            assert.match(result.stderr, /spctl --assess .*Podlord\.app[\s\S]*ditto .*Podlord\.zip/);
        }
    }
});

test('macOS failure diagnostics retain only new owned crash reports', async t => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-macos-crash-evidence-'));
    t.after(() => fs.rm(directory, {recursive: true, force: true}));
    const workflow = await fs.readFile(path.join(root, '.github/workflows/native.yml'), 'utf8');
    const step = ciStep(ciJob(workflow, 'macos'), 'Native tests, benchmarks and coverage report');
    const marker = 'reports="$HOME/Library/Logs/DiagnosticReports"';
    assert.ok(step.includes(marker), 'The failing run must retain its original owned crash reports');
    const script = step.slice(step.indexOf(marker)).split('\n          fi')[0]
        .split('\n').map(line => line.replace(/^ {12}/, '')).join('\n');
    const reports = path.join(directory, 'home/Library/Logs/DiagnosticReports');
    const output = path.join(directory, 'run');
    await fs.mkdir(reports, {recursive: true});
    await fs.mkdir(output);
    const stamp = path.join(output, 'native-tests.started');
    await fs.writeFile(stamp, ''); await fs.utimes(stamp, 2, 2);
    const expected = ['workspace_ui_test-new.ips', 'workspace_ui_test-new.crash', 'alert_ui_test-new.ips'];
    for (const name of [...expected, 'workspace_ui_test-old.ips', 'Family-new.ips', 'workspace_ui_test-new.txt']) {
        const file = path.join(reports, name);
        await fs.writeFile(file, name);
        await fs.utimes(file, name.includes('-old.') ? 1 : 3, name.includes('-old.') ? 1 : 3);
    }
    await fs.symlink(path.join(reports, 'Family-new.ips'), path.join(reports, 'workspace_ui_test-link.ips'));
    const result = spawnSync('/bin/sh', ['-eu', '-c', script], {encoding: 'utf8', timeout: 10000,
        env: {...process.env, HOME: path.join(directory, 'home'), RUNNER_TEMP: output}});
    assert.ifError(result.error);
    assert.equal(result.status, 0, result.stdout + result.stderr);
    const copied = path.join(output, 'native-crash-reports');
    assert.deepEqual((await fs.readdir(copied)).sort(), expected.sort());
    for (const name of expected) assert.equal(await fs.readFile(path.join(copied, name), 'utf8'), name);
    assert.equal((await fs.readdir(reports)).length, 7, 'Original reports must remain untouched');
});

test('macOS package matrix is independent of the complete native test job', async () => {
    const workflow = await fs.readFile(path.join(root, '.github/workflows/native.yml'), 'utf8');
    const native = ciJob(workflow, 'macos');
    const packages = ciJob(workflow, 'macos-package');
    assert.match(native, /runner: \[macos-latest\]/);
    assert.match(packages, /runner: \[macos-latest, macos-15-intel\]/);
    assert.match(native, /timeout-minutes: 120\b/, 'A cold SDK build must not consume the full-suite test budget');
    assert.match(packages, /timeout-minutes: 90\b/);
    for (const job of [native, packages]) assert.match(job, /fail-fast: false/);
    assert.doesNotMatch(packages, /^    needs:/m);
    assert.ok(packages.includes(`fromJSON(inputs.verified_run && '["store"]' || '["direct","store"]')`));
    assert.doesNotMatch(native, /PODLORD_TEST_JOBS: '[0-9]+'/);
    const runner = await fs.readFile(path.join(root, 'scripts/test-native.sh'), 'utf8');
    assert.match(runner, /native-test-plan\.cjs/);
    assert.match(runner, /--parallel "\$TEST_JOBS"/);
    assert.match(native, /\/bin\/sh scripts\/test-native\.sh/);
    assert.match(native, /name: native-preflight-\$\{\{ matrix\.runner \}\}-\$\{\{ github\.sha \}\}/);
    for (const report of ['report.txt', 'native.profdata', 'benchmark.json', 'source-benchmark.json', 'test-plan.json']) {
        assert.ok(native.includes('/podlord-native-build/coverage/' + report));
    }
    assert.doesNotMatch(native, /check-native-macos-package\.sh|test-native-macos-dependencies\.cjs|test-native-tls\.cjs|ctest --test-dir "\$store"/);
    assert.match(packages, /name: native-package-\$\{\{ matrix\.channel \}\}-\$\{\{ matrix\.runner \}\}-\$\{\{ github\.sha \}\}/);
});

test('native coverage-report tooling is advisory after functional tests pass', async () => {
    const script = await fs.readFile(path.join(root, 'scripts/test-native.sh'), 'utf8');
    assert.match(script, /if ! "\$COV" report "\$@"[\s\S]*?Native coverage report is unavailable\. Functional verification remains successful\./);
    assert.match(script, /\[ "\$TEST_STATUS" -eq 0 \] \|\| exit "\$TEST_STATUS"/);
});

test('macOS package jobs share pinned setup and retain every package scenario', async () => {
    const workflow = await fs.readFile(path.join(root, '.github/workflows/native.yml'), 'utf8');
    const action = await fs.readFile(path.join(root, '.github/actions/native-macos-toolchain/action.yml'), 'utf8');
    const prefix = 'CMAKE_PREFIX_PATH: ${{ steps.toolchain.outputs.cmake-prefix-path }}';
    const openssl = 'OPENSSL_ROOT_DIR: ${{ steps.toolchain.outputs.openssl-root-dir }}';
    for (const job of [ciJob(workflow, 'macos'), ciJob(workflow, 'macos-package')]) {
        assert.equal(job.split('id: toolchain\n        uses: ./.github/actions/native-macos-toolchain').length - 1, 1);
        assert.doesNotMatch(job, /brew install|uses: actions\/cache|\/bin\/sh scripts\/install-native-macos-toolchain\.sh/);
    }
    assert.match(action, /using: composite/);
    assert.match(action, /node --test .* > "\$RUNNER_TEMP\/native-toolchain\.log" 2>&1/, 'Keep toolchain test failures in the preflight evidence');
    for (const output of ['cmake-prefix-path:', 'openssl-root-dir:', 'Expose validated toolchain locations',
        'test -f "$prefix\/qt-sdk\/lib\/cmake\/Qt6\/Qt6Config.cmake"']) assert.ok(action.includes(output), `Missing toolchain output: ${output}`);
    assert.ok(action.indexOf('Validate pinned macOS toolchain') < action.indexOf('Expose validated toolchain locations'),
        'Toolchain outputs must be emitted only after cache restore or installation is validated.');
    assert.doesNotMatch(action, /\bbrew (?:install|upgrade|link)\b/, 'Runner prerequisites must not be reinstalled.');
    for (const command of ['cmake --version', 'ninja --version', 'python3 --version',
        'node --test scripts/test-native-macos-toolchain.cjs scripts/test-native-store-packaging.cjs',
        'install-native-macos-toolchain.sh --cache-key macosx',
        '/bin/sh scripts/install-native-macos-toolchain.sh --check "$RUNNER_TEMP/native-toolchain"']) {
        assert.ok(action.includes(command), `Shared setup lost: ${command}`);
    }
    assert.ok(action.includes("native-macos-toolchain-v1-${{ runner.os }}-${{ runner.arch }}-${{ steps.macos-toolchain-key.outputs.abi }}-${{ hashFiles('scripts/install-native-macos-toolchain.sh', 'scripts/qt-quick-shutdown.cmake', 'scripts/patches/qtdeclarative-6.11.3-shutdown.diff', 'native/tests/qt_shutdown/**') }}"));
    assert.ok(action.includes('path: out/libvterm'), 'Use a stable archive path across clean runners.');
    const publicCache = ['qt', 'qt-sdk', 'yaml-cpp', 'openssl', 'openssl-source.tar.gz', 'build-inputs.txt']
        .map(part => 'out/native-toolchain/' + part);
    for (const name of ['Restore exact public macOS toolchain', 'Retain validated public macOS toolchain']) {
        const step = action.split(`    - name: ${name}\n`)[1]?.split('\n    - name:')[0];
        assert.ok(step, `Shared cache step is missing: ${name}`);
        const cached = step.split('        path: |\n')[1]?.trim().split('\n').map(line => line.trim());
        assert.deepEqual(cached, publicCache, 'Cache must contain only the existing public SDK inputs');
    }
    const packages = ciJob(workflow, 'macos-package');
    const native = ciJob(workflow, 'macos');
    assert.ok(native.includes(`env: &macos-sdk\n          ${prefix}\n          ${openssl}`), 'Share the validated macOS SDK paths.');
    const drivers = ciStep(packages, 'Build direct package test drivers');
    for (const argument of ['-DCMAKE_PREFIX_PATH="$CMAKE_PREFIX_PATH"', '-DOPENSSL_ROOT_DIR="$OPENSSL_ROOT_DIR"',
        '-DCMAKE_BUILD_TYPE=Release', '-DBUILD_TESTING=ON', '-DPODLORD_COVERAGE=OFF',
        '--target application_startup_test tls-connection-test']) assert.ok(drivers.includes(argument), argument);
    for (const [name, channel] of [
        ['Build direct package test drivers', 'direct'],
        ['Verify native Mac App Store boundaries', 'store'],
        ['Build and inspect the native Store slice', 'store'],
        ['Build and inspect the native macOS package', 'direct'],
        ['Verify packaged dependency boundaries', 'direct'],
        ['Verify packaged Cocoa startup and command-line metadata', 'direct'],
        ['Verify packaged mutual TLS and certificate rejection', 'direct'],
    ]) {
        const step = ciStep(packages, name);
        assert.ok(step.includes(`!cancelled() && matrix.channel == '${channel}'`), `Missing channel/failure boundary: ${name}`);
        const prerequisite = name.startsWith('Verify packaged') ? 'package' : 'toolchain';
        if (prerequisite === 'toolchain') assert.ok(step.includes('env: *macos-sdk'), `${name} must use the validated SDK`);
        assert.ok(step.includes(`steps.${prerequisite}.outcome == 'success'`), `${name} must wait for ${prerequisite}`);
    }
    for (const scenarios of [
        'default ambient_kubeconfig ambient_exec profile_file profile_symlink explicit_override explicit_empty',
        'help version help_invalid_profile version_invalid_profile unknown_option',
        'trusted untrusted_ca untrusted_client',
    ]) assert.ok(packages.includes(`for scenario in ${scenarios}; do`), `Lost package scenarios: ${scenarios}`);
    assert.ok(packages.includes("--tests-regex '^native\\.(store\\.|authentication\\.(eks|gke|oci)_|source_import\\.(gke|oci)_|ui\\.gke_prompt_)' --no-tests=error --output-on-failure --parallel 2"));
    assert.ok(packages.includes('--target store-boundary-test podlord-native native-eks-test native-gke-test native-oci-test gke-import-ui-test oci-import-ui-test workspace_ui_test --parallel 3'));
    for (const evidence of ['native-toolchain.log', 'native-toolchain/build-inputs.txt', 'native-macos-cache-inputs.log',
        'native-store.log', 'native-store-frames', 'native-store-package.log', 'native-store-package/podlord-native.zip',
        'native-store-package/package-evidence.txt', 'native-package-drivers.log', 'native-package.log',
        'native-package-startup.log', 'native-package-boundaries.log', 'native-package-tls.log',
        'native-package/package-evidence.txt', 'native-package/runtime-dependencies.txt',
        'native-package/libraries.txt', 'native-package/podlord-native.zip']) {
        assert.ok(packages.includes('${{ runner.temp }}/' + evidence), `Lost package evidence: ${evidence}`);
    }
});

test('native package consumers await the complete workflow and select their own channel', async () => {
    const store = await fs.readFile(path.join(root, '.github/workflows/app-store.yml'), 'utf8');
    const qualification = await fs.readFile(path.join(root, '.github/workflows/native-qualify.yml'), 'utf8');
    for (const workflow of [store, qualification]) {
        assert.ok(ciJob(workflow, 'native-preflight').includes('uses: ./.github/workflows/native.yml'));
        assert.doesNotMatch(workflow, /native-preflight-macos-/);
    }
    assert.match(store, /needs: \[version, native-preflight\]/);
    const qualificationNeeds = ciJob(qualification, 'candidate').match(/^    needs: \[([^\]\r\n]+)\]$/m);
    assert.ok(qualificationNeeds, 'The native collector must declare its complete prerequisite list');
    const dependencies = new Set(qualificationNeeds[1].split(',').map(value => value.trim()));
    for (const required of ['native-preflight', 'linux-package-preflight']) {
        assert.ok(dependencies.has(required), `The release collector must await ${required}`);
    }
    assert.ok(ciJob(qualification, 'linux-package-preflight').includes('uses: ./.github/workflows/native-linux-package.yml'));
    const script = await fs.readFile(packageScript, 'utf8');
    for (const runner of ['macos-latest', 'macos-15-intel']) {
        assert.ok(script.includes(`native-package-store-${runner}-$revision/native-store-package/podlord-native.zip`));
        assert.ok(qualification.includes(`native-input/native-package-direct-${runner}-$SOURCE_COMMIT/native-package/podlord-native.zip`));
    }
    assert.ok(script.includes('revision=$(git rev-parse HEAD)'));
    const native = await fs.readFile(path.join(root, '.github/workflows/native.yml'), 'utf8');
    const windows = ciJob(native, 'windows');
    assert.match(windows, /workflows\/wc_cpp_windows_build\.yml@[a-f0-9]{40}/);
    assert.ok(windows.includes('store_build: ${{ inputs.windows_store }}'));
    assert.ok(windows.includes('package_paths: ~/podlord-windows-x64.zip'));
    const candidate = ciJob(qualification, 'candidate');
    const pattern = candidate.match(/^ +pattern: '(.+)'$/m)[1].replaceAll('${{ github.sha }}', 'source');
    const expected = ['native-package-direct-macos-latest-source', 'native-package-direct-macos-15-intel-source',
        'release-windows-x86_64', 'native-linux-trial-x64-source', 'native-linux-trial-arm64-source'];
    const others = ['native-package-store-macos-latest-source', 'native-package-direct-macos-latest-other',
        'native-linux-trial-x64-other', 'release-windows-x86_64-debug', 'native-preflight-macos-latest-source'];
    assert.deepEqual([...expected, ...others].filter(name => path.matchesGlob(name, pattern)), expected);
    assert.doesNotMatch(candidate, /merge-multiple: true/);
});

test('Store package normalizes application readability before productbuild', async () => {
    const workflow = await fs.readFile(path.join(root, '.github/workflows/app-store.yml'), 'utf8');
    const script = await fs.readFile(packageScript, 'utf8');
    assert.ok(script.includes('chmod -R a+rX "$APP"'));
    assert.ok(script.includes('find "$APP" -type f ! -perm -004 -print -quit'));
    assert.ok(ciJob(workflow, 'package').includes('wc_macos_app_store.yml@'));
    assert.doesNotMatch(script, /productbuild |productsign /);
});

test('iOS signs only with a matching App Store profile and explicit entitlements', async t => {
    const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'ios profile-'));
    t.after(() => fs.rm(dir, {recursive: true, force: true}));
    const tool = path.join(__dirname, 'ios-signing-entitlements.py');
    const run = code => spawnSync('python3', ['-c', code], {cwd: dir, encoding: 'utf8'});
    const fixture = run(
        'import plistlib, datetime\n' +
        'p = dict(TeamIdentifier=["TEAM"], ExpirationDate=datetime.datetime(2099, 1, 1), ' +
        'DeveloperCertificates=[b"certificate"], Entitlements={"application-identifier":"TEAM.berlin.yuna.podlord",' +
        '"com.apple.developer.team-identifier":"TEAM","get-task-allow":False,"beta-reports-active":True,' +
        '"keychain-access-groups":["TEAM.*"],"unused":"*"})\n' +
        'plistlib.dump(p, open("profile", "wb"))');
    assert.equal(fixture.status, 0, fixture.stderr);
    const sign = input => spawnSync('python3', [tool, 'profile', 'entitlements'], {cwd: dir, input, encoding: 'utf8'});
    const fingerprint = require('node:crypto').createHash('sha1').update('certificate').digest('hex').toUpperCase();
    assert.notEqual(sign('1) BAD "Apple Distribution: wrong"').status, 0);
    const selected = sign('1) ' + fingerprint + ' "Apple Distribution: test"');
    assert.equal(selected.status, 0, selected.stderr);
    assert.equal(selected.stdout.trim(), fingerprint);
    const result = run('import plistlib, json; print(json.dumps(plistlib.load(open("entitlements","rb"))))');
    assert.deepEqual(JSON.parse(result.stdout), {
        'application-identifier': 'TEAM.berlin.yuna.podlord', 'com.apple.developer.team-identifier': 'TEAM',
        'keychain-access-groups': ['TEAM.berlin.yuna.podlord'], 'get-task-allow': false, 'beta-reports-active': true,
    });
    for (const change of ['p["ProvisionedDevices"]=["device"]', 'p["Entitlements"]["get-task-allow"]=True',
        'p["ExpirationDate"]=datetime.datetime(2000,1,1)', 'p["Entitlements"]["application-identifier"]="TEAM.other"']) {
        await fs.rename(path.join(dir,'profile'), path.join(dir,'backup'));
        const invalid = run('import plistlib, datetime\np=plistlib.load(open("backup","rb"))\n'+change+'\nplistlib.dump(p,open("profile","wb"))');
        assert.equal(invalid.status, 0, invalid.stderr);
        assert.notEqual(sign('1) ' + fingerprint + ' "Apple Distribution: test"').status, 0);
        await fs.rename(path.join(dir,'backup'),path.join(dir,'profile'));
    }
});

test('Apple jobs prepare Node before executing the first Node test', async () => {
    for (const file of ['actions/native-macos-toolchain/action.yml', 'workflows/native-ios.yml']) {
        const job = await fs.readFile(path.join(root, '.github', file), 'utf8');
        assert.ok(job.includes('actions/setup-node@') && job.indexOf('actions/setup-node@') < job.indexOf('node --test'));
    }
});

test('Apple release steps leave user keychains and provisioning profiles alone', async () => {
    const workflow = await fs.readFile(path.join(root, '.github/workflows/delivery.yml'), 'utf8');
    assert.doesNotMatch(workflow, /security (default-keychain|list-keychains)|Library\/.*Provisioning Profiles/);
    assert.doesNotMatch(workflow, /import-codesign-certs|security (create-keychain|import)/);
    assert.match(workflow, /apple-signing@[a-f0-9]{40}/);
    assert.match(workflow, /apple-signing\/cleanup@[a-f0-9]{40}/);
    assert.match(workflow, /keychain: \$\{\{ steps\.signing\.outputs\.keychain \}\}/);
    assert.match(workflow, /if: always\(\) && steps\.signing\.outputs\.keychain != ''\s+uses: .*apple-signing\/cleanup@/);
    assert.ok(workflow.indexOf('apple-signing/cleanup@') < workflow.indexOf('actions/upload-artifact@'));
    const direct = await fs.readFile(path.join(root, 'scripts/package-direct-macos.sh'), 'utf8');
    for (const command of direct.split('\n').filter(line => /codesign --force|notarytool submit/.test(line))) {
        assert.match(command, /--keychain /);
    }
});

test('iOS signing refuses a missing qualified input before accessing credentials', async t => {
    const temp = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-input-'));
    t.after(() => fs.rm(temp, {recursive: true, force: true}));
    const result = spawnSync('sh', ['scripts/package-ios-app-store.sh', '2026.1.1', '123'], {
        cwd: root, encoding: 'utf8',
        env: {PATH: process.env.PATH, RUNNER_TEMP: temp, APP_STORE_BUNDLE_ID: 'berlin.yuna.podlord',
              APP_STORE_TEAM_ID: 'TEST', MACOS_SIGNING_KEYCHAIN: path.join(temp, 'unused'),
              IOS_APP_STORE_PROFILE_PATH: path.join(temp, 'unused.mobileprovision')},
    });
    assert.equal(result.status, 1);
    assert.match(result.stderr, /Missing qualified iPhone and iPad bundle/);
    assert.deepEqual(await fs.readdir(temp), []);
});

test('iOS Store package signs and validates final embedded frameworks', async () => {
    const build = await fs.readFile(path.join(root, '.github/workflows/native-ios.yml'), 'utf8');
    const workflow = await fs.readFile(path.join(root, 'scripts/package-ios-app-store.sh'), 'utf8');
    const privacyInstaller = await fs.readFile(path.join(root, 'scripts/install-native-ios-privacy.cmake'), 'utf8');
    assert.doesNotMatch(workflow, /\bbrew (?:install|upgrade|link)\b/, 'Runner prerequisites must not be reinstalled.');
    assert.doesNotMatch(workflow, /QT_NO_FFMPEG_XCODE_EMBED_FRAMEWORKS_CODE_SIGN_ON_COPY/);
    assert.match(workflow, /find "\$app\/Frameworks" -type d -name '\*\.framework' -print/);
    assert.match(workflow, /codesign --force --keychain "\$keychain" --sign "\$SIGNING_IDENTITY" "\$framework"/);
    assert.match(workflow, /Authority=Apple Distribution:/);
    assert.match(workflow, /TeamIdentifier=\$APP_STORE_TEAM_ID/);
    assert.match(workflow, /--entitlements "\$signing_dir\/entitlements.plist"/);
    assert.ok(build.includes('install-native-macos-toolchain.sh --cache-key iphoneos'));
    assert.match(build, /CODE_SIGNING_ALLOWED=NO/);
    assert.match(workflow, /"\$app\/embedded.mobileprovision"/);
    assert.match(workflow, /codesign --verify --deep --strict "\$app"/);
    const policy = build.indexOf('uses: YunaBraska/YunaBraska/.github/actions/check-apple-store@');
    assert.ok(policy > build.indexOf('CODE_SIGNING_ALLOWED=NO'));
    assert.ok(policy < build.indexOf('ditto "$APP" "$RUNNER_TEMP/Podlord.app"'));
    assert.ok(workflow.includes('native-package-store-ios-arm64-$revision/Podlord.zip'));
    assert.ok(workflow.indexOf('CFBundleVersion') < workflow.indexOf('security cms'));
    assert.ok(workflow.indexOf('codesign --verify --deep --strict "$app"') < workflow.indexOf('ditto -c'));
    assert.match(privacyInstaller, /Run before\n# embedding frameworks so their final contents can be signed without mutation/);
});

test('Store entitlement grants only client networking and selected-file access', async () => {
    const entitlements = await fs.readFile(path.join(root, 'native/macos/AppStore.entitlements'), 'utf8');
    for (const key of [
        'com.apple.security.app-sandbox',
        'com.apple.security.files.user-selected.read-only',
        'com.apple.security.network.client',
    ]) assert.match(entitlements, new RegExp(`<key>${key}</key>\\s*<true/>`));
    assert.doesNotMatch(entitlements, /com\.apple\.security\.network\.server/);
    assert.doesNotMatch(entitlements, /com\.apple\.security\.files\.user-selected\.read-write/);
});

test('Apple and Windows Store channels omit direct distribution features', async () => {
    const cmake = await fs.readFile(path.join(root, 'native/CMakeLists.txt'), 'utf8');
    const workspace = await fs.readFile(path.join(root, 'native/src/workspace.h'), 'utf8');
    assert.match(cmake, /if\(PODLORD_MAC_APP_STORE OR IOS OR PODLORD_WINDOWS_STORE\)\s+set\(distribution_channel store\)\s+target_compile_definitions\(podlord_workspace PUBLIC PODLORD_STORE_BUILD\)\s+target_sources\(podlord_workspace PRIVATE src\/store_release_updates\.cpp\)\s+else\(\)\s+set\(distribution_channel direct\)/);
    assert.match(workspace, /#ifdef PODLORD_STORE_BUILD\s+return \{\};/);
});

test('Android release packaging derives one valid code from the shared release version', async () => {
    const cmake = await fs.readFile(path.join(root, 'native/CMakeLists.txt'), 'utf8');
    const readme = await fs.readFile(path.join(root, 'native/README.md'), 'utf8');
    assert.match(cmake, /PROJECT_VERSION_MINOR GREATER 999 OR PROJECT_VERSION_PATCH GREATER 999/);
    assert.match(cmake, /math\(EXPR podlord_android_version_code "\$\{PROJECT_VERSION_MAJOR\} \* 1000000 \+ \$\{PROJECT_VERSION_MINOR\} \* 1000 \+ \$\{PROJECT_VERSION_PATCH\}"\)/);
    assert.match(cmake, /QT_ANDROID_VERSION_CODE "\$\{podlord_android_version_code\}"/);
    assert.match(readme, /cmake --build "\$ANDROID_BUILD_DIR" --target aab --parallel 4/);
});

test('Store signing seals nested code before the app executable', {skip: !mac}, async t => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-store-signing-'));
    t.after(() => fs.rm(directory, {recursive: true, force: true}));
    const app = path.join(directory, 'Podlord.app');
    const executable = path.join(app, 'Contents/MacOS/podlord-native');
    const plugin = path.join(app, 'Contents/PlugIns/quick/libfixture.dylib');
    for (const folder of ['MacOS', 'PlugIns/quick', 'Frameworks'])
        await fs.mkdir(path.join(app, 'Contents', folder), {recursive: true});
    await fs.writeFile(path.join(app, 'Contents/Info.plist'), '<?xml version="1.0"?><plist version="1.0"><dict><key>CFBundleIdentifier</key><string>berlin.yuna.podlord.packaging-test</string><key>CFBundleExecutable</key><string>podlord-native</string><key>CFBundlePackageType</key><string>APPL</string></dict></plist>');
    const program = path.join(directory, 'fixture.c');
    const library = path.join(directory, 'library.c');
    await fs.writeFile(program, 'extern int fixture(void); int main(void) { return fixture(); }\n');
    await fs.writeFile(library, 'int fixture(void) { return 0; }\n');
    for (const args of [['-dynamiclib', library, '-install_name', '@rpath/libfixture.dylib', '-o', plugin],
        [program, plugin, '-Wl,-rpath,@executable_path/../PlugIns/quick', '-o', executable]]) {
        const built = spawnSync('/usr/bin/xcrun', ['clang', ...args], {encoding: 'utf8', timeout: 30000});
        assert.ifError(built.error);
        assert.equal(built.status, 0, built.stdout + built.stderr);
    }
    // Main-first is a valid filesystem enumeration order. It must not affect signing.
    await fs.writeFile(path.join(directory, 'runtime-files.txt'), executable + '\n' + plugin + '\n' + path.join(app, 'Contents/Info.plist') + '\n');
    const entitlements = path.join(directory, 'entitlements.plist');
    await fs.writeFile(entitlements, '<?xml version="1.0"?><plist version="1.0"><dict/></plist>');
    const signer = path.join(directory, 'codesign.cjs');
    // Only Apple's distribution identity/timestamp boundary changes. Real codesign still
    // signs and verifies the actual Mach-O bundle with an ad-hoc local identity.
    await fs.writeFile(signer,
        "const {spawnSync}=require('node:child_process');const fs=require('node:fs');" +
        "const args=process.argv.slice(2);const stamp=args.indexOf('--timestamp');if(stamp>=0)args.splice(stamp,1);" +
        "const key=args.indexOf('--keychain');if(args.includes('--sign')){" +
        "if(key<0||args[key+1]!==process.env.MACOS_SIGNING_KEYCHAIN) throw Error('Wrong signing keychain');args.splice(key,2);}" +
        "const sign=args.indexOf('--sign');if(sign>=0){args[sign+1]='-';fs.appendFileSync(process.env.SIGN_CALLS,args.at(-1)+'\\n');}" +
        "const result=spawnSync('/usr/bin/codesign',args,{stdio:'inherit'});if(result.error)throw result.error;process.exit(result.status??1);"
    );
    const source = await fs.readFile(packageScript, 'utf8');
    const start = source.indexOf('while IFS= read -r binary; do');
    const end = source.indexOf('find "$APP" -type f -exec /usr/bin/stat', start);
    assert.ok(start >= 0 && end > start);
    const phase = source.slice(start, end).replaceAll('/usr/bin/codesign', 'codesign');
    const calls = path.join(directory, 'calls');
    const result = spawnSync('/bin/sh', ['-eu', '-c',
        'codesign() { "' + process.execPath + '" "' + signer + '" "$@"; }\n' + phase], {
        encoding: 'utf8', timeout: 30000,
        env: {...process.env, APP: app, DIST: directory, ENTITLEMENTS: entitlements,
            MACOS_SIGNING_KEYCHAIN: path.join(directory, 'job signing.keychain-db'),
            MACOS_APP_STORE_APPLICATION_IDENTITY: 'external-distribution-boundary', SIGN_CALLS: calls},
    });
    assert.ifError(result.error);
    assert.equal(result.status, 0, result.stdout + result.stderr);
    assert.deepEqual((await fs.readFile(calls, 'utf8')).trim().split('\n'), [plugin, app]);
});

for (const workflowFile of ['ci.yml', 'native-linux-package.yml']) {
test(workflowFile + ' concurrency isolates callers, events and individual main snapshots', async () => {
    const workflow = await fs.readFile(path.join(root, '.github/workflows', workflowFile), 'utf8');
    const configured = workflow.match(/^concurrency:\n  group: (.+)$/m)?.[1];
    assert.ok(configured, 'Native CI requires an explicit concurrency group');
    // Model only the external GitHub context expansion, using the actual configuration.
    const group = context => {
        const expanded = configured.replace(/\$\{\{\s*github\.ref == 'refs\/heads\/main' && github\.sha \|\| 'latest'\s*\}\}/g,
            () => context.ref === 'refs/heads/main' ? context.sha : 'latest')
            .replace(/\$\{\{\s*github\.head_ref \|\| github\.ref_name\s*\}\}/g, () => context.head_ref || context.ref_name)
            .replace(/\$\{\{\s*github\.([a-z_]+)\s*\}\}/g, (_, key) => context[key]);
        assert.doesNotMatch(expanded, /\$\{\{|undefined/);
        return expanded;
    };
    const push = {workflow:'CI',event_name:'push',ref:'refs/heads/feat/context',ref_name:'feat/context',head_ref:'',sha:'first'};
    const pull = {...push,workflow:'Pull request',event_name:'pull_request',ref:'refs/pull/17/merge',head_ref:'feat/context'};
    const snapshot = {...push,workflow:'Release snapshot',ref:'refs/heads/main',ref_name:'main'};
    assert.notEqual(group(push),group(pull), 'A push must not cancel the required PR check');
    assert.equal(group(push),group({...push,sha:'second'}), 'Older same-branch feature checks remain cancellable');
    assert.notEqual(group(snapshot),group({...snapshot,sha:'second'}), 'Every main snapshot retains its qualification');
    assert.notEqual(group(snapshot),group({...snapshot,event_name:'workflow_dispatch'}), 'Manual and push entrypoints are independent');
});
}
