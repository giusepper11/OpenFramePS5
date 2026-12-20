import { createHash } from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';

const [source, dest] = process.argv.slice(2);
if (!source || !dest) throw Error('usage: node shaders.mjs AMD_CHECKOUT OUTPUT');
const sha = bytes => createHash('sha256').update(bytes).digest('hex');
const inventory = readFileSync(new URL('../../cmake/fsr31.sha256', import.meta.url));
const options = ['-spirv', '-fspv-target-env=vulkan1.2', '-T', 'cs_6_2', '-E', 'CS',
    '-HV', '2018', '-O3', '-DFFX_GPU=1', '-DFFX_HLSL=1', '-DFFX_HALF=0',
    '-DFFX_PREFER_WAVE64=', '-fvk-t-shift', '0', '0', '-fvk-u-shift', '32', '0',
    '-fvk-b-shift', '64', '0', '-fvk-s-shift', '80', '0'];
mkdirSync(dest, { recursive: true });
const work = mkdtempSync(resolve(dest, 'src-'));
const run = (tool, args) => execFileSync(tool, args, { cwd: work, encoding: 'utf8' });

function variants(file) {
    if (file.includes('opticalflow')) return [['base', []]];
    const up = file.includes('fsr3upscaler');
    const prefix = up ? 'FFX_FSR3UPSCALER_OPTION_' : 'FFX_FRAMEINTERPOLATION_OPTION_';
    return ['forward', 'reversed'].map((name, depth) => [name, [
        '-D' + prefix + 'INVERTED_DEPTH=' + depth,
        '-D' + prefix + (up ? 'LOW_RESOLUTION' : 'LOW_RES') + '_MOTION_VECTORS=1',
        '-D' + prefix + 'JITTERED_MOTION_VECTORS=0'
    ]]);
}

function generate() {
    const manifest = {
        commit: '7539ae8b6568ad29ed78a753404351daf3b5cca7',
        inventory: sha(inventory), compiler: run('dxc', ['--version']).trim(), options, modules: []
    };
    const passes = [];
    for (const line of inventory.toString().trim().split(/\r?\n/)) {
        const [expected, path] = line.split('  ');
        let bytes = readFileSync(join(source, path));
        if (sha(bytes) !== expected) throw Error('Invalid source: ' + path);
        // Vulkan requires four components for stores through an RGBA view.
        // Keep AMD's independent inpainting mask and adapt only the temporary copy.
        if (path.endsWith('/ffx_frameinterpolation_callbacks_hlsl.h')) {
            const adapted = bytes.toString()
                .replace('RWTexture2D<FfxFloat32x3> rw_output', 'RWTexture2D<FfxFloat32x4> rw_output')
                .replace('rw_output[iPxPos], rw_inpainting_mask', 'rw_output[iPxPos].rgb, rw_inpainting_mask')
                .replace('rw_output[iPxPos] = val.rgb;', 'rw_output[iPxPos] = FfxFloat32x4(val.rgb, 1.0);');
            bytes = Buffer.from(adapted);
            manifest.portability = { path, original: expected, rgbaStorage: sha(bytes) };
        }
        // A subgroup can execute lanes independently. Synchronize every
        // producer/consumer step of both shared-memory reduction tails.
        if (path.endsWith('/ffx_opticalflow_compute_scd_divergence.h')) {
            let barriers = 0;
            const adapted = bytes.toString().replace(
                /^ *if \(iLocalIndex < (?:32|16|8 |4 |2 )\) tempBuffer2?\[iLocalIndex\] \+= tempBuffer2?\[iLocalIndex \+ \d+\];/gm,
                line => {
                    ++barriers;
                    return line + '\n    FFX_GROUP_MEMORY_BARRIER;';
                });
            if (barriers !== 10) throw Error('Unexpected SCD reduction layout');
            const math = readFileSync(new URL('./scd-math.hlsl', import.meta.url), 'utf8').replaceAll('\r\n','\n');
            const current = 'currentFilteredHistogramsValue', previous = 'previousHistogramsValue';
            const stable = adapted
                .replace('FfxFloat32 val =', 'precise FfxFloat32 val =')
                .replace('filteredHistogram[iLocalIndex] /= tempBuffer[0];',
                         'precise float normalized = filteredHistogram[iLocalIndex] * ScdReciprocal(tempBuffer[0]);')
                .replace(current + ' = filteredHistogram[iLocalIndex];', current + ' = normalized;')
                .replace(/tempBuffer2\[iLocalIndex\] = FfxFloat32x2\([^]*?\);/,
                    // A reset has no previous distribution. Seed history with zero divergence.
                    'precise float ratio = ' + previous + ' > 0 ? ScdLogRatio(' + current + ', ' + previous + ') : 0;\n' +
                    '    precise float2 terms = float2(' + current + ', -' + previous + ') * ratio;\n' +
                    '    tempBuffer2[iLocalIndex] = terms;')
                .replace('1 - exp(-(abs(sum.x) + abs(sum.y)))', 'ScdResponse(abs(sum.x) + abs(sum.y))');
            if (/\blog\(|\bexp\(|\/= tempBuffer/.test(stable)) throw Error('Unexpected SCD math layout');
            // One group owns each tile. Evaluate all shifts before the
            // central shift publishes history and clears the source.
            const grouped = stable
                .replace('    if (iGlobalId.y == 0)', [
                    '    [loop] for (int shiftIndex = 0; shiftIndex < 3; ++shiftIndex)',
                    '    {',
                    '    iGlobalId.y = shiftIndex == 0 ? 0 : (shiftIndex == 1 ? 2 : 1);',
                    '    if (iGlobalId.y == 0)'
                ].join('\n'))
                .replace('        StoreSCDHistogram(iGlobalId.x, 0);',
                         '        StoreSCDHistogram(iGlobalId.x, 0);\n    }\n    FFX_GROUP_MEMORY_BARRIER;');
            bytes = Buffer.from(math + '\n' + grouped);
            manifest.scd = { path, original: expected, barriers, math: sha(math), synchronized: sha(bytes) };
        }
        mkdirSync(dirname(join(work, path)), { recursive: true });
        writeFileSync(join(work, path), bytes);
        if (path.endsWith('.hlsl')) passes.push(path);
    }
    if (passes.length !== 28) throw Error('Incomplete pass inventory');
    for (const path of passes) {
        const include = path.split('/internal/')[0] + '/include/gpu';
        for (const [variant, defines] of variants(path)) {
            const file = path.split('/').pop().replace('.hlsl', '.' + variant + '.spv');
            const output = resolve(dest, file);
            run('dxc', [...options, ...defines, '-I', join(work, include), join(work, path), '-Fo', output]);
            run('spirv-val', ['--target-env', 'vulkan1.2', output]);
            const reflection = JSON.parse(run('spirv-cross', [output, '--reflect']));
            manifest.modules.push({ file, path, include, defines, hash: sha(readFileSync(output)), reflection });
        }
    }
    writeFileSync(join(dest, 'modules.json'), JSON.stringify(manifest, null, 2) + '\n');
    console.log(manifest.modules.length + ' verified permutations');
}

try {
    generate();
} finally {
    rmSync(work, { recursive: true, force: true });
}
