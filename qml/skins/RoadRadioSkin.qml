import QtQuick

// Dark "Road Radio" skin: top ruler, big frequency, station + LIVE badge,
// animated dot-matrix equalizer and a preset carousel at the bottom.
SkinBase {
    id: skin

    // ---- palette ----
    readonly property color bg: "#282439"
    readonly property color accent: "#6a4cff"
    readonly property color gray: "#d1d1d1"
    readonly property color marker: "#f0384f"
    readonly property color dim: "#8c88a0"
    readonly property color dotOff: "#3a3550"
    readonly property color dotLow: "#e49a5f"
    readonly property color dotHigh: "#ee5a78"

    // ---- presets (keep sorted by frequency) ----
    readonly property var presets: [
        {
            name: "Jamz",
            f: 88.1
        },
        {
            name: "Truth Radio",
            f: 91.5
        },
        {
            name: "Road Radio",
            f: 95.4
        },
        {
            name: "Thill Trax",
            f: 99.2
        },
        {
            name: "Kabl Radio",
            f: 103.5
        },
        {
            name: "Night Drive",
            f: 106.7
        }
    ]
    function presetAt(f) {
        for (let i = 0; i < presets.length; ++i)
            if (Math.abs(presets[i].f - f) < 0.05)
                return presets[i];
        return null;
    }
    // fractional index of `f` inside the preset list (carousel slides with the tuner)
    function presetPosition(f) {
        const p = presets;
        if (f <= p[0].f)
            return 0;
        for (let i = 0; i < p.length - 1; ++i)
            if (f < p[i + 1].f)
                return i + (f - p[i].f) / (p[i + 1].f - p[i].f);
        return p.length - 1;
    }
    readonly property var activePreset: presetAt(activeFrequency)           // confirmed frequency
    readonly property real presetPos: presetPosition(displayFrequency) // visual position

    // ---- skin-local animation state (see SkinBase) ----
    property real displayFrequency: skin.activeFrequency === 0.0 ? minFreq : skin.activeFrequency
    property bool dragging: false
    property bool favorite: false

    Behavior on displayFrequency {
        enabled: !skin.dragging
        NumberAnimation {
            duration: 250
            easing.type: Easing.OutCubic
        }
    }
    onActiveFrequencyChanged: {
        if (!skin.dragging) {
            skin.displayFrequency = skin.activeFrequency;
        }
    }
    onPlayingChanged: {
        if (!skin.playing)
            eq.flatten();
    }

    Rectangle {
        anchors.fill: parent
        color: skin.bg
    }

    // small drawn icons (inline component: must not reference ids of this file)
    component Glyph: Canvas {
        property string kind
        property color tint: "#8c88a0"
        property bool filled: false
        property bool muted: false
        onTintChanged: requestPaint()
        onFilledChanged: requestPaint()
        onMutedChanged: requestPaint()
        onPaint: {
            const c = getContext("2d");
            c.clearRect(0, 0, width, height);
            c.strokeStyle = tint;
            c.fillStyle = tint;
            c.lineWidth = 1.6;
            c.lineCap = "round";
            c.lineJoin = "round";
            const cx = width / 2, cy = height / 2;
            if (kind === "left" || kind === "right") {
                const d = kind === "left" ? -1 : 1;
                c.beginPath();
                c.moveTo(cx - d * 10, cy);
                c.lineTo(cx + d * 10, cy);
                c.moveTo(cx + d * 4, cy - 6);
                c.lineTo(cx + d * 10, cy);
                c.lineTo(cx + d * 4, cy + 6);
                c.stroke();
            } else if (kind === "heart") {
                c.beginPath();
                c.moveTo(cx, cy + 7);
                c.bezierCurveTo(cx - 13, cy - 2, cx - 6, cy - 11, cx, cy - 4);
                c.bezierCurveTo(cx + 6, cy - 11, cx + 13, cy - 2, cx, cy + 7);
                if (filled)
                    c.fill();
                else
                    c.stroke();
            } else if (kind === "speaker") {
                c.beginPath();
                c.moveTo(cx - 8, cy - 3);
                c.lineTo(cx - 4, cy - 3);
                c.lineTo(cx + 1, cy - 7);
                c.lineTo(cx + 1, cy + 7);
                c.lineTo(cx - 4, cy + 3);
                c.lineTo(cx - 8, cy + 3);
                c.closePath();
                c.stroke();
                if (muted) {
                    c.beginPath();
                    c.moveTo(cx + 5, cy - 4);
                    c.lineTo(cx + 11, cy + 4);
                    c.moveTo(cx + 11, cy - 4);
                    c.lineTo(cx + 5, cy + 4);
                    c.stroke();
                } else {
                    c.beginPath();
                    c.arc(cx + 1, cy, 5, -0.9, 0.9);
                    c.stroke();
                    c.beginPath();
                    c.arc(cx + 1, cy, 9, -0.9, 0.9);
                    c.stroke();
                }
            }
        }
    }

    // ================= header =================
    Item {
        x: 20
        y: 30
        width: 70
        height: 24
        Column {
            y: 5
            spacing: 5
            Repeater {
                model: 3
                Rectangle {
                    width: index === 1 ? 17 : 22
                    height: 2
                    radius: 1
                    color: "#d8d6e6"
                }
            }
        }
        Text {
            x: 36
            anchors.verticalCenter: parent.verticalCenter
            text: "Radio"
            color: "#f1f0f7"
            font.pixelSize: 19
        }
        MouseArea {
            anchors.fill: parent
            anchors.margins: -8
            onClicked: skin.settingsRequested()
        }
    }

    Rectangle {                                     // OFF / ON pill
        x: skin.width - width - 20
        y: 30
        width: 52
        height: 24
        radius: 12
        color: skin.powerOn ? "#3b327a" : "#1f1c30"
        enabled: skin.connected
        Text {
            x: skin.powerOn ? 29 : 10
            anchors.verticalCenter: parent.verticalCenter
            text: skin.powerOn ? "ON" : "OFF"
            color: "#d0cde0"
            font.pixelSize: 10
        }
        Rectangle {
            width: 14
            height: 14
            radius: 7
            color: enabled ? skin.accent : skin.gray
            y: 5
            x: skin.powerOn ? 5 : 33
            Behavior on x {
                NumberAnimation {
                    duration: 150
                }
            }
        }
        MouseArea {
            anchors.fill: parent
            anchors.margins: -6
            onClicked: {
                skin.stationInfo = "";
                skin.powerUpToggled();
            }
        }
    }

    // ================= ruler =================
    Item {
        id: ruler
        y: 84
        width: parent.width
        height: 64
        clip: true
        enabled: skin.powerOn
        readonly property real pxPerMHz: 66

        // How many MHz are needed on each side of the marker to fill the ruler
        // (half the width, plus a small margin).
        readonly property real sideMHz: Math.ceil((width / 2) / pxPerMHz) + 2

        // Lowest frequency any tick may have (below the band).
        readonly property real firstFreq: Math.floor(skin.minFreq - sideMHz)

        // Number of ticks to cover lowFreq … maxFreq + sideMHz.
        readonly property int tickCount: Math.round((skin.maxFreq + sideMHz - firstFreq) * 5) + 1

        Repeater {
            model: ruler.tickCount
            delegate: Item {
                readonly property real freq: ruler.firstFreq + index * 0.2
                readonly property real k: Math.max(0, 1 - Math.abs(freq - skin.displayFrequency) / 2.6)
                readonly property bool whole: index % 5 === 0      // every 1 MHz, and it *is* an integer
                x: ruler.width / 2 + (freq - skin.displayFrequency) * ruler.pxPerMHz
                visible: x > -30 && x < ruler.width + 30
                Rectangle {
                    x: -1
                    y: 33
                    width: 2
                    height: 16
                    radius: 1
                    color: Qt.rgba(0.35 + 0.62 * parent.k, 0.33 + 0.64 * parent.k, 0.45 + 0.52 * parent.k, 1)
                }
                Rectangle {
                    x: -7
                    y: 45
                    width: 1
                    height: 4
                    radius: 1
                    color: Qt.rgba(0.35 + 0.42 * parent.k, 0.33 + 0.44 * parent.k, 0.45 + 0.32 * parent.k, 1)
                    visible: true
                }
                Text {
                    visible: parent.whole
                    x: -width / 2
                    y: 1
                    text: Math.round(parent.freq)      // exact integer now
                    font.pixelSize: 17 + 2 * parent.k  // (optional: smooth, see note)
                    color: Qt.rgba(0.42 + 0.55 * parent.k, 0.41 + 0.56 * parent.k, 0.52 + 0.45 * parent.k, 1)
                }
            }
        }

        // edge fades
        Rectangle {
            anchors {
                left: parent.left
                top: parent.top
                bottom: parent.bottom
            }
            width: 60
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop {
                    position: 0
                    color: skin.bg
                }
                GradientStop {
                    position: 1
                    color: Qt.rgba(skin.bg.r, skin.bg.g, skin.bg.b, 0)
                }
            }
        }

        Rectangle {
            anchors {
                right: parent.right
                top: parent.top
                bottom: parent.bottom
            }
            width: 60
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop {
                    position: 0
                    color: Qt.rgba(skin.bg.r, skin.bg.g, skin.bg.b, 0)
                }
                GradientStop {
                    position: 1
                    color: skin.bg
                }
            }
        }

        // fixed marker (never animates)
        Canvas {
            x: ruler.width / 2 - 8
            y: 31
            width: 16
            height: 14
            onPaint: {
                const c = getContext("2d");
                c.clearRect(0, 0, width, height);
                c.fillStyle = skin.marker;
                c.lineJoin = "round";
                c.strokeStyle = skin.marker;
                c.lineWidth = 2;
                c.beginPath();
                c.moveTo(2, 2);
                c.lineTo(14, 2);
                c.lineTo(8, 12);
                c.closePath();
                c.fill();
                c.stroke();
                c.fillStyle = "white";
                c.beginPath();
                c.arc(8, 5.5, 1.8, 0, 2 * Math.PI);
                c.fill();
            }
        }

        MouseArea {
            id: rulerArea
            anchors.fill: parent
            property real startX
            property real startF: skin.displayFrequency
            property real wheelStep: 0.1
            property real accumulatedDeltaY: 0

            function requestTune(mhz) {
                if (Math.abs(mhz - skin.activeFrequency) > 0.01) {
                    skin.tuneRequested(mhz);
                }
            }

            Timer {
                id: wheelDebounce
                interval: 250
                repeat: false
                onTriggered: {
                    const curFreq = Math.max(skin.minFreq, Math.min(skin.maxFreq, Math.round((skin.activeFrequency + rulerArea.accumulatedDeltaY) * 10) / 10));
                    skin.displayFrequency = curFreq;
                    rulerArea.requestTune(curFreq);
                    rulerArea.accumulatedDeltaY = 0;
                }
            }

            onPressed: m => {
                skin.dragging = true;
                startX = m.x;
                startF = skin.displayFrequency;
            }
            onPositionChanged: m => {
                const curFreq = Math.round((startF - (m.x - startX) / ruler.pxPerMHz) * 10) / 10;
                skin.displayFrequency = Math.max(skin.minFreq, Math.min(skin.maxFreq, curFreq));
            }
            onReleased: {
                skin.dragging = false;
                requestTune(skin.displayFrequency);
            }
            onCanceled: {
                skin.dragging = false;
                skin.displayFrequency = skin.activeFrequency;
            }
            onWheel: wheel => {
                startF = skin.displayFrequency;

                if (wheel.modifiers & Qt.ControlModifier) {
                    wheelStep = 0.5;
                } else {
                    wheelStep = 0.1;
                }

                if (wheel.angleDelta.x < 0 || wheel.angleDelta.y < 0 || wheel.inverted) {
                    wheelStep = wheelStep * (-1);                    
                }

                accumulatedDeltaY += wheelStep;
                wheelDebounce.restart();
            }
        }
    }

    // ================= frequency + station =================
    Text {
        y: 160
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: skin.displayFrequency.toFixed(1)
        color: skin.powerOn ? "white" : "gray"
        font.pixelSize: 44
    }

    Text {                                           // follows confirmed frequency
        y: 232
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        text: skin.activePreset ? skin.activePreset.name : skin.stationName
        color: skin.powerOn ? "white" : "gray"
        font.pixelSize: 27
    }

    Row {
        y: 279
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 8
        Rectangle {
            visible: skin.powerOn
            width: liveText.width + 14
            height: 17
            radius: 5
            color: skin.accent
            anchors.verticalCenter: parent.verticalCenter
            Text {
                id: liveText
                anchors.centerIn: parent
                text: "LIVE"
                color: "white"
                font.pixelSize: 9
                font.bold: true
            }
        }
        Text {
            text: skin.stationInfo
            color: skin.dim
            font.pixelSize: 14
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    // prev / next
    Glyph {
        kind: "left"
        x: 18
        y: 253
        width: 40
        height: 30
        enabled: skin.powerOn
        tint: enabled ? "white" : "gray"
        Rectangle {
            anchors.fill: parent
            radius: 15
            color: "transparent"
            border.width: 1
            border.color: "#3d3956"
            Behavior on scale {
                NumberAnimation {
                    duration: 100
                }
            }
            MouseArea {
                anchors.fill: parent
                anchors.margins: -10
                onPressed: parent.scale = 0.9
                onReleased: parent.scale = 1.0
                onClicked: skin.stepRequested(-1)
            }
        }
    }
    Glyph {
        kind: "right"
        x: skin.width - 58
        y: 253
        width: 40
        height: 30
        enabled: skin.powerOn
        tint: enabled ? "white" : "gray"
        Rectangle {
            anchors.fill: parent
            radius: 15
            color: "transparent"
            border.width: 1
            border.color: "#3d3956"
            Behavior on scale {
                NumberAnimation {
                    duration: 100
                }
            }
            MouseArea {
                anchors.fill: parent
                anchors.margins: -10
                onPressed: parent.scale = 0.9
                onReleased: parent.scale = 1.0
                onClicked: skin.stepRequested(1)
            }
        }
    }

    // round buttons: mute/play + favourite
    Row {
        y: 321
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 21
        enabled: skin.powerOn
        Rectangle {
            width: 38
            height: 38
            radius: 19
            color: "transparent"
            border.width: 1
            border.color: "#3d3956"
            Glyph {
                anchors.fill: parent
                kind: "speaker"
                tint: "#b9b5cc"
                muted: !skin.playing
            }
            MouseArea {
                anchors.fill: parent
                onClicked: skin.playToggled()
            }
        }
        Rectangle {
            width: 38
            height: 38
            radius: 19
            color: "transparent"
            border.width: 1
            border.color: "#3d3956"
            Glyph {
                anchors.fill: parent
                kind: "heart"
                filled: skin.favorite
                tint: skin.favorite ? skin.dotHigh : "#b9b5cc"
            }
            MouseArea {
                anchors.fill: parent
                onClicked: skin.favorite = !skin.favorite
            }
        }
    }

    // ================= dot-matrix equalizer =================
    Canvas {
        id: eq
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: 18
            rightMargin: 18
            bottomMargin: 66
        }
        height: 132
        readonly property int cols: 25
        readonly property int rows: 10
        property var levels: []
        property real phase: 0

        function flatten() {
            levels = new Array(cols).fill(2);
            requestPaint();
        }
        function step() {
            const next = [];
            for (let i = 0; i < cols; ++i) {
                const env = 0.55 + 0.45 * Math.sin(i * 0.55 + phase);
                const target = 2 + Math.random() * 7 * env;
                next.push(Math.max(2, Math.min(rows, Math.round((levels[i] || 2) * 0.45 + target * 0.55))));
            }
            levels = next;
            phase += 0.25;
            requestPaint();
        }
        Component.onCompleted: flatten()

        onPaint: {
            const ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            const dx = width / cols, dy = height / rows, r = Math.min(dx, dy) * 0.26;
            for (let c = 0; c < cols; ++c)
                for (let rw = 0; rw < rows; ++rw) {
                    ctx.fillStyle = rw >= levels[c] ? skin.dotOff : (rw < 4 ? skin.dotLow : skin.dotHigh);
                    ctx.beginPath();
                    ctx.arc((c + 0.5) * dx, height - (rw + 0.5) * dy, r, 0, 2 * Math.PI);
                    ctx.fill();
                }
        }
    }
    Timer {
        id: eqTimer
        interval: 110
        repeat: true
        running: skin.powerOn
        onTriggered: eq.step()
    }

    // ================= preset carousel =================
    Item {
        id: carousel
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            bottomMargin: 10
        }
        height: 32
        clip: true
        readonly property real spacing: 105
        enabled: skin.powerOn

        Repeater {
            model: skin.presets
            delegate: Text {
                readonly property real d: index - skin.presetPos
                readonly property real k: Math.max(0, 1 - Math.abs(d))
                x: carousel.width / 2 + d * carousel.spacing - width / 2
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.name.toUpperCase()
                font.pixelSize: 11 + 3 * k
                color: Qt.rgba(0.55 + 0.45 * k, 0.53 + 0.47 * k, 0.63 + 0.37 * k, 1)
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -10
                    onClicked: skin.tuneRequested(modelData.f)
                }
            }
        }
    }
}
