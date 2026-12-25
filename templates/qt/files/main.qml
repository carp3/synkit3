// SPDX-License-Identifier: MIT
import QtQuick 2.5
import QtQuick.Window 2.2

Window {
    width: 800; height: 480
    visible: true
    color: "#101820"

    Text {
        anchors { top: parent.top; topMargin: 60; horizontalCenter: parent.horizontalCenter }
        color: "white"; font.pixelSize: 40; text: "Counted in C++"
    }
    Text {
        anchors { top: parent.top; topMargin: 140; horizontalCenter: parent.horizontalCenter }
        color: "#9fb3c8"; font.pixelSize: 30; text: backend.summary === "" ? "Tap a colour" : backend.summary
    }
    Row {
        anchors { bottom: parent.bottom; bottomMargin: 70; horizontalCenter: parent.horizontalCenter }
        spacing: 24
        Repeater {
            model: [{ name: "red", c: "#c0392b" }, { name: "green", c: "#1e8449" }, { name: "blue", c: "#2471a3" }]
            Rectangle {
                width: 200; height: 120; radius: 12
                color: modelData.c; opacity: car.driverRestricted ? 0.35 : 1
                Text { anchors.centerIn: parent; color: "white"; font.pixelSize: 30; text: modelData.name }
                MouseArea { anchors.fill: parent; enabled: !car.driverRestricted; onClicked: backend.add(modelData.name) }
            }
        }
    }
}
