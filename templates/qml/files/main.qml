// SPDX-License-Identifier: MIT
// The unit has Qt 5.6.3: QtQuick 2.6 and QtQuick.Controls 1.2 are the newest that work.
// `car` is provided by synkit3 (see docs/car-data.md); it is read-only.
import QtQuick 2.5
import QtQuick.Window 2.2

Window {
    id: win
    width: 800; height: 480          // the 8 inch screen
    visible: true
    color: "#101820"
    property int taps: 0
    function two(n) { return (n < 10 ? "0" : "") + n }
    function ignitionText(i) { return i === 2 ? "on" : i === 1 ? "accessory" : i === 0 ? "off" : "unknown" }

    Text {
        id: clock
        anchors { top: parent.top; topMargin: 30; horizontalCenter: parent.horizontalCenter }
        text: car.hour < 0 ? "--:--" : win.two(car.hour) + ":" + win.two(car.minute)
        color: "white"; font.pixelSize: 96
    }
    Column {
        anchors { top: clock.bottom; topMargin: 16; horizontalCenter: parent.horizontalCenter }
        spacing: 8
        Text { color: "#9fb3c8"; font.pixelSize: 26; text: "Car data: " + (car.connected ? "available" : "not available") }
        Text { color: "#9fb3c8"; font.pixelSize: 26; text: "Ignition: " + win.ignitionText(car.ignition) }
        Text { color: "#9fb3c8"; font.pixelSize: 26; text: car.driverRestricted ? "Driving: the button is locked" : "Standing" }
    }
    Rectangle {                      // taking eyes off the road is dangerous: lock what is not needed while driving
        width: 320; height: 90; radius: 12
        anchors { bottom: parent.bottom; bottomMargin: 36; horizontalCenter: parent.horizontalCenter }
        color: car.driverRestricted ? "#39424e" : area.pressed ? "#1c6fb8" : "#2a8be0"
        Text { anchors.centerIn: parent; color: "white"; font.pixelSize: 30; text: "Tapped " + win.taps + " times" }
        MouseArea { id: area; anchors.fill: parent; enabled: !car.driverRestricted; onClicked: win.taps++ }
    }
}
