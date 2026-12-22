/*
    SPDX-FileCopyrightText: 2021 Jean-Baptiste Mardelle <jb@kdenlive.org>

    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "definitions.h"
#include "kdenlive_debug.h"

#include <QAtomicInt>
#include <QMutex>
#include <QObject>
#include <QRunnable>
#include <QUuid>

class AbstractTask : public QObject, public QRunnable
{
    Q_OBJECT
    friend class TaskManager;

public:
    enum JOBTYPE {
        NOJOBTYPE = 0,
        PROXYJOB = 1,
        CUTJOB = 2,
        STABILIZEJOB = 3,
        TRANSCODEJOB = 4,
        FILTERCLIPJOB = 5,
        THUMBJOB = 6,
        ANALYSECLIPJOB = 7,
        LOADJOB = 8,
        AUDIOTHUMBJOB = 9,
        SPEEDJOB = 10,
        CACHEJOB = 11,
        MASKJOB = 12,
        MELTJOB = 13
    };
    /**
     * @brief Lifetime contract for tasks (important, read before adding one):
     *
     * - A task receives a raw pointer to its owner object (@p m_object, usually
     *   a ProjectClip living in the GUI thread) and a ObjectId (@p m_owner).
     * - The worker thread may only dereference m_object while m_runMutex is
     *   held, i.e. within run(). TaskManager::discardJobs() blocks the GUI
     *   thread on m_runMutex before the owner is destroyed, which guarantees
     *   the owner outlives any concurrent run().
     * - Consequently: do NOT touch m_object (or pointers derived from it)
     *   after run() returns, and never block on the GUI thread (for example
     *   with Qt::BlockingQueuedConnection) while holding m_runMutex — the GUI
     *   thread might be blocked waiting for that very mutex, which deadlocks.
     *   Use Qt::QueuedConnection invocations or queued lambdas instead; calls
     *   queued to the GUI thread keep their relative ordering.
     * - When possible, prefer re-resolving the owner through pCore (as
     *   ClipLoadTask does with getClipByBinID) over caching derived pointers.
     */
    AbstractTask(const ObjectId &owner, JOBTYPE type, QObject* object);
    ~AbstractTask() override;
    static void closeAll();
    static void setPreferredPriority(qint64 pid);
    const ObjectId ownerId() const;
    bool operator==(const AbstractTask& b);

protected:
    ObjectId m_owner;
    /** @brief Owner of the task, see the lifetime contract in the class docs */
    QObject* m_object;
    int m_progress{-1};
    QString m_description;
    bool m_successful;
    QAtomicInt m_isCanceled;
    QAtomicInt m_softDelete;
    /** @brief Held for the whole duration of run(); TaskManager waits on it
        before destroying the owner object. See the class lifetime contract. */
    QMutex m_runMutex;
    bool m_isForce;
    bool m_running;
    QUuid m_uuid;
    void run() override;
    void cleanup();

private:
    //QString cacheKey();
    JOBTYPE m_type;
    int m_priority;
    bool cancelJob(bool softDelete = false);
    bool isCanceled() const;

Q_SIGNALS:
    void jobCanceled();
};

/**
 * @brief When destroyed, notifies the taskManager that this task is done.
 */
class AbstractTaskDone {
public:
    AbstractTaskDone(int cid, AbstractTask *task)
        : m_cid(cid)
        , m_task(task) {}
    ~AbstractTaskDone();
private:
    int m_cid;
    AbstractTask *m_task;
};
