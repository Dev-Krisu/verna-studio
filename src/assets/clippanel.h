/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "clipselection.h"

#include <QWidget>
#include <map>

class ClipFrame;
class DragValue;
class Monitor;
class QFormLayout;
class QHBoxLayout;
class QLabel;
class QToolButton;
class QVBoxLayout;
class TitlePanel;

/** @class ClipPanel
    @brief The basic settings of the selected clips: picture, sound and speed.
 */
class ClipPanel : public QWidget
{
    Q_OBJECT

public:
    explicit ClipPanel(QWidget *parent = nullptr);

    void setMonitor(Monitor *monitor);
    ClipSelection *selection() const;
    /** @brief The frame around the picture in the monitor. It can be used while the panel is hidden. */
    ClipFrame *frame() const;

    /** @brief The text of the selected titles. */
    TitlePanel *title() const;

    /** @brief Add or remove a keyframe at the playhead, for the picture if there is one. */
    void toggleKeyframe();
    /** @brief Move the playhead to the next or previous keyframe. */
    void seekToKeyframe(bool next);

public Q_SLOTS:
    /** @brief Show the current values. */
    void refresh();

Q_SIGNALS:
    void effectDropped(const QString &effectId);

protected:
    void showEvent(QShowEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    using Setting = ClipSelection::Setting;
    using Section = ClipSelection::Section;

    struct KeyframeButtons
    {
        QToolButton *previous;
        QToolButton *toggle;
        QToolButton *next;
        QToolButton *reset;
        bool onKeyframe{false};
    };

    ClipSelection *m_selection;
    ClipFrame *m_frame;
    Monitor *m_monitor{nullptr};
    QLabel *m_severalClips;
    TitlePanel *m_title;
    QWidget *m_picture;
    QWidget *m_sound;
    QWidget *m_speed;
    std::map<Setting, DragValue *> m_fields;
    std::map<Section, KeyframeButtons> m_keyframeButtons;
    std::map<Qt::Orientation, QToolButton *> m_flipButtons;
    /** @brief The field that the user is dragging, it must not be updated in the meantime. */
    DragValue *m_draggedField{nullptr};
    /** @brief The clips of the last refresh. */
    QList<int> m_shownClips;
    /** @brief Other clips were selected, so also update a field that is being edited. */
    bool m_showAllValues{false};

    /** @brief A part of the panel with a title. Buttons can be added to the header. */
    QWidget *addPart(QVBoxLayout *layout, const QString &title, QFormLayout *&form, QHBoxLayout *&header);
    void addKeyframeButtons(QHBoxLayout *header, Section section);
    DragValue *createField(QWidget *parent, Setting setting, const QString &label, double defaultValue, int decimals, double minimum, double maximum,
                           const QString &suffix, bool slider);
    /** @brief Short fields with a label, two of them in a row. */
    static QWidget *joinFields(QWidget *parent, const QList<DragValue *> &fields);
    /** @brief Make the labels and numbers of all parts equally wide. */
    void alignParts();
    void refreshSection(Section section, QWidget *part, bool positionOnly = false);
    void showValue(Setting setting, double value);
    Section keyframeSection() const;
};
