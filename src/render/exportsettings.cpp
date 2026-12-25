/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "exportsettings.h"

#include <QMetaEnum>
#include <array>

namespace {

template <typename Enum> QString enumName(Enum value)
{
    return QString::fromLatin1(QMetaEnum::fromType<Enum>().valueToKey(int(value)));
}

template <typename Enum> Enum enumValue(const QString &name, Enum fallback)
{
    bool ok = false;
    const int value = QMetaEnum::fromType<Enum>().keyToValue(name.toLatin1().constData(), &ok);
    return ok ? Enum(value) : fallback;
}

int evenNumber(double value)
{
    // Most encoders need sizes that can be divided by two
    return qMax(2, 2 * qRound(value / 2));
}

/** One value for each quality, from small to best */
using ByQuality = std::array<int, 4>;
constexpr ByQuality H264Quality{28, 23, 19, 15};
constexpr ByQuality H265Quality{31, 27, 23, 18};
constexpr ByQuality Vp9Quality{40, 34, 29, 22};

} // namespace

QStringList ExportSettings::destinations()
{
    return {QStringLiteral("youtube"), QStringLiteral("tiktok"), QStringLiteral("instagram"), QStringLiteral("best"),
            QStringLiteral("small"),   QStringLiteral("gif"),    QStringLiteral("sound")};
}

ExportSettings ExportSettings::forDestination(const QString &id)
{
    ExportSettings settings;
    if (id == QLatin1String("tiktok")) {
        settings.shape = Shape::Vertical;
        settings.size = 1080;
    } else if (id == QLatin1String("instagram")) {
        settings.shape = Shape::Portrait;
        settings.size = 1080;
    } else if (id == QLatin1String("best")) {
        settings.quality = Quality::Best;
    } else if (id == QLatin1String("small")) {
        // Not the smaller file type, a file that is sent to someone has to work everywhere
        settings.quality = Quality::Small;
        settings.size = 720;
    } else if (id == QLatin1String("gif")) {
        settings.fileType = FileType::Gif;
        settings.size = 480;
        settings.frameRate = 15;
    } else if (id == QLatin1String("sound")) {
        settings.fileType = FileType::Mp3;
    }
    return settings;
}

QString ExportSettings::destination() const
{
    const QStringList ids = destinations();
    for (const QString &id : ids) {
        if (forDestination(id) == *this) {
            return id;
        }
    }
    return QString();
}

QMap<QString, QString> ExportSettings::toProperties() const
{
    return {{QStringLiteral("renderfiletype"), enumName(fileType)},
            {QStringLiteral("rendershape"), enumName(shape)},
            {QStringLiteral("renderbackground"), enumName(background)},
            {QStringLiteral("renderquality"), enumName(quality)},
            {QStringLiteral("rendersize"), QString::number(size)},
            {QStringLiteral("renderframerate"), QString::number(frameRate)}};
}

ExportSettings ExportSettings::fromProperties(const QMap<QString, QString> &properties)
{
    ExportSettings settings;
    settings.fileType = enumValue(properties.value(QStringLiteral("renderfiletype")), settings.fileType);
    settings.shape = enumValue(properties.value(QStringLiteral("rendershape")), settings.shape);
    settings.background = enumValue(properties.value(QStringLiteral("renderbackground")), settings.background);
    settings.quality = enumValue(properties.value(QStringLiteral("renderquality")), settings.quality);
    settings.size = qBound(0, properties.value(QStringLiteral("rendersize")).toInt(), 8000);
    settings.frameRate = qBound(0, properties.value(QStringLiteral("renderframerate")).toInt(), 240);
    return settings;
}

QString ExportSettings::extension() const
{
    switch (fileType) {
    case FileType::WebM:
        return QStringLiteral("webm");
    case FileType::Gif:
        return QStringLiteral("gif");
    case FileType::Mp3:
        return QStringLiteral("mp3");
    case FileType::Wav:
        return QStringLiteral("wav");
    default:
        return QStringLiteral("mp4");
    }
}

bool ExportSettings::hasPicture() const
{
    return fileType != FileType::Mp3 && fileType != FileType::Wav;
}

bool ExportSettings::hasSound() const
{
    return fileType != FileType::Gif;
}

bool ExportSettings::hasQuality() const
{
    return fileType != FileType::Gif && fileType != FileType::Wav;
}

QSize ExportSettings::frameSize(const QSize &project) const
{
    const int shorter = size > 0 ? size : qMin(project.width(), project.height());
    double proportions = double(project.width()) / project.height();
    switch (shape) {
    case Shape::Horizontal:
        proportions = 16. / 9;
        break;
    case Shape::Vertical:
        proportions = 9. / 16;
        break;
    case Shape::Portrait:
        proportions = 4. / 5;
        break;
    case Shape::Square:
        proportions = 1;
        break;
    default:
        break;
    }
    return proportions > 1 ? QSize(evenNumber(shorter * proportions), evenNumber(shorter)) : QSize(evenNumber(shorter), evenNumber(shorter / proportions));
}

QString ExportSettings::graphicsCardEncoder(const QStringList &available) const
{
    if (fileType != FileType::Mp4 && fileType != FileType::SmallMp4) {
        return QString();
    }
    const QString codec = fileType == FileType::Mp4 ? QStringLiteral("h264_") : QStringLiteral("hevc_");
    for (const char *type : {"nvenc", "qsv", "amf", "vaapi"}) {
        const QString encoder = codec + QLatin1String(type);
        if (available.contains(encoder)) {
            return encoder;
        }
    }
    return QString();
}

QStringList ExportSettings::encoders() const
{
    switch (fileType) {
    case FileType::SmallMp4:
        return {QStringLiteral("libx265"), QStringLiteral("aac")};
    case FileType::WebM:
        return {QStringLiteral("libvpx-vp9"), QStringLiteral("libopus")};
    case FileType::Gif:
        // Only an intermediate file, see RenderRequest
        return {QStringLiteral("ffv1")};
    case FileType::Mp3:
        return {QStringLiteral("libmp3lame")};
    case FileType::Wav:
        return {QStringLiteral("pcm_s16le")};
    default:
        return {QStringLiteral("libx264"), QStringLiteral("aac")};
    }
}

int ExportSettings::soundBitrate() const
{
    const size_t index = size_t(quality);
    switch (fileType) {
    case FileType::Gif:
        return 0;
    case FileType::Wav:
        return 1536;
    case FileType::WebM:
        return ByQuality{96, 128, 160, 192}.at(index);
    case FileType::Mp3:
        return ByQuality{128, 192, 256, 320}.at(index);
    default:
        return ByQuality{128, 160, 256, 320}.at(index);
    }
}

QMap<QString, QString> ExportSettings::parameters(double framesPerSecond, const QString &encoder) const
{
    const size_t index = size_t(quality);
    const QStringList codecs = encoders();
    QMap<QString, QString> result;
    const auto set = [&result](const char *name, const QString &value) { result.insert(QLatin1String(name), value); };

    if (hasSound()) {
        set("acodec", codecs.constLast());
        if (fileType != FileType::Wav) {
            set("ab", QStringLiteral("%1k").arg(soundBitrate()));
        }
    } else {
        set("an", QStringLiteral("1"));
        set("audio_off", QStringLiteral("1"));
    }
    if (!hasPicture()) {
        set("f", extension());
        set("vn", QStringLiteral("1"));
        set("video_off", QStringLiteral("1"));
        return result;
    }

    set("vcodec", encoder.isEmpty() ? codecs.constFirst() : encoder);
    // Players can only jump to key frames, so there is one every two seconds
    set("g", QString::number(qMax(1, qRound(2 * framesPerSecond))));
    switch (fileType) {
    case FileType::Gif:
        set("f", QStringLiteral("matroska"));
        set("pix_fmt", QStringLiteral("yuv422p"));
        set("g", QStringLiteral("1"));
        return result;
    case FileType::WebM:
        set("f", QStringLiteral("webm"));
        set("pix_fmt", QStringLiteral("yuv420p"));
        set("crf", QString::number(Vp9Quality.at(index)));
        // Without a limit only the quality counts
        set("vb", QStringLiteral("0"));
        set("deadline", QStringLiteral("good"));
        set("cpu-used", QStringLiteral("4"));
        set("row-mt", QStringLiteral("1"));
        set("tile-columns", QStringLiteral("2"));
        return result;
    default:
        break;
    }

    set("f", QStringLiteral("mp4"));
    set("movflags", QStringLiteral("+faststart"));
    const bool isH265 = fileType == FileType::SmallMp4;
    if (isH265) {
        // Players of Apple only accept this name
        set("vtag", QStringLiteral("hvc1"));
    }
    const QString constantQuality = QString::number((isH265 ? H265Quality : H264Quality).at(index));
    if (encoder.isEmpty()) {
        set("pix_fmt", QStringLiteral("yuv420p"));
        set("crf", constantQuality);
        set("preset", quality == Quality::Good || quality == Quality::High ? QStringLiteral("faster") : QStringLiteral("medium"));
    } else if (encoder.endsWith(QLatin1String("_nvenc"))) {
        set("rc", QStringLiteral("constqp"));
        set("qp", constantQuality);
    } else if (encoder.endsWith(QLatin1String("_qsv"))) {
        set("qscale", constantQuality);
    } else if (encoder.endsWith(QLatin1String("_amf"))) {
        set("rc", QStringLiteral("cqp"));
        set("qp_i", constantQuality);
        set("qp_p", constantQuality);
    } else {
        set("rc_mode", QStringLiteral("CQP"));
        set("qp", constantQuality);
    }
    return result;
}

double ExportSettings::estimatedFileSize(const QSize &frame, double framesPerSecond, double seconds) const
{
    double bitsPerPixel = 0;
    if (fileType == FileType::Gif) {
        bitsPerPixel = 2.5;
    } else if (hasPicture()) {
        bitsPerPixel = std::array<double, 4>{0.045, 0.08, 0.14, 0.26}.at(size_t(quality));
        if (fileType != FileType::Mp4) {
            bitsPerPixel *= 0.6;
        }
    }
    const double picture = bitsPerPixel * frame.width() * frame.height() * framesPerSecond;
    return (picture + soundBitrate() * 1000.) * seconds / 8;
}
