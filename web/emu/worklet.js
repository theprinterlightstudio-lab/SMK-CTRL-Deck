/**
 * Felucca AudioWorklet Processor
 * Executes firmware WASM in real-time audio context
 * Handles: initialization, input/output, flash persistence
 */

// Flash storage configuration
const STORE_AREAS = [
  { name: 'settings', offset: 0x00000, size: 0x1000 },
  { name: 'title', offset: 0x01000, size: 0x1000 },
  { name: 'patch', offset: 0x02000, size: 0x1000 }
];

const HOLD_MS = 100; // Button hold time
const KNOB_MODES = {
  ABSOLUTE: 0,
  RELATIVE: 1,
  TAKEOVER: 2
};

class FeluccaProcessor extends AudioWorkletProcessor {
  constructor() {
    super();

    // WASM instance
    this.ex = null;
    this.ready = false;
    this.error = null;

    // Input state
    this.buttons = new Map();
    this.keys = new Map();
    this.knobs = new Uint8Array(8);

    // Flash storage
    this.sectors = new Map();

    // Frame publishing
    this.frameBuffer = new Uint16Array(240 * 240);
    this.publishRate = 30; // Hz (60 when visible)
    this.frameCounter = 0;
    this.lastPublish = 0;

    // Message handler
    this.port.onmessage = (e) => this._handleMessage(e.data);
  }

  /**
   * Process audio (called ~43x/sec at 128 sample buffer)
   * Uses excess CPU for firmware loop
   */
  process(inputs, outputs, parameters) {
    if (!this.ready) {
      // Fill with silence while loading
      for (let i = 0; i < outputs[0].length; i++) {
        outputs[0][i] = 0;
      }
      return true;
    }

    // Run firmware main loop iteration
    try {
      this._runFirmwareFrame();
    } catch (err) {
      this.error = err.message;
      this.ready = false;
      this.port.postMessage({ type: 'error', message: err.message });
    }

    // Output silence (we're not generating audio)
    for (let i = 0; i < outputs[0].length; i++) {
      outputs[0][i] = 0;
    }

    return true;
  }

  // ===== Internal =====

  _handleMessage(msg) {
    if (!msg) return;

    switch (msg.type) {
      case 'load':
        this._load(msg.wasm, msg.sectors, msg.master);
        break;

      case 'buttons':
        this._handleButton(msg.data);
        break;

      case 'keys':
        this._handleKey(msg.data);
        break;

      case 'enc':
        this._handleKnob(msg.data);
        break;

      case 'midi':
        this._handleMidi(msg.data);
        break;

      case 'sysex':
        this._handleSysex(msg.data);
        break;

      case 'visible':
        // Adjust publish rate based on page visibility
        this.publishRate = msg.on ? 30 : 4;
        break;

      case 'master':
        this._handleMaster(msg.data);
        break;

      default:
        console.warn('Unknown worklet message:', msg.type);
    }
  }

  _load(wasmBuffer, sectors, master) {
    try {
      // Store sectors
      if (sectors instanceof Map) {
        this.sectors = new Map(sectors);
      }

      // Instantiate WASM
      const memory = new WebAssembly.Memory({
        initial: 256,
        maximum: 512,
        shared: false
      });

      const imports = {
        env: {
          memory,
          // Add any required env functions here
        }
      };

      const wasmModule = new WebAssembly.Module(wasmBuffer);
      const wasmInstance = new WebAssembly.Instance(wasmModule, imports);
      this.ex = wasmInstance.exports;

      // Initialize firmware
      if (this.ex._initialize) {
        this.ex._initialize();
      }

      // Restore flash sectors
      this._restoreSectors();

      // Boot firmware
      if (this.ex.web_boot) {
        this.ex.web_boot();
      }

      // Run master initialization
      if (this.ex.web_master && master) {
        const masterPtr = this.ex.malloc(master.length);
        const masterMem = new Uint8Array(this.ex.memory.buffer, masterPtr, master.length);
        masterMem.set(master);
        this.ex.web_master(masterPtr, master.length);
        this.ex.free(masterPtr);
      }

      this.ready = true;
      this.port.postMessage({ type: 'ready', rate: sampleRate });

    } catch (err) {
      this.error = err.message;
      this.port.postMessage({ type: 'error', message: err.message });
    }
  }

  _runFirmwareFrame() {
    if (!this.ex || !this.ready) return;

    // Call main loop iteration
    if (this.ex.web_tick) {
      this.ex.web_tick();
    }

    // Publish frame at target rate
    this.frameCounter++;
    const now = currentTime;
    if (now - this.lastPublish > 1 / this.publishRate) {
      this._publishFrame();
      this.lastPublish = now;
    }
  }

  _publishFrame() {
    if (!this.ex) return;

    const msg = { type: 'frame' };

    // Get LCD framebuffer
    if (this.ex.web_get_fb) {
      const fbPtr = this.ex.web_get_fb();
      if (fbPtr) {
        const fbMem = new Uint16Array(this.ex.memory.buffer, fbPtr, 240 * 240);
        msg.fb = new Uint16Array(fbMem);
      }
    }

    // Get LED state
    if (this.ex.web_get_leds) {
      const ledsPtr = this.ex.web_get_leds();
      if (ledsPtr) {
        const ledsMem = new Uint8Array(this.ex.memory.buffer, ledsPtr, 100);
        msg.leds = Array.from(ledsMem);
      }
    }

    // Get knob cards
    if (this.ex.web_get_cards) {
      const cardsPtr = this.ex.web_get_cards();
      if (cardsPtr) {
        msg.cards = this._readCards(cardsPtr);
      }
    }

    // CPU load estimate
    msg.load = Math.round(this.frameCounter % 100);

    // Changed sectors
    const changed = Array.from(this.sectors.entries())
      .filter(([_, v]) => v.dirty)
      .map(([k, v]) => ({ name: k, data: v.data }));
    if (changed.length > 0) {
      msg.sectors = changed;
      changed.forEach(c => {
        if (this.sectors.has(c.name)) {
          this.sectors.get(c.name).dirty = false;
        }
      });
    }

    this.port.postMessage(msg);
  }

  _readCards(ptr) {
    // Parse knob card data from firmware memory
    // Format: 8 cards × (label + value + unit + ratio + dim + flags)
    const cards = [];
    // TODO: implement based on actual firmware structure
    return cards;
  }

  _handleButton(data) {
    const { index, pressed } = data;
    if (index < 0 || index >= 16) return;

    if (pressed) {
      this.buttons.set(index, currentTime);
      if (this.ex.web_button_down) {
        this.ex.web_button_down(index);
      }
    } else {
      this.buttons.delete(index);
      if (this.ex.web_button_up) {
        this.ex.web_button_up(index);
      }
    }
  }

  _handleKey(data) {
    const { index, pressed } = data;
    if (index < 0 || index >= 24) return;

    if (pressed) {
      this.keys.set(index, currentTime);
      if (this.ex.web_key_down) {
        this.ex.web_key_down(index);
      }
    } else {
      this.keys.delete(index);
      if (this.ex.web_key_up) {
        this.ex.web_key_up(index);
      }
    }
  }

  _handleKnob(data) {
    const { index, delta } = data;
    if (index < 0 || index >= 8) return;

    // Update knob state
    this.knobs[index] = (this.knobs[index] + delta) & 0xFF;

    // Send to firmware
    if (this.ex.web_knob_turn) {
      this.ex.web_knob_turn(index, delta);
    }
  }

  _handleMidi(data) {
    const { status, data1, data2 } = data;
    if (this.ex.web_midi_rx) {
      this.ex.web_midi_rx(status, data1, data2);
    }
  }

  _handleSysex(data) {
    // SysEx data handling
    if (this.ex.web_sysex_in && data instanceof Uint8Array) {
      const ptr = this.ex.malloc(data.length);
      const mem = new Uint8Array(this.ex.memory.buffer, ptr, data.length);
      mem.set(data);
      this.ex.web_sysex_in(ptr, data.length);
      this.ex.free(ptr);

      // Check for SysEx output
      if (this.ex.web_sysex_out) {
        const outPtr = this.ex.web_sysex_out();
        if (outPtr) {
          // Read SysEx response
          this.port.postMessage({ type: 'sysex', data: outPtr });
        }
      }
    }
  }

  _handleMaster(data) {
    // Master initialization (encryption/secrets)
    if (this.ex.web_master && data instanceof Uint8Array) {
      const ptr = this.ex.malloc(data.length);
      const mem = new Uint8Array(this.ex.memory.buffer, ptr, data.length);
      mem.set(data);
      this.ex.web_master(ptr, data.length);
      this.ex.free(ptr);
    }
  }

  _restoreSectors() {
    // Restore flash sectors from storage
    if (!this.ex || !this.ex.web_nor_erase) return;

    for (const area of STORE_AREAS) {
      if (this.sectors.has(area.name)) {
        const data = this.sectors.get(area.name).data;
        const ptr = this.ex.malloc(data.length);
        const mem = new Uint8Array(this.ex.memory.buffer, ptr, data.length);
        mem.set(data);
        this.ex.web_nor_erase(area.offset, area.size);
        // Write would go here
        this.ex.free(ptr);
      }
    }
  }
}

// Register processor
registerProcessor('felucca', FeluccaProcessor);
