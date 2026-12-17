import { EventEmitter } from 'events';
import { HidCmd, createMessage, parseMessage, USB_VID, USB_PID, PadConfig, FxPageConfig } from '../shared/hidProtocol';

type HidDevice = any; // native-usb type

/**
 * HID Service - Handles SMK-37 USB HID communication
 * Windows only for now (uses native-usb)
 */
class HidService extends EventEmitter {
  private device: HidDevice | null = null;
  private isConnected = false;
  private messageSeq = 0;

  /**
   * Initialize HID service
   */
  async init(): Promise<void> {
    // Will be implemented when we add native-usb dependency
    console.log('HID Service initialized');
  }

  /**
   * Find and connect to SMK-37
   */
  async connect(): Promise<boolean> {
    try {
      // TODO: Implement native-usb connection
      // const usb = require('usb');
      // const device = usb.findByIds(USB_VID, USB_PID);
      // if (!device) return false;
      // await device.open();
      // this.device = device;
      // this.isConnected = true;
      // this.emit('connected');

      this.isConnected = true;
      this.emit('connected');
      return true;
    } catch (error) {
      console.error('Failed to connect to SMK-37:', error);
      return false;
    }
  }

  /**
   * Disconnect from SMK-37
   */
  async disconnect(): Promise<void> {
    if (this.device) {
      try {
        // await this.device.close();
      } catch (error) {
        console.error('Error closing device:', error);
      }
    }
    this.device = null;
    this.isConnected = false;
    this.emit('disconnected');
  }

  /**
   * Send message to SMK-37
   */
  async sendMessage(cmd: HidCmd, data: number[] = []): Promise<boolean> {
    if (!this.isConnected) {
      console.warn('Not connected to SMK-37');
      return false;
    }

    try {
      const msg = createMessage(cmd, this.messageSeq++, data);
      // TODO: Send via USB HID
      // await this.device.controlTransfer(...);
      return true;
    } catch (error) {
      console.error('Failed to send message:', error);
      return false;
    }
  }

  /**
   * Save pad position
   */
  async savePad(padId: number, x: number, y: number): Promise<boolean> {
    // Format: [padId, x_low, x_high, y_low, y_high]
    return this.sendMessage(HidCmd.PAD_SAVE, [padId, x & 0xFF, (x >> 8) & 0xFF, y & 0xFF, (y >> 8) & 0xFF]);
  }

  /**
   * Go to and click pad
   */
  async goPad(padId: number): Promise<boolean> {
    return this.sendMessage(HidCmd.PAD_GO, [padId]);
  }

  /**
   * Set pad action (hover, click, etc.)
   */
  async setPadAction(padId: number, action: number, mode: number): Promise<boolean> {
    return this.sendMessage(HidCmd.PAD_ACTION, [padId, action | mode]);
  }

  /**
   * Clear pad
   */
  async clearPad(padId: number): Promise<boolean> {
    return this.sendMessage(HidCmd.PAD_CLEAR, [padId]);
  }

  /**
   * Save FX page position
   */
  async saveFxPage(slot: number, x: number, y: number): Promise<boolean> {
    return this.sendMessage(HidCmd.FX_SAVE, [slot, x & 0xFF, (x >> 8) & 0xFF, y & 0xFF, (y >> 8) & 0xFF]);
  }

  /**
   * Begin FX page edit
   */
  async beginFxPage(slot: number, behavior: number): Promise<boolean> {
    return this.sendMessage(HidCmd.FX_BEGIN, [slot, behavior]);
  }

  /**
   * Clear FX page
   */
  async clearFxPage(slot: number): Promise<boolean> {
    return this.sendMessage(HidCmd.FX_CLEAR, [slot]);
  }

  /**
   * Reset all coordinates
   */
  async reset(bits: number): Promise<boolean> {
    return this.sendMessage(HidCmd.RESET, [bits]);
  }

  /**
   * Ping device
   */
  async ping(): Promise<boolean> {
    return this.sendMessage(HidCmd.PING, []);
  }

  /**
   * Get connection status
   */
  getIsConnected(): boolean {
    return this.isConnected;
  }
}

export default new HidService();
