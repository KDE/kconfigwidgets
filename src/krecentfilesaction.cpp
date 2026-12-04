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

#include "krecentfilesaction.h"
#include "krecentfilesaction_p.h"

#include <QAction>
#include <QDir>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QIcon>
#include <QMenu>
#include <QScreen>

#include <utility>

#include <KLocalizedString>
#include <KShell>

KRecentFilesAction::KRecentFilesAction(QObject *parent)
    : KSelectAction(parent)
    , d_ptr(new KRecentFilesActionPrivate(this))
{
    Q_D(KRecentFilesAction);
    d->init();
}

KRecentFilesAction::KRecentFilesAction(const QString &text, QObject *parent)
    : KSelectAction(parent)
    , d_ptr(new KRecentFilesActionPrivate(this))
{
    Q_D(KRecentFilesAction);
    d->init();

    // Want to keep the ampersands
    setText(text);
}

KRecentFilesAction::KRecentFilesAction(const QIcon &icon, const QString &text, QObject *parent)
    : KSelectAction(parent)
    , d_ptr(new KRecentFilesActionPrivate(this))
{
    Q_D(KRecentFilesAction);
    d->init();

    setIcon(icon);
    // Want to keep the ampersands
    setText(text);
}

void KRecentFilesActionPrivate::init()
{
    Q_Q(KRecentFilesAction);
    delete q->menu();
    q->setMenu(new QMenu());
    q->setToolBarMode(KSelectAction::MenuMode);
    m_noEntriesAction = q->menu()->addAction(i18n("No Entries"));
    m_noEntriesAction->setObjectName(QStringLiteral("no_entries"));
    m_noEntriesAction->setEnabled(false);
    clearSeparator = q->menu()->addSeparator();
    clearSeparator->setVisible(false);
    clearSeparator->setObjectName(QStringLiteral("separator"));
    clearAction = q->menu()->addAction(QIcon::fromTheme(QStringLiteral("edit-clear-history")), i18n("Clear List"), q, &KRecentFilesAction::clear);
    clearAction->setObjectName(QStringLiteral("clear_action"));
    clearAction->setVisible(false);
    q->setEnabled(false);

    q->connect(q, &KSelectAction::actionTriggered, q, [this](QAction *action) {
        const auto it = m_urlForAction.constFind(action);
        if (it != m_urlForAction.cend()) {
            Q_EMIT q_ptr->urlSelected(it.value());
        }
    });

    // The model owns the recent files; the menu actions are just a view of it.
    q->connect(m_model, &QAbstractItemModel::modelReset, q, [this] {
        rebuildActions();
    });
    q->connect(m_model, &QAbstractItemModel::rowsInserted, q, [this](const QModelIndex &parent, int first, int last) {
        onRowsInserted(parent, first, last);
    });
    q->connect(m_model, &QAbstractItemModel::rowsRemoved, q, [this](const QModelIndex &parent, int first, int last) {
        onRowsRemoved(parent, first, last);
    });
    // dataChanged?
}

KRecentFilesAction::~KRecentFilesAction() = default;

KRecentFilesModel *KRecentFilesAction::model() const
{
    Q_D(const KRecentFilesAction);
    return d->m_model;
}

static QString titleWithSensibleWidth(const QString &nameValue, const QString &value)
{
    // Calculate 3/4 of screen geometry, we do not want
    // action titles to be bigger than that
    // Since we do not know in which screen we are going to show
    // we choose the min of all the screens
    int maxWidthForTitles = INT_MAX;
    const auto screens = QGuiApplication::screens();
    for (QScreen *screen : screens) {
        maxWidthForTitles = qMin(maxWidthForTitles, screen->availableGeometry().width() * 3 / 4);
    }
    const QFontMetrics fontMetrics = QFontMetrics(QFont());

    QString title = nameValue + QLatin1String(" [") + value + QLatin1Char(']');
    const int nameWidth = fontMetrics.boundingRect(title).width();
    if (nameWidth > maxWidthForTitles) {
        // If it does not fit, try to cut only the whole path, though if the
        // name is too long (more than 3/4 of the whole text) we cut it a bit too
        const int nameValueMaxWidth = maxWidthForTitles * 3 / 4;
        QString cutNameValue;
        QString cutValue;
        if (nameWidth > nameValueMaxWidth) {
            cutNameValue = fontMetrics.elidedText(nameValue, Qt::ElideMiddle, nameValueMaxWidth);
            cutValue = fontMetrics.elidedText(value, Qt::ElideMiddle, maxWidthForTitles - nameValueMaxWidth);
        } else {
            cutNameValue = nameValue;
            cutValue = fontMetrics.elidedText(value, Qt::ElideMiddle, maxWidthForTitles - nameWidth);
        }
        title = cutNameValue + QLatin1String(" [") + cutValue + QLatin1Char(']');
    }
    return title;
}

void KRecentFilesActionPrivate::updateAction(QAction *action, int row)
{
    const QModelIndex index = m_model->index(row);
    const QUrl url = m_model->data(index, KRecentFilesModel::UrlRole).toUrl();

    QString value = url.toDisplayString(QUrl::PreferLocalFile);
#ifdef Q_OS_WIN
    if (url.isLocalFile()) {
        value = QDir::toNativeSeparators(value);
    }
#endif
    const QString title = m_model->data(index, KRecentFilesModel::TitleRole).toString();
    action->setText(titleWithSensibleWidth(title, KShell::tildeCollapse(value)));
    action->setIcon(qvariant_cast<QIcon>(m_model->data(index, Qt::DecorationRole)));
    action->setToolTip(m_model->data(index, Qt::ToolTipRole).toString());
}

void KRecentFilesActionPrivate::onRowsInserted(const QModelIndex &parent, int first, int last)
{
    Q_Q(KRecentFilesAction);
    if (parent.isValid()) {
        return;
    }

    // Insert before the action that currently occupies the first new row,
    // or before the "No Entries" action when appending at the end.
    QAction *before = m_recentActions.value(first, m_noEntriesAction);
    for (int row = first; row <= last; ++row) {
        const QUrl url = m_model->data(m_model->index(row), KRecentFilesModel::UrlRole).toUrl();

        QAction *action = new QAction;
        updateAction(action, row);
        q->KSelectAction::insertAction(before, action);

        m_recentActions.insert(row, action);
        m_urlForAction.insert(action, url);
    }

    updateMenuState();
}

void KRecentFilesActionPrivate::onRowsRemoved(const QModelIndex &parent, int first, int last)
{
    Q_Q(KRecentFilesAction);
    if (parent.isValid()) {
        return;
    }

    // Work backwards so the row numbers stay valid while removing.
    for (int row = last; row >= first; --row) {
        QAction *action = m_recentActions.takeAt(row);
        if (!action) {
            // Handed back to the caller by removeAction() already.
            continue;
        }

        const QUrl url = m_urlForAction.take(action);
        m_customActions.remove(url);

        if (action == m_reusedAction) {
            // Being re-added by addAction()
            m_reusedAction = nullptr;
            q->KSelectAction::removeAction(action);
            continue;
        }

        q->KSelectAction::removeAction(action)->deleteLater();
    }

    updateMenuState();
}

void KRecentFilesActionPrivate::rebuildActions()
{
    Q_Q(KRecentFilesAction);

    for (QAction *action : std::as_const(m_recentActions)) {
        if (action) {
            q->KSelectAction::removeAction(action)->deleteLater();
        }
    }
    m_recentActions.clear();
    m_urlForAction.clear();
    // Custom actions were part of the removed actions and are deleted with them.
    m_customActions.clear();

    if (m_model->rowCount() > 0) {
        onRowsInserted(QModelIndex(), 0, m_model->rowCount() - 1);
    } else {
        updateMenuState();
    }
}

void KRecentFilesActionPrivate::updateMenuState()
{
    Q_Q(KRecentFilesAction);

    const bool hasEntries = !m_recentActions.isEmpty();
    m_noEntriesAction->setVisible(!hasEntries);
    clearSeparator->setVisible(hasEntries);
    clearAction->setVisible(hasEntries);
    q->setEnabled(hasEntries);
}

void KRecentFilesActionPrivate::replaceAction(const QUrl &url, QAction *action)
{
    Q_Q(KRecentFilesAction);

    QAction *oldAction = m_urlForAction.key(url, nullptr);
    if (!oldAction || oldAction == action) {
        return;
    }

    const int row = m_recentActions.indexOf(oldAction);
    Q_ASSERT(row >= 0);
    QAction *before = m_recentActions.value(row + 1, m_noEntriesAction);

    q->KSelectAction::removeAction(oldAction)->deleteLater();
    m_recentActions[row] = action;
    m_urlForAction.remove(oldAction);
    m_urlForAction.insert(action, url);
    m_customActions.insert(url, action);
    q->KSelectAction::insertAction(before, action);
}

int KRecentFilesAction::maxItems() const
{
    Q_D(const KRecentFilesAction);
    return d->m_model->maxItems();
}

void KRecentFilesAction::setMaxItems(int maxItems)
{
    Q_D(KRecentFilesAction);
    d->m_model->setMaxItems(maxItems);
}

void KRecentFilesAction::addUrl(const QUrl &url, const QString &name)
{
    addUrl(url, name, QString());
}

void KRecentFilesAction::addUrl(const QUrl &url, const QString &name, const QString &mimeType)
{
    Q_D(KRecentFilesAction);
    d->m_model->addUrl(url, name, mimeType);
}

void KRecentFilesAction::addAction(QAction *action, const QUrl &url, const QString &name, const QMimeType &mimeType)
{
    Q_D(KRecentFilesAction);

    // If the caller hands back an action we already manage for this URL,
    // adding the URL may move its row (removing it first).
    const auto it = d->m_urlForAction.constFind(action);
    if (it != d->m_urlForAction.cend() && it.value() == url) {
        d->m_reusedAction = action;
    }

    d->m_model->addUrl(url, name, mimeType.name());
    d->m_reusedAction = nullptr;

    d->replaceAction(url, action);
}

QAction *KRecentFilesAction::removeAction(QAction *action)
{
    Q_D(KRecentFilesAction);
    const auto it = d->m_urlForAction.constFind(action);
    if (it == d->m_urlForAction.cend()) {
        return KSelectAction::removeAction(action);
    }

    const QUrl url = it.value();
    const int row = d->m_recentActions.indexOf(action);
    Q_ASSERT(row >= 0);

    // Detach the action and leave a placeholder behind, so the model's
    // rowsRemoved signal does not delete an action returned to the caller.
    KSelectAction::removeAction(action);
    d->m_recentActions[row] = nullptr;
    d->m_urlForAction.remove(action);
    d->m_customActions.remove(url);
    d->m_model->removeUrl(url);
    return action;
}

void KRecentFilesAction::removeUrl(const QUrl &url)
{
    Q_D(KRecentFilesAction);
    d->m_model->removeUrl(url);
}

QList<QUrl> KRecentFilesAction::urls() const
{
    Q_D(const KRecentFilesAction);
    return d->m_model->urls();
}

void KRecentFilesAction::clear()
{
    Q_D(KRecentFilesAction);
    d->m_model->clear();
    Q_EMIT recentListCleared();
}

void KRecentFilesAction::loadEntries(const KConfigGroup &config)
{
    Q_D(KRecentFilesAction);
    d->m_model->loadEntries(config);
}

void KRecentFilesAction::saveEntries(const KConfigGroup &config)
{
    Q_D(const KRecentFilesAction);
    d->m_model->saveEntries(config);
}

#include "moc_krecentfilesaction.cpp"
