const assert = require('node:assert/strict');
const { spawnSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const { test } = require('node:test');

const planner = path.join(__dirname, 'native-test-plan.cjs');

test('Native test plan groups the CTest inventory and honors a worker override', t => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'podlord-test-plan-'));
    t.after(() => fs.rmSync(dir, { recursive: true, force: true }));
    const tests = [
        ...Array.from({ length: 11 }, (_, i) => ({ name: `native.ui.radar_case_${i}` })),
        { name: 'native.ui.map_case' },
        ...Array.from({ length: 12 }, (_, i) => ({ name: `native.authentication.aws_case_${i}` })),
        { name: 'radar-reference-render-fusion' }
    ];
    const ctest = path.join(dir, 'ctest');
    fs.writeFileSync(ctest, `#!/bin/sh\nprintf '%s\\n' '${JSON.stringify({ tests })}'\n`, { mode: 0o755 });
    const output = path.join(dir, 'plan.json');
    const result = spawnSync(process.execPath, [planner, ctest, dir, output], {
        encoding: 'utf8', env: { ...process.env, PODLORD_TEST_JOBS: '3' }
    });
    assert.equal(result.status, 0, result.stderr);
    assert.equal(result.stdout, '3\n');
    const plan = JSON.parse(fs.readFileSync(output, 'utf8'));
    assert.equal(plan.cases, 25);
    assert.equal(plan.workers, 3);
    assert.deepEqual(plan.domains.map(({ name, count }) => [name, count]), [
        ['authentication', 12], ['other', 1], ['ui', 12]
    ]);
    assert.deepEqual(plan.domains.find(domain => domain.name === 'ui').features, [
        { name: 'other', count: 1 }, { name: 'radar', count: 11 }
    ]);
});

test('Native test plan rejects an invalid worker count before running CTest', t => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'podlord-test-plan-invalid-'));
    t.after(() => fs.rmSync(dir, { recursive: true, force: true }));
    const output = path.join(dir, 'plan.json');
    for (const value of ['', '0', '-1', '2.5', '999999999999999999999']) {
        const result = spawnSync(process.execPath, [planner, path.join(dir, 'missing-ctest'), dir, output], {
            encoding: 'utf8', env: { ...process.env, PODLORD_TEST_JOBS: value }
        });
        assert.equal(result.status, 2, value);
        assert.match(result.stderr, /PODLORD_TEST_JOBS/, value);
        assert.equal(fs.existsSync(output), false, value);
    }
});

test('Native test plan bounds automatic workers by host capacity', t => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'podlord-test-plan-auto-'));
    t.after(() => fs.rmSync(dir, { recursive: true, force: true }));
    const ctest = path.join(dir, 'ctest');
    fs.writeFileSync(ctest, '#!/bin/sh\nprintf \'%s\\n\' \'{"tests":[{"name":"native.ui.radar_case"}]}\'\n', { mode: 0o755 });
    const output = path.join(dir, 'plan.json');
    const env = { ...process.env };
    delete env.PODLORD_TEST_JOBS;
    const result = spawnSync(process.execPath, [planner, ctest, dir, output], { encoding: 'utf8', env });
    assert.equal(result.status, 0, result.stderr);
    const plan = JSON.parse(fs.readFileSync(output, 'utf8'));
    assert.equal(plan.capacity.overridden, false);
    assert.ok(plan.workers >= 1 && plan.workers <= 8);
    assert.ok(plan.workers <= plan.capacity.cpuWorkers);
    assert.ok(plan.workers <= plan.capacity.memoryWorkers);
    assert.equal(result.stdout, `${plan.workers}\n`);
});
