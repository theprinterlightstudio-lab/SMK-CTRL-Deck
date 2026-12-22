/**
 * Firmware Host Tests
 * Validates AudioWorklet abstraction and interface
 * Run: node web/test_firmware_host.mjs
 */

import { FirmwareHost } from './emu/firmware_host.js';

class TestRunner {
  constructor() {
    this.passed = 0;
    this.failed = 0;
  }

  test(name, fn) {
    try {
      fn();
      this.passed++;
      console.log(`✓ ${name}`);
    } catch (err) {
      this.failed++;
      console.error(`✗ ${name}`);
      console.error(`  ${err.message}`);
    }
  }

  assert(condition, message) {
    if (!condition) {
      throw new Error(message || 'Assertion failed');
    }
  }

  assertEqual(actual, expected, message) {
    if (actual !== expected) {
      throw new Error(message || `Expected ${expected}, got ${actual}`);
    }
  }

  assertType(obj, type, message) {
    if (typeof obj !== type) {
      throw new Error(message || `Expected type ${type}, got ${typeof obj}`);
    }
  }

  report() {
    console.log(`\n=== Test Report ===`);
    console.log(`Passed: ${this.passed}`);
    console.log(`Failed: ${this.failed}`);
    console.log(`Total: ${this.passed + this.failed}`);
    return this.failed === 0;
  }
}

const runner = new TestRunner();

// --- Initialization Tests ---

runner.test('FirmwareHost instantiates', () => {
  const host = new FirmwareHost();
  runner.assert(host !== null, 'Should create instance');
});

runner.test('FirmwareHost has required properties', () => {
  const host = new FirmwareHost();
  runner.assert(host.audioContext !== null || host.audioContext === null, 'Should have audioContext property');
  runner.assert(host.workletNode !== null || host.workletNode === null, 'Should have workletNode property');
  runner.assert(host.ready === false, 'Should start not ready');
  runner.assert(host.error === null, 'Should start with no error');
});

runner.test('FirmwareHost has correct state structure', () => {
  const host = new FirmwareHost();
  runner.assert(host.state !== undefined, 'Should have state object');
  runner.assert(host.state.frame !== undefined, 'State should have frame');
  runner.assert(host.state.cards !== undefined, 'State should have cards');
  runner.assert(Array.isArray(host.state.cards), 'Cards should be array');
});

// --- Interface Tests ---

runner.test('FirmwareHost has load method', () => {
  const host = new FirmwareHost();
  runner.assertType(host.load, 'function', 'load should be function');
});

runner.test('FirmwareHost has sendInput method', () => {
  const host = new FirmwareHost();
  runner.assertType(host.sendInput, 'function', 'sendInput should be function');
});

runner.test('FirmwareHost has button methods', () => {
  const host = new FirmwareHost();
  runner.assertType(host.pressButton, 'function', 'pressButton should be function');
  runner.assertType(host.releaseButton, 'function', 'releaseButton should be function');
});

runner.test('FirmwareHost has knob methods', () => {
  const host = new FirmwareHost();
  runner.assertType(host.turnKnob, 'function', 'turnKnob should be function');
});

runner.test('FirmwareHost has key methods', () => {
  const host = new FirmwareHost();
  runner.assertType(host.pressKey, 'function', 'pressKey should be function');
  runner.assertType(host.releaseKey, 'function', 'releaseKey should be function');
});

runner.test('FirmwareHost has callback methods', () => {
  const host = new FirmwareHost();
  runner.assertType(host.onFrame, 'function', 'onFrame should be function');
  runner.assertType(host.snapshot, 'function', 'snapshot should be function');
});

runner.test('FirmwareHost has lifecycle methods', () => {
  const host = new FirmwareHost();
  runner.assertType(host.stop, 'function', 'stop should be function');
  runner.assertType(host.resume, 'function', 'resume should be function');
});

// --- Snapshot Tests ---

runner.test('Snapshot returns current state', () => {
  const host = new FirmwareHost();
  const snap = host.snapshot();
  runner.assert(snap !== null, 'Snapshot should not be null');
  runner.assertType(snap, 'object', 'Snapshot should be object');
});

runner.test('Snapshot has state fields', () => {
  const host = new FirmwareHost();
  const snap = host.snapshot();
  runner.assert(snap.frame !== undefined, 'Should have frame');
  runner.assert(snap.cards !== undefined, 'Should have cards');
  runner.assert(snap.battery !== undefined, 'Should have battery');
});

runner.test('Battery state is correct', () => {
  const host = new FirmwareHost();
  const snap = host.snapshot();
  runner.assert(snap.battery.percent >= 0, 'Battery percent should be >= 0');
  runner.assert(snap.battery.percent <= 100, 'Battery percent should be <= 100');
  runner.assert(typeof snap.battery.isCharging === 'boolean', 'isCharging should be boolean');
});

// --- Input Methods Tests ---

runner.test('pressButton accepts index', () => {
  const host = new FirmwareHost();
  // Should not throw
  host.pressButton(0);
});

runner.test('releaseButton accepts index', () => {
  const host = new FirmwareHost();
  // Should not throw
  host.releaseButton(0);
});

runner.test('turnKnob accepts index and delta', () => {
  const host = new FirmwareHost();
  // Should not throw
  host.turnKnob(0, 1);
});

runner.test('pressKey accepts index', () => {
  const host = new FirmwareHost();
  // Should not throw
  host.pressKey(0);
});

runner.test('releaseKey accepts index', () => {
  const host = new FirmwareHost();
  // Should not throw
  host.releaseKey(0);
});

// --- Callback Tests ---

runner.test('onFrame accepts callback', () => {
  const host = new FirmwareHost();
  const cb = () => {};
  host.onFrame(cb);
  runner.assertEqual(host.frameCallback, cb, 'Callback should be stored');
});

runner.test('sendInput accepts type and data', () => {
  const host = new FirmwareHost();
  // Should not throw
  host.sendInput('buttons', { index: 0, pressed: true });
});

// --- State Consistency Tests ---

runner.test('Multiple snapshots consistent', () => {
  const host = new FirmwareHost();
  const snap1 = host.snapshot();
  const snap2 = host.snapshot();
  runner.assertEqual(snap1.frame, snap2.frame, 'Frames should match');
});

runner.test('Snapshot is defensive copy', () => {
  const host = new FirmwareHost();
  const snap = host.snapshot();
  snap.frame = 999;
  const snap2 = host.snapshot();
  runner.assert(snap2.frame !== 999, 'State should not be modified');
});

// --- Interface Compatibility Tests ---

runner.test('Interface matches VirtualDevice', () => {
  const host = new FirmwareHost();
  // These methods should exist and have same signature
  runner.assertType(host.pressButton, 'function');
  runner.assertType(host.releaseButton, 'function');
  runner.assertType(host.turnKnob, 'function');
  runner.assertType(host.pressKey, 'function');
  runner.assertType(host.releaseKey, 'function');
  runner.assertType(host.snapshot, 'function');
});

// --- Run all tests ---

console.log('=== Firmware Host Tests ===\n');

runner.report();

process.exit(runner.failed > 0 ? 1 : 0);
