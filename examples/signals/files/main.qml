// SPDX-License-Identifier: MIT
import QtQuick 2.5
import QtQuick.Window 2.2

Window {
    id: win
    width: 800; height: 480
    visible: true
    color: "#101820"
    property int step: -1                                    // -1: free watching
    property var steps: [
        "Do nothing for 20 seconds",
        "Open and close the driver's door", "Open and close the passenger's door", "Open and close a rear door", "Open and close the boot",
        "Lock and unlock the car", "Fasten and open the driver's seat belt", "Lights: side lights on, then low beam, then off",
        "High beam on and off", "Indicator left, then right", "Hazard lights on and off", "Wipers on and off",
        "Parking brake off and on again", "Press and release the brake pedal", "Turn the steering wheel left, then right",
        "Climate: temperature up and down", "Climate: fan faster and slower", "Rear window heating on and off", "Seat heating on and off",
        "Outside only: start the engine, wait 20 seconds, stop it",
        "Look at the instruments: write down fuel, temperature and tyre pressures"
    ]
    function go(to) {
        if (step >= 0) watcher.note("done " + (step + 1))
        step = to < steps.length ? to : -1
        watcher.quiet()
        watcher.note(step < 0 ? "all steps done" : "step " + (step + 1) + ": " + steps[step])
    }

    Text { x: 24; y: 14; color: "white"; font.pixelSize: 26; text: watcher.known + " values from the car" }
    Text { x: 24; y: 48; color: watcher.recording ? "#7bd88f" : "#9fb3c8"; font.pixelSize: 18; text: watcher.recording ? "Recording to the USB stick" : "Not recording" }
    Row {
        anchors { right: parent.right; top: parent.top; margins: 14 }
        spacing: 12
        Repeater {
            model: ["Hide these", "Show all", "Close"]
            Rectangle {
                width: 130; height: 48; radius: 8; color: index === 2 ? "#7a2e2e" : "#2471a3"
                Text { anchors.centerIn: parent; color: "white"; font.pixelSize: 22; text: modelData }
                MouseArea { anchors.fill: parent; onClicked: index === 0 ? watcher.quiet() : index === 1 ? watcher.all() : Qt.quit() }
            }
        }
    }
    Column {
        x: 24; y: 84; spacing: 4
        Repeater {
            model: watcher.lines
            Text { color: index === 0 ? "white" : "#9fb3c8"; font.pixelSize: 24; text: modelData }
        }
    }
    Rectangle {                                              // the guided test, only while parked
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 96; color: "#1b2a3a"
        Text {
            anchors { left: parent.left; leftMargin: 24; right: next.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
            color: "white"; font.pixelSize: 24; wrapMode: Text.WordWrap
            text: car.driverRestricted ? "The guided test works only while the car is parked." : win.step < 0 ? "Guided test: do what it says, then tap Next. Skip what your car does not have."
                                       : (win.step + 1) + "/" + win.steps.length + "  " + win.steps[win.step]
        }
        Rectangle {
            id: next
            anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
            width: 130; height: 64; radius: 8; color: "#1e8449"; visible: !car.driverRestricted
            Text { anchors.centerIn: parent; color: "white"; font.pixelSize: 24; text: win.step < 0 ? "Start" : "Next" }
            MouseArea { anchors.fill: parent; onClicked: win.go(win.step + 1) }
        }
    }
}
