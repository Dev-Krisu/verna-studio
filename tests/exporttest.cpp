/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/
#include "catch.hpp"

#include "render/exportsettings.h"
#include "render/renderqueue.h"

namespace {
/** Does not start any program */
class TestQueue : public RenderQueue
{
public:
    QStringList started;
    bool canStart{true};

    QString status(const QString &file) const
    {
        for (const Job &job : jobs()) {
            if (job.file == file) {
                return QStringList{QStringLiteral("waiting"),  QStringLiteral("starting"), QStringLiteral("running"),
                                   QStringLiteral("finished"), QStringLiteral("failed"),   QStringLiteral("aborted")}
                    .at(int(job.status));
            }
        }
        return QString();
    }

protected:
    bool launch(const Job &job) override
    {
        if (canStart) {
            started << job.file;
        }
        return canStart;
    }
};
} // namespace

TEST_CASE("Choices of the Export workspace", "[Export]")
{
    const QSize fullHd(1920, 1080);

    SECTION("Every place of publication can be told apart and saved")
    {
        const QStringList ids = ExportSettings::destinations();
        for (const QString &id : ids) {
            const ExportSettings settings = ExportSettings::forDestination(id);
            CHECK(settings.destination() == id);
            CHECK(ExportSettings::fromProperties(settings.toProperties()) == settings);
        }
        ExportSettings own = ExportSettings::forDestination(QStringLiteral("tiktok"));
        own.background = ExportSettings::Background::Crop;
        CHECK(own.destination().isEmpty());
        CHECK(ExportSettings::fromProperties(own.toProperties()) == own);
    }
    SECTION("Unknown values of an older project are ignored")
    {
        CHECK(ExportSettings::fromProperties({{QStringLiteral("renderfiletype"), QStringLiteral("unknown")}, {QStringLiteral("rendersize"), QStringLiteral("-5")}}) ==
              ExportSettings());
    }
    SECTION("Size of the picture")
    {
        CHECK(ExportSettings().frameSize(fullHd) == fullHd);
        CHECK(ExportSettings::forDestination(QStringLiteral("tiktok")).frameSize(fullHd) == QSize(1080, 1920));
        CHECK(ExportSettings::forDestination(QStringLiteral("instagram")).frameSize(fullHd) == QSize(1080, 1350));
        CHECK(ExportSettings::forDestination(QStringLiteral("small")).frameSize(fullHd) == QSize(1280, 720));
        // Most encoders cannot write an uneven size
        CHECK(ExportSettings::forDestination(QStringLiteral("gif")).frameSize(fullHd) == QSize(854, 480));
        // A vertical project stays vertical
        CHECK(ExportSettings::forDestination(QStringLiteral("small")).frameSize(QSize(1080, 1920)) == QSize(720, 1280));
    }
    SECTION("The graphics card is only used for files that it can write")
    {
        const QStringList available{QStringLiteral("h264_vaapi"), QStringLiteral("h264_nvenc")};
        ExportSettings settings;
        CHECK(settings.graphicsCardEncoder(available) == QLatin1String("h264_nvenc"));
        CHECK(settings.graphicsCardEncoder({}).isEmpty());
        settings.fileType = ExportSettings::FileType::SmallMp4;
        CHECK(settings.graphicsCardEncoder(available).isEmpty());
        settings.fileType = ExportSettings::FileType::Gif;
        CHECK(settings.graphicsCardEncoder(available).isEmpty());
    }
}

TEST_CASE("Exports run one after another", "[Export]")
{
    const QString first = QStringLiteral("/tmp/first.mp4");
    const QString second = QStringLiteral("/tmp/second.mp4");
    TestQueue queue;
    int allFinished = 0;
    QObject::connect(&queue, &RenderQueue::allFinished, &queue, [&allFinished]() { allFinished++; });
    queue.add(first, {});
    queue.add(second, {});
    queue.start();
    REQUIRE(queue.started == QStringList{first});
    CHECK(queue.isPending(first));
    CHECK(queue.waitingCount() == 1);

    SECTION("The next one starts when the first is finished")
    {
        queue.setProgress(first, 40);
        CHECK(queue.status(first) == QLatin1String("running"));
        queue.setStatus(first, -1, QString());
        CHECK(queue.status(first) == QLatin1String("finished"));
        CHECK(queue.started == QStringList{first, second});
        CHECK(allFinished == 0);
        queue.setStatus(second, -1, QString());
        CHECK(allFinished == 1);
        CHECK_FALSE(queue.isRunning());
    }
    SECTION("A failure does not stop the next one")
    {
        // The name is not known if the export could not even start
        queue.setStatus(QString(), -2, QStringLiteral("reason"));
        CHECK(queue.status(first) == QLatin1String("failed"));
        CHECK(queue.started == QStringList{first, second});
    }
    SECTION("Nothing happens after the last export if it was aborted")
    {
        const int waiting = queue.jobs().last().id;
        queue.abort(waiting);
        CHECK(queue.jobs().size() == 1);
        QString aborted;
        QObject::connect(&queue, &RenderQueue::abortRequested, &queue, [&aborted](const QString &file) { aborted = file; });
        queue.abort(queue.jobs().first().id);
        CHECK(aborted == first);
        CHECK(queue.isRunning());
        queue.setStatus(first, -3, QString());
        CHECK(queue.status(first) == QLatin1String("aborted"));
        CHECK(allFinished == 0);
        // Exporting it again replaces the old entry
        queue.add(first, {});
        CHECK(queue.jobs().size() == 1);
        CHECK(queue.status(first) == QLatin1String("waiting"));
    }
    SECTION("The program for the export is missing")
    {
        queue.canStart = false;
        queue.setStatus(first, -1, QString());
        CHECK(queue.status(second) == QLatin1String("failed"));
        CHECK_FALSE(queue.isRunning());
    }
}
