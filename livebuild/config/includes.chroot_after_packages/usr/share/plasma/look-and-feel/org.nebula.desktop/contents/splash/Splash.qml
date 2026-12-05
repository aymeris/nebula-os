// Écran de chargement de la session Nébula OS
import QtQuick

Rectangle {
    id: root
    color: "#070816"

    property int stage

    onStageChanged: {
        if (stage === 2) introAnimation.running = true
    }

    Image {
        anchors.fill: parent
        source: "file:///usr/share/wallpapers/Nebula/contents/images/1920x1080.png"
        fillMode: Image.PreserveAspectCrop
        opacity: 0.55
    }

    Item {
        id: content
        anchors.fill: parent
        opacity: 0

        Image {
            id: logo
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -30
            source: "images/logo.png"
            sourceSize.width: 240
            sourceSize.height: 220
        }

        Row {
            id: dots
            anchors.top: logo.bottom
            anchors.topMargin: 36
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 14

            Repeater {
                model: 5
                Rectangle {
                    width: 10; height: 10; radius: 5
                    color: index % 2 ? "#22d3ee" : "#a78bfa"
                    opacity: 0.25
                    SequentialAnimation on opacity {
                        loops: Animation.Infinite
                        PauseAnimation { duration: index * 140 }
                        NumberAnimation { to: 1.0; duration: 420; easing.type: Easing.InOutQuad }
                        NumberAnimation { to: 0.25; duration: 420; easing.type: Easing.InOutQuad }
                        PauseAnimation { duration: (4 - index) * 140 }
                    }
                }
            }
        }
    }

    OpacityAnimator {
        id: introAnimation
        running: false
        target: content
        from: 0
        to: 1
        duration: 700
        easing.type: Easing.InOutQuad
    }
}
