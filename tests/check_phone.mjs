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
  assert.ok(bytes.subarray(0, HEAD_READ).includes(Number(sequence) >= 10 ? 'bridge-most=rx:82.00.*,tx:82.00.204,tx:82.00.20E,tx:82.00.219,tx:82.00.21B,tx:82.00.21D,tx:82.00.220,tx:82.00.C04,tx:82.00.C05,tx:82.00.C07,rx:82.02.*,tx:82.02.204,tx:82.02.C04,tx:82.02.C05,tx:82.02.C07\n' : Number(sequence) >= 9 ? 'bridge-most=rx:82.00.*,tx:82.00.204,tx:82.00.C04,tx:82.00.C05,tx:82.00.C07,rx:82.02.*,tx:82.02.204,tx:82.02.C04,tx:82.02.C05,tx:82.02.C07\n' : 'bridge-most=rx:82.00.*,tx:82.00.204,tx:82.00.C04,tx:82.00.C05\n'));
  assert.ok(bytes.subarray(0, HEAD_READ).includes('bridge-tap=tcp:30502@vlan73\n'));
} else if (Number(sequence) >= 6) {
  assert.ok([PERM.carData, PERM.carData | PERM.mostRead].includes(info.permissions));
  assert.ok(bytes.subarray(0, HEAD_READ).includes('bridge-tap=tcp:30502@vlan73\n'));
  console.log('Phone preview includes MOST read:', !!(info.permissions & PERM.mostRead));
} else {
  assert.equal(info.permissions, PERM.carData);
}
assert.equal(info.version, version);
assert.equal(info.sequence, sequence);
assert.deepEqual(info.settings.map(s => s.key), ['layout', 'accent', 'brightness', 'maximum', 'red', 'resume', 'mode', ...(universal ? ['transport'] : [])]);
if (universal) {
  const auto = Number(sequence) >= 11;
  assert.equal(info.settings[7].value, auto ? 'auto' : 'video');
  assert.deepEqual(info.settings[7].choices, ['video', 'f30-6wa',
    ...(Number(sequence) >= 9 ? ['6wb-nbt', '6wb-classic'] : []), ...(auto ? ['auto'] : [])]);
}
assert.deepEqual(info.settings[6].choices, ['display', 'self-test']);
assert.equal(info.settings[6].value, 'display');
assert.deepEqual(info.settings[0].choices, ['classic', 'g-meter', 'output', 'warm-up', 'shift', 'm-view']);
assert.equal(info.settings[0].value, 'classic');
console.log('Phone import passed', key.fingerprint, info.app, info.version, info.settings.length, 'settings');
