// The page's only access to the main process: the serial port chooser.

const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('pulsegen', {
  // cb(ports): called when the page asked for a port, and when ports come and go
  onPorts: (cb) => ipcRenderer.on('serial:ports', (_event, ports) => cb(ports)),
  // portId, or '' to cancel
  choosePort: (portId) => ipcRenderer.send('serial:choose', portId),
});
