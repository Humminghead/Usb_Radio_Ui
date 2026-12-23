import QtQuick

// Contract between the app and every skin.
//
// Internal animation state (convention, NOT part of the contract):
// a skin MAY declare a skin-local `real displayFrequency` that animates toward
// `frequency`. The shell never reads or writes it.
Item {
    // state (set by app)
    property real   activeFrequency
    property bool   connected: false
    property bool   playing: false
    property bool   uiActive: false
    property string skinName: ""    
    property string stationName: "Station - " + activeFrequency.toFixed(1) + " FM"
    property string stationInfo: ""
    property bool   powerOn: false
    property bool   isStereo: false

    // requests (handled by app)
    signal tuneRequested(real mhz)
    signal stepRequested(int dir)
    signal playToggled()
    signal powerUpToggled()
    signal connectRequested()
    signal settingsRequested()

    readonly property real minFreq: 87.5
    readonly property real maxFreq: 108.0
}
