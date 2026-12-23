/*
    SPDX-FileCopyrightText: 2013-2016 Meltytech LLC
    SPDX-FileCopyrightText: 2013-2016 Dan Dennedy <dan@dennedy.org>

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

pragma ComponentBehavior: Bound

import QtQuick 2.15
import QtQuick.Controls 2.15

import org.kde.ki18n

import org.kde.kdenlive as K


Item {
    id: trackHeadRoot
    required property K.TimelineController timeline
    required property K.TimelineItemModel controller
    required property string trackName
    required property string effectNames
    required property bool isStackEnabled
    required property bool isDisabled
    required property bool collapsed
    required property int isComposite
    required property bool isLocked
    required property bool isActive
    required property bool isAudio
    required property bool showAudioRecord
    required property bool current
    required property int trackId
    required property string trackTag
    required property int thumbsFormat
    required property int collapsedHeight
    required property int trackTagWidth
    // Same background as the track, and same space around it
    required property color backgroundColor
    required property int inset
    readonly property int resizeInProgress: trimInMouseArea.pressed
    readonly property int rowHeight: collapsedHeight - 2 * inset
    // The buttons are below the name if there is enough room, beside it otherwise
    readonly property bool twoRows: !showAudioRecord && height >= 2 * rowHeight + 2 * inset

    signal showHeaderMenu()
    signal showTargetMenu(int ix)
    signal autofitTrackHeight()
    signal handBackFocus()

    SystemPalette { id: activePalette }

    // A letter in a small rounded square, coloured when active
    component LetterButton: Rectangle {
        id: letterButton
        required property string letter
        required property string description
        required property bool active
        required property color activeColor
        signal clicked(int modifiers)
        signal hoverChanged(bool hovered)
        width: Math.round(height * 0.95)
        height: trackHeadRoot.rowHeight - 6
        radius: 4
        color: active ? activeColor : Qt.rgba(activePalette.windowText.r, activePalette.windowText.g, activePalette.windowText.b, letterArea.containsMouse ? 0.2 : 0.09)
        Label {
            anchors.centerIn: parent
            text: letterButton.letter
            font: K.UiUtils.smallestReadableFont
            color: letterButton.active ? "#141414" : activePalette.windowText
        }
        MouseArea {
            id: letterArea
            anchors.fill: parent
            hoverEnabled: true
            onClicked: mouse => letterButton.clicked(mouse.modifiers)
            onContainsMouseChanged: letterButton.hoverChanged(containsMouse)
        }
        ToolTip {
            delay: 700
            visible: letterArea.containsMouse
            font: K.UiUtils.smallestReadableFont
            text: letterButton.description
        }
    }

    function editName() {
        nameEdit.visible = true
        nameEdit.forceActiveFocus()
        nameEdit.selectAll()
    }

    function animateLock() {
        flashLock.restart();
    }

    onShowAudioRecordChanged: {
        if (showAudioRecord && trackHeadRoot.height < 2 * trackHeadRoot.collapsedHeight + Math.ceil(K.UiUtils.baseSizeMedium/3)) {
            // Ensure trackheight is large enough to have the vu-meter visible
            timeline.adjustTrackHeight(trackHeadRoot.trackId, 2 * trackHeadRoot.collapsedHeight + Math.ceil(K.UiUtils.baseSizeMedium/3))
        }
    }

    clip: true

    Rectangle {
        anchors.fill: parent
        anchors.topMargin: trackHeadRoot.inset
        anchors.bottomMargin: trackHeadRoot.inset
        color: trackHeadRoot.showAudioRecord ? Qt.tint(trackHeadRoot.backgroundColor, Qt.rgba(1, 0, 0, 0.16)) : trackHeadRoot.backgroundColor
    }

    MouseArea {
        id: headerMouseArea
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: mouse => {
            trackHeadRoot.timeline.activeTrack = trackHeadRoot.trackId
            if (mouse.button === Qt.RightButton) {
                trackHeadRoot.showHeaderMenu()
            }
        }
        onClicked: mouse => {
            parent.forceActiveFocus()
            nameEdit.visible = false
            if (mouse.button === Qt.LeftButton) {
                trackHeadRoot.timeline.showTrackAsset(trackHeadRoot.trackId)
            }
        }
        onDoubleClicked: mouse => {
            if (mouse.button === Qt.LeftButton && mouse.y < trackHeadRoot.collapsedHeight) {
                trackHeadRoot.editName()
            }
        }
    }

    Item {
        // The strip marks the tracks that receive the inserted clips
        id: trackTarget
        readonly property bool hasSource: trackHeadRoot.isAudio ? trackHeadRoot.timeline.hasAudioTarget > 0 : trackHeadRoot.timeline.hasVideoTarget
        readonly property bool isTarget: trackHeadRoot.isAudio ? trackHeadRoot.timeline.audioTarget.indexOf(trackHeadRoot.trackId) > -1
                                                               : trackHeadRoot.trackId === trackHeadRoot.timeline.videoTarget
        readonly property bool wasTarget: trackHeadRoot.isAudio ? trackHeadRoot.timeline.lastAudioTarget.indexOf(trackHeadRoot.trackId) > -1
                                                                : trackHeadRoot.trackId === trackHeadRoot.timeline.lastVideoTarget
        width: 12
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.topMargin: trackHeadRoot.inset
        anchors.bottomMargin: trackHeadRoot.inset

        Rectangle {
            width: 4
            height: parent.height
            color: trackHeadRoot.timeline.targetColor
            opacity: trackTarget.hasSource && trackTarget.isTarget ? 1 : (targetArea.containsMouse ? 0.6 : (trackTarget.wasTarget ? 0.3 : 0))
            Behavior on opacity { NumberAnimation { duration: 150 } }
        }

        MouseArea {
            id: targetArea
            anchors.fill: parent
            hoverEnabled: true
            enabled: trackTarget.hasSource
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            cursorShape: Qt.PointingHandCursor
            onClicked: mouse => {
                if (mouse.button == Qt.RightButton) {
                    if (trackHeadRoot.isAudio) {
                        trackHeadRoot.showTargetMenu(trackHeadRoot.trackId)
                    } else {
                        trackHeadRoot.showHeaderMenu()
                    }
                } else if (trackHeadRoot.isAudio) {
                    trackHeadRoot.timeline.switchAudioTarget(trackHeadRoot.trackId);
                } else if (trackHeadRoot.trackId === trackHeadRoot.timeline.videoTarget) {
                    trackHeadRoot.timeline.videoTarget = -1;
                } else {
                    trackHeadRoot.timeline.videoTarget = trackHeadRoot.trackId;
                }
            }
        }
        ToolTip {
            delay: 700
            visible: targetArea.containsMouse
            font: K.UiUtils.smallestReadableFont
            text: KI18n.i18n("Click to toggle track as target. Target tracks will receive the inserted clips")
        }
    }

    Item {
        id: trackHeadColumn
        anchors.fill: parent
        anchors.leftMargin: trackTarget.width
        anchors.rightMargin: 6
        anchors.topMargin: trackHeadRoot.inset
        anchors.bottomMargin: trackHeadRoot.inset
        // Center both rows when the track is high, and a single row on a low track
        readonly property int firstRow: trackHeadRoot.showAudioRecord ? 0 : trackHeadRoot.twoRows ? Math.min(6, Math.floor((height - 2 * trackHeadRoot.rowHeight) / 2))
                                                                                                  : Math.max(0, Math.floor((height - trackHeadRoot.rowHeight) / 2))

        Label {
            id: trackLed
            anchors.left: parent.left
            y: trackHeadColumn.firstRow + 3
            width: trackHeadRoot.trackTagWidth
            height: trackHeadRoot.rowHeight - 6
            font: K.UiUtils.smallestReadableFont
            text: trackHeadRoot.trackTag
            color: trackHeadRoot.isActive ? activePalette.windowText : Qt.rgba(activePalette.windowText.r, activePalette.windowText.g, activePalette.windowText.b, 0.5)
            background: Rectangle {
                color: Qt.rgba(activePalette.windowText.r, activePalette.windowText.g, activePalette.windowText.b, trackHeadRoot.isActive ? 0.16 : 0)
                radius: 4
            }
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            MouseArea {
                id: tagMouseArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    trackHeadRoot.timeline.switchTrackActive(trackHeadRoot.trackId)
                }
            }
            ToolTip {
                delay: 700
                visible: tagMouseArea.containsMouse
                font: K.UiUtils.smallestReadableFont
                text: KI18n.i18n("Click to make track active/inactive. Active tracks will react to editing operations")
            }
        }

        Label {
            id: nameLabel
            anchors.left: trackLed.right
            anchors.leftMargin: 6
            anchors.right: trackHeadRoot.twoRows ? expandButton.left : buttonsRow.left
            anchors.rightMargin: 2
            y: trackHeadColumn.firstRow
            height: trackHeadRoot.rowHeight
            visible: width > K.UiUtils.baseSizeMedium && !nameEdit.visible
            text: K.KdenliveSettings.uiDebugMode ? trackHeadRoot.trackId
                                                 : (trackHeadRoot.trackName !== '' ? trackHeadRoot.trackName : (trackHeadRoot.isAudio ? KI18n.i18n("Audio") : KI18n.i18n("Video")))
            elide: Text.ElideRight
            font: K.UiUtils.smallestReadableFont
            color: activePalette.windowText
            opacity: trackHeadRoot.trackName !== '' || trackHeadRoot.current ? 1 : 0.65
            verticalAlignment: Text.AlignVCenter
        }

        TextField {
            id: nameEdit
            visible: false
            z: 2
            anchors.left: trackLed.right
            anchors.leftMargin: 2
            anchors.right: parent.right
            y: trackHeadColumn.firstRow
            height: trackHeadRoot.rowHeight
            topPadding: 0
            bottomPadding: 0
            text: trackHeadRoot.trackName
            placeholderText: KI18n.i18n("Edit track name")
            font: K.UiUtils.smallestReadableFont
            color: activePalette.text
            background: Rectangle {
                radius: 4
                color: activePalette.window
                border.color: activePalette.highlight
            }
            onEditingFinished: {
                if (!visible) {
                    return
                }
                visible = false
                trackHeadRoot.controller.setTrackName(trackHeadRoot.trackId, text)
                trackHeadRoot.handBackFocus()
            }
        }

        ToolButton {
            id: expandButton
            anchors.right: parent.right
            y: trackHeadColumn.firstRow
            width: trackHeadRoot.rowHeight
            height: trackHeadRoot.rowHeight
            focusPolicy: Qt.NoFocus
            property int modifier: 0
            icon.name: trackHeadRoot.collapsed ? "go-next" : "go-down"
            // Always in view on a collapsed track, where it is the only way to notice the hidden buttons
            opacity: trackHeadRoot.collapsed || hovered || headerMouseArea.containsMouse ? 1 : 0
            onClicked: {
                if (modifier & Qt.ShiftModifier) {
                    // Collapse / expand all tracks
                    trackHeadRoot.timeline.collapseAllTrackHeight(trackHeadRoot.trackId, !trackHeadRoot.collapsed, trackHeadRoot.collapsedHeight)
                } else {
                    if (trackHeadRoot.collapsed) {
                        const newHeight = Math.max(trackHeadRoot.collapsedHeight * 1.5, trackHeadRoot.controller.getTrackProperty(trackHeadRoot.trackId, "kdenlive:trackheight"))
                        trackHeadRoot.controller.setTrackProperty(trackHeadRoot.trackId, "kdenlive:trackheight", newHeight)
                        trackHeadRoot.controller.setTrackProperty(trackHeadRoot.trackId, "kdenlive:collapsed", "0")
                    } else {
                        trackHeadRoot.controller.setTrackProperty(trackHeadRoot.trackId, "kdenlive:collapsed", trackHeadRoot.collapsedHeight)
                    }
                }
                if (trackHeadRoot.timeline.autotrackHeight) {
                    trackHeadRoot.autofitTrackHeight()
                }
            }
            MouseArea {
                // Used to pass modifier state to expand button
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton
                hoverEnabled: true
                onPressed: mouse => {
                    expandButton.modifier = mouse.modifiers
                    mouse.accepted = false
                }
                onEntered: {
                    trackHeadRoot.timeline.showKeyBinding(KI18n.i18n("<b>Shift</b> to collapse/expand all tracks of the same type (audio/video)"))
                }
                onExited: {
                    trackHeadRoot.timeline.showKeyBinding()
                }
            }
            ToolTip {
                delay: 700
                visible: expandButton.hovered
                font: K.UiUtils.smallestReadableFont
                text: trackHeadRoot.collapsed ? KI18n.i18n("Expand") : KI18n.i18n("Minimize")
            }
        }

        Row {
            id: buttonsRow
            x: trackHeadRoot.twoRows ? 0 : expandButton.x - width
            y: trackHeadRoot.twoRows ? trackHeadColumn.firstRow + trackHeadRoot.rowHeight : trackHeadColumn.firstRow
            height: trackHeadRoot.rowHeight
            spacing: 3

            LetterButton {
                id: muteButton
                visible: trackHeadRoot.isAudio
                anchors.verticalCenter: parent.verticalCenter
                letter: KI18n.i18nc("@action:button one letter, mute an audio track", "M")
                description: trackHeadRoot.isDisabled ? KI18n.i18n("Unmute") : KI18n.i18n("Mute")
                active: trackHeadRoot.isDisabled
                activeColor: "#e0685c"
                onClicked: modifiers => trackHeadRoot.timeline.hideTrack(trackHeadRoot.trackId, trackHeadRoot.isDisabled, modifiers & Qt.ShiftModifier)
                onHoverChanged: hovered => trackHeadRoot.timeline.showKeyBinding(hovered ? KI18n.i18n("<b>Shift</b> to show/hide all tracks of the same type (audio/video)") : "")
            }
            LetterButton {
                id: soloButton
                visible: trackHeadRoot.isAudio
                anchors.verticalCenter: parent.verticalCenter
                letter: KI18n.i18nc("@action:button one letter, listen to this audio track only", "S")
                description: KI18n.i18n("Solo mode")
                active: trackHeadRoot.timeline.soloTracks.indexOf(trackHeadRoot.trackId) > -1
                activeColor: activePalette.highlight
                onClicked: trackHeadRoot.timeline.switchSolo(trackHeadRoot.trackId)
            }
            ToolButton {
                id: hideButton
                property int modifier: 0
                visible: !trackHeadRoot.isAudio
                focusPolicy: Qt.NoFocus
                icon.name: trackHeadRoot.isDisabled ? "kdenlive-hide-video" : "kdenlive-show-video"
                width: trackHeadRoot.rowHeight
                height: trackHeadRoot.rowHeight
                onClicked: trackHeadRoot.timeline.hideTrack(trackHeadRoot.trackId, trackHeadRoot.isDisabled, modifier & Qt.ShiftModifier)
                MouseArea {
                    // Used to pass modifier state to the button
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton
                    hoverEnabled: true
                    onPressed: mouse => {
                        hideButton.modifier = mouse.modifiers
                        mouse.accepted = false
                    }
                    onEntered: {
                        trackHeadRoot.timeline.showKeyBinding(KI18n.i18n("<b>Shift</b> to show/hide all tracks of the same type (audio/video)"))
                    }
                    onExited: {
                        trackHeadRoot.timeline.showKeyBinding()
                    }
                }
                ToolTip {
                    delay: 700
                    visible: hideButton.hovered
                    font: K.UiUtils.smallestReadableFont
                    text: trackHeadRoot.isDisabled ? KI18n.i18n("Show") : KI18n.i18n("Hide")
                }
            }
            ToolButton {
                id: lockButton
                width: trackHeadRoot.rowHeight
                height: trackHeadRoot.rowHeight
                focusPolicy: Qt.NoFocus
                icon.name: trackHeadRoot.isLocked ? "lock" : "unlock"
                opacity: trackHeadRoot.isLocked || hovered ? 1 : 0.6
                onClicked: trackHeadRoot.controller.setTrackLockedState(trackHeadRoot.trackId, !trackHeadRoot.isLocked)
                ToolTip {
                    delay: 700
                    visible: lockButton.hovered
                    font: K.UiUtils.smallestReadableFont
                    text: trackHeadRoot.isLocked ? KI18n.i18n("Unlock track") : KI18n.i18n("Lock track")
                }
                SequentialAnimation {
                    id: flashLock
                    loops: 3
                    ScaleAnimator {target: lockButton; from: 1; to: 1.2; duration: 120}
                    ScaleAnimator {target: lockButton; from: 1.6; to: 1; duration: 120}
                }
            }
            ToolButton {
                // Only for tracks with effects
                id: effectButton
                visible: trackHeadRoot.effectNames !== ''
                focusPolicy: Qt.NoFocus
                icon.name: "tools-wizard"
                opacity: trackHeadRoot.isStackEnabled ? 1 : 0.5
                onClicked: {
                    trackHeadRoot.timeline.showTrackAsset(trackHeadRoot.trackId)
                    trackHeadRoot.controller.setTrackStackEnabled(trackHeadRoot.trackId, !trackHeadRoot.isStackEnabled)
                }
                width: trackHeadRoot.rowHeight
                height: trackHeadRoot.rowHeight
                ToolTip {
                    delay: 700
                    visible: effectButton.hovered
                    font: K.UiUtils.smallestReadableFont
                    text: trackHeadRoot.isStackEnabled ? KI18n.i18n("Disable track effects") : KI18n.i18n("Enable track effects")
                }
            }
            ToolButton {
                // Choose the audio stream that goes to this track
                id: streamButton
                visible: trackHeadRoot.isAudio && trackHeadRoot.twoRows && trackTarget.hasSource && trackHeadRoot.timeline.clipTargets > 1
                focusPolicy: Qt.NoFocus
                width: trackHeadRoot.rowHeight
                height: trackHeadRoot.rowHeight
                icon.name: "go-down"
                onClicked: trackHeadRoot.showTargetMenu(trackHeadRoot.trackId)
                ToolTip {
                    delay: 700
                    visible: streamButton.hovered
                    font: K.UiUtils.smallestReadableFont
                    text: K.Core.actionText("switch_target_stream")
                }
            }
        }

        Item {
            id: volumeSlider
            // Position on the scale of the mixer, where 0.6 leaves the volume unchanged
            readonly property real neutral: 0.6
            property real volume: neutral
            visible: trackHeadRoot.isAudio && trackHeadRoot.twoRows && width > 2 * K.UiUtils.baseSizeMedium
            anchors.left: buttonsRow.right
            anchors.leftMargin: 6
            anchors.right: parent.right
            anchors.rightMargin: 2
            anchors.verticalCenter: buttonsRow.verticalCenter
            height: trackHeadRoot.rowHeight

            function refresh() {
                if (trackHeadRoot.isAudio) {
                    volume = trackHeadRoot.timeline.trackVolume(trackHeadRoot.trackId)
                }
            }

            function change(newVolume) {
                trackHeadRoot.timeline.setTrackVolume(trackHeadRoot.trackId, Math.max(0, Math.min(1, newVolume)))
            }

            Component.onCompleted: refresh()
            Connections {
                target: trackHeadRoot.timeline
                function onTrackVolumeChanged(trackId) {
                    if (trackId === trackHeadRoot.trackId) {
                        volumeSlider.refresh()
                    }
                }
            }

            Rectangle {
                id: groove
                anchors.verticalCenter: parent.verticalCenter
                x: 5
                width: parent.width - 10
                height: 3
                radius: 1.5
                color: Qt.rgba(activePalette.windowText.r, activePalette.windowText.g, activePalette.windowText.b, 0.18)
                Rectangle {
                    width: groove.width * volumeSlider.volume
                    height: parent.height
                    radius: parent.radius
                    color: Qt.rgba(activePalette.windowText.r, activePalette.windowText.g, activePalette.windowText.b, 0.55)
                }
                Rectangle {
                    // Unchanged volume
                    x: Math.round(groove.width * volumeSlider.neutral)
                    anchors.verticalCenter: parent.verticalCenter
                    width: 1
                    height: 9
                    color: Qt.rgba(activePalette.windowText.r, activePalette.windowText.g, activePalette.windowText.b, 0.35)
                }
                Rectangle {
                    x: Math.round(groove.width * volumeSlider.volume - width / 2)
                    anchors.verticalCenter: parent.verticalCenter
                    width: 10
                    height: 10
                    radius: 5
                    color: volumeArea.pressed ? activePalette.highlight : activePalette.windowText
                }
            }
            MouseArea {
                id: volumeArea
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                function moveTo(x) {
                    const newVolume = (x - groove.x) / groove.width
                    // Easy to put back in place
                    volumeSlider.change(Math.abs(newVolume - volumeSlider.neutral) < 0.03 ? volumeSlider.neutral : newVolume)
                }
                onPressed: mouse => moveTo(mouse.x)
                onPositionChanged: mouse => {
                    if (pressed) {
                        moveTo(mouse.x)
                    }
                }
                onDoubleClicked: volumeSlider.change(volumeSlider.neutral)
                onWheel: wheel => volumeSlider.change(volumeSlider.volume + (wheel.angleDelta.y > 0 ? 0.02 : -0.02))
                ToolTip {
                    delay: 700
                    visible: volumeArea.containsMouse && !volumeArea.pressed
                    font: K.UiUtils.smallestReadableFont
                    text: KI18n.i18n("Track volume. Double click to reset")
                }
            }
        }

        Item {
            id: recLayout
            y: trackHeadRoot.collapsedHeight + 4
            anchors.left: trackHeadColumn.left
            anchors.right: trackHeadColumn.right
            anchors.margins: 2
            height: trackHeadRoot.showAudioRecord ? trackHeadRoot.collapsedHeight - 4 : 0
            Loader {
                id: audioVuMeter
                asynchronous: true
                anchors.fill: parent
                visible: trackHeadRoot.showAudioRecord && (trackHeadRoot.height >= 2 * trackHeadRoot.collapsedHeight + Math.ceil(K.UiUtils.baseSizeMedium/3))
                active: trackHeadRoot.isAudio && trackHeadRoot.showAudioRecord
                sourceComponent: AudioRecordingControls {
                    trackId: trackHeadRoot.trackId
                    timeline: trackHeadRoot.timeline
                    audiorec: K.Core.audioCapture
                    isLocked: trackHeadRoot.isLocked
                }
            }
        }
    }
    Rectangle {
            id: resizer
            height: Math.round(K.UiUtils.baseSizeMedium/3)
            color: activePalette.highlight
            opacity: 0
            Drag.active: trimInMouseArea.drag.active
            Drag.proposedAction: Qt.MoveAction
            width: trackHeadRoot.width
            y: trackHeadRoot.height - height

            MouseArea {
                id: trimInMouseArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.SizeVerCursor
                drag.target: parent
                drag.axis: Drag.YAxis
                drag.minimumY: trackHeadRoot.collapsedHeight - resizer.height
                property double startY
                property double originalY
                drag.smoothed: false
                property bool dragStarted: false

                onPressed: {
                    dragStarted = false
                    startY = mapToItem(null, x, y).y
                    originalY = trackHeadRoot.height // reusing originalX to accumulate delta for bubble help
                }
                onReleased: mouse => {
                    if (!trimInMouseArea.containsMouse) {
                        parent.opacity = 0
                    }
                    if (mouse.modifiers & Qt.ShiftModifier && dragStarted) {
                        trackHeadRoot.timeline.adjustAllTrackHeight(trackHeadRoot.trackId, trackHeadRoot.height)
                    }
                }
                onEntered: parent.opacity = 0.3
                onExited: parent.opacity = 0
                onDoubleClicked: mouse => {
                    trackHeadRoot.timeline.defaultTrackHeight(mouse.modifiers & Qt.ShiftModifier ? -1 : trackHeadRoot.trackId)
                }
                onPositionChanged: mouse=> {
                    if (mouse.buttons === Qt.LeftButton) {
                        parent.opacity = 0.5
                        if (!dragStarted && Math.abs(mapToItem(null, x, y).y - startY) > 2) {
                            dragStarted = true
                        }
                        let newHeight = Math.round(originalY + (mapToItem(null, x, y).y - startY))
                        newHeight =  Math.max(trackHeadRoot.collapsedHeight, newHeight)
                        if (newHeight == trackHeadRoot.collapsedHeight) {
                            trackHeadRoot.controller.setTrackProperty(trackHeadRoot.trackId, "kdenlive:collapsed", trackHeadRoot.collapsedHeight)
                        } else {
                            trackHeadRoot.controller.setTrackProperty(trackHeadRoot.trackId, "kdenlive:trackheight", newHeight)
                            trackHeadRoot.controller.setTrackProperty(trackHeadRoot.trackId, "kdenlive:collapsed", "0")
                        }
                    }
                }
            }
        }
    DropArea { //Drop area for tracks
        anchors.fill: trackHeadRoot
        anchors.bottomMargin: resizer.height
        keys: ['kdenlive/effect']
        property string dropData
        property string dropSource
        onEntered: drag => {
            dropData = drag.getDataAsString('kdenlive/effect')
            dropSource = drag.getDataAsString('kdenlive/effectsource')
            drag.acceptProposedAction()
        }
        onDropped: drag => {
            console.log("Add effect: ", dropData)
            if (dropSource == '') {
                // drop from effects list
                trackHeadRoot.controller.addTrackEffect(trackHeadRoot.trackId, dropData);
            } else {
                trackHeadRoot.controller.copyTrackEffect(trackHeadRoot.trackId, dropSource);
            }
            drag.acceptProposedAction()
        }
    }
}

