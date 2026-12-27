/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "catch.hpp"
#include "tests_definitions.h"

#include <KLocalizedQmlContext>
#include <QQmlApplicationEngine>
#include <QQmlExpression>
#include <QUrl>

TEST_CASE("Startup actions and late thumbnail updates", "[Startup]")
{
    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    const QStringList urls{QStringLiteral("R&D.verna"), QStringLiteral("Two.verna")};
    engine.setInitialProperties({{QStringLiteral("urls"), urls}, {QStringLiteral("fileNames"), urls}, {QStringLiteral("firstRun"), false}});
    engine.load(QUrl::fromLocalFile(sourcesPath + QStringLiteral("/../src/dialogs/Splash.qml")));
    REQUIRE(engine.rootObjects().size() == 1);
    auto *window = engine.rootObjects().first();
    const auto evaluate = [window](const QString &source) {
        QQmlExpression expression(qmlContext(window), window, source);
        const auto value = expression.evaluate();
        INFO(expression.error().toString().toStdString());
        REQUIRE_FALSE(expression.hasError());
        return value;
    };
    REQUIRE(QMetaObject::invokeMethod(window, "enableActions"));
    CHECK(evaluate(QStringLiteral("resolution.currentValue")).toString() == QStringLiteral("1920x1080x709x1x1x16x9"));
    evaluate(QStringLiteral("resolution.currentIndex = 4"));
    evaluate(QStringLiteral("selectShape(1)"));
    CHECK(evaluate(QStringLiteral("resolution.currentValue")).toString() == QStringLiteral("1080x1920x709x1x1x9x16"));
    evaluate(QStringLiteral("selectShape(2)"));
    CHECK(evaluate(QStringLiteral("resolution.currentValue")).toString() == QStringLiteral("1080x1080x709x1x1x1x1"));
    evaluate(QStringLiteral("selectShape(0)"));
    CHECK(evaluate(QStringLiteral("resolution.currentIndex")).toInt() == 4);
    evaluate(QStringLiteral("projects.remove(0)"));
    REQUIRE(QMetaObject::invokeMethod(window, "updateThumb", Q_ARG(QVariant, urls.first()), Q_ARG(QVariant, QStringLiteral("stale"))));
    REQUIRE(QMetaObject::invokeMethod(window, "updateDate", Q_ARG(QVariant, urls.last()), Q_ARG(QVariant, QStringLiteral("today"))));
    CHECK(evaluate(QStringLiteral("projects.get(0).thumbnail")).toString().isEmpty());
    CHECK(evaluate(QStringLiteral("projects.get(0).dateText")).toString() == QStringLiteral("today"));
    evaluate(QStringLiteral("createProject()"));
    CHECK_FALSE(window->property("visible").toBool());
}

TEST_CASE("Recovery takes precedence when an upgrade follows a crash", "[Startup]")
{
    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    engine.setInitialProperties({{QStringLiteral("crashRecovery"), true}, {QStringLiteral("wasUpgraded"), true}});
    engine.load(QUrl::fromLocalFile(sourcesPath + QStringLiteral("/../src/dialogs/Simplesplash.qml")));
    REQUIRE(engine.rootObjects().size() == 1);
    auto *window = engine.rootObjects().first();
    REQUIRE(window->property("waiting").toBool());
    REQUIRE(QMetaObject::invokeMethod(window, "startNormally"));
    CHECK_FALSE(window->property("waiting").toBool());
}
