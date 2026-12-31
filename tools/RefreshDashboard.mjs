// Run after a full Release CTest. Only replace the data block, keeping the page offline.
import { readFileSync, writeFileSync, statSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
process.chdir(fileURLToPath(new URL('..', import.meta.url)));
const read = path => readFileSync(path, 'utf8').replaceAll('\r', '');
const build = process.argv[2] || 'build/solid';
const logfile = build + '/Testing/Temporary/LastTest.log';
const log = read(logfile);
const version = read('CMakeLists.txt').match(/BioVascular VERSION ([\d.]+)/)[1];
const cache = read(build + '/CMakeCache.txt');
const tests = [...log.matchAll(/^\d+\/(\d+) Testing: (.+)$/gm)];
const passed = log.match(/^Test Passed\.$/gm)?.length;
if (!cache.includes('CMAKE_PROJECT_VERSION:STATIC=' + version + '\n') ||
    !log.includes('/Release/SolidTests.exe') || !log.includes('End testing:') ||
    !passed || passed !== tests.length || passed !== Number(tests[0][1]) ||
    !tests.some(t => t[2] === 'Desktop') || !tests.some(t => t[2] === 'Project'))
    throw Error('Expected a complete passing Release run with Desktop and Project');
const timestamp = statSync(logfile).mtime;
const git = (...args) => execFileSync('git', args, {encoding:'utf8'}).trim();
const inputs = git('ls-files','--cached','--others','--exclude-standard','--','app','core','io','solver','tests','CMakeLists.txt').split('\n');
for (const path of [...inputs, build + '/Release/SolidTests.exe'])
    if (statSync(path).mtime > timestamp) throw Error('Rebuild and retest after changing ' + path);

function series(name, levels, columns) {
    const rows = log.split('\n').filter(line => line.startsWith(name + ' '))
        .map(line => line.split(' ').slice(1).map(Number));
    if (rows.length !== levels.length || rows.some((r,i) => r.length !== columns ||
        r[0] !== levels[i] || r.some(x => !Number.isFinite(x) || x < 0)))
        throw Error('Incomplete benchmark: ' + name);
    return rows;
}
const sources = [
    ['稳态入口','app/SolidPages.cpp','solved.flow = bio::solveStokes'],
    ['脉动入口','app/SolidPages.cpp','bio::solvePulsatile,'],
    ['线性系统','solver/TubeFlow.cpp','mfem::GMRESSolver'],
    ['双向耦合','solver/TubeFlow.cpp','auto frames = solveFlow(moved'],
    ['空间加密','tests/TestSolid.cpp','TEST(Flow, PoiseuilleMeshRefinement)'],
    ['时间加密','tests/TestSolid.cpp','TEST(Flow, Womersley)']
].map(([title,path,key]) => {
    const lines = read(path).split('\n');
    const start = lines.findIndex(line => line.includes(key));
    if (start < 0) throw Error('Update source reference: ' + key);
    const end = path.startsWith('tests/') ? lines.indexOf('}',start)+1 : start+10;
    return {title,path,line:start+1,code:lines.slice(start,end).join('\n')};
});
const data = {
    version, date:timestamp.toLocaleDateString('sv-SE'), passed,
    skipped:[...new Set([...log.matchAll(/^\[\s+SKIPPED \] (\S+\.\S+)/gm)].map(m=>m[1]))],
    spatial:series('Spatial',[12,24,48],5), temporal:series('Temporal',[8,16,32],3),
    history:git('log','-5','--format=%as · %h · %s').split('\n'), sources
};
const page = 'docs/Dashboard.html';
const block = /<script id="snapshot" type="application\/json">[^]*?<\/script>/;
const html = read(page);
if (!block.test(html)) throw Error('Missing snapshot block');
writeFileSync(page, html.replace(block, () => '<script id="snapshot" type="application/json">' +
    JSON.stringify(data,null,2).replaceAll('<','\\u003c') + '</script>'));
console.log(version, data.date, passed, data.skipped, data.spatial, data.temporal);
