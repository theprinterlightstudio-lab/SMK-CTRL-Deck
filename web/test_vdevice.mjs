/**
 * Virtual Device Tests
 * Validates semantic state model and transitions
 * Run: node web/test_vdevice.mjs
 */

import { VirtualDevice } from './emu/vdevice.js';

class TestRunner {
  constructor() {
    this.passed = 0;
    this.failed = 0;
    this.tests = [];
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

runner.test('Device initializes with home screen', () => {
  const dev = new VirtualDevice();
  runner.assert(dev.home === true, 'home should be true');
});

runner.test('Device has 8 knobs', () => {
  const dev = new VirtualDevice();
  runner.assertEqual(dev.knobs.length, 8, 'Should have 8 knobs');
});

runner.test('Each knob has correct structure', () => {
  const dev = new VirtualDevice();
  const knob = dev.knobs[0];
  runner.assert(knob.label !== undefined, 'Should have label');
  runner.assert(knob.value !== undefined, 'Should have value');
  runner.assert(knob.unit !== undefined, 'Should have unit');
  runner.assert(knob.ratio !== undefined, 'Should have ratio');
  runner.assert(knob.dim !== undefined, 'Should have dim state');
});

runner.test('Battery initialized correctly', () => {
  const dev = new VirtualDevice();
  runner.assert(dev.battery.percent >= 0, 'Battery percent should be >= 0');
  runner.assert(dev.battery.percent <= 100, 'Battery percent should be <= 100');
  runner.assert(typeof dev.battery.isCharging === 'boolean', 'isCharging should be boolean');
});

// --- Knob Interaction Tests ---

runner.test('Knob turn changes ratio', () => {
  const dev = new VirtualDevice();
  const initialRatio = dev.knobs[0].ratio;
  dev.turnKnob(0, 1);
  runner.assert(dev.knobs[0].ratio > initialRatio, 'Ratio should increase');
});

runner.test('Knob ratio bounded to 0-1', () => {
  const dev = new VirtualDevice();
  dev.turnKnob(0, 100);
  runner.assertEqual(dev.knobs[0].ratio, 1, 'Ratio should be clamped to 1');
  dev.turnKnob(0, -200);
  runner.assertEqual(dev.knobs[0].ratio, 0, 'Ratio should be clamped to 0');
});

runner.test('Knob value updates with ratio', () => {
  const dev = new VirtualDevice();
  dev.turnKnob(0, 1);
  runner.assert(dev.knobs[0].value > 0, 'Value should update');
});

runner.test('Knob turn sets hot flag', () => {
  const dev = new VirtualDevice();
  dev.turnKnob(0, 1);
  runner.assertEqual(dev.knobs[0].hot, true, 'hot flag should be set');
});

// --- Button Interaction Tests ---

runner.test('Button press tracked in held set', () => {
  const dev = new VirtualDevice();
  dev.pressButton(0);
  runner.assert(dev.held.buttons.has(0), 'Button should be in held set');
});

runner.test('Button release removes from held set', () => {
  const dev = new VirtualDevice();
  dev.pressButton(0);
  dev.releaseButton(0);
  runner.assert(!dev.held.buttons.has(0), 'Button should not be in held set');
});

runner.test('Track button changes track', () => {
  const dev = new VirtualDevice();
  dev.pressButton(2);
  runner.assertEqual(dev.track, 2, 'Track should change to button index');
});

runner.test('Menu button toggles menu', () => {
  const dev = new VirtualDevice();
  runner.assertEqual(dev.menu, null, 'Menu should start null');
  dev.pressButton(4);
  runner.assert(dev.menu !== null, 'Menu should open');
  dev.pressButton(4);
  runner.assertEqual(dev.menu, null, 'Menu should close');
});

runner.test('Play button toggles playing', () => {
  const dev = new VirtualDevice();
  runner.assertEqual(dev.playing, false, 'Should start stopped');
  dev.pressButton(5);
  runner.assertEqual(dev.playing, true, 'Should be playing');
  dev.pressButton(5);
  runner.assertEqual(dev.playing, false, 'Should be stopped');
});

// --- Key Interaction Tests ---

runner.test('Key press tracked in held set', () => {
  const dev = new VirtualDevice();
  dev.pressKey(0);
  runner.assert(dev.held.keys.has(0), 'Key should be in held set');
});

runner.test('Key release removes from held set', () => {
  const dev = new VirtualDevice();
  dev.pressKey(0);
  dev.releaseKey(0);
  runner.assert(!dev.held.keys.has(0), 'Key should not be in held set');
});

// --- Frame Rendering Tests ---

runner.test('Frame buffer is correct size', () => {
  const dev = new VirtualDevice();
  runner.assertEqual(dev.fb.length, 240 * 240, 'FB should be 240x240');
});

runner.test('Render returns frame buffer', () => {
  const dev = new VirtualDevice();
  const fb = dev.render();
  runner.assertEqual(fb.length, 240 * 240, 'Should return 240x240 buffer');
  runner.assert(fb instanceof Uint16Array, 'Should be Uint16Array');
});

runner.test('Frame updates on tick', () => {
  const dev = new VirtualDevice();
  const f1 = dev.frame;
  dev.tick();
  runner.assertEqual(dev.frame, f1 + 1, 'Frame counter should increment');
});

// --- State Snapshot Tests ---

runner.test('Snapshot contains all state fields', () => {
  const dev = new VirtualDevice();
  const snap = dev.snapshot();
  runner.assert(snap.home !== undefined, 'Should have home');
  runner.assert(snap.page !== undefined, 'Should have page');
  runner.assert(snap.knobs !== undefined, 'Should have knobs');
  runner.assert(snap.held !== undefined, 'Should have held');
  runner.assert(snap.battery !== undefined, 'Should have battery');
});

runner.test('Snapshot knobs are copies', () => {
  const dev = new VirtualDevice();
  const snap = dev.snapshot();
  dev.turnKnob(0, 1);
  runner.assert(snap.knobs[0].ratio < dev.knobs[0].ratio, 'Snapshot should not reflect changes');
});

runner.test('Snapshot held buttons are array', () => {
  const dev = new VirtualDevice();
  dev.pressButton(0);
  const snap = dev.snapshot();
  runner.assert(Array.isArray(snap.held.buttons), 'Held buttons should be array');
  runner.assertEqual(snap.held.buttons.length, 1, 'Should have 1 button');
});

// --- RGB565 Conversion Tests ---

runner.test('RGB565 conversion works', () => {
  const dev = new VirtualDevice();
  const color = dev._rgb565(255, 255, 255);
  runner.assert(color > 0, 'White should produce non-zero value');
});

runner.test('RGB565 black is 0', () => {
  const dev = new VirtualDevice();
  const color = dev._rgb565(0, 0, 0);
  runner.assertEqual(color, 0, 'Black should be 0');
});

// --- Complex Scenario Tests ---

runner.test('Multiple knobs independent', () => {
  const dev = new VirtualDevice();
  dev.turnKnob(0, 1);
  dev.turnKnob(1, -1);
  runner.assert(dev.knobs[0].ratio > dev.knobs[1].ratio, 'Knobs should be independent');
});

runner.test('Button + knob interaction', () => {
  const dev = new VirtualDevice();
  dev.pressButton(0);
  dev.turnKnob(0, 1);
  runner.assertEqual(dev.track, 0, 'Track should be 0');
  runner.assert(dev.knobs[0].ratio > 0, 'Knob should respond');
});

runner.test('Multi-frame animation', () => {
  const dev = new VirtualDevice();
  const f1 = dev.frame;
  dev.tick();
  dev.tick();
  dev.tick();
  runner.assertEqual(dev.frame, f1 + 3, 'Frame should increment 3 times');
});

// --- Run all tests ---

console.log('=== Virtual Device Tests ===\n');

runner.report();

process.exit(runner.failed > 0 ? 1 : 0);
