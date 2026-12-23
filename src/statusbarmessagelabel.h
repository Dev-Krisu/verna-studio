/*
    SPDX-FileCopyrightText: 2006 Peter Penz <peter.penz@gmx.at>
    SPDX-FileCopyrightText: 2008 Jean-Baptiste Mardelle <jb@kdenlive.org>
    SPDX-FileCopyrightText: 2012 Simon A. Eugster <simon.eu@gmail.com>

    Some code borrowed from Dolphin, adapted (2008) to Kdenlive

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include <QColor>
#include <QLabel>
#include <QList>
#include <QSemaphore>
#include <QSet>
#include <QTimer>
#include <QWidget>
#include <definitions.h>
#include <utility>

#include "lib/qtimerWithTime.h"

class QPaintEvent;
class QResizeEvent;
class QProgressBar;

/** @brief Rounded background of the messages, its color is animated to get attention */
class FlashLabel : public QWidget
{
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_OBJECT
public:
    explicit FlashLabel(QWidget *parent = nullptr);
    ~FlashLabel() override;
    QColor color() const;
    void setColor(const QColor &);
    /** @brief The color without a warning */
    static QColor defaultColor(const QPalette &palette);

Q_SIGNALS:
    void colorChanged();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QColor m_color;
};

/**
  Queue-able message item holding all important information
  */
struct StatusBarMessageItem
{

    QString text;
    MessageType type;
    int timeoutMillis;
    bool confirmed{false}; ///< MLT errors need to be confirmed.

    /// @return true if the error still needs to be confirmed
    bool needsConfirmation() const { return (type == MltError && !confirmed); }

    StatusBarMessageItem(QString messageText = QString(), MessageType messageType = DefaultMessage, int timeoutMS = 0)
        : text(std::move(messageText))
        , type(messageType)
        , timeoutMillis(timeoutMS)
    {
    }

    bool operator==(const StatusBarMessageItem &other) const { return type == other.type && text == other.text; }
};

/**
 * @brief Shows messages for a short time in a bubble above the bottom of its parent.
 *
 * Depending on the type a corresponding icon is shown in front of the text. The background is colored for errors.
 * The bubble is hidden as soon as there is nothing to say.
 */
class StatusBarMessageLabel : public QWidget
{
    Q_OBJECT

public:
    explicit StatusBarMessageLabel(QWidget *parent);
    ~StatusBarMessageLabel() override;

protected:
    void mousePressEvent(QMouseEvent *) override;
    /** @brief Stay in place when the size of the parent changes */
    bool eventFilter(QObject *watched, QEvent *event) override;
    void changeEvent(QEvent *event) override;

public Q_SLOTS:
    void setProgressMessage(const QString &text, MessageType type = ProcessingJobMessage, int progress = 100, bool allowInterrupt = false);
    void setMessage(const QString &text, MessageType type = DefaultMessage, int timeoutMS = 0);
    /** @brief Explain how to use what is below the mouse. Every hint is only shown once, if the mouse stays there for a while */
    void setHint(const QString &text);
    /** @brief Information about the item below the mouse. It follows immediately while dragging */
    void setToolTipMessage(const QString &text);

private Q_SLOTS:

    /**
     * Closes the currently shown error message and replaces it
     * by the next pending message.
     */
    void confirmErrorMessage();

    /**
     * Shows the next pending error message. If no pending message
     * was in the queue, false is returned.
     */
    bool slotMessageTimeout();
    void slotShowJobLog(const QString &text);

private:
    /** @brief Update size, position and visibility */
    void updateBubble();
    /** @brief A hint or information about an item changed. Real messages are more important */
    void updateDetails();
    void switchDetails();
    QString detailsText() const;

    FlashLabel *m_container;
    QLabel *m_pixmap;
    QLabel *m_label;
    QString m_hint;
    QString m_toolTip;
    QSet<QString> m_shownHints;
    QTimer m_detailsTimer;
    bool m_detailsShown{false};
    QProgressBar *m_progress;
    QTimerWithTime m_queueTimer;
    QSemaphore m_queueSemaphore;
    QList<StatusBarMessageItem> m_messageQueue;
    StatusBarMessageItem m_currentMessage;
    bool m_progressCanBeAborted{false};
};
