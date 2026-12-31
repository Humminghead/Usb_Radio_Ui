import QtQuick
import Radio 1.0

SettingsGroup {
    id: page    

    required property Device hid

    SettingInfo { title: "Device"; description: "USB vendor : product ID"; infoText: "c0de:cafe" }
    SettingInfo { title: "Status"; infoText: page.hid.Connected ? "Connected" : "Disconnected" }
    SettingSwitch {
        title: "Auto-connect"
        description: "Keep trying to open the device on start (applies after restart)"
        key: "hardware/autoConnect"; defaultValue: false
    }
    // add more Hardware settings here
}
