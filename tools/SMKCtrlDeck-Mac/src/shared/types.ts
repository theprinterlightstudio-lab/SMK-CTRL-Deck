/* Configuration Profile Types */

export interface MidiMapping {
  note: number;
  cc: number;
  channel: number;
  name: string;
}

export interface DeckConfig {
  id: string;
  firmware: string;
  variant: 'elite' | 'pro' | 'mke';
  midiPort?: string;
  midiMappings: MidiMapping[];
}

export interface AppConfig {
  theme: 'dark' | 'light';
  autoConnect: boolean;
  windowSize?: { width: number; height: number };
}

export interface Profile {
  id: string;
  name: string;
  description?: string;
  created: number;
  modified: number;
  deck: DeckConfig;
  app: AppConfig;
  metadata?: {
    tags: string[];
    version: string;
  };
}

export interface ProfileList {
  profiles: Profile[];
  default?: string;
}
