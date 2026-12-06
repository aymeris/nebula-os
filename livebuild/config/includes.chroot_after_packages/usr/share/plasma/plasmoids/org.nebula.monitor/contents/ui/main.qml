// Widget « Moniteur » : affichage seulement, les mesures viennent du plugin C++ org.nebula.widgets.
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami
import org.nebula.widgets

PlasmoidItem {
    id: root

    NebulaSensors { id: sensors; interval: 3000 }

    component Measure: ColumnLayout {
        property string label
        property string value
        property int load: -1
        Layout.fillWidth: true
        spacing: 2
        RowLayout {
            Layout.fillWidth: true
            PlasmaComponents.Label { text: label; Layout.fillWidth: true; opacity: 0.8 }
            PlasmaComponents.Label { text: value; font.bold: true }
        }
        PlasmaComponents.ProgressBar {
            Layout.fillWidth: true
            from: 0; to: 100
            value: Math.max(0, load)
            visible: load >= 0
        }
    }

    preferredRepresentation: fullRepresentation
    fullRepresentation: ColumnLayout {
        Layout.minimumWidth: Kirigami.Units.gridUnit * 11
        Layout.preferredWidth: Kirigami.Units.gridUnit * 14
        spacing: Kirigami.Units.smallSpacing
        PlasmaComponents.Label {
            text: "Nébula · moniteur"
            font.bold: true
            color: Kirigami.Theme.highlightColor
        }
        Measure { label: "Processeur"; value: sensors.cpuText; load: sensors.cpuLoad }
        Measure { label: "Carte graphique"; value: sensors.gpuText; load: sensors.gpuLoad; visible: sensors.hasGpu }
        Measure { label: "Mémoire"; value: sensors.ramText; load: sensors.ramLoad }
    }
}
