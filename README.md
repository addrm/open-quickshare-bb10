# Open QuickShare for BlackBerry 10

Send and receive files, text and links with **Quick Share** (Android / Windows) on BlackBerry 10 phones,
over the same Wi-Fi network. Unofficial. The app's interface is in Indonesian.

Symbian version: [open-quickshare-symbian](https://github.com/addrm/open-quickshare-symbian)

| Version 0.2.1 | |
|---|---|
| Receive from Quick Share for Windows | works on a phone |
| Receive from Android | works on a phone |
| Send to Quick Share for Windows | works on a phone |
| Send to Android, system Share menu | not confirmed yet |

"Works on a phone" was tested with an earlier version. 0.2.1 fixes large files being cut off after 30 seconds
and no longer writes Wi-Fi passwords to the log; it has not been tried on a phone yet.

## Install

Download the `.bar` file from Releases. The package is built in development mode, so the phone needs a debug token.

The phone and the other device must be on the same Wi-Fi network. Compare the PIN before you accept.
Bluetooth and Wi-Fi Direct are not supported.

## Build

Momentics NDK 10.3.1, then `build.bat`. The NDK path is hard-coded in that script; adjust it to your computer.

## License

[GPL-3.0](LICENSE). The protocol and the icon come from
[open-quickshare](https://github.com/ignotusbucius/open-quickshare), which is based on
[rquickshare](https://github.com/Martichou/rquickshare). This is a modified version:
the Wi-Fi part of the protocol was rewritten in C++ for BlackBerry 10 in December 2026.
Not affiliated with Google or BlackBerry.
