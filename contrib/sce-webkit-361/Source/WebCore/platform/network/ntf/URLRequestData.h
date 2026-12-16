/*
 * Copyright (C) 2014 Sony Computer Entertainment Inc.
 * 
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1.  Redistributions of source code must retain the above copyright
 *     notice, this list of conditions and the following disclaimer.
 * 2.  Redistributions in binary form must reproduce the above copyright
 *     notice, this list of conditions and the following disclaimer in the
 *     documentation and/or other materials provided with the distribution.
 * 
 * THIS SOFTWARE IS PROVIDED BY APPLE INC. AND ITS CONTRIBUTORS ``AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL APPLE INC. OR ITS CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#if USE(NTF)

#ifndef URLRequestData_h
#define URLRequestData_h

#include "URLRequestListenerNtf.h"

namespace WebCore {

class ResourceHandle;

// URLRequestDataFactory ------------------------------------------------------

class URLRequestDataFactory {
public:
    static NTF::URLRequestMessage* createRequestMessage(ResourceHandle*);
};



// URLRequestDataListener -----------------------------------------------------

class URLRequestDataListener : public URLRequestListenerNtf {
public:
    URLRequestDataListener(ResourceHandle*);
    virtual ~URLRequestDataListener();

private:
    // Receive a response message
    bool didReceiveResponseMessage(NTF::URLResponseMessage*);

    bool didReceiveResponseFinishMessage(NTF::URLResponseDataFinishMessage*);
};

} // namespace WebCore

#endif // URLRequestData_h

#endif // #if USE(NTF)
