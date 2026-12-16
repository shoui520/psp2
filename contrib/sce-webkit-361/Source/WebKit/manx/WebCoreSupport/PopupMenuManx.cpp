/*
 * Copyright (C) 2008 Apple Computer, Inc.  All rights reserved.
 * Copyright (C) 2012 Sony Computer Entertainment Inc.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY APPLE COMPUTER, INC. ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
 * IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL APPLE COMPUTER, INC. OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
 * PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY
 * OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#include "config.h"
#include "PopupMenuManx.h"

#include "Chrome.h"
#include "ChromeClientManx.h"
#include "Frame.h"
#include "FrameView.h"
#include "NotImplemented.h"
#include "Page.h"

namespace WebCore {

PopupMenuManx::PopupMenuManx(PopupMenuClient* client)
    : m_popupClient(client)
    , m_view(0)
{
}

PopupMenuManx::~PopupMenuManx()
{
    if (m_view)
        hide();
}

void PopupMenuManx::show(const IntRect& r, FrameView* v, int index)
{
    m_view = v;

    ChromeClientManx* chromeClient = static_cast<ChromeClientManx*>(m_view->frame()->page()->chrome().client());
    ASSERT(chromeClient);

    IntRect rect(r.x() - v->scrollX(), r.y() - v->scrollY(), r.width(), r.height());

    chromeClient->createSelectPopup(m_popupClient, index, rect);
}

void PopupMenuManx::hide()
{
    ASSERT(m_view);

    ChromeClientManx* chromeClient = static_cast<ChromeClientManx*>(m_view->frame()->page()->chrome().client());
    ASSERT(chromeClient);

    chromeClient->destroySelectPopup();
}

void PopupMenuManx::updateFromElement()
{
    ASSERT(client());

    client()->setTextFromItem(m_popupClient->selectedIndex());
}

void PopupMenuManx::disconnectClient()
{
    printf("dissconnectClient()");
    m_popupClient = 0;
}

}
