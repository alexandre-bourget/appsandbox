// Run from the repository root: node --test tools/headless-api/tests/gpu_modes.test.cjs
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const test = require('node:test');
const src = fs.readFileSync('web/app.js', 'utf8').replace(/\r\n/g, '\n');
const selector = src.slice(src.indexOf('function gpuSelectionValue('), src.indexOf("['gpu-mode', 'edit-gpu-mode'].forEach(function(id) {\n    document.getElementById(id).addEventListener('change'"));
assert.match(selector, /function populateGpus/);
const makeList = () => ({
    value: '1',
    options: [{value: '0'}, {value: '1'}],
    get selectedIndex() { return this.options.findIndex(x => x.value === this.value); },
    addEventListener() {},
    remove(i) { this.options.splice(i, 1); },
    appendChild(o) { this.options.push(o); }
});
const gpus = [{id:'intel',name:'Intel UHD'}, {id:'nvidia',name:'NVIDIA RTX'}];
function setup(isMac, devices) {
    const lists = {'gpu-mode':makeList(), 'edit-gpu-mode':makeList()};
    const ctx = vm.createContext({hostBridge:{isMac}, document:{
        getElementById(id) { return lists[id]; },
        createElement() { return {}; }
    }});
    vm.runInContext(selector, ctx);
    ctx.populateGpus(devices);
    return {lists, ctx};
}
test('Windows create and edit offer an explicit multi-GPU mode with two devices', () => {
    const {lists,ctx} = setup(false,gpus);
    for(const [id,list] of Object.entries(lists)) {
        const multi = list.options.find(o => o.value === '2');
        assert.ok(multi, id+' is missing the multi-GPU option');
        assert.equal(multi.disabled,false);
        list.value = '2';
        assert.equal(ctx.selectedGpu(id).gpuMode,2);
        assert.equal(ctx.selectedGpu(id).gpuId,'');
        ctx.populateGpus(gpus);
        assert.equal(list.value,'2');
        assert.equal(list.options.filter(o=>o.value==='2').length,1);
    }
});
test('with one Windows GPU multi is disabled and single-GPU selection still works', () => {
    const {lists,ctx} = setup(false,gpus.slice(0,1));
    const list=lists['gpu-mode'];
    assert.equal(list.options.find(o=>o.value==='2')?.disabled,true);
    list.value='gpu:intel';
    assert.equal(ctx.selectedGpu('gpu-mode').gpuMode,1);
    assert.equal(ctx.selectedGpu('gpu-mode').gpuId,'intel');
});
test('macOS never offers Windows multi-GPU mode', () => {
    const {lists} = setup(true,gpus);
    assert.equal(lists['gpu-mode'].options.some(o=>o.value==='2'),false);
});
