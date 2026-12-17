import React, { useState, useEffect } from 'react';
import './styles/App.css';

export function App() {
  const [appVersion, setAppVersion] = useState('');

  useEffect(() => {
    window.electron?.getAppVersion().then(setAppVersion);
  }, []);

  return (
    <div className="app">
      <header className="app-header">
        <h1>SMK CTRL Deck Helper</h1>
        <p className="version">v{appVersion}</p>
      </header>

      <main className="app-main">
        <div className="tabs">
          <button className="tab active">Status</button>
          <button className="tab">MIDI</button>
          <button className="tab">Deck</button>
          <button className="tab">Settings</button>
        </div>

        <div className="content">
          <section className="status-panel">
            <h2>Connection Status</h2>
            <div className="status-grid">
              <div className="status-item">
                <span className="label">SMK-37:</span>
                <span className="value disconnected">Disconnected</span>
              </div>
              <div className="status-item">
                <span className="label">MIDI:</span>
                <span className="value disconnected">Not Ready</span>
              </div>
              <div className="status-item">
                <span className="label">FM1 Link:</span>
                <span className="value disconnected">Offline</span>
              </div>
            </div>
          </section>

          <section className="controls-panel">
            <h2>Quick Controls</h2>
            <button className="btn btn-primary">Scan Devices</button>
            <button className="btn btn-secondary">Settings</button>
          </section>
        </div>
      </main>

      <footer className="app-footer">
        <p>Ready for SMK-37 firmware v1.0+</p>
      </footer>
    </div>
  );
}
