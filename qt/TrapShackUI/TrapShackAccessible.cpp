/*---------------------------------------------------------*\
| TrapShackAccessible.cpp                                   |
|                                                           |
|   Screen readers reach what a QQuickWidget shows through  |
|   the widget, but Qt has the items in it name the window  |
|   around it as their parent, which has nothing that       |
|   describes it. A reader then stops at the first item.    |
|   Qt also only learns where the items are on the screen   |
|   when the widget moves, not when its window does. Here   |
|   an item in a widget goes by that widget for all of it   |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackAccessible.h"

#ifdef _WIN32
#include <QApplication>
#include <QPointer>
#include <QQuickWidget>
#include <QtQuick/private/qaccessiblequickitem_p.h>
#include <QtQuick/private/qquickitem_p.h>

namespace
{
    class WidgetItem : public QAccessibleQuickItem
    {
    public:
        using QAccessibleQuickItem::QAccessibleQuickItem;

        QAccessibleInterface* parent() const override
        {
            QAccessibleInterface* above = QAccessibleQuickItem::parent();

            if((above == nullptr || above->object() == window()) && View() != nullptr)
            {
                return(QAccessible::queryAccessibleInterface(View()));
            }
            return(above);
        }

        QRect rect() const override
        {
            QRect area = QAccessibleQuickItem::rect();

            if(!area.isNull() && View() != nullptr)
            {
                area.moveTopLeft(View()->mapToGlobal(Item()->mapToScene(QPointF()).toPoint()));
            }
            return(area);
        }

        QAccessible::State state() const override
        {
            QAccessible::State now = QAccessibleQuickItem::state();

            if(View() != nullptr)
            {
                now.offscreen = !QRect(View()->mapToGlobal(QPoint(0, 0)), View()->size()).intersects(rect());
            }
            return(now);
        }

    private:
        mutable QPointer<QQuickWidget> view;

        QQuickItem* Item() const
        {
            return(static_cast<QQuickItem*>(object()));
        }

        /* The widget this item is shown in, looked up once */
        QQuickWidget* View() const
        {
            if(view == nullptr && Item()->window() != nullptr)
            {
                const QWidgetList widgets = QApplication::allWidgets();

                for(QWidget* widget : widgets)
                {
                    QQuickWidget* shown = qobject_cast<QQuickWidget*>(widget);

                    if(shown != nullptr && shown->quickWindow() == Item()->window())
                    {
                        view = shown;
                        break;
                    }
                }
            }
            return(view);
        }
    };

    QAccessibleInterface* Make(const QString& name, QObject* object)
    {
        QQuickItem* item = (name == "QQuickItem") ? qobject_cast<QQuickItem*>(object) : nullptr;

        return(item != nullptr && QQuickItemPrivate::get(item)->isAccessible ? new WidgetItem(item) : nullptr);
    }
}

void TrapShackAccessible::Register()
{
    QAccessible::installFactory(Make);
}
#else
void TrapShackAccessible::Register()
{
}
#endif
