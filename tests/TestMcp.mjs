// Node 20+. Run with Qt and VTK on PATH against a fresh desktop process.
import assert from 'node:assert/strict'
import { spawn } from 'node:child_process'
import { randomBytes, randomInt } from 'node:crypto'
import { setTimeout as delay } from 'node:timers/promises'

const token = randomBytes(32).toString('hex')
const port = String(randomInt(49152, 65536))
const url = 'http://127.0.0.1:' + port + '/mcp'
const desktop = spawn(process.argv[2] || 'build/solid/Release/BioVascular.exe', [], {
    env: { ...process.env, BIOVASCULAR_MCP_PORT: port, BIOVASCULAR_MCP_TOKEN: token, OMP_NUM_THREADS: '2' },
    stdio: 'inherit', windowsHide: true
})
let id = 0
function send(message, extra = {}) {
    return fetch(url, {
        method: 'POST', signal: AbortSignal.timeout(180000),
        headers: { 'Content-Type': 'application/json', Accept: 'application/json, text/event-stream',
                   Authorization: 'Bearer ' + token, ...extra },
        body: JSON.stringify({ jsonrpc: '2.0', ...message })
    })
}
async function rpc(method, params = {}) {
    const requestId = ++id
    const response = await send({ method, params, id: requestId })
    assert.equal(response.status, 200)
    const data = await response.json()
    assert.equal(data.id, requestId)
    return data
}
async function call(name, args = {}) {
    const data = await rpc('tools/call', { name, arguments: args })
    assert.ok(data.result && !data.result.isError, JSON.stringify(data))
    console.log(name, data.result.structuredContent)
    return data.result.structuredContent
}

try {
    for (let i = 0; ; ++i) {
        assert.equal(desktop.exitCode, null)
        try {
            const init = await rpc('initialize', { protocolVersion: '2025-06-18', capabilities: {},
                clientInfo: { name: 'test', version: '1' } })
            assert.equal(init.result.protocolVersion, '2025-06-18')
            break
        } catch (error) {
            if (i >= 80 || error.cause?.code !== 'ECONNREFUSED') throw error
            await delay(200)
        }
    }
    assert.equal((await send({ method: 'notifications/initialized' })).status, 202)
    assert.equal((await send({}, { Authorization: 'Bearer wrong' })).status, 401)
    assert.equal((await send({}, { Origin: 'https://example.org' })).status, 403)
    assert.equal((await rpc('tools/list')).result.tools.length, 8)
    assert.equal((await rpc('tools/call', { name: 'create_vessel',
        arguments: { type: 'hollow_tube', wall_mm: -1 } })).error.code, -32602)
    assert.equal((await call('get_model_info')).type, 'hollow_tube')
    for (const type of ['solid_branch', 'solid_tube', 'hollow_tube', 'hollow_branch']) {
        assert.equal((await call('create_vessel', { type })).type, type)
        assert.equal((await call('get_mesh_quality')).invalid_cells, 0)
        if (type === 'solid_branch') {
            assert.ok((await rpc('tools/call', { name: 'run_solver', arguments: { solver: 'tension' } })).result.isError)
            continue
        }
        const solid = type === 'solid_tube'
        await call('set_material', { young_mpa: solid ? 1000 : 1.2, poisson: solid ? 0.3 : 0.45 })
        await call('set_boundary_conditions', solid ? { traction_mpa: 10 } : { inlet_mmhg: 90, outlet_mmhg: 89.99 })
        const solver = solid ? 'tension' : type === 'hollow_tube' ? 'pressure' : 'stokes_fsi'
        const result = await call('run_solver', { solver })
        assert.ok(result.max_displacement_mm > 0)
        assert.deepEqual(await call('get_results'), result)
        assert.equal((await call('get_solver_status')).state, 'completed')
        await call('set_material', { poisson: 0.4 })
        assert.ok((await rpc('tools/call', { name: 'get_results' })).result.isError)
    }
    await call('create_vessel', { type: 'hollow_tube' })
    const solve = call('run_solver', { solver: 'two_way_fsi' })
    await delay(400)
    const progress = await call('get_solver_status')
    assert.equal(progress.state, 'running')
    assert.ok(progress.wall_step >= 0)
    assert.ok((await solve).coupling_iterations > 0)
} finally {
    desktop.kill()
}
