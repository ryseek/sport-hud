// Load the phone's actual TypeScript readers, without the React Native UI.
import { registerHooks } from 'node:module';
import { readFileSync } from 'node:fs';
import { pathToFileURL } from 'node:url';
import assert from 'node:assert/strict';

const [, , checkout, pem, nbt, expected, version, sequence] = process.argv;
const protocol = pathToFileURL(checkout + '/src/protocol/').href;
registerHooks({
  resolve(specifier, ctx, next) {
    if (ctx.parentURL?.startsWith(protocol) && /^\.\/\w+$/.test(specifier)) specifier += '.ts';
    return next(specifier, ctx);
  },
});
const { readDeveloperKey } = await import(protocol + 'developerKey.ts');
const { parsePackageHead, HEAD_READ } = await import(protocol + 'packageHeader.ts');
const { PERM } = await import(protocol + 'permissions.ts');
const key = readDeveloperKey(readFileSync(pem, 'utf8'));
const bytes = readFileSync(nbt);
const info = parsePackageHead(bytes.subarray(0, HEAD_READ), bytes.length);
assert.equal(key.fingerprint, expected);
assert.equal(info.app, 'sport-hud');
assert.equal(info.packageFormat, 2);
// The v0.12.0 phone preview omits tap. The stock Manager verifier test
// independently requires the authoritative car-data and MOST-read grants.
const universal = Number(sequence) >= 8;
if (universal) {
  assert.equal(info.permissions, PERM.carData | PERM.mostRead | PERM.mostSend);
  const seq = Number(sequence);
  const vectors = ['20E', '219', '21B', ...(seq >= 15 ? ['21C'] : []), '21D', '220'];
  const terminals = seq >= 9 ? ['00', '02'] : ['00'];
  const rules = terminals.flatMap(instance => {
    const target = '82.' + instance + '.';
    const layered = seq >= 15 || (seq >= 10 && instance === '00');
    const methods = ['204', ...(layered ? vectors : []), 'C04', 'C05', ...(seq >= 9 ? ['C07'] : [])];
    return ['rx:' + target + '*', ...methods.map(method => 'tx:' + target + method)];
  });
  if (seq >= 17) rules.unshift('rx:52.00.CFF');
  assert.ok(bytes.subarray(0, HEAD_READ).includes('bridge-most=' + rules.join(',') + '\n'));
  const tap = seq >= 16 ? 'tcp:30502@vlan73,udp:30490@vlan73' : 'tcp:30502@vlan73';
  assert.ok(bytes.subarray(0, HEAD_READ).includes('bridge-tap=' + tap + '\n'));
} else if (Number(sequence) >= 6) {
  assert.ok([PERM.carData, PERM.carData | PERM.mostRead].includes(info.permissions));
  assert.ok(bytes.subarray(0, HEAD_READ).includes('bridge-tap=tcp:30502@vlan73\n'));
  console.log('Phone preview includes MOST read:', !!(info.permissions & PERM.mostRead));
} else {
  assert.equal(info.permissions, PERM.carData);
}
assert.equal(info.version, version);
assert.equal(info.sequence, sequence);
const profiles = info.settings.some(s => s.key === "wa_render");
const calibration = Number(sequence) >= 20;
const fit = Number(sequence) >= 23;
assert.deepEqual(info.settings.map(s => s.key), [
  'layout', 'accent', 'brightness', 'maximum', 'red', 'resume', 'mode',
  ...(universal ? ['transport'] : []), ...(calibration ? ['palette'] : []),
  ...(profiles ? ['wb_layout', 'wa_render'] : []), ...(fit ? ['wa_fit'] : []),
]);
if (calibration) {
  assert.equal(info.settings[8].label, '6WA colour calibration');
  assert.equal(info.settings[8].value, 'off');
  assert.deepEqual(info.settings[8].choices, ['off', 'show']);
}
if (profiles) {
  const values = info.settings.slice(7).map(s => [s.label, s.value, s.choices]);
  assert.deepEqual(values, [
    ['HUD profile', 'auto', ['auto','g30-video','f30-6wa','f30-6wb','f10-6wa','f10-6wb']],
    ['6WA colour calibration', 'off', ['off','show']],
    ['6WB layout','nbt',['nbt','classic']],
    ['F30 6WA rendering', 'vector', ['vector', fit ? 'hybrid' : 'bitmap']],
    ...(fit ? [['6WA fit', 'glass', ['glass', 'native']]] : []),
  ]);
} else if (universal) {
  const auto = Number(sequence) >= 11;
  assert.equal(info.settings[7].value, auto ? 'auto' : 'video');
  assert.deepEqual(info.settings[7].choices, ['video', 'f30-6wa',
    ...(Number(sequence) >= 9 ? ['6wb-nbt', '6wb-classic'] : []), ...(auto ? ['auto'] : []),
    ...(Number(sequence) >= 17 ? ['6wa-f11'] : [])]);
}
assert.deepEqual(info.settings[6].choices, ['display', 'self-test', ...(Number(sequence) >= 17 ? ['observe'] : []), ...(Number(sequence) >= 22 ? ['clear'] : [])]);
assert.equal(info.settings[6].value, 'display');
assert.deepEqual(info.settings[0].choices, ['classic', 'g-meter', 'output', 'warm-up', 'shift', 'm-view']);
assert.equal(info.settings[0].value, 'classic');
console.log('Phone import passed', key.fingerprint, info.app, info.version, info.settings.length, 'settings');
