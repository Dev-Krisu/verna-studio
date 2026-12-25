/*
    SPDX-FileCopyrightText: 2017 Nicolas Carion
    SPDX-License-Identifier: GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL
*/

#include "docundostack.hpp"
#include <QUndoCommand>
#include <QUndoGroup>
#include <algorithm>

DocUndoStack::DocUndoStack(QUndoGroup *parent)
    : QUndoStack(parent)
{
}

// TODO: custom undostack everywhere do that
void DocUndoStack::push(QUndoCommand *cmd)
{
    if (index() < count()) {
        Q_EMIT invalidate(index());
    }
    if (auto *command = dynamic_cast<FunctionalUndoCommand *>(cmd)) {
        for (const auto &completion : m_completions) {
            Fun undo = []() { return true; };
            Fun redo = []() { return true; };
            if (completion.second(undo, redo)) {
                command->append(std::move(undo), std::move(redo));
            }
        }
    }
    QUndoStack::push(cmd);
}

void DocUndoStack::setCompletion(const void *owner, Completion completion)
{
    m_completions.erase(std::remove_if(m_completions.begin(), m_completions.end(), [owner](const auto &it) { return it.first == owner; }), m_completions.end());
    if (completion) {
        m_completions.emplace_back(owner, std::move(completion));
    }
}
