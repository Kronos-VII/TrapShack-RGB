/*---------------------------------------------------------*\
| TrapShackEffectsPage.cpp                                  |
|                                                           |
|   This file is part of the TrapShack RGB project          |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "TrapShackEffectsPage.h"
#include "TrapShackLightingPage.h"
#include "TrapShackWidgets.h"
#include "TrapShackWindow.h"

#include <QHBoxLayout>
#include <QVBoxLayout>

TrapShackEffectsPage::TrapShackEffectsPage(TrapShackWindow* window) : QWidget(window)
{
    QVBoxLayout* body = TrapShackUi::MakeScrollPage(this);

    TrapShackUi::MakePageHeader(body, "Effects",
        "Pick how your lights move. Built-in effects run on the devices themselves, so they cost your PC nothing.");

    QWidget* panel = window->LightingPage()->EffectsPanel();

    if(panel != nullptr)
    {
        body->addWidget(panel);
        panel->show();
    }

    body->addStretch(1);
}
