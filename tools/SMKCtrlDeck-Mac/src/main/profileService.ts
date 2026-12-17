import fs from 'fs';
import path from 'path';
import { app } from 'electron';
import { Profile, ProfileList } from '../shared/types';

class ProfileService {
  private profilesDir: string;
  private profilesFile: string;

  constructor() {
    this.profilesDir = path.join(app.getPath('userData'), 'profiles');
    this.profilesFile = path.join(this.profilesDir, 'profiles.json');
    this.ensureProfilesDir();
  }

  private ensureProfilesDir(): void {
    if (!fs.existsSync(this.profilesDir)) {
      fs.mkdirSync(this.profilesDir, { recursive: true });
    }
  }

  /**
   * Get all saved profiles
   */
  async getAllProfiles(): Promise<Profile[]> {
    try {
      if (!fs.existsSync(this.profilesFile)) {
        return [];
      }
      const data = fs.readFileSync(this.profilesFile, 'utf-8');
      const list: ProfileList = JSON.parse(data);
      return list.profiles || [];
    } catch (error) {
      console.error('Error reading profiles:', error);
      return [];
    }
  }

  /**
   * Save a new profile
   */
  async saveProfile(profile: Profile): Promise<boolean> {
    try {
      const profiles = await this.getAllProfiles();
      const existingIndex = profiles.findIndex(p => p.id === profile.id);

      if (existingIndex >= 0) {
        profiles[existingIndex] = {
          ...profile,
          modified: Date.now()
        };
      } else {
        profiles.push({
          ...profile,
          created: Date.now(),
          modified: Date.now()
        });
      }

      const list: ProfileList = { profiles };
      fs.writeFileSync(this.profilesFile, JSON.stringify(list, null, 2));
      return true;
    } catch (error) {
      console.error('Error saving profile:', error);
      return false;
    }
  }

  /**
   * Load a specific profile
   */
  async loadProfile(profileId: string): Promise<Profile | null> {
    try {
      const profiles = await this.getAllProfiles();
      const profile = profiles.find(p => p.id === profileId);
      return profile || null;
    } catch (error) {
      console.error('Error loading profile:', error);
      return null;
    }
  }

  /**
   * Delete a profile
   */
  async deleteProfile(profileId: string): Promise<boolean> {
    try {
      const profiles = await this.getAllProfiles();
      const filtered = profiles.filter(p => p.id !== profileId);
      const list: ProfileList = { profiles: filtered };
      fs.writeFileSync(this.profilesFile, JSON.stringify(list, null, 2));
      return true;
    } catch (error) {
      console.error('Error deleting profile:', error);
      return false;
    }
  }

  /**
   * Export profile to file
   */
  async exportProfile(profileId: string, exportPath: string): Promise<boolean> {
    try {
      const profile = await this.loadProfile(profileId);
      if (!profile) return false;

      const filename = `${profile.name.replace(/[^a-z0-9]/gi, '_')}_${Date.now()}.smkProfile`;
      const fullPath = path.join(exportPath, filename);
      fs.writeFileSync(fullPath, JSON.stringify(profile, null, 2));
      return true;
    } catch (error) {
      console.error('Error exporting profile:', error);
      return false;
    }
  }

  /**
   * Import profile from file
   */
  async importProfile(filePath: string): Promise<Profile | null> {
    try {
      if (!fs.existsSync(filePath)) return null;

      const data = fs.readFileSync(filePath, 'utf-8');
      const profile: Profile = JSON.parse(data);

      // Generate new ID for imported profile
      profile.id = `import_${Date.now()}`;

      // Save it
      await this.saveProfile(profile);
      return profile;
    } catch (error) {
      console.error('Error importing profile:', error);
      return null;
    }
  }

  /**
   * Create a default profile
   */
  createDefaultProfile(): Profile {
    return {
      id: `default_${Date.now()}`,
      name: 'Default Profile',
      description: 'Default configuration',
      created: Date.now(),
      modified: Date.now(),
      deck: {
        id: 'default_deck',
        firmware: 'unknown',
        variant: 'elite',
        midiMappings: []
      },
      app: {
        theme: 'dark',
        autoConnect: true
      },
      metadata: {
        tags: ['default'],
        version: '1.0'
      }
    };
  }
}

export default new ProfileService();
