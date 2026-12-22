/**
 * Shared LCD Screen Renderer
 * Converts 240x240 RGB565 framebuffers to canvas
 * Used by both Virtual Device and Firmware Emulator
 */

export class Screen {
  constructor(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext('2d', { willReadFrequently: true });
    this.imageData = null;
    this.scale = 1;

    // Set initial size
    this.resize(240, 240);
  }

  /**
   * Resize the canvas to fit container
   * Maintains 240x240 aspect ratio
   */
  resize(width = 240, height = 240) {
    const container = this.canvas.parentElement;
    if (!container) return;

    const maxWidth = container.clientWidth;
    const maxHeight = container.clientHeight;

    // Calculate scale while maintaining aspect ratio
    const scaleX = maxWidth / width;
    const scaleY = maxHeight / height;
    this.scale = Math.min(scaleX, scaleY, 1);

    // Set canvas size
    this.canvas.width = Math.floor(width * this.scale);
    this.canvas.height = Math.floor(height * this.scale);

    // Create image data buffer for rendering
    this.imageData = this.ctx.createImageData(width, height);
  }

  /**
   * Convert RGB565 framebuffer to RGBA and draw
   * @param {Uint16Array} fb - 240x240 RGB565 framebuffer
   */
  draw(fb) {
    if (!fb || fb.length !== 240 * 240) {
      console.warn('Invalid framebuffer:', fb ? `length ${fb.length}` : 'null');
      return;
    }

    const data = this.imageData.data;

    // Convert RGB565 to RGBA
    for (let i = 0; i < fb.length; i++) {
      const rgb565 = fb[i];

      // Extract components
      const r = ((rgb565 >> 11) & 0x1F) * 255 / 31;
      const g = ((rgb565 >> 5) & 0x3F) * 255 / 63;
      const b = (rgb565 & 0x1F) * 255 / 31;

      // Write RGBA
      const idx = i * 4;
      data[idx] = Math.round(r);
      data[idx + 1] = Math.round(g);
      data[idx + 2] = Math.round(b);
      data[idx + 3] = 255; // Alpha
    }

    // Create temporary canvas for the full resolution
    const tempCanvas = document.createElement('canvas');
    tempCanvas.width = 240;
    tempCanvas.height = 240;
    const tempCtx = tempCanvas.getContext('2d');
    tempCtx.putImageData(this.imageData, 0, 0);

    // Draw scaled to display canvas
    this.ctx.imageSmoothingEnabled = false;
    this.ctx.drawImage(tempCanvas, 0, 0, this.canvas.width, this.canvas.height);
  }

  /**
   * Clear the screen to black
   */
  clear() {
    this.ctx.fillStyle = '#000000';
    this.ctx.fillRect(0, 0, this.canvas.width, this.canvas.height);
  }

  /**
   * Get current canvas size
   */
  getSize() {
    return {
      width: this.canvas.width,
      height: this.canvas.height,
      scale: this.scale
    };
  }
}
