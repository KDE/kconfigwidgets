/*
    This file is part of the KDE libraries
    SPDX-FileCopyrightText: 1999 Reginald Stadlbauer <reggie@kde.org>
    SPDX-FileCopyrightText: 1999 Simon Hausmann <hausmann@kde.org>
    SPDX-FileCopyrightText: 2000 Nicolas Hadacek <haadcek@kde.org>
    SPDX-FileCopyrightText: 2000 Kurt Granroth <granroth@kde.org>
    SPDX-FileCopyrightText: 2000 Michael Koch <koch@kde.org>
    SPDX-FileCopyrightText: 2001 Holger Freyther <freyther@kde.org>
    SPDX-FileCopyrightText: 2002 Ellis Whitehead <ellis@kde.org>
    SPDX-FileCopyrightText: 2002 Joseph Wenninger <jowenn@kde.org>
    SPDX-FileCopyrightText: 2003 Andras Mantia <amantia@kde.org>
    SPDX-FileCopyrightText: 2005-2006 Hamish Rodda <rodda@kde.org>

    SPDX-License-Identifier: LGPL-2.0-only
*/

#ifndef KRECENTFILESACTION_P_H
#define KRECENTFILESACTION_P_H

#include "krecentfilesaction.h"

#include <KRecentFilesModel>

#include <QHash>
#include <QVector>

class KRecentFilesActionPrivate
{
    Q_DECLARE_PUBLIC(KRecentFilesAction)

public:
    explicit KRecentFilesActionPrivate(KRecentFilesAction *parent)
        : m_model(new KRecentFilesModel(parent))
        , q_ptr(parent)
    {
    }

    void init();

    void onRowsInserted(const QModelIndex &parent, int first, int last);
    void onRowsRemoved(const QModelIndex &parent, int first, int last);
    void onDataChanged(const QModelIndex &topLeft, const QModelIndex &bottomRight);
    void rebuildActions();
    void updateMenuState();

    void updateAction(QAction *action, int row);
    // Use a caller-provided action for an URL that is already in the model.
    void replaceAction(const QUrl &url, QAction *action);

    KRecentFilesModel *m_model = nullptr;

    // Indexed like the model rows: newest first. A nullptr is a placeholder
    // for an action that was handed back to the caller through removeAction().
    QVector<QAction *> m_recentActions;
    QHash<QAction *, QUrl> m_urlForAction;
    QHash<QUrl, QAction *> m_customActions;

    // Set while addAction() reuses an action that is already managed by us.
    QAction *m_reusedAction = nullptr;

    QAction *m_noEntriesAction = nullptr;
    QAction *clearSeparator = nullptr;
    QAction *clearAction = nullptr;

    KRecentFilesAction *const q_ptr;
};

#endif // KRECENTFILESACTION_P_H
