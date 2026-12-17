import { useState, useEffect, useCallback } from 'react';
import { Profile } from '../../shared/types';

interface UseProfilesReturn {
  profiles: Profile[];
  currentProfile: Profile | null;
  loading: boolean;
  error: string | null;
  saveProfile: (profile: Profile) => Promise<boolean>;
  loadProfile: (profileId: string) => Promise<void>;
  deleteProfile: (profileId: string) => Promise<boolean>;
  exportProfile: (profileId: string) => Promise<boolean>;
  importProfile: () => Promise<Profile | null>;
  createNewProfile: (name: string, description?: string) => Profile;
}

export function useProfiles(): UseProfilesReturn {
  const [profiles, setProfiles] = useState<Profile[]>([]);
  const [currentProfile, setCurrentProfile] = useState<Profile | null>(null);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);

  // Load all profiles on mount
  useEffect(() => {
    const loadProfiles = async () => {
      try {
        setLoading(true);
        const loaded = await window.electron?.profileGetAll();
        if (loaded) {
          setProfiles(loaded);
        }
      } catch (err) {
        setError(err instanceof Error ? err.message : 'Failed to load profiles');
      } finally {
        setLoading(false);
      }
    };

    loadProfiles();
  }, []);

  const saveProfile = useCallback(async (profile: Profile): Promise<boolean> => {
    try {
      const success = await window.electron?.profileSave(profile);
      if (success) {
        // Update local list
        setProfiles(prev => {
          const idx = prev.findIndex(p => p.id === profile.id);
          if (idx >= 0) {
            const updated = [...prev];
            updated[idx] = profile;
            return updated;
          }
          return [...prev, profile];
        });
        setCurrentProfile(profile);
        return true;
      }
      return false;
    } catch (err) {
      const msg = err instanceof Error ? err.message : 'Failed to save profile';
      setError(msg);
      return false;
    }
  }, []);

  const loadProfile = useCallback(async (profileId: string): Promise<void> => {
    try {
      const profile = await window.electron?.profileLoad(profileId);
      if (profile) {
        setCurrentProfile(profile);
      }
    } catch (err) {
      setError(err instanceof Error ? err.message : 'Failed to load profile');
    }
  }, []);

  const deleteProfile = useCallback(async (profileId: string): Promise<boolean> => {
    try {
      const success = await window.electron?.profileDelete(profileId);
      if (success) {
        setProfiles(prev => prev.filter(p => p.id !== profileId));
        if (currentProfile?.id === profileId) {
          setCurrentProfile(null);
        }
        return true;
      }
      return false;
    } catch (err) {
      setError(err instanceof Error ? err.message : 'Failed to delete profile');
      return false;
    }
  }, [currentProfile]);

  const exportProfile = useCallback(async (profileId: string): Promise<boolean> => {
    try {
      return await window.electron?.profileExport(profileId) || false;
    } catch (err) {
      setError(err instanceof Error ? err.message : 'Failed to export profile');
      return false;
    }
  }, []);

  const importProfile = useCallback(async (): Promise<Profile | null> => {
    try {
      const imported = await window.electron?.profileImport();
      if (imported) {
        setProfiles(prev => [...prev, imported]);
        return imported;
      }
      return null;
    } catch (err) {
      setError(err instanceof Error ? err.message : 'Failed to import profile');
      return null;
    }
  }, []);

  const createNewProfile = useCallback((name: string, description?: string): Profile => {
    const profile: Profile = {
      id: `profile_${Date.now()}`,
      name,
      description,
      created: Date.now(),
      modified: Date.now(),
      deck: {
        id: `deck_${Date.now()}`,
        firmware: 'unknown',
        variant: 'elite',
        midiMappings: []
      },
      app: {
        theme: 'dark',
        autoConnect: true
      },
      metadata: {
        tags: [],
        version: '1.0'
      }
    };
    return profile;
  }, []);

  return {
    profiles,
    currentProfile,
    loading,
    error,
    saveProfile,
    loadProfile,
    deleteProfile,
    exportProfile,
    importProfile,
    createNewProfile
  };
}
