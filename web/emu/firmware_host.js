/**
 * Firmware Host Abstraction
 * Manages WASM firmware execution via AudioWorklet
 * Interface: load, sendInput, onFrame, snapshot
 * Compatible with VirtualDevice interface
 */

export class FirmwareHost {
  constructor() {
    this.audioContext = null;
    this.workletNode = null;
    this.ready = false;
    this.error = null;

    this.frameCallback = null;
    this.stateCallback = null;

    // Current state from firmware
    this.state = {
      frame: 0,
      cards: [],
      leds: [],
      load: 0,
      message: null,
      battery: { percent: 85, isCharging: false, isLow: false }
    };

    // Flash sectors storage
    this.sectors = new Map();
  }

  /**
   * Initialize firmware execution
   * @param {ArrayBuffer} wasmBuffer - Compiled firmware WASM
   * @param {Object} opts - { master: Uint8Array, sectors: Map }
   */
  async load(wasmBuffer, opts = {}) {
    try {
      // Create AudioContext (requires user gesture)
      if (!this.audioContext) {
        this.audioContext = new (window.AudioContext || window.webkitAudioContext)();
      }

      // Load worklet module
      await this.audioContext.audioWorklet.addModule('web/emu/worklet.js');

      // Create worklet node
      const processorName = 'felucca';
      this.workletNode = new AudioWorkletNode(this.audioContext, processorName);

      // Set up message handlers
      this.workletNode.port.onmessage = (e) => this._handleMessage(e.data);

      // Start firmware
      const transfer = [wasmBuffer];
      this.workletNode.port.postMessage({
        type: 'load',
        wasm: wasmBuffer,
        sectors: opts.sectors || new Map(),
        master: opts.master || new Uint8Array(32)
      }, transfer);

      // Wait for ready
      await this._waitForReady(5000);
      this.ready = true;

    } catch (err) {
      this.error = err.message;
      throw err;
    }
  }

  /**
   * Send input to firmware
   */
  sendInput(type, data) {
    if (!this.workletNode) {
      console.warn('Firmware not loaded');
      return;
    }

    this.workletNode.port.postMessage({ type, data });
  }

  /**
   * Press button
   */
  pressButton(index) {
    this.sendInput('buttons', { index, pressed: true });
  }

  /**
   * Release button
   */
  releaseButton(index) {
    this.sendInput('buttons', { index, pressed: false });
  }

  /**
   * Turn knob
   */
  turnKnob(index, delta) {
    this.sendInput('enc', { index, delta });
  }

  /**
   * Press key
   */
  pressKey(index) {
    this.sendInput('keys', { index, pressed: true });
  }

  /**
   * Release key
   */
  releaseKey(index) {
    this.sendInput('keys', { index, pressed: false });
  }

  /**
   * Register frame callback
   */
  onFrame(callback) {
    this.frameCallback = callback;
  }

  /**
   * Get current state snapshot
   */
  snapshot() {
    return { ...this.state };
  }

  /**
   * Stop firmware execution
   */
  stop() {
    if (this.workletNode) {
      this.workletNode.disconnect();
      this.workletNode = null;
    }
    this.ready = false;
  }

  /**
   * Resume audio context (after user gesture)
   */
  async resume() {
    if (this.audioContext && this.audioContext.state === 'suspended') {
      await this.audioContext.resume();
    }
  }

  // --- Internal ---

  _waitForReady(timeout) {
    return new Promise((resolve, reject) => {
      const start = Date.now();
      const check = () => {
        if (this.ready) {
          resolve();
        } else if (Date.now() - start > timeout) {
          reject(new Error('Firmware load timeout'));
        } else {
          setTimeout(check, 10);
        }
      };
      check();
    });
  }

  _handleMessage(msg) {
    if (!msg) return;

    switch (msg.type) {
      case 'ready':
        this.ready = true;
        console.log(`Firmware ready, rate: ${msg.rate}`);
        break;

      case 'error':
        this.error = msg.message;
        this.ready = false;
        console.error('Firmware error:', msg.message);
        break;

      case 'frame':
        this._handleFrame(msg);
        break;

      case 'sysex':
        // Editor protocol
        console.log('SysEx from firmware:', msg.data);
        break;

      case 'fm6bank':
        console.log('FM6 bank load result:', msg.rc);
        break;

      default:
        console.warn('Unknown message type:', msg.type);
    }
  }

  _handleFrame(msg) {
    // Extract frame data
    if (msg.fb) {
      // Update state from frame
      this.state.frame++;
      this.state.load = msg.load || 0;
    }

    if (msg.leds) {
      this.state.leds = msg.leds;
    }

    if (msg.cards) {
      this.state.cards = msg.cards;
    }

    // Notify callback
    if (this.frameCallback) {
      this.frameCallback(msg);
    }
  }
}
