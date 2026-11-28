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
        "Choose how your lights move. Effects run on the devices themselves wherever they can, so they cost your PC nothing.");

    QWidget* panel = window->LightingPage()->EffectsPanel();

    if(panel != nullptr)
    {
        body->addWidget(panel);
        panel->show();
    }

    body->addStretch(1);
}
