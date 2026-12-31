import QtQuick
import QtQuick.Window
import Radio 1.0

Window {
    id: root
    width: 360
    height: 600
    visible: !startHidden
    title: "HID Radio"
    color: "#202020"

    // Typed properties from C++ layer
    required property Device hid
    required property TrayController tray
    required property ComboBoxSettings settings

    // Skin registry: add a new skin = add a file + one line here ----
    readonly property var skins: [
        {
            name: "Road Radio",
            source: "skins/RoadRadioSkin.qml"
        },
        {
            name: "Nokia",
            source: "skins/NokiaSkin.qml"
        },
        {
            name: "Minimal",
            source: "skins/MinimalSkin.qml"
        }
    ]

    // QML properties
    property int skinIndex: Math.max(0, Math.min(skins.length - 1, settings.value("general/skin", 0)))
    property bool settingsOpen: false
    readonly property bool startHidden: tray.available && settingBool("general/startInTray", false)
    property bool playing: true
    property bool hidOpen: false
    property bool uiActive: false
    property bool isPowerOn: false
    property real currentFreq: 87.5 //\todo move in global QSettings
    readonly property string noStationInfo: "RSSI:  --   SNR:  --  "
    property string stationInfo: noStationInfo
    property bool isTuneActive: false
    property bool hasPilotFlag: false
    property bool isSwitchActive: !isAutoConnectActive()

    onPlayingChanged: {
        hid.devSetRxHardMute(root.playing);
    }

    function settingBool(key, fallback = false) {
        const v = root.settings.value(key);
        if (v === undefined || v === null)
            return fallback;
        if (typeof v === "boolean")
            return v;
        const s = String(v).trim().toLowerCase();
        return s === "true" || s === "1" || s === "yes" || s === "on";
    }

    function isAutoConnectActive() {
        return settingBool("hardware/autoConnect", false);
    }

    function resetUi() {
        root.stationInfo = root.noStationInfo;
        root.isTuneActive = false;
        root.isPowerOn = false;
        root.hidOpen = false;
        timerTelemetry.running = false;
        timerHidOpen.running = false;
    }

    Item {
        Timer {
            id: timerTelemetry
            interval: 5000
            running: root.isPowerOn
            repeat: true
            onTriggered: {
                root.hid.devRequestTelemetry();
            }
        }

        Timer {
            id: timerHidOpen
            interval: 500
            running: root.isAutoConnectActive()
            repeat: true
            onTriggered: {
                if (root.isAutoConnectActive() && !root.hidOpen) {
                    root.hidOpen = root.hid.open();
                }
            }
        }

        Text {
            id: time
        }
    }

    Loader {
        id: loader
        anchors.fill: parent
    }

    // The skin is created with the current state as initial properties, so a freshly
    // loaded skin starts at the confirmed frequency and never replays an animation.
    function loadSkin() {
        loader.setSource(Qt.resolvedUrl(skins[skinIndex].source), {
            "activeFrequency": root.currentFreq,
            "connected": root.isSwitchActive,
            "playing": root.playing,
            "skinName": skins[skinIndex].name,
            "stationInfo": root.stationInfo,
            "uiActive": root.uiActive,
            "powerOn": root.isPowerOn,
            "isStereo": root.hasPilotFlag
        });
    }
    onSkinIndexChanged: loadSkin()

    onCurrentFreqChanged: () => {}

    // Everything a skin gets/sends is defined by SkinBase.qml
    Binding {
        target: loader.item
        property: "activeFrequency"
        value: root.currentFreq
        when: loader.item
    }
    Binding {
        target: loader.item
        property: "connected"
        value: root.isSwitchActive
        when: loader.item
    }
    Binding {
        target: loader.item
        property: "playing"
        value: root.playing
        when: loader.item
    }
    Binding {
        target: loader.item
        property: "skinName"
        value: root.skins[root.skinIndex].name
        when: loader.item
    }
    Binding {
        target: loader.item
        property: "stationInfo"
        value: root.stationInfo
        when: loader.item
    }
    Binding {
        target: loader.item
        property: "powerOn"
        value: root.isPowerOn
        when: loader.item
    }
    Binding {
        target: loader.item
        property: "isStereo"
        value: root.hasPilotFlag
        when: loader.item
    }

    Connections {
        id: loaderItem
        target: loader.item
        //Manual tune
        function onTuneRequested(mhz) {
            if (!root.isTuneActive) {
                root.stationInfo = root.noStationInfo;
                root.isTuneActive = root.hid.devSetFrequency(mhz);
            }
        }

        //Seek
        function onStepRequested(dir) {
            root.stationInfo = root.noStationInfo;
            root.hid.devSeekStation(dir);
        }

        //Play button
        function onPlayToggled() {
            root.playing = !root.playing;
        }

        //Power up button
        function onPowerUpToggled() {
            if (!root.hid.Connected) {
                root.hid.open();
            } else {
                root.hid.devPowerDown();
            }

            root.stationInfo = root.noStationInfo;
            root.isTuneActive = false;
        }

        function onSettingsRequested() {
            root.settingsOpen = true;
        }
    }

    // ---- tray: fold / unfold ----
    function toggleWindow() {
        if (root.visible && root.visibility !== Window.Minimized) {
            root.hide();
        } else {
            root.showNormal();
            root.raise();
            root.requestActivate();
        }
    }
    onVisibleChanged: tray.windowVisible = visible
    // close button folds into the tray (only when a tray exists)
    onClosing: close => {
        if (tray.available) {
            if (settings.value("general/closeToTray", true)) {
                close.accepted = false;
                root.hide();
            } else
                Qt.quit();
        }
    }
    Binding {
        target: root.tray
        property: "connected"
        value: root.hid.Connected
    }
    Connections {
        target: root.tray
        function onToggleRequested() {
            root.toggleWindow();
        }
        function onConnectToggleRequested() { /*hid.Connected ? hid.close() : hid.open()*/
        }
        function onQuitRequested() {
            Qt.quit();
        }
    }

    Connections {
        target: root.hid
        function onSeekCanceled() {
        }
    }

    Connections {
        target: root.hid
        function onSeekFinished() {
        }
    }

    Connections {
        target: root.hid
        function onFrequencyChanged() {
            root.isTuneActive = false;
            timerTelemetry.running = true;
        }
    }

    Connections {
        target: root.hid
        function onTelemetryUpdated(valid, pilot, freq, rssi, snr) {
            console.log("onTelemetryUpdated: ", "valid: ", valid, "pilot: ", pilot, freq, "RSSI: " + rssi.toString() + " SNR: " + snr.toString());
            root.hasPilotFlag = pilot;
            root.currentFreq = freq;
            if (rssi > 0) {
                root.stationInfo = "RSSI: " + rssi.toString() + " SNR: " + snr.toString();
            } else {
                root.stationInfo = root.noStationInfo;
            }
        }
    }

    Connections {
        target: root.hid
        function onReportReceived(data) {
            // TODO: decode the 7-byte input report (Report ID 1) here
        }
    }

    Connections {
        target: root.hid
        function onLastErrorChanged() {
            root.resetUi();
        }
    }

    Connections {
        target: root.hid
        function onConnectedChanged() {
            if (root.hid.Connected) {
                root.hid.devPowerUp();
                // timerTelemetry.running = true;
                timerHidOpen.running = root.isAutoConnectActive();
            } else {
                root.resetUi();
            }
        }
    }

    Connections {
        target: root.hid
        function onReportReceived(data) {
        }
    }

    Connections {
        target: root.hid
        function onIsSwitchedOn(enabled) {
            root.isPowerOn = enabled;

            if (enabled) {
                if (root.hid.devSetFrequency(root.currentFreq)) {
                    root.isTuneActive = true;
                    //todo represet command and values as the enum values
                    root.hid.devSetDigitalOutSampleRate48Bps();
                }
            } else {
                root.hid.close();
            }
        }
    }

    Connections {
        target: root.hid
        function onSingnalQualityUpdated() {
        }
    }

    // ---- settings page (shared by all skins) ----
    SettingsPage {
        id: settingsPage
        z: 100
        width: root.width
        height: root.height
        x: root.settingsOpen ? 0 : root.width
        visible: x < root.width
        Behavior on x {
            NumberAnimation {
                duration: 220
                easing.type: Easing.OutCubic
            }
        }
        skins: root.skins
        skinIndex: root.skinIndex
        playing: root.playing
        onCloseRequested: root.settingsOpen = false
        onSkinSelected: i => {
            root.skinIndex = i;
            root.settings.setValue("general/skin", i);
        }
        onMuteToggled: root.playing = !root.playing
        onVolumeChanged: percentage => {
            root.hid.devSetRxVolume(percentage * 0.63);
        }
        hid: root.hid
    }

    // Reacts to every changed setting; add new keys here when they need to reach the device.
    Connections {
        target: root.settings
        function onValueChanged(key) {
            if (key === "")
                root.skinIndex = Math.max(0, Math.min(root.skins.length - 1, root.settings.value("general/skin", 0)));
            else if (key === "audio/volume") {} else if (key === "hardware/autoConnect") {
                timerHidOpen.start();
                root.isSwitchActive = !root.isAutoConnectActive();
            }
        }
    }

    Component.onCompleted: {
        tray.windowVisible = root.visible;
        loadSkin();
    }
}
