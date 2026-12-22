'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs/promises');
const os = require('node:os');
const path = require('node:path');
const { execFile } = require('node:child_process');
const { promisify } = require('node:util');
const { test } = require('node:test');
const http = require('node:http');
const execute = promisify(execFile);
const installer = path.join(__dirname, 'install-native-macos-toolchain.sh');
for (const [version, fixed, rootPackage] of [
    ['6.11.2', false, false], ['6.11.3', false, false], ['6.11.3', true, true], ['6.11.3', true, false]
]) {
    test(`toolchain cache requires the pinned Qt version, root package and upstream fix: ${version}, fixed=${fixed}, rootPackage=${rootPackage}`, async () => {
        const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-qt-patch-'));
        const target = path.join(directory, 'toolchain');
        try {
            const files = [
                'qt/plugins/platforms/libqcocoa.dylib', 'qt/plugins/tls/libqopensslbackend.dylib',
                'qt/qml/QtQuick/Controls/qmldir', 'yaml-cpp/lib/cmake/yaml-cpp/yaml-cpp-config.cmake',
                'yaml-cpp/lib/libyaml-cpp.dylib',
                ...(rootPackage ? ['qt/lib/cmake/Qt6/Qt6Config.cmake'] : []),
                ...['Multimedia', 'WebSockets', 'ShaderTools'].map(module => `qt/lib/cmake/Qt6${module}/Qt6${module}Config.cmake`)
            ];
            for (const file of files) {
                await fs.mkdir(path.dirname(path.join(target, file)), { recursive: true });
                await fs.writeFile(path.join(target, file), '');
            }
            for (const [file, output] of [['qt/bin/qmake', version], ['qt/bin/qsb', ''], ['openssl/bin/openssl', 'OpenSSL 3.5.10 LTS']]) {
                await fs.mkdir(path.dirname(path.join(target, file)), { recursive: true });
                await fs.writeFile(path.join(target, file), `#!/bin/sh\nprintf '%s\\n' '${output}'\n`, { mode: 0o755 });
            }
            await fs.symlink('qt', path.join(target, 'qt-sdk'));
            await fs.writeFile(path.join(target, 'build-inputs.txt'),
                `Qt: ${version} official\nyaml-cpp: 0.9.0\nOpenSSL: 3.5.10 LTS\nBuild architecture: ${process.arch === 'x64' ? 'x86_64' : process.arch}\nCandidate deployment floor: macOS 13.0\n`);
            if (fixed) {
                const patch = await fs.readFile(path.join(__dirname, 'patches/qtdeclarative-6.11.3-shutdown.diff'));
                const digest = require('node:crypto').createHash('sha256').update(patch).digest('hex');
                await fs.writeFile(path.join(target, 'qt/podlord-qtquick-patch.txt'), `Qt Quick patch SHA256: ${digest}\n`);
                await fs.appendFile(path.join(target, 'build-inputs.txt'), `Qt Quick patch SHA256: ${digest}\n`);
            }
            if (version === '6.11.3' && fixed && rootPackage) {
                const result = await execute('/bin/sh', [installer, '--check', target]);
                assert.match(result.stdout, /Pinned public macOS toolchain validated/);
            } else {
                await assert.rejects(execute('/bin/sh', [installer, '--check', target]), error => error.code === 1);
            }
            assert.equal(await fs.readlink(path.join(target, 'qt-sdk')), 'qt');
        } finally { await fs.rm(directory, { recursive: true, force: true }); }
    });
}
async function reject(args, pattern, env = process.env) {
    await assert.rejects(execute('/bin/sh', [installer, ...args], { env }), error => error.code === 2 && pattern.test(error.stderr));
}
test('failed external registry installation cleans only its new toolchain', { timeout: 60000 }, async () => {
    const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-toolchain-failure-'));
    const target = path.join(directory, 'target');
    const sentinel = path.join(directory, 'keep.txt');
    let requests = 0;
    // Only the external Python package registry is unavailable; the installer is real.
    const registry = http.createServer((_request, response) => { requests++; response.writeHead(503); response.end('Unavailable'); });
    try {
        await fs.writeFile(sentinel, 'preserve');
        await new Promise(resolve => registry.listen(0, '127.0.0.1', resolve));
        await assert.rejects(execute('/bin/sh', [installer, target], { timeout: 45000, env: {
            ...process.env, PIP_CONFIG_FILE: '/dev/null', PIP_INDEX_URL: `http://127.0.0.1:${registry.address().port}/simple`,
            PIP_EXTRA_INDEX_URL: '', PIP_NO_INDEX: '0', PIP_RETRIES: '0', PIP_TIMEOUT: '1',
            HTTP_PROXY: '', HTTPS_PROXY: '', ALL_PROXY: '', NO_PROXY: '127.0.0.1'
        } }), error => error.code === 1);
        assert.ok(requests > 0, 'The real package installer did not reach its external boundary.');
        await assert.rejects(fs.lstat(target), { code: 'ENOENT' });
        assert.equal(await fs.readFile(sentinel, 'utf8'), 'preserve');
    } finally {
        await new Promise(resolve => registry.close(resolve));
        await fs.rm(directory, { recursive: true, force: true });
    }
});
test('toolchain installer requires its destination', async () => reject([], /Usage:/));
test('toolchain installer refuses extra arguments', async () => reject(['/tmp/new', 'extra'], /Usage:/));
test('toolchain installer refuses relative destinations', async () => reject(['relative'], /must be absolute/));
test('toolchain cache validation refuses relative destinations', async () => reject(['--check', 'relative'], /must be absolute/));
for (const scenario of ['missing', 'incomplete']) {
    test(`toolchain cache validation rejects ${scenario} inputs without modifying them`, async () => {
        const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-toolchain-cache-'));
        const target = path.join(directory, 'toolchain');
        try {
            if (scenario === 'incomplete') {
                await fs.mkdir(target);
                await fs.writeFile(path.join(target, 'keep.txt'), 'preserve');
            }
            await assert.rejects(execute('/bin/sh', [installer, '--check', target]), error => error.code === 1);
            if (scenario === 'missing') await assert.rejects(fs.lstat(target), { code: 'ENOENT' });
            else assert.equal(await fs.readFile(path.join(target, 'keep.txt'), 'utf8'), 'preserve');
        } finally { await fs.rm(directory, { recursive: true, force: true }); }
    });
}
for (const scenario of ['directory', 'file', 'symlink', 'broken-link', 'missing-tool']) {
    test(`toolchain installation preserves existing state: ${scenario}`, async () => {
        const directory = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-toolchain-test-'));
        const target = path.join(directory, 'target');
        const sentinel = path.join(directory, 'keep.txt');
        try {
            await fs.writeFile(sentinel, 'preserve');
            if (scenario === 'directory') await fs.mkdir(target);
            if (scenario === 'file') await fs.writeFile(target, 'existing');
            if (scenario === 'symlink' || scenario === 'broken-link') await fs.symlink(scenario === 'symlink' ? sentinel : path.join(directory, 'absent'), target);
            await reject([target], scenario === 'missing-tool' ? /Required tool is missing: cmake/ : /new toolchain directory/,
                scenario === 'missing-tool' ? { ...process.env, PATH: '/usr/bin:/bin' } : process.env);
            assert.equal(await fs.readFile(sentinel, 'utf8'), 'preserve');
            if (scenario === 'file') assert.equal(await fs.readFile(target, 'utf8'), 'existing');
            if (scenario === 'symlink' || scenario === 'broken-link') assert.ok((await fs.lstat(target)).isSymbolicLink());
            if (scenario === 'directory') assert.deepEqual(await fs.readdir(target), []);
            if (scenario === 'missing-tool') await assert.rejects(fs.lstat(target), { code: 'ENOENT' });
        } finally { await fs.rm(directory, { recursive: true, force: true }); }
    });
}
test('a nested Qt source tree cannot report a successful patch when the target is missing', async () => {
    const repo = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-qt-workspace-'));
    const source = path.join(repo, 'out', 'qt');
    try {
        await execute('git', ['init', '-q', repo]);
        await fs.mkdir(source, { recursive: true });
        await fs.writeFile(path.join(source, '.cmake.conf'), 'set(QT_REPO_MODULE_VERSION "6.11.3")\n');
        await assert.rejects(execute('cmake', [`-DQT_SOURCE_DIR=${source}`, '-P',
            path.join(__dirname, 'qt-quick-shutdown.cmake')]), /qquickpixmapcache[.]cpp/);
        await assert.rejects(fs.stat(path.join(source, 'podlord-qtquick-patch.txt')), { code: 'ENOENT' });
    } finally {
        await fs.rm(repo, { recursive: true, force: true });
    }
});
test('a cache restored to its original prefix reuses OpenSSL without the source archive', async () => {
    const target = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-reuse-'));
    try {
        await fs.mkdir(path.join(target, 'openssl/bin'), { recursive: true });
        await fs.symlink('/usr/bin/openssl', path.join(target, 'openssl/bin/openssl'));
        await fs.writeFile(path.join(target, 'build-inputs.txt'), `OpenSSL prefix: ${target}/openssl\n`);
        await execute('/bin/sh', [installer, '--restore', target]);
        assert.deepEqual((await fs.readdir(target)).sort(), ['build-inputs.txt', 'openssl']);
    } finally {
        await fs.rm(target, { recursive: true, force: true });
    }
});
test('a relocated macOS toolchain rejects damaged OpenSSL sources before extraction', async () => {
    const target = await fs.mkdtemp(path.join(os.tmpdir(), 'podlord-restore-'));
    try {
        await fs.writeFile(path.join(target, 'openssl-source.tar.gz'), 'damaged');
        await assert.rejects(execute('/bin/sh', [installer, '--restore', target]),
            error => error.code === 1 && error.stdout.includes('FAILED'));
        assert.deepEqual(await fs.readdir(target), ['openssl-source.tar.gz']);
    } finally {
        await fs.rm(target, { recursive: true, force: true });
    }
});
