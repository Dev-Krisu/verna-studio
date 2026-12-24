/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "test_utils.hpp"
// test specific headers
#include "utils/shortcutsets.h"

#include <KActionCollection>
#include <QAction>

TEST_CASE("Ready shortcuts for cutting", "[Shortcuts]")
{
    KActionCollection collection(static_cast<QObject *>(nullptr));
    // Don't touch the shortcuts of the program
    collection.setConfigGroup(QStringLiteral("ShortcutSetsTest"));
    const auto add = [&](const QString &name, const QString &shortcut) {
        QAction *action = collection.addAction(name);
        KActionCollection::setDefaultShortcut(action, QKeySequence(shortcut));
        return action;
    };
    QAction *select = add(QStringLiteral("select_tool"), QStringLiteral("S"));
    QAction *cut = add(QStringLiteral("cut_timeline_clip"), QStringLiteral("Shift+R"));
    QAction *trim = add(QStringLiteral("resize_timeline_clip_start"), QStringLiteral("("));
    QAction *active = add(QStringLiteral("switch_active_target"), QStringLiteral("A"));
    QAction *other = add(QStringLiteral("other"), QStringLiteral("S, S"));
    QAction *custom = add(QStringLiteral("custom"), QString());
    custom->setShortcuts({QKeySequence(QStringLiteral("Q")), QKeySequence(QStringLiteral("F9"))});

    ShortcutSets::apply(&collection, ShortcutSets::CapCut);
    REQUIRE(select->shortcut() == QKeySequence(QStringLiteral("A")));
    REQUIRE(cut->shortcut() == QKeySequence(QStringLiteral("Ctrl+B")));
    REQUIRE(trim->shortcut() == QKeySequence(QStringLiteral("Q")));
    // The keys were taken from these
    REQUIRE(active->shortcuts().isEmpty());
    REQUIRE(custom->shortcuts() == QList<QKeySequence>{QKeySequence(QStringLiteral("F9"))});
    REQUIRE(other->shortcut() == QKeySequence(QStringLiteral("S, S")));

    ShortcutSets::apply(&collection, ShortcutSets::DaVinciResolve);
    REQUIRE(select->shortcut() == QKeySequence(QStringLiteral("A")));
    REQUIRE(cut->shortcut() == QKeySequence(QStringLiteral("Ctrl+\\")));
    REQUIRE(trim->shortcut() == QKeySequence(QStringLiteral("Shift+[")));
    REQUIRE(active->shortcuts().isEmpty());

    ShortcutSets::apply(&collection, ShortcutSets::Default);
    REQUIRE(select->shortcut() == QKeySequence(QStringLiteral("S")));
    REQUIRE(cut->shortcut() == QKeySequence(QStringLiteral("Shift+R")));
    REQUIRE(active->shortcut() == QKeySequence(QStringLiteral("A")));
    REQUIRE(custom->shortcut() == QKeySequence(QStringLiteral("F9")));

    REQUIRE(ShortcutSets::summary(&collection, ShortcutSets::CapCut).contains(QStringLiteral("Q")));
}
