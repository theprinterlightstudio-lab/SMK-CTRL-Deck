// Environment detection
export const isDev = process.env.NODE_ENV === 'development' || process.env.ELECTRON_DEV_MODE === 'true';

// App constants
export const APP_NAME = 'SMK CTRL Deck';
export const APP_VERSION = '2.0.0';

// MIDI constants
export const MIDI_PORT_NAME = 'ARBI MIDI';
export const MIDI_CHANNEL = 9; // Channel 9 for Ableton Push

// Profile file extension
export const PROFILE_EXTENSION = '.smkProfile';

// Hardware variants
export const HARDWARE_VARIANTS = ['elite', 'pro', 'mke'] as const;
export type HardwareVariant = typeof HARDWARE_VARIANTS[number];
