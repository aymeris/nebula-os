// Diaporama affiché pendant l'installation de Nébula OS
import QtQuick 2.0
import calamares.slideshow 1.0

Presentation {
    id: presentation

    Timer {
        interval: 7000
        running: presentation.activatedInCalamares
        repeat: true
        onTriggered: presentation.goToNextSlide()
    }

    component NebulaSlide: Slide {
        property string title
        property string body
        property string glyph

        Image {
            anchors.fill: parent
            source: "slide-bg.png"
            fillMode: Image.PreserveAspectCrop
        }
        Column {
            anchors.centerIn: parent
            width: parent.width * 0.75
            spacing: 18
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: glyph
                color: "#a78bfa"
                font.pixelSize: 54
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: title
                color: "#ffffff"
                font.pixelSize: 30
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: body
                color: "#c4c6e0"
                font.pixelSize: 17
                wrapMode: Text.WordWrap
                lineHeight: 1.25
            }
        }
    }

    NebulaSlide {
        glyph: "✦"
        title: "Bienvenue dans Nébula OS"
        body: "Un système Linux pensé pour être beau, rapide et simple. Détendez-vous, l'installation s'occupe de tout."
    }
    NebulaSlide {
        glyph: "◈"
        title: "Nébula Store : tout en un clic"
        body: "Navigateurs, jeux, création, développement… Installez des milliers d'applications Flathub sans jamais ouvrir un terminal."
    }
    NebulaSlide {
        glyph: "⚙"
        title: "Une vraie boîte à outils"
        body: "Mises à jour, nettoyage, pilotes NVIDIA, codecs, pack gaming : les réglages essentiels sont à portée de main."
    }
    NebulaSlide {
        glyph: "☾"
        title: "Sombre, doux pour les yeux"
        body: "Thème Nébula, éclairage nocturne automatique, effets de flou et animations fluides avec KDE Plasma."
    }
    NebulaSlide {
        glyph: "✓"
        title: "Presque terminé…"
        body: "Au redémarrage, retirez la clé USB. Votre nouvel univers vous attend."
    }

    function onActivate() { presentation.currentSlide = 0 }
    function onLeave() { }
}
