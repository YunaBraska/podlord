const { execFileSync } = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');

const [ctest, build, output] = process.argv.slice(2);
if (!ctest || !build || !output || process.argv.length !== 5) {
    process.stderr.write('Usage: node scripts/native-test-plan.cjs CTEST BUILD OUTPUT\n');
    process.exit(2);
}

const override = process.env.PODLORD_TEST_JOBS;
if (override !== undefined && !/^[1-9][0-9]*$/.test(override)) {
    process.stderr.write('PODLORD_TEST_JOBS must be a positive integer.\n');
    process.exit(2);
}

const cpus = Math.max(1, os.availableParallelism?.() ?? os.cpus().length);
const memoryLimits = [os.totalmem(), process.constrainedMemory?.()].filter(value => value > 0);
const memoryMiB = Math.floor(Math.min(...memoryLimits) / 1048576);
// Qt tests spend time waiting for frames. Allow more processes than CPU cores,
// but leave 1 GiB for the build host and budget 600 MiB per test process.
const cpuWorkers = Math.min(8, cpus * 3);
const memoryWorkers = Math.max(1, Math.floor((memoryMiB - 1024) / 600));
const workers = override === undefined ? Math.max(1, Math.min(cpuWorkers, memoryWorkers)) : Number(override);
if (!Number.isSafeInteger(workers)) {
    process.stderr.write('PODLORD_TEST_JOBS is outside the supported integer range.\n');
    process.exit(2);
}

const inventory = JSON.parse(execFileSync(ctest, ['--test-dir', build, '--show-only=json-v1'], {
    encoding: 'utf8', maxBuffer: 32 * 1024 * 1024
}));
const domains = new Map();
for (const test of inventory.tests) {
    const parts = test.name.split('.');
    const domain = parts[0] === 'native' && parts.length > 1 ? parts[1] : 'other';
    const scenario = parts[0] === 'native' ? parts.slice(2).join('.') : test.name;
    const feature = scenario.split(/[._-]/, 1)[0] || 'other';
    if (!domains.has(domain)) domains.set(domain, new Map());
    const features = domains.get(domain);
    features.set(feature, (features.get(feature) || 0) + 1);
}
const tree = [...domains].sort(([a], [b]) => a.localeCompare(b)).map(([name, features]) => {
    const groups = new Map();
    for (const [feature, count] of features) {
        // Keep the report readable without changing case names or execution.
        const group = count >= 10 ? feature : 'other';
        groups.set(group, (groups.get(group) || 0) + count);
    }
    return {
        name,
        count: [...features.values()].reduce((sum, count) => sum + count, 0),
        features: [...groups].sort(([a], [b]) => a.localeCompare(b)).map(([feature, count]) => ({ name: feature, count }))
    };
});
fs.writeFileSync(output, `${JSON.stringify({
    schema: 1, cases: inventory.tests.length, workers,
    capacity: { cpus, memoryMiB, cpuWorkers, memoryWorkers, overridden: override !== undefined },
    domains: tree
}, null, 2)}\n`);
process.stderr.write(`Native test tree: ${inventory.tests.length} cases, ${tree.length} domains, ${tree.reduce((count, domain) => count + domain.features.length, 0)} feature groups\n`);
process.stdout.write(`${workers}\n`);
