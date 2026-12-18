# openDAQ Studio installation guide

openDAQ Studio is a measurement program built on openDAQ. Customers only run the installer; Qt, openDAQ and the Visual C++ runtime are included.

## Requirements

- Windows 10 (version 1809 or later) or Windows 11, 64-bit
- About 150 MB of disk space
- To connect a device: computer and device on the same network (or directly connected by a network cable)

## Install

1. Download `openDAQ-Studio-<version>-setup.exe` from [Releases](../../../releases).
2. Double-click it. If Windows shows the blue "Windows protected your PC" window, the installer is not code-signed:
   click **More info** and then **Run anyway**.
3. Follow the wizard. You can choose whether to create a desktop shortcut.
   By default it installs for the current user and needs no administrator rights; choose all users if asked and wanted.
4. Start **openDAQ Studio** from the Start menu or the desktop shortcut.

## First start

1. The Windows firewall may ask for network access the first time: click **Allow** (needed to find devices on the network).
2. Click **Add device** in the toolbar:
   - Devices on the network are listed; double-click one to connect.
   - If none is found, type an address, for example `daq.lt://169.254.61.22/stream` (BMX60) or `daq.nd://192.168.1.10`.
   - Without hardware, click **Simulated devices** to try everything.
3. Click **Start acquisition**.
4. Help: menu **Help > User manual** (Chinese / English) with pictures and video tutorials.

## Portable version

Download `openDAQ-Studio-<version>-win64.zip`, unpack it anywhere and run `opendaq_studio.exe`.

## Language

Menu **View > Language** (restart to apply): Traditional Chinese or English.

## Uninstall

Windows **Settings > Apps > Installed apps > openDAQ Studio > Uninstall**.
Your recordings are kept. Settings are stored in the registry (`HKCU\Software\openDAQ Studio`) and the user accounts file is `%APPDATA%\openDAQ Studio\openDAQ Studio\users.json`; uninstalling does not remove them.

## Troubleshooting

| Problem | What to do |
|---|---|
| No device found | Computer and device must be on the same network; if the device is not listed, type its address (for example a link-local 169.254.x.x device) |
| Device web page says Streaming not possible | A BMX60 allows one openDAQ stream at a time; close other connections |
| Firewall blocks it | Allow openDAQ Studio network access (private networks) |
| Forgot the login password | Close the program and delete `%APPDATA%\openDAQ Studio\openDAQ Studio\users.json` (deletes all users) |
| Data gaps | Use a wired network with a good adapter; avoid heavy UI work while recording |
