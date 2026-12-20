import assert from 'node:assert/strict';
import { image } from './backend.mjs';

const square = (n, format) => image(n, n, format);
const grid = (n, group = 8) => [Math.ceil(n / group), Math.ceil(n / group), 1];
const floats = (n, format, values) => image(n, n, format, new Float32Array(values));
const depthClear = n => image(n, n, 'r32ui', new Float32Array(n*n).fill(1));
const pyramid = (levels) => ({ ...levels[0], levels: levels.length,
    buffer: Buffer.concat(levels.map(level => level.buffer)) });

function constants(size, integers, floats = {}) {
    const buffer = Buffer.alloc(size);
    for (const [offset, values] of Object.entries(integers))
        values.forEach((v, i) => buffer.writeUInt32LE(v, Number(offset) + 4*i));
    for (const [offset, values] of Object.entries(floats))
        values.forEach((v, i) => buffer.writeFloatLE(v, Number(offset) + 4*i));
    return { buffer };
}

// A translating foreground rectangle uncovers the checkerboard and a thin line.
function scene(n, frame, pan = 0) {
    const color = [], depth = [], motion = [];
    for (let y = 0; y < n; ++y) for (let x = 0; x < n; ++x) {
        const u = x * 64/n + pan, v = y * 64/n;
        const object = u >= 16 + 4*frame && u < 32 + 4*frame && v >= 16 && v < 48;
        const luma = Math.floor(u) === 17 ? 1 : ((u >> 3) ^ (v >> 3)) & 1 ? 0.6 : 0.2;
        color.push(...(object ? [0.9, 0.25, 0.125, 1] : [luma, luma, luma, 1]));
        depth.push(object ? 0.25 : 0.75);
        motion.push((pan - (object && frame ? 4 : 0))*n/64, 0);
    }
    return { color: floats(n, 'rgba32f', color), depth: floats(n, 'r32f', depth),
             motion: floats(n, 'rg32f', motion) };
}

const planes = [100/99, -100/99, 1, 1];
function upscale(pass, n, d, t, src, history) {
    const cb = constants(148, { 0: [n,n,n,n,d,d,d,d,n,n,d,d] }, {
        48: planes, 80: [1/n,1/n,n/d,n/d], 104: [1,8*(d/n)**2,0.016,1,1,t,1,1,1,1/3,-1/3]
    });
    const spd = constants(24, { 0: [6,1,0,0,n,n] });
    const run = (name, args, groups = grid(n)) => pass('fsr3upscaler_' + name + '_pass', groups,
        { 'type.cbFSR3Upscaler': cb, 'type.cbSPD': spd, ...args });
    const p = run('prepare_inputs', {
        r_input_depth: src.depth, r_input_motion_vectors: src.motion, r_input_color_jittered: src.color,
        rw_dilated_motion_vectors: square(n,'rg32f'), rw_dilated_depth: square(n,'r32f'),
        rw_reconstructed_previous_nearest_depth: depthClear(n), rw_farthest_depth: square(n,'r32f'),
        rw_current_luma: square(n,'r32f')
    });
    const exposure = floats(1,'rg32f',[1,0]);
    const common = { r_input_exposure: exposure, r_dilated_motion_vectors: p.rw_dilated_motion_vectors,
                     r_current_luma: p.rw_current_luma };
    const luma = run('luma_pyramid', { ...common, r_farthest_depth: p.rw_farthest_depth,
        rw_farthest_depth_mip1: square(n/2,'r32f'), rw_frame_info: history.info ?? floats(1,'rgba32f',[-1,0,0,0]),
        rw_spd_mip5: square(1,'rg32f'), rw_spd_global_atomic: square(1,'r32ui') }, [1,1,1]);
    const mips = Array.from({length: 6}, (_, i) => 'rw_spd_mip' + i);
    const changes = run('shading_change_pyramid', { ...common,
        r_previous_luma: history.luma ?? square(n,'r32f'), rw_spd_global_atomic: square(1,'r32ui'),
        ...Object.fromEntries(mips.map((key,i) => [key, square(n >> (i+1),'rg32f')])) }, [1,1,1]);
    const shading = run('shading_change', { r_spd_mips: pyramid(mips.map(key => changes[key])),
        rw_shading_change: square(n/2,'r32f') }, grid(n/2));
    const reactive = run('prepare_reactivity', { ...common,
        r_reactive_mask: square(n,'r32f'), r_transparency_and_composition_mask: square(n,'r32f'),
        r_accumulation: history.accumulation ?? square(n,'r32f'), r_shading_change: shading.rw_shading_change,
        r_reconstructed_previous_nearest_depth: p.rw_reconstructed_previous_nearest_depth,
        r_dilated_depth: p.rw_dilated_depth, rw_accumulation: square(n,'r32f'),
        rw_new_locks: square(d,'r32f'), rw_dilated_reactive_masks: square(n,'rgba32f') });
    common.r_dilated_reactive_masks = reactive.rw_dilated_reactive_masks;
    const instability = run('luma_instability', { ...common, r_luma_history: history.lumaHistory ?? square(n,'rgba32f'),
        rw_luma_history: square(n,'rgba32f'), rw_luma_instability: square(n,'r32f') });
    const result = run('accumulate', { ...common, r_input_color_jittered: src.color,
        r_internal_upscaled_color: history.internal ?? square(d,'rgba32f'),
        r_farthest_depth_mip1: luma.rw_farthest_depth_mip1, r_luma_instability: instability.rw_luma_instability,
        rw_internal_upscaled_color: square(d,'rgba32f'), rw_upscaled_output: square(d,'rgba32f'),
        rw_new_locks: reactive.rw_new_locks }, grid(d));
    Object.assign(history, { info: luma.rw_frame_info, luma: p.rw_current_luma,
        accumulation: reactive.rw_accumulation, lumaHistory: instability.rw_luma_history,
        internal: result.rw_internal_upscaled_color });
    return result.rw_upscaled_output;
}

export function opticalFlow(pass, d, t, color, history) {
    let level = 0;
    const run = (name, groups, args) => pass('opticalflow_' + name, groups,
        { 'type.cbOF': constants(32, { 0:[d,d,level,7,t,0] }, {24:[0,1]}), ...args }, level);
    const luma = run('prepare_luma_pass', grid(d,32), { r_input_color: color,
        rw_optical_flow_input: square(d,'r32ui') });
    const keys = Array.from({length:7}, (_,i) => 'rw_optical_flow_input' + (i ? '_level_' + i : ''));
    const levels = run('compute_luminance_pyramid_pass', grid(d,64), {
        ...Object.fromEntries(keys.map((key,i) => [key, square(d >> i,'r32ui')])), ...luma });
    const histogram = run('generate_scd_histogram_pass', [Math.ceil(d/384),16,9], {
        r_optical_flow_input: luma.rw_optical_flow_input,
        rw_optical_flow_scd_histogram: image(2304,1,'r32ui') });
    const scene = run('compute_scd_divergence_pass', [9,1,1], { ...histogram,
        rw_optical_flow_scd_previous_histogram: history.histogram ?? image(2304,1,'r32f'),
        rw_optical_flow_scd_temp: image(3,1,'r32ui'),
        rw_optical_flow_scd_output: history.scd ?? image(3,1,'r32ui') });
    let flow;
    for (level = 6; level >= 0; --level) {
        const size = d >> level, blocks = Math.ceil(size/8);
        const inputs = { r_optical_flow_input: levels[keys[level]],
            r_optical_flow_previous_input: history.levels?.[keys[level]] ?? square(size,'r32ui'),
            rw_optical_flow_scd_output: scene.rw_optical_flow_scd_output };
        const search = run('compute_optical_flow_advanced_pass_v5', grid(size,16),
            { ...inputs, rw_optical_flow: flow ?? square(blocks,'rg32i') });
        const filtered = run('filter_optical_flow_pass_v5', [Math.ceil(blocks/16), Math.ceil(blocks/4),1],
            { r_optical_flow_previous: search.rw_optical_flow, rw_optical_flow: square(blocks,'rg32i') });
        flow = filtered.rw_optical_flow;
        if (level) {
            const next = Math.ceil(size/4);
            flow = run('scale_optical_flow_advanced_pass_v5', grid(next,4), {
                ...inputs, r_optical_flow: flow, rw_optical_flow_next_level: square(next,'rg32i')
            }).rw_optical_flow_next_level;
        }
    }
    Object.assign(history, { levels, histogram: scene.rw_optical_flow_scd_previous_histogram,
                            scd: scene.rw_optical_flow_scd_output });
    return flow;
}

function interpolate(pass, n, d, t, src, color, history) {
    const cb = constants(192, { 0:[n,n,d,d], 32:[d,d,0,t ? 0 : 1], 72:[1,1],
        88:[8,0,n,n,0,1,0,0,d,d] }, { 16:[1/d,1/d,1,100], 48:planes, 64:[16,0],
        80:[1/d,1/d], 144:[0,1,1], 168:[1/n,1/n] });
    const common = { 'type.cbFI': cb, r_current_interpolation_source: color,
        r_previous_interpolation_source: history.real ?? color, r_present_backbuffer: color,
        r_input_distortion_field: square(1,'rg32f') };
    const run = (name, args, size = n, group = 8) =>
        pass('frameinterpolation' + (name ? '_' + name : '') + '_pass', grid(size, group),
             { ...common, ...args });
    const p = run('reconstruct_and_dilate', { r_input_depth: src.depth, r_input_motion_vectors: src.motion,
        rw_reconstructed_depth_previous_frame: depthClear(n), rw_dilated_depth: square(n,'r32f'),
        rw_dilated_motion_vectors: square(n,'rg32f') });
    common.r_optical_flow = opticalFlow(pass,d,t,color,history);
    common.r_optical_flow_scd = history.scd;
    common.r_dilated_depth = p.rw_dilated_depth;
    common.r_dilated_motion_vectors = p.rw_dilated_motion_vectors;
    common.r_reconstructed_depth_previous_frame = p.rw_reconstructed_depth_previous_frame;
    const setup = run('setup', { rw_counters: history.counters ?? { buffer: Buffer.alloc(64) },
                                 rw_disocclusion_mask: square(n,'rg32f') });
    history.counters = setup.rw_counters;
    assert.equal(history.counters.buffer.readUInt32LE(4), t, 'unexpected reset or scene cut');
    const fill = (name, size, args) => {
        const count = Math.log2(size);
        const keys = Array.from({length:12}, (_,i) => 'rw_inpainting_pyramid' + i);
        const outputs = run(name, { ...args, rw_counters: history.counters,
            'type.cbInpaintingPyramid': constants(16, { 0:[count,(size/64)**2,0,0] }),
            ...Object.fromEntries(keys.map((key,i) => [key,square(Math.max(1,size >> (i+1)),'rgba32f')]))
        }, size, 64);
        history.counters = outputs.rw_counters;
        return pyramid(keys.slice(0,count).map(key => outputs[key]));
    };
    if (t) {
        common.r_reconstructed_depth_interpolated_frame = run('reconstruct_previous_depth',
            { rw_reconstructed_depth_interpolated_frame: depthClear(n) }).rw_reconstructed_depth_interpolated_frame;
        const game = run('game_motion_vector_field', {
            rw_game_motion_vector_field_x: square(n,'r32ui'), rw_game_motion_vector_field_y: square(n,'r32ui') });
        common.r_game_motion_vector_field_x = game.rw_game_motion_vector_field_x;
        common.r_game_motion_vector_field_y = game.rw_game_motion_vector_field_y;
        common.r_inpainting_pyramid = fill('compute_game_vector_field_inpainting_pyramid', n, {});
        const optical = run('optical_flow_vector_field', {
            rw_optical_flow_motion_vector_field_x: square(d/8,'r32ui'),
            rw_optical_flow_motion_vector_field_y: square(d/8,'r32ui') }, d/8);
        common.r_optical_flow_motion_vector_field_x = optical.rw_optical_flow_motion_vector_field_x;
        common.r_optical_flow_motion_vector_field_y = optical.rw_optical_flow_motion_vector_field_y;
        common.r_disocclusion_mask = run('disocclusion_mask', {
            rw_disocclusion_mask: setup.rw_disocclusion_mask }).rw_disocclusion_mask;
        const generated = run('', { r_counters: history.counters,
            rw_output: square(d,'rgba32f'), rw_inpainting_mask: square(d,'r32f') }, d);
        common.r_inpainting_pyramid = fill('compute_inpainting_pyramid', d,
            { r_output: generated.rw_output, r_inpainting_mask: generated.rw_inpainting_mask });
        const final = run('inpainting', generated, d).rw_output;
        for (const endpoint of [history.real, color]) {
            let different = false;
            for (let offset = 0; offset < final.buffer.length; offset += 4) {
                if (offset % 16 !== 12 && Math.abs(final.buffer.readFloatLE(offset) -
                        endpoint.buffer.readFloatLE(offset)) > 1e-4) different = true;
            }
            assert(different, 'interpolation repeated a real frame');
        }
    }
    history.real = color;
}

export function sequence(mode, observe, extended = false) {
    assert(['aa', 'upscale', 'external', 'combined'].includes(mode));
    const n = 64, d = mode === 'aa' ? 64 : 128;
    let history = {};
    for (let id = 0; id < (extended ? 4 : 2); ++id) {
        // Replay frame one after a cut to test reset with populated history.
        const t = id === 3 ? 0 : id;
        if (!t) history = {};
        const pass = (name, groups, inputs, level = 0) => {
            const variant = name.startsWith('opticalflow') ? 'base' : 'forward';
            const constants = Object.fromEntries(Object.entries(inputs)
                .filter(([key]) => key.startsWith('type.'))
                .map(([key, value]) => [key, value.buffer.toString('hex')]));
            return observe({ mode, id: id + 1, reset: !t, level, groups, constants,
                file: 'ffx_' + name + '.' + variant + '.spv' }, inputs);
        };
        const pan = t === 2 ? 2 : 0;
        const src = scene(n,t,pan);
        const color = mode === 'external' ? scene(d,t,pan).color : upscale(pass,n,d,t,src,history);
        if (mode === 'combined' || mode === 'external') interpolate(pass,n,d,t,src,color,history);
    }
}
