/*
    SPDX-FileCopyrightText: 2016 Jean-Baptiste Mardelle <jb@kdenlive.org>
    This file is part of Kdenlive. See www.kdenlive.org.

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "qmlmanager.h"
#include "monitor.h"
#include "monitorproxy.h"
#include "videowidget.h"

#include <QFontDatabase>
#include <QQmlContext>
#include <QQmlError>
#include <QQuickItem>
#include <QQuickWidget>

QmlManager::QmlManager(VideoWidget *view, Monitor *monitor)
    : QObject(monitor)
    , m_view(view)
    , m_monitor(monitor)
    , m_sceneType(SceneType::MonitorSceneNone)
{
}

SceneType::MonitorSceneType QmlManager::sceneType() const
{
    return m_sceneType;
}

void QmlManager::setProperty(const QString &name, const QVariant &value)
{
    if (auto *root = m_view->rootObject()) {
        root->setProperty(name.toUtf8().constData(), value);
    }
}

void QmlManager::blockSceneChange(bool block)
{
    m_sceneChangeBlocked = block;
}

void QmlManager::clearSceneType()
{
    m_sceneType = SceneType::MonitorSceneNone;
}

bool QmlManager::setScene(Kdenlive::MonitorId id, SceneType::MonitorSceneType type, QSize profile, double profileStretch, int duration)
{
    if (type == m_sceneType || m_sceneChangeBlocked) {
        // Scene type already active
        return false;
    }
    QString file;
    switch (type) {
    case SceneType::MonitorSceneGeometry:
    case SceneType::MonitorSceneRotatedGeometry:
        file = QStringLiteral("MonitorGeometryScene.qml");
        break;
    case SceneType::MonitorSceneCorners:
        file = QStringLiteral("MonitorCornerScene.qml");
        break;
    case SceneType::MonitorSceneRoto:
        file = QStringLiteral("MonitorRotoScene.qml");
        break;
    case SceneType::MonitorSplitTrack:
        file = QStringLiteral("MonitorSplitTracks.qml");
        break;
    case SceneType::MonitorSceneSplit:
        file = QStringLiteral("MonitorSplit.qml");
        break;
    case SceneType::MonitorSceneTrimming:
        file = QStringLiteral("MonitorTrimming.qml");
        break;
    case SceneType::MonitorSceneAutoMask:
        file = QStringLiteral("MonitorAutomask.qml");
        break;
    default:
        file = id == Kdenlive::ClipMonitor ? QStringLiteral("ClipMonitor.qml") : QStringLiteral("ProjectMonitor.qml");
        break;
    }
    m_view->setInitialProperties({{QStringLiteral("controller"), QVariant::fromValue(m_view->getControllerProxy())}});
    m_view->setSource(QUrl(QStringLiteral("qrc:/qt/qml/org/verna/verna/") + file));
    QQuickItem *root = m_view->rootObject();
    if (!root) {
        clearSceneType();
        qWarning() << "Cannot load monitor scene" << file << m_view->errors();
        return false;
    }
    m_sceneType = type;
    switch (type) {
    case SceneType::MonitorSceneGeometry:
        QObject::connect(root, SIGNAL(effectChanged(QRectF)), m_monitor, SIGNAL(effectChanged(QRectF)), Qt::UniqueConnection);
        QObject::connect(root, SIGNAL(centersChanged()), this, SLOT(effectPolygonChanged()), Qt::UniqueConnection);
        root->setProperty("framesize", QRect(0, 0, profile.width(), profile.height()));
        break;
    case SceneType::MonitorSceneRotatedGeometry:
        QObject::connect(root, SIGNAL(effectChanged(QRectF)), m_monitor, SIGNAL(effectChanged(QRectF)), Qt::UniqueConnection);
        QObject::connect(root, SIGNAL(centersChanged()), this, SLOT(effectPolygonChanged()), Qt::UniqueConnection);
        QObject::connect(root, SIGNAL(effectRotationChanged(double)), m_monitor, SIGNAL(effectRotationChanged(double)), Qt::UniqueConnection);
        QObject::connect(root, SIGNAL(changeFinished()), m_monitor, SIGNAL(effectChangeFinished()), Qt::UniqueConnection);
        // Queued because this can change the scene, which would delete the sender
        QObject::connect(root, SIGNAL(pictureClicked(QPointF)), m_monitor, SIGNAL(pictureClicked(QPointF)), Qt::QueuedConnection);
        QObject::connect(root, SIGNAL(pictureDoubleClicked()), m_monitor, SIGNAL(pictureDoubleClicked()), Qt::QueuedConnection);
        root->setProperty("framesize", QRect(0, 0, profile.width(), profile.height()));
        root->setProperty("rotatable", true);
        break;
    case SceneType::MonitorSceneCorners:
        QObject::connect(root, SIGNAL(effectPolygonChanged()), this, SLOT(effectPolygonChanged()), Qt::UniqueConnection);
        root->setProperty("framesize", QRect(0, 0, profile.width(), profile.height()));
        root->setProperty("stretch", profileStretch);
        break;
    case SceneType::MonitorSceneRoto:
        QObject::connect(root, SIGNAL(effectPolygonChanged(QVariant, QVariant)), this, SLOT(effectRotoChanged(QVariant, QVariant)), Qt::UniqueConnection);
        root->setProperty("framesize", QRect(0, 0, profile.width(), profile.height()));
        root->setProperty("stretch", profileStretch);
        break;
    case SceneType::MonitorSplitTrack:
        QObject::connect(root, SIGNAL(activateTrack(int)), this, SIGNAL(activateTrack(int)), Qt::UniqueConnection);
        root->setProperty("framesize", QRect(0, 0, profile.width(), profile.height()));
        root->setProperty("stretch", profileStretch);
        break;
    case SceneType::MonitorSceneAutoMask:
        QObject::connect(root, SIGNAL(moveControlPoint(int, double, double)), m_monitor, SLOT(moveControlPoint(int, double, double)), Qt::UniqueConnection);
        QObject::connect(root, SIGNAL(addControlPoint(double, double, bool, bool)), m_monitor, SLOT(addControlPoint(double, double, bool, bool)),
                         Qt::UniqueConnection);
        QObject::connect(root, SIGNAL(addControlRect(double, double, double, double, bool)), m_monitor,
                         SLOT(addControlRect(double, double, double, double, bool)), Qt::UniqueConnection);
        QObject::connect(root, SIGNAL(generateMask()), m_monitor, SIGNAL(generateMask()), Qt::UniqueConnection);
        QObject::connect(root, SIGNAL(exitMaskPreview()), m_monitor, SIGNAL(disablePreviewMask()), Qt::UniqueConnection);
        root->setProperty("maskStart", m_monitor->getZoneStart());
        root->setProperty("maskEnd", m_monitor->getZoneEnd());
        break;
    default:
        break;
    }
    if (duration > 0) {
        root->setProperty("duration", duration);
    }
    return true;
}

void QmlManager::effectPolygonChanged()
{
    if (!m_view->rootObject()) {
        return;
    }
    const QVariantList points = m_view->rootObject()->property("centerPoints").toList();
    Q_EMIT effectPointsChanged(points);
}

void QmlManager::effectRotoChanged(const QVariant &pts, const QVariant &centers)
{
    if (!m_view->rootObject()) {
        return;
    }
    QVariantList points = pts.toList();
    QVariantList controlPoints = centers.toList();
    if (2 * points.size() != controlPoints.size()) {
        // Mismatch, abort
        return;
    }
    // rotoscoping effect needs a list of
    QVariantList mix;
    mix.reserve(points.count());
    for (int i = 0; i < points.count(); i++) {
        mix << controlPoints.at(2 * i);
        mix << points.at(i);
        mix << controlPoints.at(2 * i + 1);
    }
    Q_EMIT effectPointsChanged(mix);
}
