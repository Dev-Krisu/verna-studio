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
    property int border: 10
    readonly property int sizeUnit: Math.ceil(splashFontMetrics.height * 2)

    FontMetrics {
        id: splashFontMetrics
    }

    signal timeout()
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
    minimumWidth: splashContent.implicitWidth
    minimumHeight: splashContent.implicitHeight
    width: splashContent.implicitWidth
    height: splashContent.implicitHeight

    ListModel {
        id: myFilesModel
    }

    function updateDate(ix, date)
    {
        myFilesModel.setProperty(ix, "itemDate", date)
    }

    function updateThumb(ix, thumb)
    {
        if (ix >= 0 && ix < myFilesModel.count)
            myFilesModel.setProperty(ix, "itemThumb", thumb)
    }

    onClosing: function(close) {
      close.accepted = true
      splash.closeApp()
    }

    function hideWindow()
    {
        splash.visible = false
    }

    function fade()
    {
        fadeAnimation.start()
    }

    function enableActions()
    {
        actionsEnabled = true
    }

    function displayProgress(message)
    {
        loadingLabel.text = message
        loadingBox.visible = message.length > 0
        recentProjects.enabled = false
    }

    Component.onCompleted: {
        for (let i = 0; i < splash.fileNames.length; i++) {
            myFilesModel.append({ itemUrl: splash.urls[i], itemText:splash.fileNames[i], itemDate:'', itemThumb:''})
        }
        splash.x = Math.round((Screen.width - splash.width) / 2)
        splash.y = Math.round((Screen.height - splash.height) / 2)
        if (splash.firstRun)
            buttonNext.forceActiveFocus();
        else if (urls.length === 0) {
            tlistView.forceActiveFocus();
        } else {
            listView.forceActiveFocus();
        }
        visible = true;
    }

    SystemPalette {
        id: activePalette
    }

    Rectangle {
        id: splashContent
        anchors.fill: parent
        implicitHeight: splash.crashRecovery || splash.wasUpgraded ? splash.sizeUnit * 20 : splash.sizeUnit * 18
        implicitWidth: splash.sizeUnit * 17
        radius: 5
        border.width: 2
        border.color: "#d7566e"
        color: activePalette.window
        clip: true
        focus: true
        NumberAnimation on opacity {
            id: fadeAnimation
            running: false
            duration: 1000
            easing.type: Easing.OutCubic
            from: 1
            to: 0
        }
        Keys.enabled: splash.actionsEnabled
        Keys.onDownPressed: {
            if (listView.activeFocus) {
                if (listView.currentIndex < myFilesModel.count)
                    listView.currentIndex += 1;

            } else if (tlistView.activeFocus) {
                if (tlistView.currentIndex < splash.profileIds.length)
                    tlistView.currentIndex += 1;

            }
        }
        Keys.onUpPressed: {
            if (listView.activeFocus) {
                if (listView.currentIndex > 0)
                    listView.currentIndex -= 1;

            } else if (tlistView.activeFocus) {
                if (tlistView.currentIndex > 0)
                    tlistView.currentIndex -= 1;

            }
        }
        Keys.onReturnPressed: {
            if (listView.activeFocus) {
                if (listView.currentIndex >= 0 && listView.currentIndex < myFilesModel.count) {
                    splashContent.enabled = false
                    splash.fade()
                    splash.openFile(myFilesModel.get(listView.currentIndex).itemUrl);
                }

            } else if (tlistView.activeFocus) {
                if (tlistView.currentIndex >= 0 && tlistView.currentIndex < splash.profileIds.length)
                    splash.openTemplate(splash.profileIds[tlistView.currentIndex]);
            }
        }
        Keys.onEnterPressed: {
            if (listView.activeFocus) {
                if (listView.currentIndex >= 0 && listView.currentIndex < myFilesModel.count) {
                    splashContent.enabled = false
                    splash.fade()
                    splash.openFile(myFilesModel.get(listView.currentIndex).itemUrl);
                }

            } else if (tlistView.activeFocus) {
                if (tlistView.currentIndex >= 0 && tlistView.currentIndex < splash.profileIds.length)
                    splash.openTemplate(splash.profileIds[tlistView.currentIndex]);

            }
        }
        Keys.onEscapePressed: {
            if (splash.wizardMode && !splash.firstRun) {
                splash.wizardMode = false
            } else if (splash.firstRun) {
                splash.firstStart(profileCombo.currentValue, fpsCombo.currentValue, horizontalFrame.checked && interlacedSwitch.enabled ? interlacedSwitch.checked : false, vTracks.value, aTracks.value)
                splash.hide()
            } else {
                splash.openBlank()
            }
        }

        Shortcut {
            sequences: [StandardKey.Quit]
            context: Qt.ApplicationShortcut
            onActivated: splash.closeApp()
        }

        Shortcut {
            sequences: [StandardKey.Open]
            context: Qt.ApplicationShortcut
            enabled: !splash.firstRun
            onActivated: splash.openOtherFile()
        }

        Item {
            id: header
            height: splashContent.height / 3
            anchors.left: parent.left
            anchors.right: parent.right

            DragHandler {
                target: null
                grabPermissions: PointerHandler.CanTakeOverFromAnything
                onActiveChanged: if (active) splash.startSystemMove()
            }

            Image {
                id: background
                anchors.fill: parent
                anchors.margins: 5
                anchors.bottomMargin: 10
                source: "qrc:/pics/splash-background.webp"
                verticalAlignment: Image.AlignTop
                fillMode: Image.PreserveAspectCrop

            }
            // rounded corners for image

            Rectangle {
                anchors.fill: parent
                anchors.margins: 2
                color: "transparent"
                border.color: splashContent.color
                border.width: 4
                radius: 5
            }

            Rectangle {
                anchors.bottom: background.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 5
                anchors.rightMargin: 5
                height: 5
                color: splashContent.color
            }

        }

        Item {
            id: recentProjects
            anchors.top: header.bottom
            anchors.left: splashContent.left
            anchors.leftMargin: splash.border
            anchors.right: splashContent.right
            anchors.rightMargin: splash.border
            anchors.bottom: splashContent.bottom
            visible: !splash.firstRun && !splash.wizardMode
            RowLayout {
                id: recentListContainer
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 10
                anchors.rightMargin: 10
                spacing: 20

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: splash.sizeUnit * 7.5
                    Layout.alignment: Qt.AlignTop
                    spacing: 8

                    Label {
                        text: KI18n.i18n("New Project")
                        font.bold: true
                    }

                    Row {
                        spacing: 10

                        Column {
                            spacing: 4
                            Rectangle {
                                width: 88
                                height: 49
                                radius: 6
                                color: Qt.darker(splashContent.color, 1.2)
                                border.width: splash.quickShape === 0 ? 3 : 1
                                border.color: splash.quickShape === 0 ? activePalette.highlight : activePalette.text
                                opacity: splash.quickShape === 0 ? 1 : 0.55
                                MouseArea {
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: splash.quickShape = 0
                                }
                            }
                            Label {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: KI18n.i18nc("@item shape of a picture", "Horizontal")
                                font.bold: splash.quickShape === 0
                            }
                        }

                        Column {
                            spacing: 4
                            Rectangle {
                                width: 28
                                height: 49
                                radius: 6
                                color: Qt.darker(splashContent.color, 1.2)
                                border.width: splash.quickShape === 1 ? 3 : 1
                                border.color: splash.quickShape === 1 ? activePalette.highlight : activePalette.text
                                opacity: splash.quickShape === 1 ? 1 : 0.55
                                MouseArea {
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: splash.quickShape = 1
                                }
                            }
                            Label {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: KI18n.i18nc("@item shape of a picture", "Vertical")
                                font.bold: splash.quickShape === 1
                            }
                        }

                        Column {
                            spacing: 4
                            Rectangle {
                                width: 49
                                height: 49
                                radius: 6
                                color: Qt.darker(splashContent.color, 1.2)
                                border.width: splash.quickShape === 2 ? 3 : 1
                                border.color: splash.quickShape === 2 ? activePalette.highlight : activePalette.text
                                opacity: splash.quickShape === 2 ? 1 : 0.55
                                MouseArea {
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: splash.quickShape = 2
                                }
                            }
                            Label {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: KI18n.i18nc("@item shape of a picture", "Square")
                                font.bold: splash.quickShape === 2
                            }
                        }

                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Label {
                            text: KI18n.i18n("Resolution")
                            Layout.alignment: Qt.AlignVCenter
                        }
                        ComboBox {
                            id: quickResCombo
                            Layout.fillWidth: true
                            enabled: splash.actionsEnabled
                            model: splash.quickShape === 0 ? splash.horizontalModel : splash.quickShape === 1 ? splash.verticalModel : splash.squareModel
                            textRole: "text"
                            valueRole: "value"
                            function pickPreferred() {
                                let wanted = splash.quickShape === 0 ? "1920x1080x709x1x1x16x9" : splash.quickShape === 1 ? "1080x1920x709x1x1x9x16" : "1080x1080x709x1x1x1x1";
                                let idx = indexOfValue(wanted);
                                if (idx >= 0)
                                    currentIndex = idx;
                            }
                            onModelChanged: pickPreferred()
                            Component.onCompleted: pickPreferred()
                        }
                    }

                    Row {
                        spacing: 10
                        Button {
                            id: createProjectButton
                            text: KI18n.i18n("Create Project")
                            icon.name: "document-new"
                            enabled: splash.actionsEnabled
                            onClicked: {
                                splash.firstStart(quickResCombo.currentValue, splash.palFps ? "25" : "30", false, 2, 2);
                                splash.hide();
                            }
                            KeyNavigation.tab: openButton
                        }
                        Button {
                            id: moreSettingsButton
                            text: KI18n.i18n("More Settings…")
                            enabled: splash.actionsEnabled
                            onClicked: splash.wizardMode = true
                        }
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: childrenRect.height
                        visible: splash.profileIds.length > 0

                        Rectangle {
                            id: templateSeparator
                            anchors.top: parent.top
                            anchors.margins: 10
                            height: templatesLabel.height + 6
                            width: parent.width
                            radius: height / 4
                            color: Qt.darker(splashContent.color, 1.5)
                            Label {
                                id: templatesLabel
                                anchors.verticalCenter: parent.verticalCenter
                                leftPadding: 10
                                text: KI18n.i18n("New From Profile")
                            }
                            ToolButton {
                                id: templatesClearButton
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                icon.name: "edit-clear-history"
                                enabled: splash.actionsEnabled
                                hoverEnabled: true
                                ToolTip.text: KI18n.i18n("Clear History of Recent Profiles")
                                ToolTip.delay: 1000
                                ToolTip.visible: hovered
                                onClicked: {
                                    splash.clearProfiles()
                                    splash.profileIds = []
                                    splash.profileNames = []
                                    tlistView.model = splash.profileIds
                                }
                            }

                        }

                        ScrollView {
                            anchors.top: templateSeparator.bottom
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: 10
                            height: splash.sizeUnit * 2
                            ScrollBar.vertical.policy: ScrollBar.AsNeeded
                            clip: true

                            ListView {
                                id: tlistView

                                property int hoveredIndex: -1
                                focus: true
                                model: splash.profileIds

                                delegate: Item {
                                    id: templateItem
                                    width: parent.width
                                    height: templatesLabel.font.pixelSize * 2.2
                                    required property int index

                                    ToolTip.text: splash.profileIds[templateItem.index]
                                    ToolTip.visible: index == tlistView.hoveredIndex
                                    ToolTip.delay: Application.styleHints.mousePressAndHoldInterval
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 4
                                        color: activePalette.highlight
                                        visible: templateItem.index == tlistView.currentIndex && tlistView.activeFocus
                                        opacity: 0.5
                                    }

                                    Label {
                                        id: tlistLabel
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.left: parent.left
                                        anchors.leftMargin: 4
                                        anchors.right: parent.right
                                        anchors.rightMargin: 4
                                        leftPadding: 4
                                        text: splash.profileNames[templateItem.index]
                                        color: templatesArea.containsMouse || tlistButton.hovered ? activePalette.highlight : activePalette.text
                                        elide: Text.ElideMiddle
                                        opacity: recentProjects.enabled ? 1 : 0.5
                                    }

                                    MouseArea {
                                        id: templatesArea
                                        anchors.fill: parent

                                        hoverEnabled: true
                                        enabled: splash.actionsEnabled
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            tlistView.currentIndex = templateItem.index;
                                            tlistView.forceActiveFocus();
                                            splash.openTemplate(splash.profileIds[templateItem.index]);
                                        }
                                        onPositionChanged: {
                                            if (templateItem.index != tlistView.hoveredIndex)
                                                tlistView.hoveredIndex = templateItem.index;
                                        }
                                        onExited: {
                                            tlistView.hoveredIndex = -1;
                                        }
                                    }
                                    ToolButton {
                                        id: tlistButton
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        height: tlistLabel.height
                                        width: height
                                        enabled: splash.actionsEnabled
                                        icon.name: "list-remove"
                                        ToolTip.text: KI18n.i18n("Remove profile from list")
                                        ToolTip.delay: 1000
                                        ToolTip.visible: hovered
                                        hoverEnabled: true
                                        visible: templatesArea.containsMouse || hovered
                                        onClicked: {
                                            splash.forgetProfile(splash.profileIds[templateItem.index])
                                            splash.profileNames.splice(templateItem.index, 1)
                                            splash.profileIds.splice(templateItem.index, 1)
                                            tlistView.model = splash.profileIds
                                        }
                                    }

                                }

                            }

                        }

                    }

                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.preferredWidth: splash.sizeUnit * 7.5
                    Layout.alignment: Qt.AlignTop
                    spacing: 8

                    Button {
                        id: openButton
                        icon.name: "document-open"
                        text: KI18n.i18n("Open Project…")
                        enabled: splash.actionsEnabled
                        onClicked: splash.openOtherFile()
                    }

                    Item {
                        Layout.fillWidth: true
                        Layout.preferredHeight: childrenRect.height
                        visible: myFilesModel.count > 0

                        Rectangle {
                            id: recentSeparator
                            anchors.top: parent.top
                            anchors.margins: 10
                            height: recentLabel.height + 6
                            width: parent.width
                            radius: height / 4
                            color: Qt.darker(splashContent.color, 1.5)

                            Label {
                                id: recentLabel
                                anchors.verticalCenter: parent.verticalCenter
                                leftPadding: 10
                                text: KI18n.i18n("Recent Projects")
                            }
                            ToolButton {
                                id: clearHistoryButton
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                icon.name: "edit-clear-history"
                                hoverEnabled: true
                                ToolTip.text: KI18n.i18n("Clear History of Recent Projects")
                                ToolTip.delay: 1000
                                ToolTip.visible: hovered
                                onClicked: {
                                    splash.clearHistory()
                                    myFilesModel.clear()
                                }
                            }

                        }

                        ScrollView {
                            id: recentListView
                            anchors.top: recentSeparator.bottom
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.topMargin: 10
                            height: splash.sizeUnit * 5
                            ScrollBar.vertical.policy: ScrollBar.AsNeeded
                            clip: true

                            ListView {
                                id: listView
                                property int hoveredIndex: -1
                                property int itemHeight: splash.sizeUnit * 1.6
                                focus: true
                                model: myFilesModel
                                KeyNavigation.left: tlistView
                                KeyNavigation.tab: tlistView

                                delegate: Item {
                                    id: fileItem
                                    width: parent.width
                                    height: listView.itemHeight
                                    required property int index
                                    required property string itemUrl
                                    required property string itemText
                                    required property string itemDate
                                    required property string itemThumb

                                    ToolTip.text: itemUrl
                                    ToolTip.visible: index == listView.hoveredIndex
                                    ToolTip.delay: Application.styleHints.mousePressAndHoldInterval
                                    Rectangle {
                                        anchors.fill: parent
                                        radius: 4
                                        color: activePalette.highlight
                                        visible: fileItem.index == listView.currentIndex && listView.activeFocus
                                        opacity: 0.5
                                    }

                                    Rectangle {
                                        id: thumbBox
                                        anchors.left: parent.left
                                        anchors.leftMargin: 2
                                        anchors.verticalCenter: parent.verticalCenter
                                        width: 64
                                        height: 36
                                        radius: 4
                                        color: Qt.darker(splashContent.color, 1.4)
                                        clip: true
                                        Image {
                                            anchors.fill: parent
                                            fillMode: Image.PreserveAspectCrop
                                            source: fileItem.itemThumb
                                            visible: fileItem.itemThumb.length > 0
                                        }
                                    }

                                    Label {
                                        id: listLabel
                                        anchors.left: thumbBox.right
                                        anchors.leftMargin: 8
                                        anchors.right: parent.right
                                        anchors.rightMargin: 26
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.verticalCenterOffset: -listLabel.font.pixelSize * 0.55
                                        text: fileItem.itemText
                                        elide: Text.ElideRight
                                        color: labelArea.containsMouse || listButton.hovered ? activePalette.highlight : activePalette.text
                                        opacity: recentProjects.enabled ? 1 : 0.5
                                    }
                                    Label {
                                        id: datesLabel
                                        anchors.left: thumbBox.right
                                        anchors.leftMargin: 8
                                        anchors.right: parent.right
                                        anchors.rightMargin: 26
                                        anchors.verticalCenter: parent.verticalCenter
                                        anchors.verticalCenterOffset: listLabel.font.pixelSize * 0.55
                                        text: fileItem.itemDate
                                        elide: Text.ElideRight
                                        color: activePalette.text
                                        opacity: recentProjects.enabled ? 0.7 : 0.4
                                    }

                                    MouseArea {
                                        id: labelArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        enabled: splash.actionsEnabled
                                        cursorShape: Qt.PointingHandCursor
                                        onPositionChanged: {
                                            if (fileItem.index != listView.hoveredIndex)
                                                listView.hoveredIndex = fileItem.index;
                                        }
                                        onExited: {
                                            listView.hoveredIndex = -1;
                                        }
                                        onClicked: {
                                            splashContent.enabled = false
                                            splash.fade()
                                            splash.openFile(fileItem.itemUrl);
                                        }
                                    }

                                    ToolButton {
                                        id: listButton
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        height: width
                                        width: 22
                                        icon.name: "list-remove"
                                        enabled: splash.actionsEnabled
                                        hoverEnabled: true
                                        ToolTip.text: KI18n.i18n("Remove file from list")
                                        ToolTip.delay: 1000
                                        ToolTip.visible: hovered
                                        visible: labelArea.containsMouse || hovered
                                        onClicked: {
                                            splash.forgetFile(fileItem.itemUrl)
                                            myFilesModel.remove(fileItem.index)
                                        }
                                    }

                                }

                            }

                        }

                    }

                }

            }
            Item {
                id: buttonBar

                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: showBox.height + 8
                anchors.margins: 10

                CheckBox {
                    id: showBox

                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    checked: true
                    text: KI18n.i18n("Show on Startup")
                    onCheckStateChanged: {
                        splash.showWelcome(checked)
                    }
                }

                Label {
                    id: kdenliveid
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Verna Studio " + splash.version
                }

            }
            Item {
                // Crash recovery
                visible: splash.crashRecovery
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: buttonBar.top
                anchors.margins: 10
                height: Math.max(restartButton.height, restartLabel.height) + 10
                Rectangle {
                    anchors.fill: parent
                    color: "#22FF0000"
                    radius: 5
                }
                Label {
                    id: restartLabel
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.right: restartButton.left
                    text: KI18n.i18n("Verna Studio crashed on last start. Reset config and restart?")
                    Layout.alignment: Qt.AlignVCenter
                    wrapMode: Text.Wrap
                }
                Button {
                    id: restartButton
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    text: KI18n.i18n("Reset")
                    icon.name: "view-refresh"
                    enabled: splash.actionsEnabled
                    onClicked: splash.resetConfig()
                    KeyNavigation.tab: listView
                }
            }
            // Loading progress info
            Rectangle {
                id: loadingBox
                visible: false
                color: activePalette.highlight
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: buttonBar.top
                radius: 5
                height: loadingLabel.height + 10
                opacity: 0.5
            }
            Label {
                id: loadingLabel
                anchors.verticalCenter: loadingBox.verticalCenter
                anchors.left: loadingBox.left
                anchors.margins: 5
                wrapMode: Text.Wrap
                color: activePalette.highlightedText
            }

        }

        Item {
            id: welcome
            anchors.fill: parent
            anchors.margins: splash.border
            anchors.topMargin: header.height
            visible: splash.firstRun || splash.wizardMode

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 10
                spacing: 10

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.alignment: Qt.AlignTop
                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.StyledText
                        horizontalAlignment: Text.AlignJustify
                        text: KI18n.i18n("<h3>Welcome to Verna Studio</h3>")
                    }

                    Switch {
                        id: themeSwitch
                        enabled: !splash.crashRecovery
                        text: KI18n.i18n("Always Use Dark Color Theme")
                        checked: true
                        onCheckedChanged: {
                            splash.switchPalette(checked);
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        textFormat: Text.StyledText
                        horizontalAlignment: Text.AlignJustify
                        wrapMode: Text.WordWrap
                        text: KI18n.i18n("<b>Default Project Profile</b>")
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.minimumHeight: childrenRect.height + 2 * 14
                        radius: 5
                        color: Qt.darker(splashContent.color, 1.4)

                        RowLayout {
                            id: profileRow
                            anchors.top: parent.top
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: 14
                            spacing: 20

                            ColumnLayout {
                                Layout.fillWidth: false
                                // Layout.preferredWidth: horizontalFrame.implicitWidth

                                Rectangle {
                                    id: horizontalFrame
                                    implicitHeight: buttonNext.height * 1.4
                                    implicitWidth: horizontalFrame.implicitHeight * 16 / 9
                                    Layout.alignment: Qt.AlignHCenter
                                    radius: 5
                                    property bool checked: true
                                    property int lastIndex: -1
                                    property int lastFpsIndex: -1
                                    border.color: checked ? activePalette.highlight : horizontalArea.containsMouse ? activePalette.highlight : activePalette.text
                                    border.width: checked ? 3 : horizontalArea.containsMouse ? 2 : 1
                                    color: checked ? splashContent.color : Qt.darker(splashContent.color, 1.2)
                                    opacity: checked ? 1 : 0.5

                                    MouseArea {
                                        id: horizontalArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            if (verticalFrame.checked) {
                                                verticalFrame.lastIndex = profileCombo.currentIndex
                                                verticalFrame.lastFpsIndex = fpsCombo.currentIndex
                                            }
                                            if (squareFrame.checked) {
                                                squareFrame.lastIndex = profileCombo.currentIndex
                                                squareFrame.lastFpsIndex = fpsCombo.currentIndex
                                            }
                                            horizontalFrame.checked = true
                                            verticalFrame.checked = false
                                            squareFrame.checked = false
                                            if (horizontalFrame.lastIndex > -1) {
                                                profileCombo.currentIndex = horizontalFrame.lastIndex
                                            }
                                            if (horizontalFrame.lastFpsIndex > -1) {
                                                fpsCombo.currentIndex = horizontalFrame.lastFpsIndex
                                            }
                                        }
                                    }

                                }

                                Label {
                                    id: horizontalLabel
                                    text: KI18n.i18n("Horizontal")
                                    Layout.alignment: Qt.AlignHCenter
                                    font.bold: horizontalFrame.checked
                                }

                            }

                            ColumnLayout {
                                Layout.fillWidth: false

                                Rectangle {
                                    id: verticalFrame
                                    implicitHeight: horizontalFrame.implicitHeight
                                    implicitWidth: verticalFrame.implicitHeight * 9 / 16
                                    Layout.alignment: Qt.AlignHCenter
                                    radius: 5
                                    property bool checked: false
                                    property int lastIndex: -1
                                    property int lastFpsIndex: -1
                                    border.color: checked ? activePalette.highlight : verticalArea.containsMouse ? activePalette.highlight : activePalette.text
                                    border.width: checked ? 3 : verticalArea.containsMouse ? 2 : 1
                                    color: checked ? splashContent.color : Qt.darker(splashContent.color, 1.2)
                                    opacity: checked ? 1 : 0.5

                                    MouseArea {
                                        id: verticalArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            if (horizontalFrame.checked) {
                                                horizontalFrame.lastIndex = profileCombo.currentIndex
                                                horizontalFrame.lastFpsIndex = fpsCombo.currentIndex
                                            }
                                            if (squareFrame.checked) {
                                                squareFrame.lastIndex = profileCombo.currentIndex
                                                squareFrame.lastFpsIndex = fpsCombo.currentIndex
                                            }
                                            horizontalFrame.checked = false
                                            verticalFrame.checked = true
                                            squareFrame.checked = false
                                            if (verticalFrame.lastIndex > -1) {
                                                profileCombo.currentIndex = verticalFrame.lastIndex
                                            }
                                            if (verticalFrame.lastFpsIndex > -1) {
                                                fpsCombo.currentIndex = verticalFrame.lastFpsIndex
                                            }
                                        }
                                    }

                                }

                                Label {
                                    id: vLabel
                                    text: KI18n.i18n("Vertical")
                                    Layout.alignment: Qt.AlignHCenter
                                    font.bold: verticalFrame.checked
                                }

                            }

                            ColumnLayout {
                                Layout.fillWidth: false

                                Rectangle {
                                    id: squareFrame
                                    implicitHeight: horizontalFrame.implicitHeight
                                    implicitWidth: horizontalFrame.implicitHeight
                                    Layout.alignment: Qt.AlignHCenter
                                    radius: 5
                                    property bool checked: false
                                    property int lastIndex: -1
                                    property int lastFpsIndex: -1
                                    border.color: checked ? activePalette.highlight : squareArea.containsMouse ? activePalette.highlight : activePalette.text
                                    border.width: checked ? 3 : squareArea.containsMouse ? 2 : 1
                                    color: checked ? splashContent.color : Qt.darker(splashContent.color, 1.2)
                                    opacity: checked ? 1 : 0.5

                                    MouseArea {
                                        id: squareArea
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            if (horizontalFrame.checked) {
                                                horizontalFrame.lastIndex = profileCombo.currentIndex
                                                horizontalFrame.lastFpsIndex = fpsCombo.currentIndex
                                            }
                                            if (verticalFrame.checked) {
                                                verticalFrame.lastIndex = profileCombo.currentIndex
                                                verticalFrame.lastFpsIndex = fpsCombo.currentIndex
                                            }
                                            horizontalFrame.checked = false
                                            verticalFrame.checked = false
                                            squareFrame.checked = true
                                            if (squareFrame.lastIndex > -1) {
                                                profileCombo.currentIndex = squareFrame.lastIndex
                                            }
                                            if (squareFrame.lastFpsIndex > -1) {
                                                fpsCombo.currentIndex = squareFrame.lastFpsIndex
                                            }
                                        }
                                    }

                                }

                                Label {
                                    id: sLabel
                                    text: KI18n.i18nc("@item shape of a picture", "Square")
                                    Layout.alignment: Qt.AlignHCenter
                                    font.bold: squareFrame.checked
                                }

                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Row {
                                    spacing: 10
                                    Label {
                                        text: KI18n.i18n("Resolution")
                                        verticalAlignment: Qt.AlignVCenter
                                        Layout.alignment: Qt.AlignVCenter
                                        height: profileCombo.height
                                    }

                                    ComboBox {
                                        id: profileCombo
                                        // profile value is: width x height x colorspace x sarNum x sarDen x darNum x darDen
                                        model: horizontalFrame.checked ? splash.horizontalModel : verticalFrame.checked ? splash.verticalModel : splash.squareModel
                                        textRole: "text"
                                        valueRole: "value"
                                        property bool sdProfile: horizontalFrame.checked && (currentValue.startsWith("720x480x") || currentValue.startsWith("720x576x"))
                                        Component.onCompleted: {
                                            let index = indexOfValue("1920x1080x709x1x1x16x9");
                                            if (index >= 0) {
                                                currentIndex = index
                                            }
                                        }
                                    }

                                }

                                Row {
                                    spacing: 10

                                    Label {
                                        text: KI18n.i18n("Frame Rate")
                                        verticalAlignment: Qt.AlignVCenter
                                        Layout.alignment: Qt.AlignVCenter
                                        height: profileCombo.height
                                        enabled: fpsCombo.enabled
                                    }

                                    ComboBox {
                                        id: fpsCombo
                                        model: horizontalFrame.checked ? splash.horizontalFpsModel : splash.verticalFpsModel
                                        textRole: "text"
                                        valueRole: "value"
                                        Component.onCompleted: {
                                            let index = indexOfValue(splash.palFps ? "25" : horizontalFrame.checked ? "24000/1001" : "30");
                                            if (index >= 0) {
                                                currentIndex = index
                                            }
                                        }
                                    }

                                }

                                Row {
                                    spacing: 10
                                    Switch {
                                        id: interlacedSwitch
                                        text: KI18n.i18n("Interlaced")
                                        enabled: !profileCombo.sdProfile && horizontalFrame.checked
                                    }

                                }

                            }

                        }

                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10
                        Label {
                            text: KI18n.i18n("Video Tracks")
                            Layout.alignment: Qt.AlignVCenter
                        }
                        SpinBox {
                            id: vTracks
                            value: 2

                        }
                        Label {
                            text: KI18n.i18n("Audio Tracks")
                            Layout.alignment: Qt.AlignVCenter
                        }
                        SpinBox {
                            id: aTracks
                            value: 2
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: KI18n.i18n("This can always be changed later in the Settings.")
                        font.italic: true
                    }
                    Rectangle {
                        // Crash recovery
                        visible: splash.crashRecovery
                        Layout.fillWidth: true
                        Layout.minimumHeight: crashRecoveryLayout.implicitHeight + radius * 2

                        color: "#22FF0000"
                        radius: 5

                        RowLayout {
                            id: crashRecoveryLayout
                            anchors.fill: parent
                            anchors.leftMargin: parent.radius * 2
                            anchors.rightMargin: parent.radius * 2
                            Label {
                                id: restartWelcomeLabel
                                text: KI18n.i18n("Verna Studio crashed on last start. Reset config and restart?")
                                Layout.alignment: Qt.AlignVCenter
                                wrapMode: Text.Wrap
                            }
                            Button {
                                id: restartWelcomeButton
                                enabled: splash.actionsEnabled
                                text: KI18n.i18n("Reset")
                                icon.name: "view-refresh"
                                Layout.alignment: Qt.AlignVCenter | Qt.AlignRight
                                onClicked: splash.resetConfig()
                            }
                        }
                    }

                }

                RowLayout {
                    Button {
                        id: buttonBack
                        icon.name: "go-previous"
                        text: KI18n.i18n("Back")
                        enabled: splash.actionsEnabled
                        visible: !splash.firstRun
                        onClicked: splash.wizardMode = false
                        Layout.alignment: Qt.AlignLeft
                    }
                    Button {
                        id: buttonHelp
                        icon.name: "help-browser"
                        text: KI18n.i18n("Check Online Documentation")
                        enabled: splash.actionsEnabled
                        Layout.alignment: Qt.AlignLeft
                        onClicked: splash.openLink("https://docs.kdenlive.org?utm_campaign=kdenlive_inapp&utm_term=splash_documentation&utm_content=" + splash.version)
                    }

                    Button {
                        id: buttonNext
                        icon.name: "go-next"
                        text: KI18n.i18n("Start Editing")
                        enabled: splash.actionsEnabled
                        onClicked: {
                            splash.firstStart(profileCombo.currentValue, fpsCombo.currentValue, horizontalFrame.checked && interlacedSwitch.enabled ? interlacedSwitch.checked : false, vTracks.value, aTracks.value)
                            splash.hide()
                        }
                        Layout.alignment: Qt.AlignRight
                    }

                }
            }

        }

        Button {
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.topMargin: 8
            anchors.rightMargin: 8
            icon.name: "window-close"
            enabled: splash.actionsEnabled
            onClicked: splash.closeApp()
            opacity: 0.6
        }

    }

}
