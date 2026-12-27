/*
    SPDX-FileCopyrightText: 2025 Jean-Baptiste Mardelle <jb@kdenlive.org>

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

import QtQuick
import QtQuick.Controls
import QtQuick.Window
import QtQuick.Layouts

import org.kde.ki18n

Window {
    id: splash
    visible: true
    color: "transparent"
    title: "Verna Studio"
    SystemPalette { id: activePalette }
    palette.buttonText: activePalette.buttonText
    palette.button: activePalette.button
    palette.highlight: activePalette.highlight
    palette.highlightedText: activePalette.highlightedText
    modality: Qt.WindowModal
    flags: crashRecovery ? Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint : Qt.SplashScreen | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    property string version
    property bool crashRecovery: false
    property bool wasUpgraded: false
    x: (Screen.width - splashContent.width) / 2
    y: (Screen.height - splashContent.height) / 2
    width: splashContent.width
    height: splashContent.height
    signal openLink(string url)
    signal openBlank()
    signal resetConfig()

    FontMetrics { id: metrics }
    readonly property int unit: Math.ceil(metrics.height)
    readonly property color ink: activePalette.windowText
    readonly property color accent: activePalette.window.hslLightness < 0.5 ? "#ffb339" : "#965000"
    property bool waiting: crashRecovery || wasUpgraded

    function fade() { fadeAnimation.start() }
    function hideWindow() { hide() }
    function displayProgress(message) { loadingLabel.text = message }
    function activate() {
        requestActivate()
        if (waiting)
            continueButton.forceActiveFocus()
    }

    function startNormally() {
        if (!waiting)
            return
        waiting = false
        displayProgress(KI18n.i18n("Starting…"))
        openBlank()
    }

    Rectangle {
        id: splashContent
        width: Math.min(splash.unit * 35, Screen.width * 0.94)
        height: Math.max(splash.unit * 11, content.implicitHeight + 3 * splash.unit)
        radius: 12
        border.color: Qt.alpha(splash.ink, 0.26)
        color: activePalette.window
        NumberAnimation on opacity {
            id: fadeAnimation
            running: false
            duration: 230
            to: 0
        }

        Keys.onEscapePressed: splash.startNormally()
        ColumnLayout {
            id: content
            anchors.centerIn: parent
            width: parent.width - splash.unit * 3
            spacing: splash.unit
            StartupHeader {
                Layout.fillWidth: true
                version: splash.version
                ink: splash.ink
                accent: splash.accent
                unit: splash.unit
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: 1
                color: Qt.alpha(splash.ink, 0.16)
            }
            Text {
                Layout.fillWidth: true
                visible: splash.waiting
                color: splash.ink
                wrapMode: Text.Wrap
                text: splash.crashRecovery ? KI18n.i18n("Verna Studio crashed on last start.")
                                           : KI18n.i18n("Verna Studio has been updated.")
            }
            RowLayout {
                visible: splash.waiting
                Layout.fillWidth: true
                spacing: splash.unit * 0.6
                Button {
                    text: splash.crashRecovery ? KI18n.i18n("Reset Configuration") : KI18n.i18n("What's New")
                    icon.name: splash.crashRecovery ? "view-refresh" : "help-contents"
                    onClicked: {
                        if (splash.crashRecovery) {
                            splash.waiting = false
                            splash.displayProgress(KI18n.i18n("Starting…"))
                            splash.resetConfig()
                        } else {
                            splash.openLink("https://github.com/Dev-Krisu/verna/releases")
                        }
                    }
                    Keys.onReturnPressed: click()
                }
                Item { Layout.fillWidth: true }
                Button {
                    id: continueButton
                    text: splash.crashRecovery ? KI18n.i18n("Start Normally") : KI18n.i18n("Continue")
                    icon.name: "go-next"
                    highlighted: true
                    onClicked: splash.startNormally()
                    Keys.onReturnPressed: click()
                }
            }
            Text {
                id: loadingLabel
                Layout.fillWidth: true
                visible: !splash.waiting
                wrapMode: Text.Wrap
                color: splash.ink
                opacity: 0.8
                textFormat: Text.PlainText
                text: KI18n.i18n("Starting…")
            }
        }
    }
    Component.onCompleted: {
        if (waiting)
            continueButton.forceActiveFocus()
    }
}
