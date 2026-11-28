const installer = document.querySelector('#installer');
const button = document.querySelector('#flash');
const status = document.querySelector('#status');

async function initialize() {
  if (!window.isSecureContext || !('serial' in navigator)) {
    status.textContent = 'Für USB-Zugriff diese HTTPS-Seite in Chrome oder Edge am Computer öffnen.';
    return;
  }
  try {
    const url = new URL(installer.getAttribute('manifest'), document.baseURI);
    const response = await fetch(url, {cache: 'no-cache'});
    if (!response.ok) throw new Error('Manifest nicht verfügbar');
    const manifest = await response.json();
    if (!manifest.builds.some(build => build.chipFamily === 'ESP32' && build.parts.length > 0))
      throw new Error('ESP32-Build fehlt');
    document.querySelector('#version').textContent = manifest.version;
    installer.manifest = url.href;
    await import('https://unpkg.com/esp-web-tools@10.1.1/dist/web/install-button.js?module');
    await customElements.whenDefined('esp-web-install-button');
    button.disabled = false;
    status.textContent = 'Bereit zur USB-Verbindung.';
  } catch {
    status.textContent = 'Installer konnte nicht geladen werden. Prüfe die Internetverbindung und lade die Seite neu.';
  }
}

initialize();
