// Build a self-contained probe input from a trusted local shader generation.
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { sequence, opticalFlow } from '../fsr31/sequence.mjs';
import { validate, validateScd } from '../fsr31/backend.mjs';

const [directory, output] = process.argv.slice(2);
const manifest = JSON.parse(readFileSync(join(directory, 'modules.json')));
assert(manifest.options.includes('-fspv-target-env=vulkan1.2'), 'expected Vulkan 1.2 shaders');
const sha = data => createHash('sha256').update(data).digest('hex');
assert.equal(manifest.inventory, sha(readFileSync(new URL('../../cmake/fsr31.sha256', import.meta.url))));
assert.equal(manifest.commit, '7539ae8b6568ad29ed78a753404351daf3b5cca7');
assert.equal(manifest.portability?.rgbaStorage, '5744c7182ec8362c02d05dae0d2d9d1c3851c1dc17cbbb126eba502456b4478b');
validateScd(manifest);
const types = ['SAMPLED_IMAGE', 'STORAGE_IMAGE', 'UNIFORM_BUFFER', 'STORAGE_BUFFER', 'SAMPLER'];
// Sampled textures carry scalar class only. Choose compatible synthetic views.
const formats = { texture2D: 'R32G32B32A32_SFLOAT', itexture2D: 'R32G32_SINT',
    utexture2D: 'R32_UINT', r32f: 'R32_SFLOAT', rg32f: 'R32G32_SFLOAT',
    rgba32f: 'R32G32B32A32_SFLOAT', r32ui: 'R32_UINT', rg32i: 'R32G32_SINT' };
const layouts = [], sampled = [], rows = [], header = [];
const caps = new Set();
for (const [index, module] of manifest.modules.entries()) {
    assert(/^ffx_\w+\.(base|forward|reversed)\.spv$/.test(module.file));
    const code = readFileSync(join(directory, module.file));
    assert(code.readUInt32LE(4) <= 0x00010500, 'SPIR-V exceeds Vulkan 1.2');
    if (module.file === 'ffx_opticalflow_prepare_luma_pass.base.spv')
        header.push('#define LUMA_INDEX ' + index + '\n');
    const bindings = validate(module, code).sort((a,b) => a.binding - b.binding);
    const local = module.reflection.entryPoints[0].workgroup_size;
    sampled.push([module.file, ...bindings.filter(b => b.kind === 0).map(b => [b.binding,b.type])]);
    layouts.push([module.file, local, ...bindings.map(b => [b.binding,b.kind,b.name,b.format,b.block_size])]);
    for (let i = 20; i < code.length; i += code.readUInt16LE(i+2)*4)
        if (code.readUInt16LE(i) === 17) caps.add(code.readUInt32LE(i+4));
    header.push('static const uint32_t code' + index + '[] = {');
    for (let i = 0; i < code.length; i += 4)
        header.push('0x' + code.readUInt32LE(i).toString(16) + 'u,' + (i%32 === 28 ? '\n' : ''));
    header.push('};\nstatic const VkDescriptorSetLayoutBinding layout' + index + '[] = {\n');
    for (const b of bindings)
        header.push('{' + b.binding + ',VK_DESCRIPTOR_TYPE_' + types[b.kind] +
                    ',1,VK_SHADER_STAGE_COMPUTE_BIT,0},\n');
    header.push('};\n');
    const views = bindings.map(b => {
        if (b.kind > 1) return 'VK_FORMAT_UNDEFINED';
        const format = formats[b.kind === 0 ? b.type : b.format];
        assert(format, 'unsupported image type');
        return 'VK_FORMAT_' + format;
    });
    if (module.file === 'ffx_opticalflow_prepare_luma_pass.base.spv')
        assert.deepEqual(bindings.map(b => [b.binding,b.kind]), [[0,0],[32,1],[64,2]]);
    header.push('static const VkFormat formats' + index + '[] = {' + views.join(',') + '};\n');
    header.push('static const uint32_t sizes' + index + '[] = {' +
                bindings.map(b => b.block_size ?? 0).join(',') + '};\n');
    rows.push('{"' + module.file + '",code' + index + ',sizeof(code' + index + '),layout' +
              index + ',' + bindings.length + ',{' + local.join(',') + '},formats' + index + ',sizes' + index + '}');
}
// Reviewed against DXC 75a029d95. Update the capability checks with any inventory change.
assert.deepEqual([...caps].sort((a,b) => a-b), [1,49,50,61,63,68]);
assert.equal(sha(JSON.stringify(sampled.sort())), '859bde7f201c4b79b18403e22a3af1c362a9ba94e9611c7a220ea399cb5338f1',
             'unreviewed sampled image type');
assert.equal(sha(JSON.stringify(layouts.sort())), 'e2882fb7ace882cf3b9295211671b104151e669e66ab3ad2855f1da5d8478d85',
             'unreviewed descriptor layout, format or workgroup');
header.push('static const struct shader inventory[] = {\n' + rows.join(',\n') + '\n};\n');
header.push('#ifndef OF_SHADERS_ONLY\n');
// Build an independent trace oracle from the host scheduler. Only metadata
// is consumed here. The host integration test compares actual pixel output.
const traces = [];
for (const mode of ['aa', 'upscale']) sequence(mode, (record, inputs) => {
    const words = key => {
        const data = Buffer.from(record.constants[key], 'hex');
        return Array.from({length: data.length/4}, (_, i) => data.readUInt32LE(i*4) + 'u').join(',');
    };
    traces.push('{"' + record.file + '",{' + record.groups.join(',') + '},{' +
                words('type.cbFSR3Upscaler') + '},{' + words('type.cbSPD') + '}}');
    return inputs;
}, true);
assert.equal(traces.length, 56);
header.push('static const struct temporal_trace oracle[] = {\n' + traces.join(',\n') + '\n};\n');
// Trace actual host resource dimensions and sorted bindings, independently
// of the native coarse-to-fine scheduler. This requires no GPU at link time.
const flow = [];
opticalFlow((name, grid, inputs, level) => {
    const file = 'ffx_' + name + '.base.spv';
    const module = manifest.modules.find(m => m.file === file);
    const slots = {
        r_input_color: 'OF_COLOR', rw_optical_flow_input: 'OF_LUMA',
        rw_optical_flow_scd_histogram: 'OF_HIST', rw_optical_flow_scd_previous_histogram: 'OF_PREV_HIST',
        rw_optical_flow_scd_temp: 'OF_TEMP', rw_optical_flow_scd_output: 'OF_SCD',
        r_optical_flow_input: 'OF_LUMA+' + level, r_optical_flow_previous_input: 'OF_PREV+' + level,
        rw_optical_flow: (name.includes('filter') ? 'OF_FILTERED+' : 'OF_RAW+') + level,
        r_optical_flow_previous: 'OF_RAW+' + level, r_optical_flow: 'OF_FILTERED+' + level,
        rw_optical_flow_next_level: 'OF_RAW+' + (level-1), 'type.cbOF': 'OF_CB+' + level
    };
    for (let i = 1; i < 7; ++i) slots['rw_optical_flow_input_level_' + i] = 'OF_LUMA+' + i;
    const bindings = validate(module, readFileSync(join(directory, file))).sort((a,b) => a.binding-b.binding);
    const refs = bindings.map(b => {
        const resource = inputs[b.name];
        assert(resource && slots[b.name]);
        const format = resource.format ? formats[resource.format] : 'UNDEFINED';
        assert(format);
        return '{' + [slots[b.name], b.binding, resource.width ?? 0, resource.height ?? 0,
                      'VK_FORMAT_' + format, 'VK_DESCRIPTOR_TYPE_' + types[b.kind]].join(',') + '}';
    });
    flow.push('{"' + file + '",' + level + ',{' + grid.join(',') + '},' + refs.length +
              ',{' + refs.join(',') + '}}');
    return Object.fromEntries(bindings.filter(b => b.kind === 1).map(b => [b.name, inputs[b.name]]));
}, 128, 0, {width:128,height:128,format:'rgba32f'}, {});
assert.equal(flow.length, 24);
header.push('static const struct flow_reference flow_oracle[] = {\n' + flow.join(',\n') + '\n};\n');
// Dry run with zero-filled outputs and the expected setup counter.
// The dispatcher test separately executes these passes with real buffers.
const fg = [];
sequence('external', (record, inputs) => {
    if (record.file.startsWith('ffx_frameinterpolation')) {
        const cb = Buffer.from(record.constants['type.cbFI'], 'hex');
        assert.deepEqual(record.groups, [record.groups[0],record.groups[0],1]);
        const words = Array.from({length:48}, (_,i) => cb.readUInt32LE(i*4) + 'u');
        fg.push('{"' + record.file + '",' + record.groups[0] + ',{' + words.join(',') + '}}');
        if (record.file.includes('_setup_')) inputs.rw_counters.buffer.writeUInt32LE(record.id-1,4);
    }
    return inputs;
});
assert.equal(fg.length, 12);
header.push('static const struct fg_reference fg_oracle[] = {\n' + fg.join(',\n') + '\n};\n');
header.push('#endif\n');
writeFileSync(output, header.join(''));
console.log('Checked', rows.length, 'compute layouts and SPIR-V capabilities');
