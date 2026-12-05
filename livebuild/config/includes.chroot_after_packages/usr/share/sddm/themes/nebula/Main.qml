// Écran de connexion Nébula OS (SDDM) — QtQuick pur, compatible Qt 5 et Qt 6
import QtQuick 2.15

Rectangle {
    id: root
    width: 1920
    height: 1080
    color: "#070816"

    property string accent: "#8b5cf6"
    property string cyan: "#22d3ee"
    property string textColor: "#ece9ff"
    property string mutedColor: "#9497b8"
    property int sessionIndex: sessionModel.lastIndex >= 0 ? sessionModel.lastIndex : 0
    property bool busy: false

    LayoutMirroring.enabled: Qt.locale().textDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true

    Connections {
        target: sddm
        function onLoginSucceeded() { root.busy = false; outro.start() }
        function onLoginFailed() {
            root.busy = false
            password.text = ""
            errorText.text = "Mot de passe incorrect, réessayez."
            shake.restart()
            password.forceActiveFocus()
        }
    }

    function doLogin() {
        if (busy) return
        errorText.text = ""
        busy = true
        sddm.login(username.text, password.text, root.sessionIndex)
    }

    // ── Fond ─────────────────────────────────────────────────────
    Image {
        id: background
        anchors.fill: parent
        source: config.background || "background.jpg"
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        scale: 1.12
        // entrée en douceur, puis lente dérive « Ken Burns » en boucle
        SequentialAnimation on scale {
            NumberAnimation { from: 1.14; to: 1.06; duration: 2600; easing.type: Easing.OutCubic }
            SequentialAnimation {
                loops: Animation.Infinite
                NumberAnimation { to: 1.12; duration: 28000; easing.type: Easing.InOutSine }
                NumberAnimation { to: 1.06; duration: 28000; easing.type: Easing.InOutSine }
            }
        }
        SequentialAnimation on x {
            loops: Animation.Infinite
            NumberAnimation { from: 0; to: -root.width * 0.02; duration: 31000; easing.type: Easing.InOutSine }
            NumberAnimation { to: root.width * 0.02; duration: 31000; easing.type: Easing.InOutSine }
            NumberAnimation { to: 0; duration: 31000; easing.type: Easing.InOutSine }
        }
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#66070816" }
            GradientStop { position: 0.6; color: "#33070816" }
            GradientStop { position: 1.0; color: "#cc05050d" }
        }
    }

    // ── Horloge ──────────────────────────────────────────────────
    Column {
        id: clock
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: root.height * 0.11
        spacing: 2

        Text {
            id: timeText
            anchors.horizontalCenter: parent.horizontalCenter
            color: root.textColor
            font.family: "Inter"
            font.pixelSize: Math.round(root.height * 0.11)
            font.weight: Font.Light
            text: Qt.formatTime(new Date(), "HH:mm")
        }
        Text {
            id: dateText
            anchors.horizontalCenter: parent.horizontalCenter
            color: root.mutedColor
            font.family: "Inter"
            font.pixelSize: Math.round(root.height * 0.022)
            text: Qt.locale().toString(new Date(), "dddd d MMMM")
        }
        Timer {
            interval: 1000; running: true; repeat: true
            onTriggered: {
                timeText.text = Qt.formatTime(new Date(), "HH:mm")
                dateText.text = Qt.locale().toString(new Date(), "dddd d MMMM")
            }
        }
    }

    // ── Carte de connexion ───────────────────────────────────────
    Rectangle {
        id: card
        width: 380
        height: column.height + 64
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: clock.bottom
        anchors.topMargin: root.height * 0.07
        radius: 28
        color: "#9e0d0e1f"
        border.color: "#33a78bfa"
        border.width: 1

        transform: [Translate { id: shakeT; x: 0 }, Translate { id: riseT; y: 40 }]
        NumberAnimation { id: rise; target: riseT; property: "y"; to: 0; duration: 900; easing.type: Easing.OutBack }
        SequentialAnimation {
            id: shake
            NumberAnimation { target: shakeT; property: "x"; to: -14; duration: 50 }
            NumberAnimation { target: shakeT; property: "x"; to: 14; duration: 80 }
            NumberAnimation { target: shakeT; property: "x"; to: -8; duration: 70 }
            NumberAnimation { target: shakeT; property: "x"; to: 0; duration: 60 }
        }

        opacity: 0
        Component.onCompleted: { fadeIn.start(); rise.start() }
        NumberAnimation { id: fadeIn; target: card; property: "opacity"; to: 1; duration: 800; easing.type: Easing.OutCubic }

        Column {
            id: column
            anchors.centerIn: parent
            width: parent.width - 64
            spacing: 16

            // Avatar
            Rectangle {
                width: 92; height: 92; radius: 46
                anchors.horizontalCenter: parent.horizontalCenter
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#c084fc" }
                    GradientStop { position: 0.5; color: root.accent }
                    GradientStop { position: 1.0; color: "#0891b2" }
                }
                Text {
                    anchors.centerIn: parent
                    text: username.text.length > 0 ? username.text.charAt(0).toUpperCase() : "✦"
                    color: "white"
                    font.family: "Inter"
                    font.pixelSize: 40
                    font.weight: Font.DemiBold
                }
            }

            // Champ utilisateur
            Rectangle {
                width: parent.width; height: 48; radius: 24
                color: "#1affffff"
                border.color: username.activeFocus ? root.accent : "#26ffffff"
                border.width: username.activeFocus ? 2 : 1
                TextInput {
                    id: username
                    anchors.fill: parent
                    anchors.leftMargin: 20; anchors.rightMargin: 20
                    verticalAlignment: TextInput.AlignVCenter
                    horizontalAlignment: TextInput.AlignHCenter
                    color: root.textColor
                    font.family: "Inter"; font.pixelSize: 16
                    text: userModel.lastUser
                    selectByMouse: true
                    KeyNavigation.tab: password
                    onAccepted: password.forceActiveFocus()
                }
                Text {
                    anchors.centerIn: parent
                    visible: username.text.length === 0
                    text: "Nom d'utilisateur"
                    color: root.mutedColor
                    font.family: "Inter"; font.pixelSize: 16
                }
            }

            // Champ mot de passe + bouton
            Rectangle {
                width: parent.width; height: 48; radius: 24
                color: "#1affffff"
                border.color: password.activeFocus ? root.accent : "#26ffffff"
                border.width: password.activeFocus ? 2 : 1
                TextInput {
                    id: password
                    anchors.left: parent.left; anchors.right: loginButton.left
                    anchors.top: parent.top; anchors.bottom: parent.bottom
                    anchors.leftMargin: 20; anchors.rightMargin: 8
                    verticalAlignment: TextInput.AlignVCenter
                    color: root.textColor
                    font.family: "Inter"; font.pixelSize: 16
                    echoMode: TextInput.Password
                    passwordCharacter: "●"
                    focus: true
                    KeyNavigation.backtab: username
                    onAccepted: root.doLogin()
                }
                Text {
                    anchors.left: parent.left; anchors.leftMargin: 20
                    anchors.verticalCenter: parent.verticalCenter
                    visible: password.text.length === 0
                    text: "Mot de passe"
                    color: root.mutedColor
                    font.family: "Inter"; font.pixelSize: 16
                }
                Rectangle {
                    id: loginButton
                    width: 40; height: 40; radius: 20
                    anchors.right: parent.right; anchors.rightMargin: 4
                    anchors.verticalCenter: parent.verticalCenter
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: root.accent }
                        GradientStop { position: 1.0; color: root.cyan }
                    }
                    opacity: loginMouse.containsMouse ? 1 : 0.88
                    Text {
                        anchors.centerIn: parent
                        text: root.busy ? "…" : "→"
                        color: "white"
                        font.pixelSize: 20; font.bold: true
                    }
                    MouseArea {
                        id: loginMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.doLogin()
                    }
                }
            }

            Text {
                id: errorText
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                color: "#fca5a5"
                font.family: "Inter"; font.pixelSize: 13
                text: keyboard.capsLock ? "Verr. Maj est activé" : ""
                visible: text.length > 0
            }
        }
    }

    // ── Session (bas gauche) ─────────────────────────────────────
    Rectangle {
        anchors.left: parent.left; anchors.bottom: parent.bottom
        anchors.margins: 28
        height: 40; radius: 20
        width: sessionRow.width + 32
        color: sessionMouse.containsMouse ? "#33ffffff" : "#1affffff"
        Row {
            id: sessionRow
            anchors.centerIn: parent
            spacing: 8
            Text { text: "◐"; color: root.cyan; font.pixelSize: 15; anchors.verticalCenter: parent.verticalCenter }
            ListView {
                id: sessionList
                width: 220; height: 20
                anchors.verticalCenter: parent.verticalCenter
                model: sessionModel
                currentIndex: root.sessionIndex
                interactive: false
                clip: true
                orientation: ListView.Horizontal
                highlightMoveDuration: 0
                delegate: Text {
                    width: sessionList.width; height: 20
                    text: "Session : " + model.name
                    color: root.textColor
                    font.family: "Inter"; font.pixelSize: 13
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }
            }
        }
        MouseArea {
            id: sessionMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.sessionIndex = (root.sessionIndex + 1) % Math.max(1, sessionList.count)
        }
    }

    // ── Alimentation (bas droite) ────────────────────────────────
    Row {
        anchors.right: parent.right; anchors.bottom: parent.bottom
        anchors.margins: 28
        spacing: 12

        Repeater {
            model: [
                { label: "Veille", glyph: "☾", action: "suspend", enabled: sddm.canSuspend },
                { label: "Redémarrer", glyph: "↻", action: "reboot", enabled: sddm.canReboot },
                { label: "Éteindre", glyph: "⏻", action: "poweroff", enabled: sddm.canPowerOff }
            ]
            delegate: Rectangle {
                visible: modelData.enabled
                width: 40; height: 40; radius: 20
                color: powerMouse.containsMouse ? "#33ffffff" : "#1affffff"
                Text {
                    anchors.centerIn: parent
                    text: modelData.glyph
                    color: root.textColor
                    font.pixelSize: 17
                }
                MouseArea {
                    id: powerMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (modelData.action === "suspend") sddm.suspend()
                        else if (modelData.action === "reboot") sddm.reboot()
                        else sddm.powerOff()
                    }
                }
            }
        }
    }

    // fondu vers le bureau après une connexion réussie
    Rectangle {
        id: blackout
        anchors.fill: parent
        color: "#070816"
        opacity: 0
        NumberAnimation on opacity { id: outro; running: false; to: 1; duration: 600; easing.type: Easing.InCubic }
    }

    Component.onCompleted: {
        if (username.text.length === 0) username.forceActiveFocus()
        else password.forceActiveFocus()
    }
}
