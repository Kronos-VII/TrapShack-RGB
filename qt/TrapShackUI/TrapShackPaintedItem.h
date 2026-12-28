/*---------------------------------------------------------*\
| TrapShackPaintedItem.h                                    |
|                                                           |
|   What every painted part of the interface is made from:  |
|   while it can't be seen it isn't painted, and before it   |
|   is first seen it takes no memory. It catches up once,   |
|   when its page is opened                                 |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QQuickPaintedItem>
#include <utility>

class TrapShackPaintedItem : public QQuickPaintedItem
{
public:
    explicit TrapShackPaintedItem(QQuickItem* parent) : QQuickPaintedItem(parent)
    {
        connect(this, &QQuickItem::visibleChanged, this, [this]() { if(isVisible() && std::exchange(waiting, false)) update(); });
    }

protected:
    /* Qt Quick makes the picture of a part that can't be seen as well */
    QSGNode*            updatePaintNode(QSGNode* node, UpdatePaintNodeData* data) override
    {
        if(isVisible()) return(QQuickPaintedItem::updatePaintNode(node, data));
        waiting = true;
        return(node);
    }

    void                Repaint()
    {
        if(isVisible()) update();
        else            waiting = true;
    }

private:
    bool                waiting = false;
};
