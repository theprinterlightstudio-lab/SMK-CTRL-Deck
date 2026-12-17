import { ipcMain, dialog } from 'electron';
import profileService from './profileService';
import { Profile } from '../shared/types';

export function registerProfileHandlers() {
  /**
   * Get all profiles
   */
  ipcMain.handle('profile:getAll', async () => {
    return await profileService.getAllProfiles();
  });

  /**
   * Save profile
   */
  ipcMain.handle('profile:save', async (event, profile: Profile) => {
    return await profileService.saveProfile(profile);
  });

  /**
   * Load profile
   */
  ipcMain.handle('profile:load', async (event, profileId: string) => {
    return await profileService.loadProfile(profileId);
  });

  /**
   * Delete profile
   */
  ipcMain.handle('profile:delete', async (event, profileId: string) => {
    return await profileService.deleteProfile(profileId);
  });

  /**
   * Export profile
   */
  ipcMain.handle('profile:export', async (event, profileId: string) => {
    const result = await dialog.showOpenDialog({
      properties: ['openDirectory'],
      title: 'Select Export Directory'
    });

    if (result.canceled) return false;
    return await profileService.exportProfile(profileId, result.filePaths[0]);
  });

  /**
   * Import profile
   */
  ipcMain.handle('profile:import', async () => {
    const result = await dialog.showOpenDialog({
      properties: ['openFile'],
      filters: [
        { name: 'SMK CTRL Deck Profile', extensions: ['smkProfile'] },
        { name: 'JSON', extensions: ['json'] },
        { name: 'All Files', extensions: ['*'] }
      ],
      title: 'Select Profile to Import'
    });

    if (result.canceled) return null;
    return await profileService.importProfile(result.filePaths[0]);
  });

  /**
   * Create default profile
   */
  ipcMain.handle('profile:createDefault', () => {
    return profileService.createDefaultProfile();
  });
}

export function registerAppHandlers() {
  /**
   * Get app version
   */
  ipcMain.handle('app:getVersion', (event) => {
    return require('electron').app.getVersion();
  });

  /**
   * Get app path
   */
  ipcMain.handle('app:getPath', (event, name: string) => {
    return require('electron').app.getPath(name as any);
  });
}
