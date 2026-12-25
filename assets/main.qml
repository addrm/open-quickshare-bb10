import bb.cascades 1.2

TabbedPane {
    id: tabs
    showTabsOnActionBar: true

    // Menu geser dari atas layar
    Menu.definition: MenuDefinition {
        actions: [
            ActionItem {
                title: "Log"
                imageSource: "asset:///images/log.png"
                onTriggered: { logPage.info = ""; logPage.muat(true); logSheet.open(); }
            }
        ]
    }

    onActiveTabChanged: {
        qs.setDiscovering(activeTab == kirimTab);
    }
    onCreationCompleted: {
        qs.showSendTab.connect(function () { tabs.activeTab = kirimTab; });
        qs.devicesChanged.connect(isiPerangkat);
        qs.historyChanged.connect(isiRiwayat);
        isiRiwayat();
    }
    function isiPerangkat() { devModel.clear(); devModel.append(qs.devices); }
    function isiRiwayat() { histModel.clear(); histModel.append(qs.history); }

    // ---------------- Terima ----------------
    Tab {
        id: terimaTab
        title: "Terima"
        imageSource: "asset:///images/terima.png"
        Page {
            titleBar: TitleBar { title: "Open QuickShare" }
            ScrollView {
                Container {
                    topPadding: 30; leftPadding: 30; rightPadding: 30; bottomPadding: 30
                    Label {
                        text: "Terlihat sebagai: " + qs.deviceName
                        textStyle.base: SystemDefaults.TextStyles.TitleText
                    }
                    TransferCard { dir: "in"; onLihatRiwayat: tabs.activeTab = riwayatTab }
                    Label {
                        visible: qs.phase == "idle" || qs.phase == "done" || qs.direction == "out"
                        topMargin: 30
                        multiline: true
                        text: "Di Android: Bagikan → Quick Share → pilih \"" + qs.deviceName + "\". Biarkan aplikasi ini terbuka atau diminimalkan."
                            + (qs.autoAccept ? "\nTerima otomatis: AKTIF" : "")
                        textStyle.base: SystemDefaults.TextStyles.SubtitleText
                    }
                }
            }
        }
    }

    // ---------------- Kirim ----------------
    Tab {
        id: kirimTab
        title: "Kirim"
        imageSource: "asset:///images/kirim.png"
        Page {
            titleBar: TitleBar { title: "Kirim" }
            actions: [
                ActionItem {
                    title: "Pilih file"
                    imageSource: "asset:///images/pilih.png"
                    ActionBar.placement: ActionBarPlacement.OnBar
                    onTriggered: qs.pickFiles()
                },
                ActionItem {
                    title: "Hapus pilihan"
                    imageSource: "asset:///images/batal.png"
                    ActionBar.placement: ActionBarPlacement.InOverflow
                    onTriggered: qs.clearOutgoing()
                }
            ]
            Container {
                topPadding: 20; leftPadding: 30; rightPadding: 30
                Label {
                    text: qs.outgoingText
                    multiline: true
                }
                TransferCard { dir: "out" }
                Label {
                    topMargin: 20
                    text: "Perangkat terdekat (ketuk untuk kirim):"
                    textStyle.base: SystemDefaults.TextStyles.TitleText
                }
                Label {
                    visible: qs.devices.length == 0
                    multiline: true
                    text: "Mencari... Di Android buka Quick Share dan pilih \"Terlihat oleh semua orang\", di Wi-Fi yang sama."
                    textStyle.base: SystemDefaults.TextStyles.SubtitleText
                }
                ListView {
                    dataModel: ArrayDataModel { id: devModel }
                    listItemComponents: [
                        ListItemComponent {
                            type: ""
                            StandardListItem {
                                title: ListItemData.name
                                description: ListItemData.host
                            }
                        }
                    ]
                    onTriggered: qs.sendTo(devModel.data(indexPath).id)
                }
            }
        }
    }

    // ---------------- Riwayat ----------------
    Tab {
        id: riwayatTab
        title: "Riwayat"
        imageSource: "asset:///images/riwayat.png"
        Page {
            titleBar: TitleBar { title: "Riwayat (ketuk untuk buka/salin)" }
            actions: [
                ActionItem {
                    title: "Hapus riwayat"
                    imageSource: "asset:///images/hapus.png"
                    ActionBar.placement: ActionBarPlacement.InOverflow
                    onTriggered: qs.clearHistory()
                }
            ]
            Container {
                Label {
                    visible: qs.history.length == 0
                    text: "  Belum ada riwayat."
                }
                ListView {
                    dataModel: ArrayDataModel { id: histModel }
                    listItemComponents: [
                        ListItemComponent {
                            type: ""
                            StandardListItem {
                                title: ListItemData.title
                                description: (ListItemData.dir == "in" ? "↓ dari " : "↑ ke ") + ListItemData.peer
                                status: ListItemData.time
                            }
                        }
                    ]
                    onTriggered: qs.openItem(indexPath[0])
                }
            }
        }
    }

    // ---------------- Setelan ----------------
    Tab {
        id: setelanTab
        title: "Setelan"
        imageSource: "asset:///images/setelan.png"
        Page {
            titleBar: TitleBar { title: "Setelan" }
            ScrollView {
                Container {
                    topPadding: 30; leftPadding: 30; rightPadding: 30
                    Label { text: "Nama perangkat (terlihat di Android)" }
                    TextField {
                        id: namaField
                        text: qs.deviceName
                    }
                    Button {
                        text: "Simpan nama"
                        onClicked: qs.setDeviceName(namaField.text)
                    }
                    Container {
                        topPadding: 30
                        layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
                        Label {
                            text: "Terima otomatis (tanpa konfirmasi)"
                            multiline: true
                            layoutProperties: StackLayoutProperties { spaceQuota: 1 }
                        }
                        ToggleButton {
                            checked: qs.autoAccept
                            onCheckedChanged: if (checked != qs.autoAccept) qs.setAutoAccept(checked)
                        }
                    }
                    Label {
                        topMargin: 30
                        multiline: true
                        text: "File diterima disimpan di folder Downloads.\nHanya lewat Wi-Fi yang sama; Bluetooth dan Wi-Fi Direct tidak didukung BB10."
                        textStyle.base: SystemDefaults.TextStyles.SubtitleText
                    }
                }
            }
        }
    }

    // ---------------- Log ----------------
    attachedObjects: Sheet {
        id: logSheet
        Page {
            id: logPage
            property int ukuranTerakhir: -1
            property string isiLog: ""
            property string info: ""
            function muat(paksa) {
                try {
                    var u = appLog.ukuran();
                    if (!paksa && u == ukuranTerakhir) return;
                    ukuranTerakhir = u;
                    isiLog = appLog.isi(300);
                } catch (e) {
                    isiLog = "log tidak terbaca: " + e;
                }
            }
            titleBar: TitleBar {
                title: "Log (terbaru di atas)"
                dismissAction: ActionItem { title: "Tutup"; onTriggered: logSheet.close() }
            }
            actions: [
                ActionItem {
                    title: "Muat ulang"
                    imageSource: "asset:///images/muat.png"
                    ActionBar.placement: ActionBarPlacement.OnBar
                    onTriggered: logPage.muat(true)
                },
                ActionItem {
                    title: "Salin ke Downloads"
                    imageSource: "asset:///images/simpan.png"
                    ActionBar.placement: ActionBarPlacement.OnBar
                    onTriggered: {
                        var j = "";
                        try { j = appLog.salinKeDownloads(); } catch (e) { }
                        logPage.info = (j != "") ? ("Tersalin: " + j) : "GAGAL menyalin - lihat log";
                        logPage.muat(true);
                    }
                },
                ActionItem {
                    title: "Kosongkan log"
                    imageSource: "asset:///images/hapus.png"
                    ActionBar.placement: ActionBarPlacement.InOverflow
                    onTriggered: { try { appLog.kosongkan(); } catch (e) { } logPage.muat(true); }
                }
            ]
            ScrollView {
                Container {
                    background: Color.create("#000000")
                    topPadding: 12; bottomPadding: 12; leftPadding: 12; rightPadding: 12
                    Label {
                        visible: logPage.info != ""
                        multiline: true
                        text: logPage.info
                        textStyle.fontSize: FontSize.XSmall
                        textStyle.color: Color.create("#00a884")
                    }
                    Label {
                        multiline: true
                        text: logPage.isiLog
                        textFormat: TextFormat.Plain
                        textStyle.fontSize: FontSize.XXSmall
                        textStyle.color: Color.create("#d0d0d0")
                    }
                }
            }
        }
    }
}
