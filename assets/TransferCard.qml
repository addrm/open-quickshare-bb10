import bb.cascades 1.2

// Status of the current transfer, for one direction ("in" or "out").
Container {
    property string dir: "in"
    property bool mine: qs.direction == dir
    signal lihatRiwayat()
    topPadding: 20

    Label {
        text: qs.status
        multiline: true
        textStyle.color: qs.phase == "error" ? Color.Red : Color.Gray
        visible: mine || qs.phase == "error" || dir == "in"
    }

    Label {
        visible: mine && (qs.phase == "consent" || qs.phase == "waiting") && qs.pin != ""
        text: "PIN: " + qs.pin
        textStyle.base: SystemDefaults.TextStyles.BigText
    }

    // Incoming offer: check the PIN matches the phone, then accept or decline.
    Container {
        visible: mine && qs.phase == "consent" && !qs.autoAccept
        Label {
            text: qs.offer
            multiline: true
        }
        Container {
            layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
            Button { text: "Terima"; onClicked: qs.accept() }
            Button { text: "Tolak"; onClicked: qs.reject() }
        }
    }

    ProgressIndicator {
        visible: mine && (qs.phase == "receiving" || qs.phase == "sending")
        fromValue: 0
        toValue: 1
        value: qs.progress
    }

    Button {
        visible: mine && (qs.phase == "connecting" || qs.phase == "waiting" || qs.phase == "receiving" || qs.phase == "sending")
        text: "Batalkan"
        onClicked: qs.cancel()
    }

    Container {
        visible: mine && qs.phase == "done"
        TextArea {
            text: qs.result
            editable: false
        }
        Container {
            layout: StackLayout { orientation: LayoutOrientation.LeftToRight }
            // One file or link opens directly; several are picked from the history tab.
            Button {
                visible: dir == "in" && qs.resultCount > 0 && (qs.resultCount > 1 || qs.history[0].kind == "file" || qs.history[0].kind == "url")
                text: qs.resultCount > 1 ? "Buka (" + qs.resultCount + " file)" : "Buka"
                onClicked: { if (qs.resultCount > 1) lihatRiwayat(); else qs.openItem(0); }
            }
            Button {
                text: "Salin"
                onClicked: qs.copyText(qs.result)
            }
        }
    }
}
