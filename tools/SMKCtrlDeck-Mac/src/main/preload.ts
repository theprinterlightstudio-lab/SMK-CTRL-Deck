import { contextBridge, ipcRenderer } from 'electron';

// Expose safe IPC methods to renderer
contextBridge.exposeInMainWorld('electron', {
  // App
  getAppVersion: () => ipcRenderer.invoke('app:getVersion'),
  getAppPath: (name: string) => ipcRenderer.invoke('app:getPath', name),

  // Profiles
  profileGetAll: () => ipcRenderer.invoke('profile:getAll'),
  profileSave: (profile: any) => ipcRenderer.invoke('profile:save', profile),
  profileLoad: (profileId: string) => ipcRenderer.invoke('profile:load', profileId),
  profileDelete: (profileId: string) => ipcRenderer.invoke('profile:delete', profileId),
  profileExport: (profileId: string) => ipcRenderer.invoke('profile:export', profileId),
  profileImport: () => ipcRenderer.invoke('profile:import'),
  profileCreateDefault: () => ipcRenderer.invoke('profile:createDefault'),
});

declare global {
  interface Window {
    electron: {
      getAppVersion: () => Promise<string>;
      getAppPath: (name: string) => Promise<string>;
      profileGetAll: () => Promise<any[]>;
      profileSave: (profile: any) => Promise<boolean>;
      profileLoad: (profileId: string) => Promise<any>;
      profileDelete: (profileId: string) => Promise<boolean>;
      profileExport: (profileId: string) => Promise<boolean>;
      profileImport: () => Promise<any>;
      profileCreateDefault: () => Promise<any>;
    };
  }
}
