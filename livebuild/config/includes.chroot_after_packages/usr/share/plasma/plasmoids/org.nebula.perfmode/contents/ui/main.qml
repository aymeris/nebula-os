// Widget « Mode de performance » : affichage seulement, la logique est dans le plugin C++ org.nebula.widgets.
import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.components as PlasmaComponents
import org.kde.kirigami as Kirigami
import org.nebula.widgets

PlasmoidItem {
    id: root

    NebulaSensors { id: sensors; interval: root.expanded ? 2000 : 6000 }

    toolTipMainText: "Mode de performance"
    toolTipSubText: sensors.perfModeName

    compactRepresentation: MouseArea {
        hoverEnabled: true
        onClicked: root.expanded = !root.expanded
        Kirigami.Icon {
            anchors.fill: parent
            source: sensors.perfModeIcon
            active: parent.containsMouse
        }
    }

    fullRepresentation: ColumnLayout {
        Layout.minimumWidth: Kirigami.Units.gridUnit * 12
        spacing: Kirigami.Units.smallSpacing
        PlasmaComponents.Label { text: "Mode de performance"; font.bold: true }
        Repeater {
            model: sensors.modes
            PlasmaComponents.RadioButton {
                text: modelData.name
                checked: modelData.id === sensors.perfMode
                onClicked: sensors.setPerfMode(modelData.id)
            }
        }
        PlasmaComponents.Button {
            text: "Plus de réglages…"
            icon.name: "configure"
            onClicked: sensors.openStore()
        }
    }
}
