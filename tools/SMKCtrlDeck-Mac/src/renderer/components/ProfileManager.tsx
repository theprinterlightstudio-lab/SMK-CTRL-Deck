import React, { useState } from 'react';
import { useProfiles } from '../hooks/useProfiles';
import { Profile } from '../../shared/types';
import '../styles/ProfileManager.css';

export function ProfileManager() {
  const {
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
  } = useProfiles();

  const [newProfileName, setNewProfileName] = useState('');
  const [showCreateForm, setShowCreateForm] = useState(false);

  const handleCreateProfile = async () => {
    if (!newProfileName.trim()) return;

    const profile = createNewProfile(newProfileName);
    const success = await saveProfile(profile);

    if (success) {
      setNewProfileName('');
      setShowCreateForm(false);
    }
  };

  const handleLoadProfile = async (profileId: string) => {
    await loadProfile(profileId);
  };

  const handleDeleteProfile = async (profileId: string) => {
    if (window.confirm('Delete this profile?')) {
      await deleteProfile(profileId);
    }
  };

  const handleExportProfile = async (profileId: string) => {
    const success = await exportProfile(profileId);
    if (success) {
      alert('Profile exported successfully');
    }
  };

  const handleImportProfile = async () => {
    const imported = await importProfile();
    if (imported) {
      alert(`Profile "${imported.name}" imported successfully`);
    }
  };

  if (loading) {
    return <div className="profile-manager loading">Loading profiles...</div>;
  }

  return (
    <div className="profile-manager">
      <div className="profile-header">
        <h3>Configuration Profiles</h3>
        <div className="profile-buttons">
          <button
            className="btn btn-sm btn-primary"
            onClick={() => setShowCreateForm(!showCreateForm)}
          >
            {showCreateForm ? 'Cancel' : '+ New Profile'}
          </button>
          <button
            className="btn btn-sm btn-secondary"
            onClick={handleImportProfile}
          >
            Import
          </button>
        </div>
      </div>

      {error && <div className="error-message">{error}</div>}

      {showCreateForm && (
        <div className="create-form">
          <input
            type="text"
            placeholder="Profile name..."
            value={newProfileName}
            onChange={e => setNewProfileName(e.target.value)}
            className="form-input"
            autoFocus
          />
          <button
            className="btn btn-sm btn-primary"
            onClick={handleCreateProfile}
            disabled={!newProfileName.trim()}
          >
            Create
          </button>
        </div>
      )}

      <div className="profiles-list">
        {profiles.length === 0 ? (
          <p className="empty-state">No profiles yet. Create one to get started!</p>
        ) : (
          profiles.map(profile => (
            <div
              key={profile.id}
              className={`profile-item ${currentProfile?.id === profile.id ? 'active' : ''}`}
            >
              <div className="profile-info" onClick={() => handleLoadProfile(profile.id)}>
                <div className="profile-name">{profile.name}</div>
                <div className="profile-meta">
                  <span className="variant">{profile.deck.variant}</span>
                  <span className="date">
                    {new Date(profile.modified).toLocaleDateString()}
                  </span>
                </div>
                {profile.description && (
                  <div className="profile-description">{profile.description}</div>
                )}
              </div>

              <div className="profile-actions">
                <button
                  className="btn-icon"
                  title="Export"
                  onClick={() => handleExportProfile(profile.id)}
                >
                  💾
                </button>
                <button
                  className="btn-icon delete"
                  title="Delete"
                  onClick={() => handleDeleteProfile(profile.id)}
                >
                  🗑️
                </button>
              </div>
            </div>
          ))
        )}
      </div>

      <div className="profile-info-box">
        {currentProfile ? (
          <>
            <h4>Current Profile</h4>
            <div className="info-grid">
              <div><strong>Name:</strong> {currentProfile.name}</div>
              <div><strong>Variant:</strong> {currentProfile.deck.variant}</div>
              <div><strong>Theme:</strong> {currentProfile.app.theme}</div>
              <div><strong>Auto-Connect:</strong> {currentProfile.app.autoConnect ? 'Yes' : 'No'}</div>
              <div><strong>Modified:</strong> {new Date(currentProfile.modified).toLocaleString()}</div>
            </div>
          </>
        ) : (
          <p className="no-selection">Select a profile to view details</p>
        )}
      </div>
    </div>
  );
}
