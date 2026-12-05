// Electron main process: one window, and the serial port chooser that the
// page's navigator.serial.requestPort() asks for.

const { app, BrowserWindow, ipcMain } = require('electron');
const path = require('node:path');

let pending = null; // {callback, ports, webContents} while the page chooses

function sendPorts() {
  pending?.webContents.send('serial:ports', pending.ports);
}

function createWindow() {
  const win = new BrowserWindow({
    width: 1320,
    height: 860,
    minWidth: 1000,
    minHeight: 640,
    title: 'pulsegen',
    backgroundColor: '#101317',
    autoHideMenuBar: true,
    webPreferences: {
      preload: path.join(__dirname, 'preload.cjs'),
      contextIsolation: true,
      sandbox: true,
      nodeIntegration: false,
    },
  });

  const ses = win.webContents.session;

  ses.on('select-serial-port', (event, portList, webContents, callback) => {
    event.preventDefault();
    pending?.callback(''); // a request still open is cancelled
    pending = {
      callback,
      webContents,
      ports: portList.map(({ portId, portName, displayName, vendorId, productId, serialNumber }) => ({
        portId, portName, displayName, vendorId, productId, serialNumber,
      })),
    };
    sendPorts();
  });
  ses.on('serial-port-added', (_event, port) => {
    if (!pending) return;
    pending.ports.push(port);
    sendPorts();
  });
  ses.on('serial-port-removed', (_event, port) => {
    if (!pending) return;
    pending.ports = pending.ports.filter((p) => p.portId !== port.portId);
    sendPorts();
  });

  ses.setPermissionCheckHandler((_wc, permission) => permission === 'serial');
  ses.setDevicePermissionHandler((details) => details.deviceType === 'serial');

  // the page is local: no navigation, no new windows
  win.webContents.setWindowOpenHandler(() => ({ action: 'deny' }));
  win.webContents.on('will-navigate', (e) => e.preventDefault());

  win.loadFile(path.join(__dirname, 'app', 'index.html'));
}

// '' cancels
ipcMain.on('serial:choose', (_event, portId) => {
  pending?.callback(portId || '');
  pending = null;
});

app.whenReady().then(() => {
  createWindow();
  app.on('activate', () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});

app.on('window-all-closed', () => {
  if (process.platform !== 'darwin') app.quit();
});
