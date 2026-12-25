// SPDX-License-Identifier: MIT
// Speed, position, compass, buttons, temperature and parking sensors, in QML only. Bright or dark like the unit's own screens.
import QtQuick 2.5
import QtQuick.Window 2.2

Window {
    id: win
    width: 800; height: 480
    visible: true
    color: car.night ? "#101820" : "#e8eef4"
    property color strong: car.night ? "white" : "#101820"
    property color soft: car.night ? "#9fb3c8" : "#48586a"
    property string lastButton: "none yet"
    property int volume: 0
    property int tune: 0

    function steps(from) { return car.parking.slice(from, from + 4).map(function(v) { return v < 0 ? "-" : v }).join(" ") }
    Connections {
        target: car
        onButtonPressed: win.lastButton = name + " pressed"
        onButtonReleased: win.lastButton = name + " released"
        onKnobTurned: { if (name === "volume") win.volume += steps; else win.tune += steps }
    }

    Text { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 12 } color: win.soft; font.pixelSize: 24; text: car.vehicleName + "   " + car.language + "   " + car.country }
    Column {                                                 // speed
        anchors { left: parent.left; leftMargin: 60; top: parent.top; topMargin: 50 }
        width: 300
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: car.speed < 0 ? "--" : Math.round(car.miles ? car.speed / 1.609344 : car.speed); color: win.strong; font.pixelSize: 140 }
        Text { anchors.horizontalCenter: parent.horizontalCenter; text: car.miles ? "mph" : "km/h"; color: win.soft; font.pixelSize: 30 }
    }
    Rectangle {                                              // compass: the needle shows the direction of travel
        id: rose
        width: 200; height: 200; radius: 100
        anchors { right: parent.right; rightMargin: 110; top: parent.top; topMargin: 50 }
        color: car.night ? "#1b2733" : "white"; border { color: car.night ? "#39424e" : "#a9b8c8"; width: 3 }
        Text { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 6 } text: "N"; color: win.soft; font.pixelSize: 22 }
        Item {
            anchors.fill: parent
            visible: car.heading >= 0
            rotation: car.heading
            Rectangle { width: 8; height: 62; radius: 4; color: "#e0502a"; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.verticalCenter } }
        }
        Text { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 26 } text: car.heading < 0 ? "--" : car.compass + " " + car.heading + "°"; color: win.strong; font.pixelSize: 26 }
    }
    Column {
        anchors { left: parent.left; leftMargin: 60; bottom: parent.bottom; bottomMargin: 34 }
        spacing: 8
        Text { color: win.soft; font.pixelSize: 26; text: "Position: " + (car.positionKnown ? car.latitude.toFixed(5) + ", " + car.longitude.toFixed(5) : "unknown") }
        Text { color: win.soft; font.pixelSize: 26; text: "Button: " + win.lastButton }
        Text { color: win.soft; font.pixelSize: 26; text: "Volume knob: " + win.volume + "   Tune knob: " + win.tune }
        Text { color: win.soft; font.pixelSize: 26; text: "Outside: " + (car.outsideTemperatureKnown ? car.outsideTemperature.toFixed(1) + "°" : "unknown") }
        Text { color: win.soft; font.pixelSize: 26; text: "Parking: front " + win.steps(0) + "   rear " + win.steps(4) }
    }
}
