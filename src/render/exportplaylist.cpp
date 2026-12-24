/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "exportplaylist.h"

#include <QRect>

namespace {

void setProperty(QDomElement element, const QString &name, const QString &value)
{
    QDomElement property = element.ownerDocument().createElement(QStringLiteral("property"));
    property.setAttribute(QStringLiteral("name"), name);
    property.appendChild(element.ownerDocument().createTextNode(value));
    element.appendChild(property);
}

} // namespace

QRect ExportPlaylist::pictureRect(const QSize &picture, const QSize &frame)
{
    const QSize scaled = picture.scaled(frame, Qt::KeepAspectRatio);
    QRect rect(QPoint(), QSize(2 * qRound(scaled.width() / 2.), 2 * qRound(scaled.height() / 2.)).boundedTo(frame));
    rect.moveTo((frame.width() - rect.width()) / 2, (frame.height() - rect.height()) / 2);
    return rect;
}

QDomDocument ExportPlaylist::createFrame(const QString &film, const QSize &filmSize, const QSize &frame, ExportSettings::Background background,
                                         const QDomDocument &project)
{
    QDomDocument doc;
    QDomElement root = doc.createElement(QStringLiteral("mlt"));
    root.setAttribute(QStringLiteral("LC_NUMERIC"), QStringLiteral("C"));
    root.setAttribute(QStringLiteral("producer"), QStringLiteral("export"));
    doc.appendChild(root);

    QDomElement profile = doc.importNode(project.documentElement().firstChildElement(QStringLiteral("profile")), false).toElement();
    profile.removeAttribute(QStringLiteral("description"));
    const QMap<QString, int> values{{QStringLiteral("width"), frame.width()},
                                    {QStringLiteral("height"), frame.height()},
                                    {QStringLiteral("display_aspect_num"), frame.width()},
                                    {QStringLiteral("display_aspect_den"), frame.height()},
                                    {QStringLiteral("sample_aspect_num"), 1},
                                    {QStringLiteral("sample_aspect_den"), 1},
                                    {QStringLiteral("progressive"), 1}};
    for (auto it = values.cbegin(); it != values.cend(); ++it) {
        profile.setAttribute(it.key(), it.value());
    }
    root.appendChild(profile);

    QDomElement producer = doc.createElement(QStringLiteral("producer"));
    producer.setAttribute(QStringLiteral("id"), QStringLiteral("film"));
    setProperty(producer, QStringLiteral("resource"), film);
    // Unlike opening the project directly, this keeps its own size and shape
    setProperty(producer, QStringLiteral("mlt_service"), QStringLiteral("consumer"));
    const QRect picture = pictureRect(filmSize, frame);
    // A difference of a few pixels comes from rounding
    const bool isOtherShape = frame.width() - picture.width() > 4 || frame.height() - picture.height() > 4;
    if (isOtherShape && background != ExportSettings::Background::Black) {
        QDomElement filter = doc.createElement(QStringLiteral("filter"));
        if (background == ExportSettings::Background::Crop) {
            setProperty(filter, QStringLiteral("mlt_service"), QStringLiteral("crop"));
            setProperty(filter, QStringLiteral("center"), QStringLiteral("1"));
        } else {
            setProperty(filter, QStringLiteral("mlt_service"), QStringLiteral("pillar_echo"));
            setProperty(filter, QStringLiteral("rect"),
                        QStringLiteral("%1 %2 %3 %4").arg(picture.x()).arg(picture.y()).arg(picture.width()).arg(picture.height()));
            setProperty(filter, QStringLiteral("blur"), QStringLiteral("4"));
        }
        producer.appendChild(filter);
    }
    root.appendChild(producer);

    // The range is set in addConsumer(). This has to be the last element.
    QDomElement range = doc.createElement(QStringLiteral("playlist"));
    range.setAttribute(QStringLiteral("id"), QStringLiteral("export"));
    QDomElement entry = doc.createElement(QStringLiteral("entry"));
    entry.setAttribute(QStringLiteral("producer"), QStringLiteral("film"));
    range.appendChild(entry);
    root.appendChild(range);
    return doc;
}

void ExportPlaylist::addConsumer(QDomDocument &playlist, bool framed, int in, int out, const Target &target)
{
    QDomElement root = playlist.documentElement();
    if (framed) {
        QDomElement entry = root.lastChildElement(QStringLiteral("playlist")).firstChildElement(QStringLiteral("entry"));
        entry.setAttribute(QStringLiteral("in"), in);
        entry.setAttribute(QStringLiteral("out"), out);
        out -= in;
        in = 0;
    }
    const bool nested = framed && (target.frameRateNum > 0 || !target.intermediateFile.isEmpty());

    QDomElement consumer = playlist.createElement(QStringLiteral("consumer"));
    consumer.setAttribute(QStringLiteral("mlt_service"), nested ? QStringLiteral("multi") : QStringLiteral("avformat"));
    consumer.setAttribute(QStringLiteral("in"), in);
    consumer.setAttribute(QStringLiteral("out"), out);
    // Also tells the progress window which file is exported
    consumer.setAttribute(QStringLiteral("target"), target.file);
    // Converting only the encoded frames keeps the sound in sync
    const QString prefix = nested ? QStringLiteral("0.") : QString();
    if (nested) {
        setProperty(consumer, QStringLiteral("0"), QStringLiteral("avformat:%1").arg(target.intermediateFile.isEmpty() ? target.file : target.intermediateFile));
        if (target.frameRateNum > 0) {
            setProperty(consumer, QStringLiteral("0.frame_rate_num"), QString::number(target.frameRateNum));
            setProperty(consumer, QStringLiteral("0.frame_rate_den"), QString::number(target.frameRateDen));
        }
    }
    static const QStringList forBoth{QStringLiteral("channels"), QStringLiteral("deinterlacer"), QStringLiteral("rescale")};
    for (auto it = target.parameters.cbegin(); it != target.parameters.cend(); ++it) {
        const bool isForRenderer = it.key() == QLatin1String("real_time");
        if (nested && (isForRenderer || forBoth.contains(it.key()))) {
            setProperty(consumer, it.key(), it.value());
        }
        if (!nested || !isForRenderer) {
            setProperty(consumer, prefix + it.key(), it.value());
        }
    }

    // The profile has to come first, the size depends on it
    const QDomElement profile = root.lastChildElement(QStringLiteral("profile"));
    if (profile.isNull()) {
        root.insertBefore(consumer, root.firstChild());
    } else {
        root.insertAfter(consumer, profile);
    }
}
