/*
    SPDX-FileCopyrightText: 2026 Verna Studio contributors
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "exportdestinations.h"
#include "style/vernastyle.h"

#include <KConfigGroup>
#include <KAcceleratorManager>
#include <KLocalizedString>
#include <KSharedConfig>

#include <QAbstractButton>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

constexpr int TileHeight = 54;
constexpr int TilePadding = 9;
constexpr int IconSize = TileHeight - 2 * TilePadding;

KConfigGroup ownTiles()
{
    return KSharedConfig::openConfig()->group(QStringLiteral("ExportTiles"));
}

QString shapeName(const ExportSettings &settings)
{
    switch (settings.shape) {
    case ExportSettings::Shape::Horizontal:
        return i18nc("@item shape of a picture", "Horizontal");
    case ExportSettings::Shape::Vertical:
        return i18nc("@item shape of a picture", "Vertical");
    case ExportSettings::Shape::Portrait:
        return i18nc("@item shape of a picture", "Portrait 4:5");
    case ExportSettings::Shape::Square:
        return i18nc("@item shape of a picture", "Square");
    default:
        return QString();
    }
}

/** What is special about own settings, in a few words */
QString shortDescription(const ExportSettings &settings)
{
    QStringList parts{settings.fileType == ExportSettings::FileType::SmallMp4 ? i18nc("@item file type", "Smaller MP4") : settings.extension().toUpper()};
    if (settings.hasPicture()) {
        if (settings.shape != ExportSettings::Shape::Project) {
            parts << shapeName(settings);
        }
        if (settings.size > 0) {
            parts << QStringLiteral("%1p").arg(settings.size);
        }
        if (settings.frameRate > 0) {
            parts << i18nc("frames per second", "%1 fps", settings.frameRate);
        }
    }
    return parts.join(QStringLiteral(" · "));
}

} // namespace

/** A picture, a name and a short text */
class DestinationTile : public QAbstractButton
{
public:
    DestinationTile(const QString &id, const QString &title, const QString &description, const ExportSettings &settings, QWidget *parent)
        : QAbstractButton(parent)
        , m_id(id)
        , m_title(title)
        , m_description(description)
        , m_settings(settings)
    {
        KAcceleratorManager::setNoAccel(this);
        setAccessibleName(title);
        setAccessibleDescription(description);
        setCheckable(true);
        setAttribute(Qt::WA_Hover);
        setFixedHeight(TileHeight);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFocusPolicy(Qt::TabFocus);
    }

    const ExportSettings &settings() const { return m_settings; }

    QSize sizeHint() const override { return QSize(220, TileHeight); }
    QSize minimumSizeHint() const override { return QSize(140, TileHeight); }

    /** @brief Keep space at the right for a button. */
    void addButton(QToolButton *button)
    {
        button->setParent(this);
        m_button = button;
    }

protected:
    void resizeEvent(QResizeEvent *) override
    {
        if (m_button) {
            m_button->resize(m_button->sizeHint());
            m_button->move(width() - m_button->width() - 6, (height() - m_button->height()) / 2);
        }
    }

    void nextCheckState() override
    {
        // The settings decide which tile is marked
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF tile = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const QColor accent = palette().color(QPalette::Highlight);
        painter.setPen(isChecked() || hasFocus() ? QPen(accent, 1) : QPen(Qt::NoPen));
        painter.setBrush(isChecked() ? VernaStyle::selectionColor(palette())
                                     : (underMouse() ? VernaStyle::hoverColor(palette()) : VernaStyle::fieldColor(palette())));
        painter.drawRoundedRect(tile, VernaStyle::CardRadius, VernaStyle::CardRadius);

        drawPicture(painter, QRectF(TilePadding, TilePadding, IconSize, IconSize));

        const int left = 2 * TilePadding + IconSize;
        const int right = m_button ? m_button->x() - 4 : width() - TilePadding;
        const int lineHeight = fontMetrics().height();
        const QRect title(left, height() / 2 - lineHeight, right - left, lineHeight);
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(title, Qt::AlignLeft | Qt::AlignVCenter, fontMetrics().elidedText(m_title, Qt::ElideRight, title.width()));
        painter.setPen(VernaStyle::dimmedTextColor(palette()));
        painter.drawText(title.translated(0, lineHeight), Qt::AlignLeft | Qt::AlignVCenter,
                         fontMetrics().elidedText(m_description, Qt::ElideRight, title.width()));
    }

private:
    QString m_id;
    QString m_title;
    QString m_description;
    ExportSettings m_settings;
    QToolButton *m_button{nullptr};

    /** The shape of the video is easier to recognize than a text */
    void drawPicture(QPainter &painter, const QRectF &area) const
    {
        const QColor color = isChecked() ? palette().color(QPalette::Highlight) : VernaStyle::dimmedTextColor(palette());
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPointF center = area.center();
        if (!m_settings.hasPicture()) {
            const double step = area.width() / 7;
            int line = -3;
            for (double part : {0.25, 0.6, 0.95, 0.5, 0.8, 0.4, 0.2}) {
                const QPointF half(0, area.height() * 0.38 * part);
                const QPointF middle(center.x() + line++ * step, center.y());
                painter.drawLine(middle - half, middle + half);
            }
            return;
        }
        QSizeF size(16, 9);
        if (m_settings.shape != ExportSettings::Shape::Project) {
            size = m_settings.frameSize(QSize(1920, 1080));
        }
        size.scale(area.size() - QSizeF(2, 2), Qt::KeepAspectRatio);
        QRectF frame(QPointF(), size);
        frame.moveCenter(center);
        painter.drawRoundedRect(frame, 4, 4);
        if (m_settings.fileType == ExportSettings::FileType::Gif) {
            QFont small = font();
            small.setPixelSize(10);
            small.setBold(true);
            painter.setFont(small);
            painter.drawText(frame, Qt::AlignCenter, QStringLiteral("GIF"));
            painter.setFont(font());
            return;
        }
        QPainterPath symbol;
        if (m_id == QLatin1String("best")) {
            // A star
            for (int i = 0; i < 10; i++) {
                const double angle = M_PI * i / 5;
                const double radius = i % 2 == 0 ? 6.5 : 2.8;
                const QPointF point = center + QPointF(radius * std::sin(angle), -radius * std::cos(angle));
                i == 0 ? symbol.moveTo(point) : symbol.lineTo(point);
            }
        } else if (m_id == QLatin1String("small")) {
            // An arrow that points down
            symbol.moveTo(center + QPointF(-4.5, -0.5));
            symbol.lineTo(center + QPointF(4.5, -0.5));
            symbol.lineTo(center + QPointF(0, 5));
            symbol.closeSubpath();
            symbol.addRect(QRectF(center + QPointF(-1.2, -5), QSizeF(2.4, 5)));
        } else {
            // Play
            symbol.moveTo(center + QPointF(-3, -4.5));
            symbol.lineTo(center + QPointF(5, 0));
            symbol.lineTo(center + QPointF(-3, 4.5));
        }
        symbol.closeSubpath();
        painter.setPen(Qt::NoPen);
        symbol.setFillRule(Qt::WindingFill);
        painter.fillPath(symbol, color);
        // Soften the sharp symbol corners (play triangle, star, arrow)
        painter.strokePath(symbol, QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    }
};

ExportDestinations::ExportDestinations(QWidget *parent)
    : QScrollArea(parent)
{
    setFrameShape(QFrame::NoFrame);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *content = new QWidget(this);
    m_layout = new QVBoxLayout(content);
    m_layout->setContentsMargins(10, 10, 10, 10);
    m_layout->setSpacing(6);

    const auto add = [this](const QString &id, const QString &title, const QString &description) {
        addTile(m_layout, id, title, description, ExportSettings::forDestination(id));
    };
    add(QStringLiteral("youtube"), i18nc("@action:button", "YouTube"), i18n("Same format as the project"));
    add(QStringLiteral("tiktok"), i18nc("@action:button", "TikTok and Reels"), i18n("Vertical, also for Shorts"));
    add(QStringLiteral("instagram"), i18nc("@action:button", "Instagram"), i18n("Post with 4:5 format"));
    add(QStringLiteral("best"), i18nc("@action:button", "Best Quality"), i18n("Large file to keep"));
    add(QStringLiteral("small"), i18nc("@action:button", "Small File"), i18n("Easy to send, 720p"));
    add(QStringLiteral("gif"), i18nc("@action:button", "GIF"), i18n("Short video without sound"));
    add(QStringLiteral("sound"), i18nc("@action:button", "Only Sound"), i18n("MP3 without picture"));

    m_ownTitle = new QLabel(i18nc("@title:group", "My Settings"), content);
    QFont font = m_ownTitle->font();
    font.setBold(true);
    m_ownTitle->setFont(font);
    m_ownTitle->setContentsMargins(2, 8, 0, 0);
    m_layout->addWidget(m_ownTitle);
    m_ownLayout = new QVBoxLayout;
    m_ownLayout->setSpacing(6);
    m_layout->addLayout(m_ownLayout);
    m_layout->addStretch(1);
    setWidget(content);
    loadOwnTiles();
}

DestinationTile *ExportDestinations::addTile(QVBoxLayout *layout, const QString &id, const QString &title, const QString &description,
                                             const ExportSettings &settings)
{
    auto *tile = new DestinationTile(id, title, description, settings, widget() ? widget() : layout->parentWidget());
    connect(tile, &QAbstractButton::clicked, this, [this, tile]() { Q_EMIT chosen(tile->settings()); });
    layout->addWidget(tile);
    m_tiles << tile;
    return tile;
}

void ExportDestinations::loadOwnTiles()
{
    while (m_ownLayout->count() > 0) {
        const std::unique_ptr<QLayoutItem> item(m_ownLayout->takeAt(0));
        m_tiles.removeOne(static_cast<DestinationTile *>(item->widget()));
        // The button in the tile can be the reason for this
        item->widget()->hide();
        item->widget()->deleteLater();
    }
    const KConfigGroup config = ownTiles();
    const QStringList names = config.groupList();
    for (const QString &name : names) {
        const ExportSettings settings = ExportSettings::fromProperties(config.group(name).entryMap());
        DestinationTile *tile = addTile(m_ownLayout, QString(), name, shortDescription(settings), settings);
        auto *button = new QToolButton;
        button->setAutoRaise(true);
        button->setIcon(QIcon::fromTheme(QStringLiteral("edit-delete-remove"), QIcon::fromTheme(QStringLiteral("edit-delete-symbolic"), QIcon::fromTheme(QStringLiteral("edit-delete")))));
        button->setToolTip(i18n("Remove this tile"));
        connect(button, &QToolButton::clicked, this, [this, name]() { removeTile(name); });
        tile->addButton(button);
    }
    m_ownTitle->setVisible(!names.isEmpty());
    setCurrent(m_current);
}

void ExportDestinations::setCurrent(const ExportSettings &settings)
{
    m_current = settings;
    bool found = false;
    for (DestinationTile *tile : std::as_const(m_tiles)) {
        // Own settings can be the same as those of another tile
        const bool isCurrent = !found && tile->settings() == settings;
        tile->setChecked(isCurrent);
        found = found || isCurrent;
    }
}

void ExportDestinations::saveTile(const QString &name, const ExportSettings &settings)
{
    KConfigGroup config = ownTiles();
    KConfigGroup tile = config.group(name);
    const QMap<QString, QString> properties = settings.toProperties();
    for (auto it = properties.cbegin(); it != properties.cend(); ++it) {
        tile.writeEntry(it.key(), it.value());
    }
    config.sync();
    loadOwnTiles();
}

void ExportDestinations::removeTile(const QString &name)
{
    KConfigGroup config = ownTiles();
    config.deleteGroup(name);
    config.sync();
    loadOwnTiles();
}
