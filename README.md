# Open QuickShare untuk BlackBerry 10

Kirim dan terima file, teks, dan tautan lewat **Quick Share** (Android / Windows) di HP BlackBerry 10,
lewat jaringan Wi-Fi yang sama.

*Quick Share for BlackBerry 10 phones, over the same Wi-Fi network. Unofficial; the interface is in Indonesian.
Download it under Releases.*

Versi Symbian: [open-quickshare-symbian](https://github.com/addrm/open-quickshare-symbian)

| Versi 0.2.1 | |
|---|---|
| Terima dari Quick Share Windows | berhasil di HP |
| Terima dari Android | berhasil di HP |
| Kirim ke Quick Share Windows | berhasil di HP |
| Kirim ke Android, menu Bagikan | belum dipastikan |

"Berhasil di HP" dicoba pada versi sebelumnya. 0.2.1 memperbaiki file besar yang terputus setelah 30 detik dan
tidak lagi mencatat sandi Wi-Fi di log; versi ini belum dicoba di HP.

## Pasang

Unduh berkas `.bar` di Releases. Paket ini dibuat dalam mode pengembangan, jadi HP memerlukan debug token.

HP dan perangkat lawan harus tersambung ke Wi-Fi yang sama. Cocokkan PIN sebelum menerima.
Bluetooth dan Wi-Fi Direct tidak didukung.

## Build

Momentics NDK 10.3.1, lalu `build.bat`. Lokasi NDK ditulis langsung di skrip itu; sesuaikan dengan komputermu.

## Lisensi

[GPL-3.0](LICENSE). Protokol dan ikon berasal dari
[open-quickshare](https://github.com/ignotusbucius/open-quickshare), yang berbasis
[rquickshare](https://github.com/Martichou/rquickshare). Tidak terkait dengan Google atau BlackBerry.
