/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "shortcutsets.h"

#include <KActionCollection>
#include <KLocalizedString>

#include <QAction>
#include <QHash>
#include <QKeySequence>
#include <QSet>
#include <QStringList>

namespace {
using Keys = QHash<QString, QList<QKeySequence>>;

Keys keysOf(int set)
{
    const auto key = [](const char *text) { return QKeySequence(QString::fromLatin1(text), QKeySequence::PortableText); };
    switch (set) {
    case ShortcutSets::CapCut:
        return {
            {QStringLiteral("select_tool"), {key("A")}},
            {QStringLiteral("razor_tool"), {key("B")}},
            {QStringLiteral("cut_timeline_clip"), {key("Ctrl+B")}},
            {QStringLiteral("cut_timeline_all_clips"), {key("Ctrl+Shift+B")}},
            {QStringLiteral("resize_timeline_clip_start"), {key("Q")}},
            {QStringLiteral("resize_timeline_clip_end"), {key("W")}},
            {QStringLiteral("delete_selected_item"), {key("Del"), key("Backspace")}},
            {QStringLiteral("extract_clip"), {key("Ctrl+Shift+D"), key("Shift+Del")}},
            {QStringLiteral("magnetic_timeline"), {key("P")}},
            {QStringLiteral("snap"), {key("N")}},
            {QStringLiteral("zoom_fit"), {key("Shift+Z")}},
        };
    case ShortcutSets::DaVinciResolve:
        return {
            {QStringLiteral("select_tool"), {key("A")}},
            {QStringLiteral("razor_tool"), {key("B")}},
            {QStringLiteral("ripple_tool"), {key("T")}},
            {QStringLiteral("cut_timeline_clip"), {key("Ctrl+\\")}},
            {QStringLiteral("cut_timeline_all_clips"), {key("Ctrl+B")}},
            {QStringLiteral("resize_timeline_clip_start"), {key("Shift+[")}},
            {QStringLiteral("resize_timeline_clip_end"), {key("Shift+]")}},
            {QStringLiteral("delete_selected_item"), {key("Del"), key("Backspace")}},
            {QStringLiteral("extract_clip"), {key("Shift+Del"), key("Shift+Backspace")}},
            {QStringLiteral("snap"), {key("N")}},
            {QStringLiteral("zoom_fit"), {key("Shift+Z")}},
        };
    default:
        return {};
    }
}

QSet<QKeySequence> usedKeys(const Keys &keys)
{
    QSet<QKeySequence> used;
    for (const QList<QKeySequence> &shortcuts : keys) {
        used.unite(QSet<QKeySequence>(shortcuts.begin(), shortcuts.end()));
    }
    return used;
}
} // namespace

void ShortcutSets::apply(KActionCollection *collection, int set)
{
    const Keys keys = keysOf(set);
    QSet<QString> names;
    // All that a set can take from other actions
    QSet<QKeySequence> disputed;
    for (int other : {CapCut, DaVinciResolve}) {
        const Keys otherKeys = keysOf(other);
        for (auto it = otherKeys.cbegin(); it != otherKeys.cend(); ++it) {
            names.insert(it.key());
        }
        disputed.unite(usedKeys(otherKeys));
    }

    QList<QAction *> others;
    QSet<QKeySequence> taken;
    const QList<QAction *> actions = collection->actions();
    for (QAction *action : actions) {
        if (!KActionCollection::isShortcutsConfigurable(action)) {
            continue;
        }
        if (names.contains(action->objectName())) {
            action->setShortcuts(keys.value(action->objectName(), KActionCollection::defaultShortcuts(action)));
            const QList<QKeySequence> shortcuts = action->shortcuts();
            taken.unite(QSet<QKeySequence>(shortcuts.begin(), shortcuts.end()));
        } else {
            others << action;
        }
    }

    // A key does only one thing
    for (QAction *action : std::as_const(others)) {
        QList<QKeySequence> shortcuts = action->shortcuts();
        const auto removed = shortcuts.removeIf([&taken](const QKeySequence &shortcut) { return taken.contains(shortcut); });
        if (removed > 0) {
            action->setShortcuts(shortcuts);
        }
        for (const QKeySequence &shortcut : std::as_const(shortcuts)) {
            taken.insert(shortcut);
        }
    }
    // Give back what the previous set had taken
    for (QAction *action : std::as_const(others)) {
        QList<QKeySequence> shortcuts = action->shortcuts();
        const QList<QKeySequence> usual = KActionCollection::defaultShortcuts(action);
        bool changed = false;
        for (const QKeySequence &shortcut : usual) {
            if (disputed.contains(shortcut) && !taken.contains(shortcut)) {
                shortcuts << shortcut;
                taken.insert(shortcut);
                changed = true;
            }
        }
        if (changed) {
            action->setShortcuts(shortcuts);
        }
    }
    collection->writeSettings();
}

QString ShortcutSets::summary(const KActionCollection *collection, int set)
{
    const Keys keys = keysOf(set);
    const auto text = [&](const QString &name) {
        QAction *action = collection->action(name);
        const QList<QKeySequence> shortcuts = keys.value(name, action ? KActionCollection::defaultShortcuts(action) : QList<QKeySequence>());
        return shortcuts.isEmpty() ? i18nc("@info no keyboard shortcut", "none") : shortcuts.constFirst().toString(QKeySequence::NativeText);
    };
    const QStringList lines = {
        i18nc("@info keyboard shortcuts", "Cut the clip: %1, cut everything: %2", text(QStringLiteral("cut_timeline_clip")),
              text(QStringLiteral("cut_timeline_all_clips"))),
        i18nc("@info keyboard shortcuts", "Trim up to the playhead: start %1, end %2", text(QStringLiteral("resize_timeline_clip_start")),
              text(QStringLiteral("resize_timeline_clip_end"))),
        i18nc("@info keyboard shortcuts", "Selection tool: %1, razor tool: %2, snapping: %3", text(QStringLiteral("select_tool")),
              text(QStringLiteral("razor_tool")), text(QStringLiteral("snap"))),
    };
    return lines.join(QLatin1Char('\n'));
}
