/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

Item {
    id: header
    required property string version
    required property color ink
    required property color accent
    required property int unit
    implicitHeight: unit * 5

    RowLayout {
        anchors.fill: parent
        spacing: header.unit * 0.75
        Image {
            source: "qrc:/pics/verna-start.png"
            Layout.preferredHeight: header.unit * 3
            Layout.preferredWidth: header.unit * 3
            mipmap: true
        }
        Text {
            text: "Verna Studio"
            font.pixelSize: header.unit * 1.65
            font.weight: Font.DemiBold
            font.letterSpacing: -0.5
            color: header.ink
        }
        Text {
            text: header.version
            color: header.ink
            opacity: 0.68
            elide: Text.ElideRight
            Layout.maximumWidth: header.width * 0.24
        }
        Item { Layout.fillWidth: true }

        // A static waveform keeps startup independent of animation and GPU effects.
        Row {
            id: wave
            spacing: 3
            Layout.preferredHeight: header.unit * 2.8
            visible: header.width > header.unit * 29
            Repeater {
                model: [2,3,6,4,10,7,3,5,14,9,6,7,10,6,3,2,4,9,13,8,15,20,11,6,9,4,3,6,8,5,2,4,2]
                Rectangle {
                    required property int modelData
                    anchors.verticalCenter: parent.verticalCenter
                    width: 3
                    height: Math.round(wave.height * modelData / 20)
                    radius: 1.5
                    color: header.accent
                    opacity: 0.2 + 0.75 * modelData / 20
                }
            }
        }
    }
}
