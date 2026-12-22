/**
 * Virtual Device Simulation
 * Semantic state model matching firmware behavior
 * Input: button/knob events → Output: 240x240 RGB565 framebuffer + state snapshot
 */

export class VirtualDevice {
  constructor() {
    // Semantic device state
    this.home = true;              // On home screen
    this.page = 0;                 // Current page (0-7 for multi-page)
    this.menu = null;              // Menu stack
    this.track = 0;                // Current track
    this.engine = 0;               // Current engine
    this.preset = 0;               // Current preset
    this.playing = false;           // Playback state
    this.bank = 0;                 // Bank index
    this.cursor = { x: 0, y: 0 };  // Cursor position

    // 8 knobs (4x2 grid)
    this.knobs = Array(8).fill(null).map(() => ({
      label: 'Knob',
      value: 50,
      unit: '%',
      ratio: 0.5,  // 0-1
      dim: false,
      learn: false,
      kind: 'rotary',
      hot: false
    }));

    // Button/key states
    this.held = {
      buttons: new Set(),  // Button indices
      keys: new Set()      // Key indices
    };

    // Frame counter for animations
    this.frame = 0;

    // Message display
    this.message = null;
    this.messageTime = 0;

    // Battery simulation
    this.battery = {
      percent: 85,
      isCharging: false,
      isLow: false
    };

    // Frame buffer (240x240 RGB565)
    this.fb = new Uint16Array(240 * 240);
    this._drawInitial();
  }

  /**
   * Process button press
   */
  pressButton(index) {
    this.held.buttons.add(index);
    this._handleButtonPress(index);
  }

  /**
   * Process button release
   */
  releaseButton(index) {
    this.held.buttons.delete(index);
    this._handleButtonRelease(index);
  }

  /**
   * Process knob turn
   */
  turnKnob(index, delta) {
    if (index < 0 || index >= 8) return;

    const knob = this.knobs[index];
    const newRatio = Math.max(0, Math.min(1, knob.ratio + delta * 0.01));

    knob.ratio = newRatio;
    knob.value = Math.round(newRatio * 100);
    knob.hot = true;

    // Reset hot after delay
    setTimeout(() => { knob.hot = false; }, 100);
  }

  /**
   * Process key press
   */
  pressKey(index) {
    this.held.keys.add(index);
    this._handleKeyPress(index);
  }

  /**
   * Process key release
   */
  releaseKey(index) {
    this.held.keys.delete(index);
    this._handleKeyRelease(index);
  }

  /**
   * Advance frame (called ~30x/sec)
   */
  tick() {
    this.frame++;
    this._updateFrame();
  }

  /**
   * Render semantic state to RGB565 framebuffer
   */
  render() {
    this._drawFrame();
    return this.fb;
  }

  /**
   * Get current state snapshot for display
   */
  snapshot() {
    return {
      home: this.home,
      page: this.page,
      menu: this.menu,
      track: this.track,
      engine: this.engine,
      preset: this.preset,
      playing: this.playing,
      bank: this.bank,
      knobs: this.knobs.map(k => ({ ...k })),
      held: {
        buttons: Array.from(this.held.buttons),
        keys: Array.from(this.held.keys)
      },
      message: this.message,
      battery: { ...this.battery },
      frame: this.frame
    };
  }

  // --- Internal ---

  _handleButtonPress(index) {
    // Top row buttons: Pad selectors, Menu, etc.
    if (index < 4) {
      this.track = index;
    } else if (index === 4) {
      // Menu button
      this.menu = this.menu ? null : 'options';
    } else if (index === 5) {
      // Play/stop
      this.playing = !this.playing;
    }
  }

  _handleButtonRelease(index) {
    // Unused in this implementation
  }

  _handleKeyPress(index) {
    // Unused in this implementation
  }

  _handleKeyRelease(index) {
    // Unused in this implementation
  }

  _updateFrame() {
    // Simulate animations: battery charging pulse, etc.
    if (this.battery.isCharging && this.frame % 20 === 0) {
      // Pulse effect
    }
  }

  _drawInitial() {
    this._fillRect(0, 0, 240, 240, this._rgb565(0, 0, 0));
  }

  _drawFrame() {
    // Clear
    this._fillRect(0, 0, 240, 240, this._rgb565(0, 0, 0));

    // Draw header (22px)
    this._fillRect(0, 0, 240, 22, this._rgb565(44, 46, 48));
    this._drawLine(0, 21, 240, 21, this._rgb565(255, 50, 50));

    // Draw knob cards (4x2 grid)
    const cardW = 57;
    const cardH = 84;
    const startY = 22;

    for (let row = 0; row < 2; row++) {
      for (let col = 0; col < 4; col++) {
        const idx = row * 4 + col;
        const x = 3 + col * 59;
        const y = startY + row * 85;

        this._drawCard(x, y, cardW, cardH, this.knobs[idx]);
      }
    }

    // Draw footer area
    this._fillRect(0, 192, 240, 48, this._rgb565(30, 30, 30));

    // Draw battery indicator (top right)
    this._drawBatteryIndicator(220, 4);
  }

  _drawCard(x, y, w, h, knob) {
    // Card background
    const bgColor = knob.dim ? this._rgb565(30, 30, 30) : this._rgb565(44, 46, 48);
    this._fillRect(x, y, w, h, bgColor);

    // Selection frame if hot
    if (knob.hot) {
      this._drawFrame(x - 1, y - 1, w + 2, h + 2, this._rgb565(255, 200, 50), 2);
    }

    // Text color
    const textColor = knob.dim ? this._rgb565(100, 100, 100) : this._rgb565(250, 250, 250);

    // Draw label (simple placeholder)
    // In real impl: would render actual bitmap font
    this._drawText(x + 4, y + 4, knob.label, textColor);

    // Draw value
    this._drawText(x + 4, y + 25, `${knob.value}${knob.unit}`, textColor);

    // Draw ratio arc (placeholder: simple bar)
    const barY = y + h - 8;
    const barW = Math.round((w - 8) * knob.ratio);
    this._fillRect(x + 4, barY, barW, 4, this._rgb565(100, 150, 200));
  }

  _drawBatteryIndicator(x, y) {
    const color = this.battery.isLow ? this._rgb565(255, 50, 50) :
                  this.battery.isCharging ? this._rgb565(255, 200, 50) :
                  this._rgb565(100, 200, 100);

    // Simple placeholder
    this._drawText(x - 20, y, `${this.battery.percent}%`, color);
  }

  // --- Drawing primitives ---

  _fillRect(x, y, w, h, color) {
    for (let py = Math.max(0, y); py < Math.min(240, y + h); py++) {
      for (let px = Math.max(0, x); px < Math.min(240, x + w); px++) {
        this.fb[py * 240 + px] = color;
      }
    }
  }

  _drawLine(x0, y0, x1, y1, color) {
    // Bresenham line
    const dx = Math.abs(x1 - x0);
    const dy = Math.abs(y1 - y0);
    const sx = x0 < x1 ? 1 : -1;
    const sy = y0 < y1 ? 1 : -1;
    let err = dx - dy;
    let x = x0;
    let y = y0;

    while (true) {
      if (x >= 0 && x < 240 && y >= 0 && y < 240) {
        this.fb[y * 240 + x] = color;
      }
      if (x === x1 && y === y1) break;
      const e2 = 2 * err;
      if (e2 > -dy) { err -= dy; x += sx; }
      if (e2 < dx) { err += dx; y += sy; }
    }
  }

  _drawFrame(x, y, w, h, color, thickness = 1) {
    // Top
    this._fillRect(x, y, w, thickness, color);
    // Bottom
    this._fillRect(x, y + h - thickness, w, thickness, color);
    // Left
    this._fillRect(x, y, thickness, h, color);
    // Right
    this._fillRect(x + w - thickness, y, thickness, h, color);
  }

  _drawText(x, y, text, color) {
    // Placeholder: would render bitmap font
    // For now, just mark that text would be here
    // Real impl uses firmware font bitmaps
  }

  _rgb565(r, g, b) {
    // Convert 8-bit RGB to 16-bit RGB565
    const r5 = ((r >> 3) & 0x1F);
    const g6 = ((g >> 2) & 0x3F);
    const b5 = ((b >> 3) & 0x1F);
    return (r5 << 11) | (g6 << 5) | b5;
  }
}
