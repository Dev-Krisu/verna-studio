/*
    SPDX-FileCopyrightText: 2017 Nicolas Carion
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#pragma once

#include "undohelper.hpp"
#include <QUndoCommand>
#include <QUndoStack>
#include <utility>
#include <vector>

class QUndoGroup;
class QUndoCommand;

class DocUndoStack : public QUndoStack
{
    Q_OBJECT
public:
    explicit DocUndoStack(QUndoGroup *parent = Q_NULLPTR);
    void push(QUndoCommand *cmd);

    /** @brief A function that is called for every action, after it was made and before it is recorded. What it does is part of the action
     *  It returns false if it did nothing */
    using Completion = std::function<bool(Fun &undo, Fun &redo)>;
    /** @brief Add a function, or remove it if it is empty
     *  @param owner identifies the function, there is only one for each owner
     */
    void setCompletion(const void *owner, Completion completion);

Q_SIGNALS:
    void invalidate(int ix);

private:
    std::vector<std::pair<const void *, Completion>> m_completions;
};
