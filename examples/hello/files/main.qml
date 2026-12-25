// SPDX-License-Identifier: MIT
import QtQuick 2.5
import QtQuick.Window 2.2

Window {
    width: 800; height: 480
    visible: true
    color: "#101820"
    property int count: 0

    Text {
        id: title
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 90 }
        text: "Hello, SYNC 3!"; color: "white"; font.pixelSize: 64
    }
    Text {
        id: answer
        anchors { horizontalCenter: parent.horizontalCenter; top: title.bottom; topMargin: 24 }
        text: "Tap the button"; color: "#9fb3c8"; font.pixelSize: 30
    }
    Rectangle {
        width: 280; height: 90; radius: 12
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 70 }
        color: car.driverRestricted ? "#39424e" : "#2a8be0"
        Text { anchors.centerIn: parent; text: "Say hello"; color: "white"; font.pixelSize: 30 }
        MouseArea {
            anchors.fill: parent
            enabled: !car.driverRestricted          // locked while driving
            onClicked: { count++; answer.text = greeter.greet(count) }
        }
    }
}
