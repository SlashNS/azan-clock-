import assert from 'node:assert/strict'; import { test } from 'node:test'; import { choose, newer } from './choose.ts';
const r = (version: string, tier: 'free' | 'plus', from?: string) => ({ version, tier, from, notes: '', size: 1 }), all = [r('1.1.2', 'free'), r('1.3.0', 'plus'), r('1.2.1', 'plus', '1.2.0'), r('1.10.0', 'plus')], pick = (has: string, paid: boolean) => choose(all, has, paid)?.version;
test('versions compare as numbers', () => { assert.ok(newer('1.10.0', '1.9.9')); assert.ok(!newer('1.2.0', '1.2.0')); assert.ok(newer('2.0.0', '1.255.255')); });
test('subscribers get the newest', () => assert.equal(pick('1.1.0', true), '1.10.0'));
test('others get the free fix before the offer', () => { assert.equal(pick('1.1.0', false), '1.1.2'); assert.equal(pick('1.1.2', false), '1.10.0'); });
test('a former subscriber still gets the fix for what the clock has', () => assert.equal(pick('1.2.0', false), '1.2.1'));
test('nothing new', () => { assert.equal(pick('1.10.0', true), undefined); assert.equal(choose([], '1.0.0', false), null); });
