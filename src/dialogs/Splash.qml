/*
    SPDX-FileCopyrightText: 2017 Nicolas Carion
    SPDX-FileCopyrightText: 2025 Jean-Baptiste Mardelle <jb@kdenlive.org>

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

import org.kde.ki18n

Window {
    id: splash
    property string version
    property var urls: []
    property var fileNames: []
    property var profileIds: []
    property var profileNames: []
    property var horizontalModel: [{value: "3840x2160x709x1x1x16x9", text: KI18n.i18n("4K UHD 3840x2160")}, {value: "4096x2160x709x1x1x256x135", text: KI18n.i18n("4K DCI 4096x2160")}, {value: "2560x1440x709x1x1x16x9", text: KI18n.i18n("2.5K QHD 2560x1440")}, {value: "1920x1080x709x1x1x16x9", text: KI18n.i18n("Full HD 1920x1080")}, {value: "1280x720x709x1x1x16x9", text: KI18n.i18n("HD 1280x720")}, {value: "720x480x601x32x27x16x9", text: KI18n.i18n("SD NTSC Wide 720x480")}, {value: "720x480x601x8x9x4x3", text: KI18n.i18n("SD NTSC 720x480")}, {value: "720x576x601x64x45x16x9", text: KI18n.i18n("SD PAL Wide 720x576")}, {value: "720x576x601x16x15x4x3", text: KI18n.i18n("SD PAL 720x576")}]
    property var verticalModel: [{value: "1080x1920x709x1x1x9x16", text: KI18n.i18n("Full HD 1080x1920")}, {value: "720x1280x709x1x1x9x16", text: KI18n.i18n("HD 720x1280")}]
    property var squareModel: [{value: "2160x2160x709x1x1x1x1", text: KI18n.i18n("4K 2160x2160")}, {value: "1080x1080x709x1x1x1x1", text: KI18n.i18n("Full HD 1080x1080")}, {value: "720x720x709x1x1x1x1", text: KI18n.i18n("HD 720x720")}]
    property bool wizardMode: false
    property int quickShape: 0
    property var horizontalFpsModel: [{value: "24000/1001", text: KI18n.i18n("23.98 fps")},
        {value: "24", text: KI18n.i18n("24 fps")}, {value: "25", text: KI18n.i18n("25 fps")}, {value: "30000/1001", text: KI18n.i18n("29.97 fps")}, {value: "30", text: KI18n.i18n("30 fps")}, {value: "50", text: KI18n.i18n("50 fps")}, {value: "60000/1001", text: KI18n.i18n("59.94 fps")}, {value: "60", text: KI18n.i18n("60 fps")}]
    property var verticalFpsModel: [{value: "25", text: KI18n.i18n("25 fps")}, {value: "30", text: KI18n.i18n("30 fps")}, {value: "60", text: KI18n.i18n("60 fps")}]
    property bool firstRun: true
    property bool crashRecovery: false
    property bool actionsEnabled: false
    property bool wasUpgraded: false
    property bool palFps: true
    signal openBlank()
    signal openOtherFile()
    signal closeApp()
    signal switchPalette(bool dark)
    signal openFile(string url)
    signal openLink(string url)
    signal firstStart(string resolution, string fps, bool interlaced, int vTracks, int aTracks)
    signal openTemplate(string templateId)
    signal showWelcome(bool show)
    signal resetConfig()
    signal clearHistory()
    signal clearProfiles()
    signal forgetFile(string url)
    signal forgetProfile(string id)

    visible: true
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint
    title: "Verna Studio"
    FontMetrics { id: metrics }
    SystemPalette { id: colors }
    palette.windowText: colors.windowText
    palette.text: colors.text
    palette.buttonText: colors.buttonText
    palette.base: colors.base
    palette.button: colors.button
    palette.highlight: colors.highlight
    palette.highlightedText: colors.highlightedText
    readonly property int unit: Math.ceil(metrics.height)
    readonly property bool setup: firstRun || wizardMode
    readonly property color ink: colors.windowText
    readonly property color accent: colors.window.hslLightness < 0.5 ? "#ffb339" : "#965000"
    readonly property color line: Qt.alpha(ink, 0.14)
    readonly property color panel: Qt.tint(colors.window, Qt.alpha(ink, 0.045))
    readonly property bool compact: crashRecovery || height < unit * 36
    readonly property int pad: Math.round(unit * (compact ? 0.85 : 1.35))
    property var resolutions: [3, 0, 1]
    property var frameRates: [palFps ? 2 : 0, palFps ? 0 : 1, palFps ? 0 : 1]
    width: Math.min(unit * 57, Screen.width * 0.94)
    height: Math.min(unit * 38, Screen.height * 0.91)

    ListModel { id: projects }
    ListModel { id: profiles }

    function updateProject(url, role, value) {
        // The list can change while the worker is generating thumbnails.
        for (let i = 0; i < projects.count; ++i) {
            if (projects.get(i).path === url)
                projects.setProperty(i, role, value)
        }
    }

    function updateDate(url, date) { updateProject(url, "dateText", date) }
    function updateThumb(url, thumb) { updateProject(url, "thumbnail", thumb) }
    function hideWindow() { hide() }
    function fade() { fadeAnimation.start() }
    function enableActions() {
        actionsEnabled = true
        if (setup || !projects.count)
            createButton.forceActiveFocus()
        else
            recent.forceActiveFocus()
    }

    function displayProgress(message) {
        status.text = message
    }

    function selectShape(index) {
        resolutions[quickShape] = resolution.currentIndex
        frameRates[quickShape] = fps.currentIndex
        quickShape = index
        resolution.currentIndex = resolutions[index]
        fps.currentIndex = frameRates[index]
    }

    function createProject() {
        if (!actionsEnabled || !resolution.currentValue || !fps.currentValue || (setup && video.value + audio.value === 0))
            return
        actionsEnabled = false
        firstStart(resolution.currentValue, setup ? fps.currentValue : (palFps ? "25" : "30"),
                   setup && interlaced.enabled && interlaced.checked, setup ? video.value : 2, setup ? audio.value : 2)
        hide()
    }

    function openRecent(index) {
        if (!actionsEnabled || index < 0 || index >= projects.count)
            return
        actionsEnabled = false
        openFile(projects.get(index).path)
    }

    Component.onCompleted: {
        for (let i = 0; i < urls.length; ++i)
            projects.append({path: urls[i], name: fileNames[i] || urls[i], dateText: "", thumbnail: ""})
        for (let i = 0; i < profileIds.length; ++i)
            profiles.append({profileId: profileIds[i], name: profileNames[i] || profileIds[i]})
        x = Math.round((Screen.width - width) / 2)
        y = Math.round((Screen.height - height) / 2)
    }
    onClosing: splash.closeApp()

    component Caption: Text {
        color: splash.ink
        textFormat: Text.PlainText
        elide: Text.ElideRight
        verticalAlignment: Text.AlignVCenter
    }
    component Heading: Caption {
        font.pixelSize: splash.unit * 1.08
        font.weight: Font.DemiBold
        Layout.fillWidth: true
    }
    component ActionButton: AbstractButton {
        id: action
        property bool primary: false
        property bool quiet: false
        hoverEnabled: true
        padding: 8
        implicitWidth: implicitContentWidth + 2 * padding
        implicitHeight: Math.max(splash.unit * 2, implicitContentHeight + 10)
        contentItem: Caption {
            text: action.text
            color: action.primary ? "#211709" : splash.ink
            font.weight: action.primary ? Font.DemiBold : Font.Normal
            horizontalAlignment: Text.AlignHCenter
        }
        background: Rectangle {
            radius: 6
            color: action.primary ? (action.down ? "#da8f26" : action.hovered ? "#ffc75d" : "#ffb339")
                                  : Qt.alpha(splash.ink, action.down ? 0.15 : action.hovered ? 0.10 : action.quiet ? 0 : 0.045)
            border.color: action.visualFocus ? splash.ink : action.quiet || action.primary ? "transparent" : splash.line
            border.width: action.visualFocus ? 2 : 1
        }
        Keys.onReturnPressed: click()
    }
    component SmallAction: ActionButton {
        id: tool
        required property string hint
        quiet: true
        implicitWidth: implicitHeight
        Accessible.name: hint
        ToolTip.text: hint
        ToolTip.delay: 450
        ToolTip.visible: hovered || visualFocus
    }
    component Divider: Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: splash.line
    }

    Rectangle {
        id: surface
        anchors.fill: parent
        radius: 12
        color: colors.window
        border.color: Qt.alpha(splash.ink, 0.26)
        focus: true
        NumberAnimation on opacity {
            id: fadeAnimation
            running: false
            duration: 230
            to: 0
        }
        Shortcut {
            sequences: [StandardKey.Quit]
            onActivated: splash.closeApp()
        }
        Shortcut {
            sequences: [StandardKey.Open]
            enabled: splash.actionsEnabled && !splash.firstRun
            onActivated: splash.openOtherFile()
        }
        Keys.onEscapePressed: {
            if (!splash.actionsEnabled)
                return
            if (splash.wizardMode)
                splash.wizardMode = false
            else if (splash.firstRun)
                splash.createProject()
            else
                splash.openBlank()
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.leftMargin: splash.pad
            anchors.rightMargin: splash.pad
            anchors.bottomMargin: splash.pad * 0.6
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                StartupHeader {
                    version: splash.version
                    ink: splash.ink
                    accent: splash.accent
                    unit: splash.unit
                    Layout.fillWidth: true
                    Layout.preferredHeight: splash.unit * (splash.compact ? 3.6 : 5)
                    DragHandler {
                        target: null
                        onActiveChanged: if (active) splash.startSystemMove()
                    }
                }
                SmallAction {
                    text: "✕"
                    hint: KI18n.i18n("Close")
                    enabled: splash.actionsEnabled
                    onClicked: splash.closeApp()
                }
            }
            Divider {}
            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.topMargin: splash.pad
                Layout.bottomMargin: splash.pad
                spacing: splash.pad
                enabled: splash.actionsEnabled

                ScrollView {
                    id: createPane
                    Layout.preferredWidth: surface.width * 0.32
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    clip: true
                    ColumnLayout {
                        width: createPane.availableWidth - 8
                        spacing: splash.unit * (splash.compact ? 0.42 : 0.7)
                        Heading {
                            Layout.preferredHeight: splash.unit * 2
                            text: KI18n.i18n("New Project")
                        }
                        Repeater {
                            model: [KI18n.i18nc("@item shape of a picture", "Horizontal"),
                                    KI18n.i18nc("@item shape of a picture", "Vertical"),
                                    KI18n.i18nc("@item shape of a picture", "Square")]
                            AbstractButton {
                                id: shape
                                required property int index
                                required property string modelData
                                readonly property bool selected: splash.quickShape === index
                                Layout.fillWidth: true
                                Layout.preferredHeight: splash.unit * (splash.compact ? 2.55 : 3.3)
                                text: modelData
                                hoverEnabled: true
                                Accessible.role: Accessible.RadioButton
                                Accessible.checked: selected
                                onClicked: splash.selectShape(index)
                                Keys.onReturnPressed: click()
                                background: Rectangle {
                                    radius: 7
                                    border.width: shape.visualFocus ? 2 : 1
                                    border.color: shape.visualFocus ? splash.ink : shape.selected ? splash.accent : splash.line
                                    color: shape.selected ? Qt.alpha(splash.accent, 0.10) : shape.hovered ? Qt.alpha(splash.ink, 0.09) : splash.panel
                                }
                                contentItem: RowLayout {
                                    spacing: splash.unit * 0.6
                                    Item {
                                        Layout.preferredWidth: splash.unit * 3.2
                                        Rectangle {
                                            anchors.centerIn: parent
                                            radius: 3
                                            width: splash.unit * [1.8, 0.87, 1.28][shape.index]
                                            height: splash.unit * [1.01, 1.55, 1.28][shape.index]
                                            color: "transparent"
                                            border.width: 2
                                            border.color: shape.selected ? splash.accent : Qt.alpha(splash.ink, 0.74)
                                        }
                                    }
                                    Caption {
                                        Layout.fillWidth: true
                                        text: shape.text
                                        font.weight: shape.selected ? Font.DemiBold : Font.Normal
                                    }
                                    Caption {
                                        Layout.rightMargin: splash.unit * 0.8
                                        text: ["16:9","9:16","1:1"][shape.index]
                                        opacity: 0.7
                                    }
                                }
                            }
                        }
                        Caption {
                            Layout.topMargin: splash.unit * 0.4
                            text: KI18n.i18n("Resolution")
                        }
                        ComboBox {
                            id: resolution
                            Layout.fillWidth: true
                            Layout.preferredHeight: splash.unit * 2
                            model: splash.quickShape === 0 ? splash.horizontalModel : splash.quickShape === 1 ? splash.verticalModel : splash.squareModel
                            textRole: "text"
                            valueRole: "value"
                            Component.onCompleted: currentIndex = splash.resolutions[0]
                        }
                        ActionButton {
                            id: createButton
                            enabled: !splash.setup || video.value + audio.value > 0
                            Layout.topMargin: splash.unit * 0.5
                            Layout.fillWidth: true
                            primary: true
                            text: splash.setup ? KI18n.i18n("Start Editing") : KI18n.i18n("Create Project")
                            onClicked: splash.createProject()
                        }
                        ActionButton {
                            Layout.fillWidth: true
                            visible: !splash.firstRun
                            text: splash.wizardMode ? KI18n.i18n("Back") : KI18n.i18n("More Settings…")
                            onClicked: splash.wizardMode = !splash.wizardMode
                        }
                    }
                }
                Rectangle { Layout.fillHeight: true; implicitWidth: 1; color: splash.line }
                ColumnLayout {
                    visible: !splash.setup
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: splash.unit * 0.6
                    RowLayout {
                        Layout.fillWidth: true
                        Heading { text: KI18n.i18n("Recent Projects") }
                        ActionButton {
                            text: KI18n.i18n("Open Project…")
                            onClicked: splash.openOtherFile()
                        }
                        SmallAction {
                            visible: projects.count > 0
                            text: "⋯"
                            hint: KI18n.i18n("Clear History of Recent Projects")
                            onClicked: historyMenu.popup()
                            Menu {
                                id: historyMenu
                                MenuItem {
                                    text: KI18n.i18n("Clear History of Recent Projects")
                                    onTriggered: {
                                        splash.clearHistory()
                                        projects.clear()
                                    }
                                }
                            }
                        }
                    }
                    GridView {
                        id: recent
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        model: projects
                        cellWidth: Math.floor((width - 6) / Math.max(1, Math.floor(width / (splash.unit * 10))))
                        cellHeight: Math.round(splash.unit * 7.8)
                        ScrollBar.vertical: ScrollBar {}
                        Keys.onReturnPressed: splash.openRecent(currentIndex)
                        Keys.onEnterPressed: splash.openRecent(currentIndex)
                        Caption {
                            anchors.centerIn: parent
                            width: parent.width
                            horizontalAlignment: Text.AlignHCenter
                            visible: projects.count === 0
                            text: KI18n.i18n("No recent projects")
                            opacity: 0.65
                        }
                        delegate: Item {
                            id: card
                            required property int index
                            required property string path
                            required property string name
                            required property string dateText
                            required property string thumbnail
                            width: recent.cellWidth - 8
                            height: recent.cellHeight - 8
                            Rectangle {
                                anchors.fill: parent
                                radius: 7
                                color: area.containsMouse ? Qt.alpha(splash.ink, 0.09) : splash.panel
                                border.color: recent.activeFocus && card.GridView.isCurrentItem ? splash.accent : splash.line
                            }
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 7
                                spacing: 3
                                Rectangle {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    radius: 4
                                    color: Qt.tint(colors.base, Qt.alpha(splash.accent, 0.04))
                                    clip: true
                                    Image {
                                        id: preview
                                        anchors.fill: parent
                                        fillMode: Image.PreserveAspectFit
                                        source: card.thumbnail
                                        asynchronous: true
                                    }
                                    Caption {
                                        anchors.centerIn: parent
                                        visible: preview.status !== Image.Ready
                                        text: card.name.charAt(0).toUpperCase()
                                        font.pixelSize: splash.unit * 1.65
                                        opacity: 0.52
                                    }
                                }
                                Caption {
                                    Layout.fillWidth: true
                                    text: card.name
                                    font.weight: Font.Medium
                                }
                                Caption {
                                    Layout.fillWidth: true
                                    text: card.dateText
                                    font.pixelSize: splash.unit * 0.7
                                    opacity: 0.7
                                }
                            }
                            MouseArea {
                                id: area
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                ToolTip.visible: containsMouse
                                ToolTip.delay: 700
                                ToolTip.text: card.path
                                onClicked: splash.openRecent(card.index)
                            }
                            SmallAction {
                                anchors.right: parent.right
                                anchors.top: parent.top
                                visible: area.containsMouse || hovered || (card.GridView.isCurrentItem && recent.activeFocus)
                                text: "×"
                                hint: KI18n.i18n("Remove file from list")
                                background: Rectangle { radius: 6; color: colors.window; border.color: splash.line }
                                onClicked: {
                                    splash.forgetFile(card.path)
                                    projects.remove(card.index)
                                }
                            }
                        }
                    }
                    Divider { visible: profiles.count > 0 }
                    RowLayout {
                        visible: profiles.count > 0
                        Heading { text: KI18n.i18n("New From Profile") }
                        SmallAction {
                            text: "⋯"
                            hint: KI18n.i18n("Clear History of Recent Profiles")
                            onClicked: profileMenu.popup()
                            Menu {
                                id: profileMenu
                                MenuItem {
                                    text: KI18n.i18n("Clear History of Recent Profiles")
                                    onTriggered: {
                                        splash.clearProfiles()
                                        profiles.clear()
                                    }
                                }
                            }
                        }
                    }
                    ListView {
                        id: profileList
                        visible: profiles.count > 0
                        Layout.fillWidth: true
                        Layout.preferredHeight: splash.unit * 2 * Math.min(count, splash.compact ? 1 : 2)
                        model: profiles
                        clip: true
                        ScrollBar.vertical: ScrollBar {}
                        delegate: RowLayout {
                            id: profile
                            required property int index
                            required property string profileId
                            required property string name
                            width: profileList.width - 12
                            ActionButton {
                                id: preset
                                Layout.fillWidth: true
                                contentItem: Caption { text: preset.text }
                                text: profile.name
                                ToolTip.text: profile.profileId
                                ToolTip.visible: hovered
                                ToolTip.delay: 650
                                onClicked: splash.openTemplate(profile.profileId)
                            }
                            SmallAction {
                                text: "×"
                                hint: KI18n.i18n("Remove profile from list")
                                onClicked: {
                                    splash.forgetProfile(profile.profileId)
                                    profiles.remove(profile.index)
                                }
                            }
                        }
                    }
                }
                ScrollView {
                    id: setupPane
                    visible: splash.setup
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    clip: true
                    ColumnLayout {
                        width: setupPane.availableWidth - 12
                        spacing: splash.unit
                        Heading {
                            Layout.preferredHeight: splash.unit * 2
                            text: KI18n.i18n("Project Settings")
                        }
                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: splash.unit
                            rowSpacing: splash.unit * 0.8
                            Caption { text: KI18n.i18n("Frame Rate") }
                            ComboBox {
                                id: fps
                                Layout.fillWidth: true
                                model: splash.quickShape === 0 ? splash.horizontalFpsModel : splash.verticalFpsModel
                                textRole: "text"
                                valueRole: "value"
                                Component.onCompleted: currentIndex = splash.frameRates[0]
                            }
                            Caption { text: KI18n.i18n("Video Tracks") }
                            SpinBox { id: video; value: 2; Layout.fillWidth: true }
                            Caption { text: KI18n.i18n("Audio Tracks") }
                            SpinBox { id: audio; value: 2; Layout.fillWidth: true }
                        }
                        Switch {
                            id: interlaced
                            text: KI18n.i18n("Interlaced")
                            enabled: splash.quickShape === 0 && !/^720x(480|576)x/.test(resolution.currentValue || "")
                        }
                        Divider {}
                        Switch {
                            visible: splash.firstRun
                            enabled: !splash.crashRecovery
                            text: KI18n.i18n("Always Use Dark Color Theme")
                            checked: true
                            onToggled: splash.switchPalette(checked)
                        }
                        Caption {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            opacity: 0.72
                            text: KI18n.i18n("This can always be changed later in the Settings.")
                        }
                        ActionButton {
                            text: KI18n.i18n("Check Online Documentation")
                            onClicked: splash.openLink("https://docs.kdenlive.org")
                        }
                    }
                }
            }

            Rectangle {
                visible: splash.crashRecovery && !status.text
                Layout.fillWidth: true
                Layout.preferredHeight: recovery.implicitHeight + 12
                Layout.bottomMargin: 8
                radius: 6
                color: Qt.alpha(splash.accent, 0.12)
                RowLayout {
                    id: recovery
                    anchors.fill: parent
                    anchors.margins: 6
                    Caption {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: KI18n.i18n("Verna Studio crashed on last start. Reset config and restart?")
                    }
                    ActionButton {
                        enabled: splash.actionsEnabled
                        text: KI18n.i18n("Reset")
                        onClicked: splash.resetConfig()
                    }
                }
            }
            Divider {}
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 6
                CheckBox {
                    visible: !splash.firstRun
                    checked: true
                    text: KI18n.i18n("Show on Startup")
                    onToggled: splash.showWelcome(checked)
                }
                Caption {
                    id: status
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignRight
                    color: splash.accent
                }
            }
        }
    }
}
