/* HID Protocol - SMK-37 Mouse/FX Communication */

// USB IDs
export const USB_VID = 0x1209;
export const USB_PID = 0x0001;
export const USB_USAGE_PAGE = 0xFF00;
export const REPORT_SIZE = 64;

// Protocol Commands
export enum HidCmd {
  // Mouse mode
  SNAP_BEGIN = 0x10,
  MOVE = 0x11,
  SNAP_END = 0x12,
  WHEEL = 0x13,

  // Pads
  PAD_SAVE = 0x21,
  PAD_GO = 0x20,
  PAD_ACTION = 0x22,
  PAD_CLEAR = 0x23,

  // FX Pages
  FX_SAVE = 0x24,
  FX_BEGIN = 0x25,
  FX_BEH = 0x26,
  FX_CLEAR = 0x27,

  // Map & Control
  MAP = 0x80,
  PING = 0x81,
  FX_MAP = 0x83,
  RESET = 0x84,
  TITLES = 0x85,
  FX_BEHS = 0x86,
  PAD_ACTS = 0x87,
  SELECT = 0x88,
  CTRL = 0x89,
  GLOBAL = 0x8A,
  CTRL_GET = 0x8B,
  KEYBED = 0x8C,

  // Hello & Status
  HELLO = 0x30,
  SNAP_ACK = 0x90,
  PAD_RESULT = 0x91,
  FX_RESULT = 0x92,
  VOL = 0x82,

  // Response
  TITLES_UP = 0x31,
  SELECT_UP = 0x32,
  FX_BEHS_UP = 0x33,
  CTRL_UP = 0x34,
  GLOBAL_UP = 0x35,
  KEYBED_UP = 0x36,
  KEYS_UP = 0x37,
  VALUES_UP = 0x38,
}

// Pad Action Modes
export enum PadActionMode {
  ABSOLUTE = 0x00,
  WINDOW = 0x80,
}

// Pad Actions
export enum PadAction {
  HOVER = 0,
  CLICK = 1,
  RIGHT_CLICK = 2,
  DOUBLE_CLICK = 3,
}

// FX Behaviors
export enum FxBehavior {
  DRAG_SNAP_V = 0,
  DRAG_SNAP_H = 1,
  SCROLL_V = 2,
  SCROLL_H = 3,
}

// Volume
export const VOL_OUT = 0;
export const VOL_IN = 1;

// Window Mode Flags
export const WIN_MODE = 0x80;

// Pad Types
export enum TitleKind {
  FX_SLOTS = 0,
  PADS = 1,
  FX_PAGES = 2,
}

// Message Structure
export interface HidMessage {
  cmd: HidCmd;
  seq: number;
  data: Uint8Array;
}

// Pad Configuration
export interface PadConfig {
  id: number;
  x: number;
  y: number;
  action: PadAction;
  mode: PadActionMode;
  windowTitle?: string;
}

// FX Page Configuration
export interface FxPageConfig {
  page: number;
  slot: number;
  x: number;
  y: number;
  behavior: FxBehavior;
  mode: PadActionMode;
  windowTitle?: string;
}

/**
 * Create HID message buffer
 */
export function createMessage(cmd: HidCmd, seq: number, data: number[] = []): Uint8Array {
  const buf = new Uint8Array(REPORT_SIZE);
  buf[0] = cmd;
  buf[1] = seq;
  for (let i = 0; i < data.length && i < REPORT_SIZE - 2; i++) {
    buf[i + 2] = data[i];
  }
  return buf;
}

/**
 * Parse HID message
 */
export function parseMessage(buf: Uint8Array): HidMessage {
  return {
    cmd: buf[0] as HidCmd,
    seq: buf[1],
    data: buf.slice(2),
  };
}
