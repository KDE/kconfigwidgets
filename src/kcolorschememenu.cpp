/*
    SPDX-FileCopyrightText: 2013 Martin Gräßlin <mgraesslin@kde.org>
    SPDX-FileCopyrightText: 2023 David Redondo <kde@david-redondo.de>

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#include "kcolorschememenu.h"

#include <KActionMenu>
#include <KColorSchemeManager>
#include <KColorSchemeModel>
#include <KLocalizedString>

#include <QActionGroup>
#include <QHash>
#include <QIcon>
#include <QMenu>

#include <algorithm>
#include <utility>
#include <vector>

constexpr int defaultSchemeRow = 0;

namespace
{
struct SchemeEntry {
    QString fullName;
    QString group;
    QString leafName;
    QString path;
    QString id;
    QModelIndex index;
};

QString schemeLeafName(const QString &fullName)
{
    const int slash = fullName.indexOf(QLatin1Char('/'));
    if (slash <= 0 || slash + 1 >= fullName.size()) {
        return fullName;
    }
    return fullName.mid(slash + 1);
}

QString schemeGroupName(const QString &fullName)
{
    const int slash = fullName.indexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return {};
    }
    return fullName.left(slash);
}
}

KActionMenu *KColorSchemeMenu::createMenu(KColorSchemeManager *manager, QObject *parent)
{
    // Be careful here when connecting to signals. The menu can outlive the manager
    KActionMenu *menu = new KActionMenu(QIcon::fromTheme(QStringLiteral("preferences-desktop-color")), i18n("Color Scheme"), parent);
    QActionGroup *group = new QActionGroup(menu);
    QObject::connect(group, &QActionGroup::triggered, manager, [manager](QAction *action) {
        const QString schemePath = action->data().toString();
        if (schemePath.isEmpty()) {
            // Reset to default
            manager->activateScheme(QModelIndex());
        } else {
            // Prefer the full scheme name stored on the action. Display text may be only the
            // leaf ("Tomboy (Light)") when the scheme lives under a Group/Name submenu.
            // KXmlGui's KAcceleratorManager may inject accelerators into action texts, so strip
            // those when falling back to text (see KColorSchemeManager::saveSchemeToConfigFile).
            QString schemeName = action->property("colorSchemeName").toString();
            if (schemeName.isEmpty()) {
                schemeName = action->text();
            }
            schemeName = KLocalizedString::removeAcceleratorMarker(schemeName);
            manager->activateScheme(manager->indexForScheme(schemeName));
        }
    });

    const auto model = manager->model();

    auto makeAction =
        [&](QObject *parentObject, const QString &leafName, const QString &fullName, const QString &path, const QString &id, const QModelIndex &index) {
            QAction *action = new QAction(leafName, parentObject);
            action->setData(path);
            action->setProperty("colorSchemeName", fullName);
            action->setActionGroup(group);
            action->setCheckable(true);
            if (id == manager->activeSchemeId()) {
                action->setChecked(true);
            }
            QObject::connect(menu->menu(), &QMenu::aboutToShow, model, [action, index] {
                if (action->icon().isNull()) {
                    action->setIcon(index.data(KColorSchemeModel::IconRole).value<QIcon>());
                }
            });
            return action;
        };

    // Row 0 is the platform "Default" entry — keep it at the top of the root menu.
    if (model->rowCount() > 0) {
        const QModelIndex index = model->index(defaultSchemeRow, 0);
        const QString name = index.data(KColorSchemeModel::NameRole).toString();
        QAction *defaultAction =
            makeAction(menu, name, name, index.data(KColorSchemeModel::PathRole).toString(), index.data(KColorSchemeModel::IdRole).toString(), index);
        menu->addAction(defaultAction);
    }

    std::vector<SchemeEntry> entries;
    entries.reserve(std::max(0, model->rowCount() - 1));
    for (int i = 1; i < model->rowCount(); ++i) {
        const QModelIndex index = model->index(i, 0);
        SchemeEntry entry;
        entry.fullName = index.data(KColorSchemeModel::NameRole).toString();
        entry.path = index.data(KColorSchemeModel::PathRole).toString();
        entry.id = index.data(KColorSchemeModel::IdRole).toString();
        entry.index = index;
        entry.group = schemeGroupName(entry.fullName);
        entry.leafName = schemeLeafName(entry.fullName);
        entries.push_back(std::move(entry));
    }

    // Default sort: by scheme Name= (locale-aware). Group prefixes keep groups ordered too.
    std::sort(entries.begin(), entries.end(), [](const SchemeEntry &left, const SchemeEntry &right) {
        return QString::localeAwareCompare(left.fullName, right.fullName) < 0;
    });

    QHash<QString, QMenu *> groupMenus;
    for (const SchemeEntry &entry : entries) {
        QMenu *parentMenu = menu->menu();
        if (!entry.group.isEmpty()) {
            QMenu *subMenu = groupMenus.value(entry.group);
            if (!subMenu) {
                subMenu = parentMenu->addMenu(entry.group);
                groupMenus.insert(entry.group, subMenu);
            }
            parentMenu = subMenu;
        }
        parentMenu->addAction(makeAction(parentMenu, entry.leafName, entry.fullName, entry.path, entry.id, entry.index));
    }

    const auto groupActions = group->actions();
    if (!group->checkedAction() && !groupActions.isEmpty()) {
        // If no (valid) color scheme has been selected we select the default one
        groupActions[defaultSchemeRow]->setChecked(true);
    }

    return menu;
}
