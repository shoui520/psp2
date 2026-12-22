/*
 * SceSettings console_info_plugin Intellectual Property Notices (0x81034a64..0x81037476,
 * 0x81038b4c..0x810394a6 CEX):
 * Builds the HTML legal/OSS notice document and merges optional PSM runtime notices.
 */
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/char_encoding.h>
#include <file/localfile.h>
#include <buffer/buffer.h>
#include <system/system.h>
#include <datetime/datetime.h>
#include <kernel/appmgr.h>
#include <locale_format/locale_format.h>
#include "console_info_plugin.h"

using namespace paf;

extern "C" {
int32_t sceRegMgrSrvGetRegion(void);
int32_t sceAppMgrGameDataMount(const char *appPath, const char *patchPath,
			       const char *rifPath, char *mountPoint);
int32_t sceAppMgrUmount(const char *mountPoint);
}

#define NOTICE_SPACER \
	L"<br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br>\n"

static const wchar_t *kNoticeSpacer = NOTICE_SPACER;

ExtraLicenseReader::ExtraLicenseReader()
{
}

ExtraLicenseReader::~ExtraLicenseReader()
{
}

bool ExtraLicenseReader::findLicenseFile()
{
	m_path.clear();
	m_path.append("ux0:patch/PCSI00011");
	m_path.append("/copyright.txt");
	if (LocalFile::Exists(m_path.c_str()))
		return true;

	m_path.clear();
	m_path.append("ux0:app/PCSI00011");
	m_path.append("/copyright.txt");
	return LocalFile::Exists(m_path.c_str());
}

bool ExtraLicenseReader::checkAvailable()
{
	m_path.clear();
	return findLicenseFile();
}

SceInt32 ExtraLicenseReader::loadInto(LegalNoticeBuilder *builder)
{
	if (m_path.empty())
		return 0;

	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
	SceInt32 ret = sceAppMgrGameDataMount("ux0:app/PCSI00011", NULL, NULL, m_mountPoint);
	if (ret < 0)
		return ret;

	LocalFileStat stat;
	ret = LocalFile::Getstat(m_path.c_str(), &stat);
	if (ret < 0) {
		sceAppMgrUmount(m_mountPoint);
		return ret;
	}

	LocalFile file;
	LocalFile::OpenArg arg;
	arg.filename = m_path.c_str();
	arg.flag = 1;
	arg.mode = stat.st_mode;
	ret = file.Open(&arg);
	if (ret >= 0) {
		SceOff fileSize = LocalFile::GetFileSize(m_path.c_str());
		common::SharedPtr<MallocBuffer> buf = MallocBuffer::Allocate((size_t)fileSize);
		file.Read(buf->GetAddr(), buf->GetSize());
		file.Close();

		string content((const char *)buf->GetAddr());
		size_t pos = 0;
		for (;;) {
			size_t b = content.find("[begin]", pos);
			if (b == string::npos)
				break;
			b += 7;
			size_t e = content.find("[end]", b);
			if (e == string::npos)
				break;
			string chunk = content.substr(b, e - b);
			wstring wchunk;
			common::Utf8ToUtf16(chunk, &wchunk, 0);
			wstring html = wstring(L"<p>") + wchunk + L"</p>";
			LegalNoticeItem *item = new LegalNoticeItem(true, kNoticeSpacer);
			item->m_body = html;
			builder->m_items.push_back(item);
			pos = e + 5;
		}
	}

	sceAppMgrUmount(m_mountPoint);
	return ret;
}

LegalNoticeBuilder::LegalNoticeBuilder(Plugin *plugin)
	: m_plugin(plugin),
	  m_isDolce(false),
	  m_extraReader(NULL)
{
	m_extraReader = new ExtraLicenseReader();
}

LegalNoticeBuilder::~LegalNoticeBuilder()
{
	if (m_extraReader != NULL) {
		delete m_extraReader;
		m_extraReader = NULL;
	}
}

void LegalNoticeBuilder::addOpenCv()
{
	if (m_isDolce)
		return;
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>OpenCV</p>\n"
		L"<p>\n"
		L"  Copyright (C) 2000-2008, Intel Corporation, all rights reserved.<br>\n"
		L"  Copyright (C) 2008-2010, Willow Garage Inc., all rights reserved.<br>\n"
		L"  Third party copyrights are property of their respective owners.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  * Redistribution's of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  * Redistribution's in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  * The name of the copyright holders may not be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>This software is provided by the copyright holders and contributors \"as is\" and any express or implied warranties, including, but not limited to, the implied warranties of merchantability and fitness for a particular purpose are disclaimed. In no event shall the Intel Corporation or contributors be liable for any direct, indirect, incidental, special, exemplary, or consequential damages (including, but not limited to, procurement of substitute goods or services; loss of use, data, or profits; or business interruption) however caused and on any theory of liability, whether in contract, strict liability, or tort (including negligence or otherwise) arising in any way out of the use of this software, even if advised of the possibility of such damage.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addWelcomeParkFlann()
{
	if (m_isDolce)
		return;
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_header.append(L"<p>\n"
		L"  <b>Welcome Park</b>\n"
		L"</p>\n"
		L"<img src=\"tex_notice_line\">\n"
		L"<br><br>\n");
	item->m_body.append(L"<p>FLANN</p>\n"
		L"<p>\n"
		L"  Copyright 2008-2009  Marius Muja (mariusm@cs.ubc.ca). All rights reserved.<br>\n"
		L"  Copyright 2008-2009  David G. Lowe (lowe@cs.ubc.ca). All rights reserved.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE AUTHOR \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addPanoramicCameraOpenCv()
{
	if (m_isDolce)
		return;
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_header.append(L"<p>\n"
		L"  <b>Panoramic Camera</b>\n"
		L"</p>\n"
		L"<img src=\"tex_notice_line\">\n"
		L"<br><br>\n");
	item->m_body.append(L"<p>OpenCV</p>\n"
		L"<p>\n"
		L"  Copyright (C) 2000-2008, Intel Corporation, all rights reserved.<br>\n"
		L"  Copyright (C) 2008-2011, Willow Garage Inc., all rights reserved.<br>\n"
		L"  Third party copyrights are property of their respective owners.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L" *  Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L" *  Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L" *  The name of the copyright holders may not be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>This software is provided by the copyright holders and contributors \"as is\" and any express or implied warranties, including, but not limited to, the implied warranties of merchantability and fitness for a particular purpose are disclaimed. In no event shall the Intel Corporation or contributors be liable for any direct, indirect, incidental, special, exemplary, or consequential damages (including, but not limited to, procurement of substitute goods or services; loss of use, data, or profits; or business interruption) however caused and on any theory of liability, whether in contract, strict liability, or tort (including negligence or otherwise) arising in any way out of the use of this software, even if advised of the possibility of such damage.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addWebKit()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>WebKit</p>\n"
		L"<p>This software includes open source software licensed under GNU Lesser General Public License Version 2.0 or GNU Lesser General Public License Version 2.1 (\"LGPL\"). You can obtain a copy of the LGPL at http://doc.dl.playstation.net/doc/psvita-oss/.\x3000In compliance with the LGPL, the source code of the open source software is made available to you. For more information, please visit Sony Interactive Entertainment Inc.'s official website: http://doc.dl.playstation.net/doc/psvita-oss/. The copyright notice for the software can be found in the source code. Modification of this software for your own use and reverse engineering for debugging such modifications are permitted.</p>\n"
		L"<p>\n"
		L"  The copyright notice and the \"COPYRIGHT HOLDERS\" are one of:<br>\n"
		L"  Copyright (C) 2006, 2007, 2008 Apple Inc., 2006 Samuel Weinig &lt;sam.weinig@gmail.com&gt;, 2009, 2010, 2011 Apple Inc., 2009, 2010 Apple Inc., 2011 Apple Inc., 1995-2006 International Business Machines Corporation and others, 1999-2004, International Business Machines, 1997-2004, International Business Machines, 1996-2005, International Business Machines Corporation and others., 2002-2004, International Business Machines, 1996-2004, International Business Machines Corporation, 1997-2006, International Business Machines, 1998-2004, International Business Machines, 1996-2004, International Business Machines, 2000-2004, International Business Machines, 2004, International Business Machines Corporation and others., 2012 Kevin Ollivier , 2005, 2006, 2007, 2008 Apple Inc., 2005, 2007, 2008 Apple Inc., 2009 Apple Inc., 2007, 2008, 2009, 2011 Apple Inc., 2003, 2006, 2007 Apple Inc. , 2007-2009 Torch Mobile, Inc., 2007, 2008, 2010 Apple Inc., 2007 Justin Haygood (jhaygood@reaktix.com), 2008 Apple Inc., 2010 Apple Inc., 2009, 2010, 2011 Research In Motion Limited., 2009 Google Inc., 2011, 2012 Apple Inc., 2010 Google Inc., 1996, David Mazieres &lt;dm@uun.org&gt;, 2008, Damien Miller &lt;djm@openbsd.org&gt;, 2008 Torch Mobile Inc. (http:www.torchmobile.com/), 2006, 2010 Apple Inc., 2008 Google Inc., 2006 Apple Computer, Inc. , 2012 Apple Inc., 1999-2000 Harri Porten (porten@kde.org), 2006, 2007 Apple Inc., 2010 &yet, LLC. (nate@andyet.net), 2010 Research In Motion Limited., 2007, 2008 Apple Inc., 2007 Apple Inc., 1991, 2000, 2001 by Lucent Technologies., 2002, 2005, 2006, 2007, 2008, 2010, 2012 Apple Inc., 2003, 2008, 2012 Apple Inc., 2011 Google Inc., 2008 Diego Gonzalez, 2008 Kenneth Rohde Christiansen, 2009-2010 ProFUSION embedded systems, 2009-2010 Samsung Electronics, 2011 ProFUSION embedded systems, 2011 Samsung Electronics, 2011 Apple Inc. , 2008, 2009 Paul Pedriana &lt;ppedriana@ea.com&gt;., 2005, 2007, Google Inc., 2005, 2006, 2007, 2008, 2009, 2011 Apple Inc., 2005, 2006, 2007, 2008, 2009 Apple Inc., 2006, 2009, 2011 Apple Inc., 2006 Apple Computer, Inc., 2010 Igalia, S.L., 2008 Collabora Ltd., 2009 Martin Robinson, 2005, 2006, 2008 Apple Inc., 2007 Apple Inc. , 2005, 2006, 2007, 2008, 2011 Apple Inc., 2005 Apple Inc., 2005, 2006, 2007, 2008, 2011, 2012 Apple Inc., 2008 David Levin &lt;levin@chromium.org&gt;, 2011 Research In Motion Limited., 2010, Google Inc., 2011, Benjamin Poulain &lt;ikipou@gmail.com&gt;, 2008 Apple Computer, Inc. , 2006, 2007, 2008, 2009, 2010 Apple Inc., 2012 University of Szeged., Google, Inc., 2009 Torch Mobile, Inc., 2010 Company 100 Inc., 2011 University of Szeged, 2011 Gabor Loki &lt;loki@webkit.org&gt;, 2005, 2006, 2007, 2008, 2009, 2010 Apple Inc., 2006, 2007, 2008, 2009 Apple Inc., 2010, 2011 Research In Motion Limited., 2011 Nokia Corporation and/or its subsidiary(-ies), 2007 Staikos Computing Services Inc., 2008 Nokia Corporation and/or its subsidiary(-ies), 2006 Nikolas Zimmermann &lt;zimmermann@kde.org&gt;, 2010, 2011 Apple Inc., 2005, 2006, 2007, 2008, 2010 Apple Inc., 2003, 2004, 2005, 2006, 2007, 2008, 2009 Apple Inc., 2007 Eric Seidel &lt;eric@webkit.org&gt;, 2009 Company 100, Inc., 2005, 2006, 2008, 2010 Apple Inc., 2010 Patrick Gansterer &lt;paroga@paroga.com&gt;, 2007, Google Inc., 2005, Google Inc., 2005, 2006, Google Inc., 2010, Patrick Gansterer &lt;paroga@paroga.com&gt;, 2011 Nokia Corporation and/or its subsidiary(-ies)., 2004, 2005, 2006, 2007, 2008 Apple Inc., 2012 Google Inc., 2004, 2005, 2006, 2008 Apple Inc., 2003, 2006, 2008, 2009, 2010 Apple Inc., 2008, 2010 Apple Inc., 2006, 2007, 2008, 2012 Apple Inc., Research In Motion Limited 2009., 1999 Lars Knoll (knoll@kde.org), 2006 Andrew Wellington (proton@wiretapped.net), 2004, 2005, 2006, 2007, 2008, 2009, 2010 Apple Inc., Research In Motion Limited 2011., 2004, 2005, 2006, 2007, 2008, 2010 Apple Inc., 2009, 2011 Google Inc., 2008, 2009 Apple Inc., 2007, 2009 Apple Inc., 2009 Jian Li &lt;jianli@chromium.org&gt;, 2009, 2010 Google Inc., 2012 Nokia Corporation and/or its subsidiary(-ies)., 2007, 2009, 2010 Apple Inc., 2008 Jurg Billeter &lt;j@bitron.ch&gt;, 2008 Dominik Rottsches &lt;dominik.roettsches@access-company.com&gt;, 2010 Igalia S.L., 2006 George Staikos &lt;staikos@kde.org&gt;, 2006 Alexey Proskuryakov &lt;ap@nypop.com&gt;, 2007 Apple Computer, Inc., 2006, 2008, 2009 Apple Inc., 1999-2004, International Business Machines Corporation and others., 2010 Google, Inc., 1998 Netscape Communications Corporation., 2009 Torch Mobile Inc., 2008, 2009 Torch Mobile, Inc., 2008-2009 Torch Mobile Inc., 2007 Kevin Ollivier, 2007 Vaclav Slavik, Kevin Ollivier &lt;kevino@theolliviers.com&gt;, 2009, 2010, 2011, 2012 Research In Motion Limited., 2010, 2011, 2012 Research In Motion Limited., 2012 Research In Motion Limited., 2011, 2012 Research In Motion Limited., 2009 Torch Mobile Inc. http:www.torchmobile.com/, 2006, 2007, 2008 Apple Inc. , 2011, 2012 Research In Motion Ltd. , 2009 Joel Stanley., 2011, Google Inc., 2009, 2012 Google Inc., 2010, 2011 Google Inc., 2011, 2012 Google Inc., 2011, 2012 Google Inc. , 2009, 2010, 2011, 2012 Google Inc., 2002 Douglas Crockford  (www.crockford.com), 2010, 2011, 2012 Google Inc., 2010 Nokia Corporation and/or its subsidiary(-ies)., 2006, 2007 Apple, Inc. , 2012 Google, Inc. , 2010 Nokia Corporation and/or its subsidiary(-ies), 2006-2009 Google Inc., 2010 Joel Stanley., 2010, 2012 Google Inc., 2004, 2006, 2007 Apple Inc., 2010-2011 Google Inc., 2009 The Chromium Authors., 2008,2009 INdT - Instituto Nokia de Tecnologia, 2009,2010 ProFUSION embedded systems, 2009,2010 Samsung Electronics, 2010 Samsung Electronics, 2008-2009 INdT - Instituto Nokia de Tecnologia, 2009 Igalia S.L., 2010 ProFUSION embedded systems, 2009-2011 Samsung Electronics, 2012 Intel Corporation, 2012 ProFUSION embedded systems, 2009-2012 Samsung Electronics, 2012 Samsung Electronics, 2006 Zack Rusin &lt;zack@kde.org&gt;, 2007 Holger Hans Peter Freyther, 2008 INdT - Instituto Nokia de Tecnologia, 2007 Alp Toker &lt;alp@atoker.com&gt;, 2008 Nuanti Ltd., 2006, 2011 Apple Inc., 2008 Holger Hans Peter Freyther, 2010 Igalia S.L, 2008, 2009 Luke Kenneth Casson Leighton &lt;lkcl@lkcl.net&gt;, 2010 Free Software Foundation, Inc., 2010 webkit's COPYRIGHT HOLDER, 2011 webkit's COPYRIGHT HOLDER, 2009 webkit's COPYRIGHT HOLDER, 2011 Rosetta Contributors and Canonical Ltd 2011, 2010 The WebKitGTK+ Team, 2009-2010 Listed translators., 1995-1997, 2000-2007 by Ulrich Drepper &lt;drepper@gnu.ai.mit.edu&gt;, 2009 Free Software Foundation, Inc., 2000-2003, 2005 Free Software Foundation, Inc., 2009 Collabora Ltd., 2002-2007 Free Software Foundation, Inc., 2010 Arno Renevier, 2011 Lukasz Slachciak, 2012 Igalia S.L., 2009 Christian Dywan &lt;christian@twotoasts.de&gt;, 2010 Collabora Ltd., 2009 Gustavo Noronha Silva, 2009, 2010 Martin Robinson &lt;mrobinson@webkit.org&gt;, 2009, 2010 Gustavo Noronha Silva, 2009 Jan Michael Alonzo, 2012 Gustavo Noronha Silva &lt;gns@gnome.org&gt;, 2009, 2010 Collabora Ltd., 2011 Igalia, S.L., 2011 Collabora Ltd., 2012 Igalia, S.L., 2007, 2008 Holger Hans Peter Freyther, 2007, 2008 Christian Dywan &lt;christian@imendio.com&gt;, 2008 Alp Toker &lt;alp@atoker.com&gt;, 2008 Gustavo Noronha Silva &lt;gns@gnome.org&gt;, 2012 Igalia S. L., 2009 Gustavo Noronha Silva &lt;gns@gnome.org&gt;, 2009  Jan Michael Alonzo, 2009, 2010 Igalia S.L., Research In Motion Limited 2010., 2010 Joone Hur &lt;joone@kldp.org&gt;, 2011 Igalia S.L., 2009 Diego Escalante Urrelo &lt;diegoe@gnome.org&gt;, 2006, 2007 Apple Inc. , 2010, Martin Robinson &lt;mrobinson@webkit.org&gt;, 2010 Martin Robinson &lt;mrobinson@webkit.org&gt;, 2007, 2008 Alp Toker &lt;alp@atoker.com&gt;, 2007, 2008, 2009 Holger Hans Peter Freyther, 2007 Christian Dywan &lt;christian@twotoasts.de&gt;, 2008, 2009 Collabora Ltd. , 2009, 2010 Gustavo Noronha Silva &lt;gns@gnome.org&gt;, 2008 Holger Hans Peter Freyther &lt;zecke@selfish.org&gt;, 2008, 2012 Gustavo Noronha Silva, 2007 Luca Bruno &lt;lethalman88@gmail.com&gt;, 2009 Holger Hans Peter Freyther, 2009, 2010, 2011 Igalia S.L., 2012 Intel Inc., 2009 Jan Michael Alonzo &lt;jmalonzo@gmail.com&gt;, 2008 Jan Michael C. Alonzo, 2008 Luca Bruno &lt;lethalman88@gmail.com&gt;, 2011 Christian Dywan &lt;christian@lanedo.com&gt;, 2008, 2010 Collabora Ltd., 2009 Martin Robinson, Jan Michael C. Alonzo, 2008 Christian Dywan &lt;christian@imendio.com&gt;, 2008 Jan Michael C. Alonzo &lt;jmalonzo@unpluggable.com&gt;, 2009 Jan Michael C. Alonzo, 2009 Jan Alonzo &lt;jmalonzo@gmail.com&gt;, 2008, 2009 Jan Michael C. Alonzo, 2008 Gustavo Noronha Silva, 2008, 2009 Holger Hans Peter Freyther, 2011 Gustavo Noronha Silva &lt;gns@gnome.org&gt;, 2009 Movial Creative Technologies Inc., 2009 Jan Michael Alonzo &lt;jmalonzo@gmail.com&gt;, 2007, 2008, 2009 Christian Dywan &lt;christian@imendio.com&gt;, 2007 Xan Lopez &lt;xan@gnome.org&gt;, 2008 Jan Alonzo &lt;jmalonzo@unpluggable.com&gt;, 2008, 2009, 2010 Collabora Ltd., 2009, 2010, 2012 Igalia S.L., 2009 Bobby Powers, 2004, 2005 Apple Computer, Inc. , 2005 Apple Computer, Inc. , 2005, 2007 Apple Inc., 2005, 2008 Apple Inc., 2005, 2008, 2009 Apple Inc., 2003 Apple Computer, Inc. , 2003, 2004 Apple Computer, Inc. , 2006, 2008 Apple Inc., 2003-2004, International Business Machines, 2005, 2006 Apple Computer, Inc. , 2006, 2007, 2008, 2010 Apple Inc., 2002, 2003, 2004, 2005, 2006, 2007, 2008, 2009 Apple Inc., 2006, 2007, 2009 Apple Inc., 2002, 2003, 2004, 2005, 2006, 2007, 2009 Apple Inc., 2005, 2010 Apple Inc., 2005, 2006, 2007 Apple Inc., 2005, 2007, 2008, 2009 Apple Inc., 2006 Alexey Proskuryakov (ap@nypop.com), 2005, 2010 Apple, Inc. , 2008, 2009, 2010 Apple Inc., 2004 Apple Computer, Inc. , 2009 Apple Inc. , 2007, 2010 Apple Inc., 2009, 2011 Apple Inc., 2008, 2010 Nokia Corporation and/or its subsidiary(-ies), 2006, 2007, 2008, 2011 Apple Inc., 2006, 2007, 2008, 2009, 2011 Apple Inc., 2009, 2012 Apple Inc., 2005, 2011 Apple Inc. , 2008 Apple Inc. , 2007, 2010, 2012 Apple Inc., 2007, 2010, 2012 Apple Inc. , 2007, 2008 Apple Inc. , 2006, 2008 Apple Computer, Inc. , 2004 Apple Inc., 2003, 2004, 2005 Apple Computer, Inc. , 2006 David Smith (catfish.man@gmail.com), 2005, 2008, 2010 Apple Inc., 2003, 2005, 2006 Apple Computer, Inc. , 2003, 2004, 2005, 2007 Apple Inc. , 2009 Adam Barth. , 2005, 2006, 2007, 2008, 2009, 2010, 2011 Apple Inc., 2003, 2004, 2005, 2006 Apple Computer, Inc. , 2012 Apple Computer, Inc. , 2005, 2006, 2007 Apple Computer, Inc. , 2003, 2004, 2005, 2007 Apple Inc., 2005, 2012 Apple Computer, Inc. , 2003, 2004, 2005, 2012 Apple Computer, Inc. , 2005, 2006, 2007, 2011, 2012 Apple Inc., 2005, 2007, 2011 Apple Computer, Inc. , 2005, 2006, 2007, 2008, 2009, 2010, 2012 Apple Inc., 2005-2012 Apple Inc., 2005, 2006, 2007, 2008, 2009, 2012 Apple Inc., 2009 Nokia Corporation and/or its subsidiary(-ies), 2009 Girish Ramakrishnan &lt;girish@forwardbias.in&gt;, 2012 Nokia Corporation and/or its subsidiary(-ies), 2008,2009 Nokia Corporation and/or its subsidiary(-ies), 2007 Staikos Computing Services Inc.  &lt;info@staikos.net&gt;, 2007 Staikos Computing Services, Inc.  &lt;info@staikos.net&gt;, 2008, 2009 Nokia Corporation and/or its subsidiary(-ies), 2009 Robert Hogan &lt;robert@roberthogan.net&gt;, 2009 Jakub Wieczorek &lt;faw217@gmail.com&gt;, 2010 Robert Hogan &lt;robert@roberthogan.net&gt;, 2010 Holger Hans Peter Freyther, 2008,2009,2010 Nokia Corporation and/or its subsidiary(-ies), 2011 Andreas Kling &lt;kling@webkit.org&gt;, 2007 Staikos Computing Services Inc. &lt;info@staikos.net&gt;, 2010 INdT - Instituto Nokia de Tecnologia, 2010, 2012 Apple Inc., 2008, 2009, 2010 Nokia Corporation and/or its subsidiary(-ies), 2006 Michael Emmel mike.emmel@gmail.com, 2010 Girish Ramakrishnan &lt;girish@forwardbias.in&gt;, 2009, 2011 Nokia Corporation and/or its subsidiary(-ies), 2008-2012 Nokia Corporation and/or its subsidiary(-ies), 2011 Lindsay Mathieson &lt;lindsay.mathieson@gmail.com&gt;, 2011 Dawit Alemayehu  &lt;adawit@kde.org&gt;, 2005, 2006, 2007, 2009 Apple Inc., 2009, Julien Chaffraix &lt;jchaffraix@webkit.org&gt;, 2009 Torch Mobile Inc. (http:www.torchmobile.com/), 2009 Apple Computer, Inc. , 2006, 2007, 2008, 2009 Apple Inc. , 2006, 2007, 2009 Apple Inc. , 2010 Apple Inc. , 2007, 2008, 2009 Apple Inc., 2008 Brent Fulgham &lt;bfulgham@gmail.com&gt;., 2006, 2007, 2011 Apple Inc. , 2006, 2007, 2008, 2009, 2010 Apple Inc. , 2008 Matt Lilek &lt;webkit@mattlilek.com&gt;, 2006, 2007, 2011 Apple Inc., 2007 Apple, Inc. , 2005, 2006, 2007, 2008, 2009, 2011 Apple Inc. , 2006, 2007, 2008, 2009, 2010, 2011 Apple Inc. , 2006, 2007, 2008, 2009, 2010, 2011 Apple, Inc. , 2009, 2010, 2011 Appcelerator, Inc., 2011 Brent Fulgham., 2006, 2007, 2008, 2009, 2010 Apple, Inc. , 2007 Kevin Ollivier , 2009 Kevin Ollivier , 2007 Kevin Ollivier &lt;kevino@theolliviers.com&gt;, 2008 Kevin Ollivier &lt;kevino@theolliviers.com&gt;, 2009 Kevin Ollivier &lt;kevino@theolliviers.com&gt;, 2008 Kevin Ollivier. , 2010 Kevin Ollivier &lt;kevino@theolliviers.com&gt;, Kevin Ollivier , 2009 Kevin Ollivier. , 2007 Kevin Ollivier. , 2011 Samsung Electronics., 2012 SCEI, 2010 University of Szeged., 2010 University of Szeged, 2011 Nokia Inc., 2010, 2011 Nokia Inc., 2011 University of Szeged., 2010 Andras Becsi (abecsi@inf.u-szeged.hu), University of Szeged, 2011 Igalia SL, 2011 Motorola Mobility, Inc. , 2011 Brent Fulgham &lt;bfulgham@webkit.org&gt;, 2011 Igalia S.L, 2011 Benjamin Poulain &lt;benjamin@webkit.org&gt;, 2011 Zeno Albisser &lt;zeno@webkit.org&gt;, 2009, 2011 Igalia S.L., 2011, 2012 Igalia S.L., 2010, 2011 Nokia Corporation and/or its subsidiary(-ies), 2010 Juha Savolainen (juha.savolainen@weego.fi), 2010, 2011, 2012 Apple Inc., 2011, 2011 Apple Inc., 2011 Brent Fulgham &lt;bfulgham@webkit.org&gt;., 2010 Brent Fulgham &lt;bfulgham@webkit.org&gt;, 2009, 2011, 2012 Apple Inc., 2006, 2010, 2011 Apple Computer, Inc. , 2006, 2007, 2008, 2009, 2010, 2011 Apple Inc., 2006-2008 the V8 project authors., 2010 the V8 project authors., 2006-2011, the V8 project authors., 2010 Sony Network Entertainment, 1998 John E. Bossom, 1999,2005 Pthreads-win32 contributors, 2010 Joanmarie Diggs, 2012 Sony Computer Entertainment Inc., 2011 Hewlett-Packard Development Company, L.P., Apple Inc., Portions Copyright (c) 2012 Igalia S.L., Portions Copyright (c) 2011 Motorola Mobility, Inc., Modifications Copyright 2006 Google Inc., or Portions Copyright (c) 2010 Motorola Mobility, Inc.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE COMPUTER, INC. OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>\n"
		L"  The \"ORGANIZATION\" is one of:<br>\n"
		L"  Google Inc., Apple Computer, Inc. (\"Apple\"), Google Inc. (\"Google\"), Google, Inc. (\"Google\"), Motorola Mobility, Inc., Code Aurora Forum, Inc., IBM Corp., Adam Barth. (\"Adam Barth\"), Google, Inc., Ericsson, Googl, Inc. (\"Google\"), Intel Corporation, Apple Inc. (\"Apple\"), Apple puter, Inc. (\"Apple\"), Apple Computer, Inc. (\"Apple\", Apple, Inc. (\"Apple\"), or Hewlett-Packard.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  3. Neither the name of the &lt;ORGANIZATION&gt; nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL APPLE COMPUTER, INC. OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addPixman()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>pixman</p>\n"
		L"<p>\n"
		L"  Copyright 1987, 1988, 1989, 1998  The Open Group<br>\n"
		L"  Copyright 1987, 1988, 1989 Digital Equipment Corporation<br>\n"
		L"  Copyright 1999, 2004, 2008 Keith Packard<br>\n"
		L"  Copyright 2000 SuSE, Inc.<br>\n"
		L"  Copyright 2000 Keith Packard, member of The XFree86 Project, Inc.<br>\n"
		L"  Copyright 2004, 2005, 2007, 2008, 2009, 2010 Red Hat, Inc.<br>\n"
		L"  Copyright 2004 Nicholas Miell<br>\n"
		L"  Copyright 2005 Lars Knoll & Zack Rusin, Trolltech<br>\n"
		L"  Copyright 2005 Trolltech AS<br>\n"
		L"  Copyright 2007 Luca Barbato<br>\n"
		L"  Copyright 2008 Aaron Plattner, NVIDIA Corporation<br>\n"
		L"  Copyright 2008 Rodrigo Kumpera<br>\n"
		L"  Copyright 2008 Andr\x00e9 Tupinamb\x00e1<br>\n"
		L"  Copyright 2008 Mozilla Corporation<br>\n"
		L"  Copyright 2008 Frederic Plourde<br>\n"
		L"  Copyright 2009, Oracle and/or its affiliates. All rights reserved.<br>\n"
		L"  Copyright 2009, 2010 Nokia Corporation\n"
		L"</p>\n"
		L"<p>Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:</p>\n"
		L"<p>The above copyright notice and this permission notice (including the next paragraph) shall be included in all copies or substantial portions of the Software.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addPcre()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>PCRE</p>\n"
		L"<p>\n"
		L"  PCRE is a library of functions to support regular expressions whose syntax and semantics are as close as possible to those of the Perl 5 language.<br>\n"
		L"  This is JavaScriptCore's variant of the PCRE library. While this library started out as a copy of PCRE, many of the features of PCRE have been removed.<br>\n"
		L"  Copyright (c) 1997-2005 University of Cambridge. All rights reserved.<br>\n"
		L"  Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:\n"
		L"</p>\n"
		L"<p>\n"
		L"  * Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  * Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  * Neither the name of the University of Cambridge nor the name of Apple Inc. nor the names of their contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addOpenSsl()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>OpenSSL</p>\n"
		L"<p>This product includes software developed by the OpenSSL Project for use in the OpenSSL Toolkit (http://www.openssl.org/)</p>\n"
		L"<p>\n"
		L"  ====================================================<br>\n"
		L"  Copyright (c) 1998-2011 The OpenSSL Project.  All rights reserved.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  3. All advertising materials mentioning features or use of this software must display the following acknowledgment:<br>\n"
		L"  \"This product includes software developed by the OpenSSL Project for use in the OpenSSL Toolkit. (http://www.openssl.org/)\"<br>\n"
		L"  4. The names \"OpenSSL Toolkit\" and \"OpenSSL Project\" must not be used to endorse or promote products derived from this software without prior written permission. For written permission, please contact openssl-core@openssl.org.<br>\n"
		L"  5. Products derived from this software may not be called \"OpenSSL\" nor may \"OpenSSL\" appear in their names without prior written permission of the OpenSSL Project.<br>\n"
		L"  6. Redistributions of any form whatsoever must retain the following acknowledgment:<br>\n"
		L"  \"This product includes software developed by the OpenSSL Project for use in the OpenSSL Toolkit (http://www.openssl.org/)\"\n"
		L"</p>\n"
		L"<p>\n"
		L"  THIS SOFTWARE IS PROVIDED BY THE OpenSSL PROJECT \"AS IS\" AND ANY EXPRESSED OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE OpenSSL PROJECT OR ITS CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.<br>\n"
		L"  ====================================================\n"
		L"</p>\n"
		L"<p>This product includes cryptographic software written by Eric Young(eay@cryptsoft.com).  This product includes software written by Tim Hudson (tjh@cryptsoft.com).</p>\n"
		L"<p>\n"
		L"  Original SSLeay License<br>\n"
		L"  --------------------------\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (C) 1995-1998 Eric Young (eay@cryptsoft.com)<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  This package is an SSL implementation written by Eric Young (eay@cryptsoft.com).<br>\n"
		L"  The implementation was written so as to conform with Netscapes SSL.\n"
		L"</p>\n"
		L"<p>This library is free for commercial and non-commercial use as long as the following conditions are aheared to.  The following conditions apply to all code found in this distribution, be it the RC4, RSA, lhash, DES, etc., code; not just the SSL code.  The SSL documentation included with this distribution is covered by the same copyright terms except that the holder is Tim Hudson (tjh@cryptsoft.com).</p>\n"
		L"<p>\n"
		L"  Copyright remains Eric Young's, and as such any Copyright notices in the code are not to be removed.<br>\n"
		L"  If this package is used in a product, Eric Young should be given attribution as the author of the parts of the library used.<br>\n"
		L"  This can be in the form of a textual message at program startup or in documentation (online or textual) provided with the package.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  3. All advertising materials mentioning features or use of this software must display the following acknowledgement:<br>\n"
		L"  \"This product includes cryptographic software written by Eric Young (eay@cryptsoft.com)\"<br>\n"
		L"  The word 'cryptographic' can be left out if the rouines from the library being used are not cryptographic related :-).<br>\n"
		L"  4. If you include any Windows specific code (or a derivative thereof) from the apps directory (application code) you must include an acknowledgement:<br>\n"
		L"  \"This product includes software written by Tim Hudson <nobr>(tjh@cryptsoft.com)\"</nobr>\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY ERIC YOUNG \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>\n"
		L"  The licence and distribution terms for any publically available version or derivative of this code cannot be changed.  i.e. this code cannot simply be copied and put under another distribution licence<br>\n"
		L"  [including the GNU Public Licence.]\n"
		L"</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addLibxml2()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>libxml2</p>\n"
		L"<p>Copyright (C) 1998-2003 Daniel Veillard. All Rights Reserved.</p>\n"
		L"<p>Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:</p>\n"
		L"<p>The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FIT- NESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE DANIEL VEILLARD BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CON- NECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.</p>\n"
		L"<p>Except as contained in this notice, the name of Daniel Veillard shall not be used in advertising or otherwise to promote the sale, use or other dealings in this Software without prior written authorization from him.</p>\n"
		L"<p>  hash.c: chained hash tables</p>\n"
		L"<p>Reference: Your favorite introductory book on algorithms</p>\n"
		L"<p>Copyright (C) 2000 Bjorn Reese and Daniel Veillard.</p>\n"
		L"<p>Permission to use, copy, modify, and distribute this software for any purpose with or without fee is hereby granted, provided that the above copyright notice and this permission notice appear in all copies.</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED \"AS IS\" AND WITHOUT ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, WITHOUT LIMITATION, THE IMPLIED WARRANTIES OF MERCHANTIBILITY AND FITNESS FOR A PARTICULAR PURPOSE. THE AUTHORS AND CONTRIBUTORS ACCEPT NO RESPONSIBILITY IN ANY CONCEIVABLE MANNER.</p>\n"
		L"<p>Author: breese@users.sourceforge.net</p>\n"
		L"<p> list.c: lists handling implementation</p>\n"
		L"<p>Copyright (C) 2000 Gary Pennington and Daniel Veillard.</p>\n"
		L"<p>Permission to use, copy, modify, and distribute this software for any purpose with or without fee is hereby granted, provided that the above copyright notice and this permission notice appear in all copies.</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED \"AS IS\" AND WITHOUT ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, WITHOUT LIMITATION, THE IMPLIED WARRANTIES OF MERCHANTIBILITY AND FITNESS FOR A PARTICULAR PURPOSE. THE AUTHORS AND CONTRIBUTORS ACCEPT NO RESPONSIBILITY IN ANY CONCEIVABLE MANNER.</p>\n"
		L"<p>Author: Gary.Pennington@uk.sun.com</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addLibjpegTurbo()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>libjpeg-turbo</p>\n"
		L"<p>This software is based in part on the work of the Independent JPEG Group.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addLibjpeg()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>libjpeg</p>\n"
		L"<p>This software is based in part on the work of the Independent JPEG Group.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addIcuBrowser()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>ICU</p>\n"
		L"<p>\n"
		L"  ICU License - ICU 1.8.1 and later<br>\n"
		L"  COPYRIGHT AND PERMISSION NOTICE\n"
		L"</p>\n"
		L"<p>Copyright (c) 1995-2009 International Business Machines Corporation and others All rights reserved.</p>\n"
		L"<p>Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, provided that the above copyright notice(s) and this permission notice appear in all copies of the Software and that both the above copyright notice(s) and this permission notice appear in supporting documentation.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF THIRD PARTY RIGHTS. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES, OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.</p>\n"
		L"<p>Except as contained in this notice, the name of a copyright holder shall not be used in advertising or otherwise to promote the sale, use or other dealings in this Software without prior written authorization of the copyright holder.</p>\n"
		L"<p>All trademarks and registered trademarks mentioned herein are the property of their respective owners.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addFreeTypeBrowser()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>FreeType 2</p>\n"
		L"<p>Portions of this software are copyright \x00a9 2012 The FreeType Project (www.freetype.org). All rights reserved.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addExpat()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>expat</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1998, 1999, 2000 Thai Open Source Software Center Ltd and Clark Cooper<br>\n"
		L"  Copyright (c) 2001, 2002, 2003 Expat maintainers.\n"
		L"</p>\n"
		L"<p>Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:</p>\n"
		L"<p>The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addDtoa()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>dtoa</p>\n"
		L"<p>The author of this software is David M. Gay.</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1991, 2000, 2001 by Lucent Technologies.<br>\n"
		L"  Copyright (C) 2002, 2005, 2006, 2007, 2008, 2010 Apple Inc. All rights reserved.\n"
		L"</p>\n"
		L"<p>Permission to use, copy, modify, and distribute this software for any purpose without fee is hereby granted, provided that this entire notice is included in all copies of any software which is or includes a copy or modification of this software and in all copies of the supporting documentation for such software.</p>\n"
		L"<p>THIS SOFTWARE IS BEING PROVIDED \"AS IS\", WITHOUT ANY EXPRESS OR IMPLIED WARRANTY. IN PARTICULAR, NEITHER THE AUTHOR NOR LUCENT MAKES ANY REPRESENTATION OR WARRANTY OF ANY KIND CONCERNING THE MERCHANTABILITY OF THIS SOFTWARE OR ITS FITNESS FOR ANY PARTICULAR PURPOSE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addCurl()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>cURL</p>\n"
		L"<p>Copyright (c) 1996 - 2012, Daniel Stenberg, &lt;daniel@haxx.se&gt;.</p>\n"
		L"<p>All rights reserved.</p>\n"
		L"<p>Permission to use, copy, modify, and distribute this software for any purpose with or without fee is hereby granted, provided that the above copyright notice and this permission notice appear in all copies.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF THIRD PARTY RIGHTS. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.</p>\n"
		L"<p>Except as contained in this notice, the name of a copyright holder shall not be used in advertising or otherwise to promote the sale, use or other dealings in this Software without prior written authorization of the copyright holder.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addInternetBrowserCairo()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_header.append(L"<p>\n"
		L"  <b>Internet Browser</b>\n"
		L"</p>\n"
		L"<img src=\"tex_notice_line\">\n"
		L"<br><br>\n");
	item->m_body.append(L"<p>cairo</p>\n"
		L"<p>This software is licensed under GNU Lesser General Public License Version 2.1  (\"LGPL\"). You can obtain a copy of the LGPL at http://doc.dl.playstation.net/doc/psvita-oss/.\x3000In compliance with the LGPL, the source code of the software is made available to you. For more information, please visit Sony Interactive Entertainment Inc.'s official website: http://doc.dl.playstation.net/doc/psvita-oss/. The copyright notice for the software can be found in the source code. Modification of the software for your own use and reverse engineering for debugging such modifications are permitted.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addCalendarLibical()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_header.append(L"<p>\n"
		L"  <b>Calendar</b>\n"
		L"</p>\n"
		L"<img src=\"tex_notice_line\">\n"
		L"<br><br>\n");
	item->m_body.append(L"<p>libical</p>\n"
		L"<p>\n"
		L"  The Original Code is libical.<br>\n"
		L"  The Initial Developer of the Original Code is Eric Busboom\n"
		L"</p>\n"
		L"<p>The Source Code version of this software is available under the terms of Mozilla Public License version 1.0 (\"MPL\"). In compliance with the MPL, the Source Code of Modification made to the Original Code by Sony Interactive Entertainment Inc. is made available to you at our official website: http://doc.dl.playstation.net/doc/psvita-oss/.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addStrlcpy()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>strlcpy</p>\n"
		L"<p>Copyright (c) 1998 Todd C. Miller &lt;Todd.Miller@courtesan.com&gt;</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  3. All advertising materials mentioning features or use of this software must display the following acknowledgement:<br>\n"
		L"     This product includes software developed by the NetBSD Foundation, Inc. and its contributors.<br>\n"
		L"  4. Neither the name of The NetBSD Foundation nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE NETBSD FOUNDATION, INC. AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addSquish()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>squish</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2006 Simon Brown      si@sjbrown.co.uk<br>\n"
		L"  Copyright (c) 2007 Ignacio Castano  icastano@nvidia.com\n"
		L"</p>\n"
		L"<p>Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:</p>\n"
		L"<p>The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addProtobuf()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>Protocol Buffers</p>\n"
		L"<p>\n"
		L"  Copyright 2008, Google Inc.<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  * Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  * Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  * Neither the name of Google Inc. nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addOpus()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>Opus</p>\n"
		L"<p>Copyright 2001-2011 Xiph.Org, Skype Limited, Octasic, Jean-Marc Valin, Timothy B. Terriberry, CSIRO, Gregory Maxwell, Mark Borgerding, Erik de Castro Lopo</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  - Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  - Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  - Neither the name of Internet Society, IETF or IETF Trust, nor the names of specific contributors, may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addNetBsd()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>NetBSD</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  3. All advertising materials mentioning features or use of this software must display the following acknowledgement: This product includes software developed by the NetBSD Foundation, Inc. and its contributors.<br>\n"
		L"  4. Neither the name of The NetBSD Foundation nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE NETBSD FOUNDATION, INC. AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1991, 1993<br>\n"
		L"    The Regents of the University of California.  All rights reserved.<br>\n"
		L"    This code is derived from software contributed to Berkeley by Berkeley Software Design, Inc.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1982, 1986, 1989, 1990, 1991, 1993, 1994<br>\n"
		L"    The Regents of the University of California.  All rights reserved.<br>\n"
		L"    (c) UNIX System Laboratories, Inc.<br>\n"
		L"    All or some portions of this file are derived from material licensed to the University of California by American Telephone and Telegraph Co. or Unix System Laboratories, Inc. and are reproduced herein with the permission of UNIX System Laboratories, Inc.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1992<br>\n"
		L"    The Regents of the University of California. All rights reserved.<br>\n"
		L"    This software was developed by the Computer Systems Engineering group at Lawrence Berkeley Laboratory under DARPA contract BG 91-66 and contributed to Berkeley.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1992, 1993<br>\n"
		L"    The Regents of the University of California.  All rights reserved.<br>\n"
		L"    This software was developed by the Computer Systems Engineering group at Lawrence Berkeley Laboratory under DARPA contract BG 91-66 and contributed to Berkeley.\n"
		L"</p>\n"
		L"<p>\n"
		L"    All advertising materials mentioning features or use of this software must display the following acknowledgement:\n"
		L"</p>\n"
		L"<p>\n"
		L"    This product includes software developed by the University of California, Lawrence Berkeley Laboratory.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1990-1997<br>\n"
		L"    This code is derived from the Stanford/CMU enet packet filter, (net/enet.c) distributed as part of 4.3BSD, and code contributed to Berkeley by Steven McCanne and Van Jacobson both of Lawrence Berkeley Laboratory.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1992, 1993<br>\n"
		L"    The Regents of the University of California.  All rights reserved.<br>\n"
		L"    This code is derived from software contributed to Berkeley by Stephen Deering of Stanford University.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1996-2001, 2003<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Jason R. Thorpe of the Numerical Aerospace Simulation Facility, NASA Ames Research Center.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997-1999, 2002<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Jason R. Thorpe of the Numerical Aerospace Simulation Facility, NASA Ames Research Center, and by Luke Mewburn.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997-1999<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Luke Mewburn.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997-1999<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Jason R. Thorpe of the Numerical Aerospace Simulation Facility, NASA Ames Research Center, and by Luke Mewburn.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997, 1998, 2003<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by J.T. Conklin, by Nathan J. Williams, and by Jason R. Thorpe.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997, 1998, 2000, 2001<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Jason R. Thorpe and Kevin M. Lahey of the Numerical Aerospace Simulation Facility, NASA Ames Research Center.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997, 1998, 1999, 2001, 2005<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Jason R. Thorpe and Kevin M. Lahey of the Numerical Aerospace Simulation Facility, NASA Ames Research Center.This code is derived from software contributed to The NetBSD Foundation by Charles M. Hannum.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1998<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Kevin M. Lahey of the Numerical Aerospace Simulation Facility, NASA Ames Research Center.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1998<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Public Access Networks Corporation (\"Panix\"). It was developed under contract to Panix by Eric Haszlakiewicz and Thor Lancelot Simon.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1999-2001<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by William Studnemund and Jason R. Thorpe.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2000<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2000<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Jun-ichiro itojun Hagino.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2001<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Klaus Klein.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2001<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Matt Thomas &lt;matt@3am-software.com&gt;.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2002<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Thor Lancelot Simon.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2002<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Jason R. Thorpe of Wasabi Systems, Inc.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2002<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Martin Husemann &lt;martin@NetBSD.org&gt;.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2003<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Jason R. Thorpe.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (C) 1995-1999, 2003<br>\n"
		L"    WIDE Project. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (C) 1996<br>\n"
		L"    Matt Thomas. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1996-1999<br>\n"
		L"    by Internet Software Consortium.<br>\n"
		L"    Permission to use, copy, modify, and distribute this software for any purpose with or without fee is hereby granted, provided that the above copyright notice and this permission notice appear in all copies.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2004<br>\n"
		L"    by Internet Systems Consortium, Inc. (\"ISC\")<br>\n"
		L"    Permission to use, copy, modify, and distribute this software for any purpose with or without fee is hereby granted, provided that the above copyright notice and this permission notice appear in all copies.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997<br>\n"
		L"    Jonathan Stone and Jason R. Thorpe.  All rights reserved.<br>\n"
		L"    This software is derived from information provided by Matt Thomas.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997<br>\n"
		L"    Joerg Wunsch.<br>\n"
		L"    This software is distributed with NO WARRANTIES, not even the implied warranties for MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.<br>\n"
		L"    Authors grant any other persons or organizations permission to use or modify this software as long as this message is kept with the software, all derivative works or modified versions.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1994-1996<br>\n"
		L"    Cronyx Engineering Ltd.<br>\n"
		L"    Author: Serge Vakulenko, &lt;vak@cronyx.ru&gt;<br>\n"
		L"    Heavily revamped to conform to RFC 1661.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2000<br>\n"
		L"    Jun-ichiro itojun Hagino &lt;itojun@iijlab.net&gt;.<br>\n"
		L"    This software is distributed with NO WARRANTIES, not even the implied warranties for MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.<br>\n"
		L"    Authors grant any other persons or organisations permission to use or modify this software as long as this message is kept with the software, all derivative works or modified versions.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1998<br>\n"
		L"    Niels Provos &lt;provos@citi.umich.edu&gt; All rights reserved.<br>\n"
		L"    Theo de Raadt &lt;deraadt@openbsd.org&gt; came up with the idea of using such a mathematical system to generate more random (yet non-repeating) ids to solve the resolver/named problem. But Niels designed the actual system based on the constraints.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1997-2000<br>\n"
		L"    Sony Computer Science Laboratories Inc. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1988, 1989<br>\n"
		L"    Stephen Deering.<br>\n"
		L"    This code is derived from software contributed to Berkeley by Stephen Deering of Stanford University.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1989-2002<br>\n"
		L"    Paul Mackerras. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2001<br>    Thomas Nordin &lt;nordin@openbsd.org&gt;\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2000-2001<br>\n"
		L"    Artur Grabowski &lt;art@openbsd.org&gt; All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2005<br>\n"
		L"    The NetBSD Foundation, Inc. All rights reserved.<br>\n"
		L"    This code is derived from software contributed to The NetBSD Foundation by Kentaro A. Kurahone.\n"
		L"</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addMd5()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>MD5</p>\n"
		L"<p>Copyright (C) 1991-2, RSA Data Security, Inc. Created 1991. All rights reserved.</p>\n"
		L"<p>License to copy and use this software is granted provided that it is identified as the \"RSA Data Security, Inc. MD5 Message-Digest Algorithm\" in all material mentioning or referencing this software or this function.</p>\n"
		L"<p>License is also granted to make and use derivative works provided that such works are identified as \"derived from the RSA Data Security, Inc. MD5 Message-Digest Algorithm\" in all material mentioning or referencing the derived work.</p>\n"
		L"<p>RSA Data Security, Inc. makes no representations concerning either the merchantability of this software or the suitability of this software for any particular purpose. It is provided \"as is\" without express or implied warranty of any kind.</p>\n"
		L"<p>These notices must be retained in any copies of any part of this documentation and/or software.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addLibusrsctp()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>libusrsctp</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2001-2008, by Cisco Systems, Inc. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Randall Stewart. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Michael Tuexen. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2001-2007, by Cisco Systems, Inc. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Randall Stewart. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Michael Tuexen. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2001-2007, by Cisco Systems, Inc. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Randall Stewart. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Michael Tuexen. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Brad Penoff. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2006-2007, by Cisco Systems, Inc. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Randall Stewart. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Michael Tuexen. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2006-2007, by Cisco Systems, Inc. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2011, by Randall Stewart. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2011, by Michael Tuexen. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2011, by Brad Penoff. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2001-2007, by Cisco Systems, Inc. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2011, by Randall Stewart. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2011, by Michael Tuexen. All rights reserved.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  a) Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  b) Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  c) Neither the name of Cisco Systems, Inc. nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2001-2007, by Cisco Systems, Inc. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Randall Stewart. All rights reserved.<br>\n"
		L"  Copyright (c) 2008-2012, by Michael Tuexen. All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (C) 1995, 1996, 1997, and 1998 WIDE Project.<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:<br>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  3. Neither the name of the project nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE PROJECT AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE PROJECT OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2010-2012, by Michael Tuexen. All rights reserved.<br>\n"
		L"  Copyright (c) 2010-2012, by Randall Stewart. All rights reserved.<br>\n"
		L"  Copyright (c) 2010-2012, by Robin Seggelmann. All rights reserved.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  a) Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  b) Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2011-2012 Irene Ruengeler<br>\n"
		L"  Copyright (c) 2011-2012 Michael Tuexen<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2009-2010 Brad Penoff<br>\n"
		L"  Copyright (c) 2009-2010 Humaira Kamal<br>\n"
		L"  Copyright (c) 2011-2012 Irene Ruengeler<br>\n"
		L"  Copyright (c) 2011-2012 Michael Tuexen<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2012 Michael Tuexen<br>\n"
		L"  Copyright (c) 2012 Irene Ruengeler<br>\n"
		L"  All rights reserved.<br>\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2012 Michael Tuexen<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1982, 1986, 1988, 1990, 1993<br>\n"
		L"  The Regents of the University of California.<br>\n"
		L"  Copyright (c) 2004 The FreeBSD Foundation<br>\n"
		L"  Copyright (c) 2004-2008 Robert N. M. Watson<br>\n"
		L"  Copyright (c) 2009-2010 Brad Penoff<br>\n"
		L"  Copyright (c) 2009-2010 Humaira Kamal<br>\n"
		L"  Copyright (c) 2011-2012 Irene Ruengeler<br>\n"
		L"  Copyright (c) 2011-2012 Michael Tuexen<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:<br>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE AUTHOR AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1982, 1986, 1990, 1993<br>\n"
		L"  The Regents of the University of California.  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1982, 1986, 1993<br>\n"
		L"  The Regents of the University of California.  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1987, 1993<br>\n"
		L"  The Regents of the University of California.<br>\n"
		L"  Copyright (c) 2005 Robert N. M. Watson<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1982, 1986, 1988, 1993<br>\n"
		L"  The Regents of the University of California.<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1991, 1993<br>\n"
		L"  The Regents of the University of California.  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1980, 1986, 1993<br>\n"
		L"  The Regents of the University of California.  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Copyright (c) 1982, 1986, 1990, 1993<br>\n"
		L"  The Regents of the University of California.  All rights reserved.\n"
		L"</p>\n"
		L"<p>\n"
		L"  Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:<br>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  4. Neither the name of the University nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE REGENTS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addLibtiff()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>libtiff</p>\n"
		L"<p>\n"
		L"  Copyright (C) 1988-1997 Sam Leffler<br>\n"
		L"  Copyright (C) 1991-1997 Silicon Graphics, Inc.\n"
		L"</p>\n"
		L"<p>Permission to use, copy, modify, distribute, and sell this software and its documentation for any purpose is hereby granted without fee, provided that (i) the above copyright notices and this permission notice appear in all copies of the software and related documentation, and (ii) the names of Sam Leffler and Silicon Graphics may not be used in any advertising or publicity relating to the software without the specific, prior written permission of Sam Leffler and Silicon Graphics.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS-IS\" AND WITHOUT WARRANTY OF ANY KIND, EXPRESS, IMPLIED OR OTHERWISE, INCLUDING WITHOUT LIMITATION, ANY WARRANTY OF MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE.</p>\n"
		L"<p>IN NO EVENT SHALL SAM LEFFLER OR SILICON GRAPHICS BE LIABLE FOR ANY SPECIAL, INCIDENTAL, INDIRECT OR CONSEQUENTIAL DAMAGES OF ANY KIND, OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER OR NOT ADVISED OF THE POSSIBILITY OF DAMAGE, AND ON ANY THEORY OF LIABILITY, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addJerasure()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>Jerasure 1.2A</p>\n"
		L"<p>\n"
		L"  Copyright (c) 2011, James S. Plank<br>\n"
		L"  All rights reserved.\n"
		L"</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  - Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  - Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  - Neither the name of the University of Tennessee nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addMpscQueue()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>Intrusive MPSC node-based queue</p>\n"
		L"<p>Copyright (c) 2010-2011 Dmitry Vyukov. All rights reserved.</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br><br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY DMITRY VYUKOV \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL DMITRY VYUKOV OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>The views and conclusions contained in the software and documentation are those of the authors and should not be interpreted as representing official policies, either expressed or implied, of Dmitry Vyukov. </p>");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addIcuSystem()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>ICU</p>\n"
		L"<p>\n"
		L"  ICU License - ICU 1.8.1 and later<br>\n"
		L"  COPYRIGHT AND PERMISSION NOTICE\n"
		L"</p>\n"
		L"<p>Copyright (c) 1995-2009 International Business Machines Corporation and others All rights reserved.</p>\n"
		L"<p>Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, provided that the above copyright notice(s) and this permission notice appear in all copies of the Software and that both the above copyright notice(s) and this permission notice appear in supporting documentation.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT OF THIRD PARTY RIGHTS. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR HOLDERS INCLUDED IN THIS NOTICE BE LIABLE FOR ANY CLAIM, OR ANY SPECIAL INDIRECT OR CONSEQUENTIAL DAMAGES, OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.</p>\n"
		L"<p>Except as contained in this notice, the name of a copyright holder shall not be used in advertising or otherwise to promote the sale, use or other dealings in this Software without prior written authorization of the copyright holder.</p>\n"
		L"<p>All trademarks and registered trademarks mentioned herein are the property of their respective owners.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addGiflib()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>giflib</p>\n"
		L"<p>The GIFLIB distribution is Copyright (c) 1997 Eric S. Raymond</p>\n"
		L"<p>Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:</p>\n"
		L"<p>The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addFreeTypeSystem()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>FreeType 2</p>\n"
		L"<p>Portions of this software are copyright \x00a9 2012 The FreeType Project (www.freetype.org).  All rights reserved.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addFreeBsd()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>FreeBSD</p>\n"
		L"<p>Copyright 1992-2010 The FreeBSD Project. All rights reserved.</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE FREEBSD PROJECT \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE FREEBSD PROJECT OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n"
		L"<p>The views and conclusions contained in the software and documentation are those of the authors and should not be interpreted as representing official policies, either expressed or implied, of the FreeBSD Project.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addCjson()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>cJSON</p>\n"
		L"<p>Copyright (c) 2009 Dave Gamble</p>\n"
		L"<p>Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:</p>\n"
		L"<p>The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.</p>\n"
		L"<p>THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addSystemSoftwareBlist()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_header.append(L"<p>\n"
		L"  <b>PlayStation\x00aeVita system software includes the following third-party open source software.</b>\n"
		L"</p>\n"
		L"<br><br><br>\n");
	item->m_body.append(L"<p>Blist</p>\n"
		L"<p>Copyright (c) 1998 Matthew Dillon.</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"  1. Redistributions of source code must retain the above copyright notice,this list of conditions and the following disclaimer.<br>\n"
		L"  2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"  3. All advertising materials mentioning features or use of this software must display the following acknowledgement:<br>\n"
		L"     This product includes software developed by the NetBSD Foundation, Inc. and its contributors.<br>\n"
		L"  4. Neither the name of The NetBSD Foundation nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.<br>\n"
		L"</p>\n"
		L"<p>THIS SOFTWARE IS PROVIDED BY THE NETBSD FOUNDATION, INC. AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.  IN NO EVENT SHALL THE FOUNDATION OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addMp3License()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>MPEG Layer-3 audio coding technology and patents licensed from Fraunhofer IIS and Thomson.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addSonyMusicPublishing()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>\n"
		L"  <center>Sony Music Publishing (Japan), Inc.</center>\n"
		L"</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addSkype()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>Copyright (c) 2006-2011, Skype Limited. All rights reserved.</p>\n"
		L"<p>Redistribution and use in source and binary forms, with or without modification, (subject to the limitations in the disclaimer below) are permitted provided that the following conditions are met:</p>\n"
		L"<p>\n"
		L"- Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.<br>\n"
		L"- Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.<br>\n"
		L"- Neither the name of Skype Limited, nor the names of specific contributors, may be used to endorse or promote products derived from this software without specific prior written permission.<br>\n"
		L"</p>\n"
		L"<p>NO EXPRESS OR IMPLIED LICENSES TO ANY PARTY'S PATENT RIGHTS ARE GRANTED BY THIS LICENSE. THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS \"AS IS\" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addLocationTechnology()
{
	if (m_isDolce)
		return;
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>This product includes technology provided by Skyhook Wireless, Inc. that is subject to copyright, trademark, patent and other intellectual property protections. All rights reserved.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addRsaBsafe()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"  <img src=\"tex_RSA\">\n"
		L"    <p>\n");
	if (m_plugin->m_locale != 0)
		item->m_body.append(L"      This product includes RSA BSAFE\x00ae Cryptographic software of EMC Corporation. RSA and BSAFE are registered trademarks or trademarks of EMC Corporation in the United States and other countries.\n");
	else
		item->m_body.append(L"      \x672c\x88fd\x54c1\x306f\x3001\x7c73\x56fdEMC\x30b3\x30fc\x30dd\x30ec\x30fc\x30b7\x30e7\x30f3\x306eRSA BSAFE\x00ae\x30bd\x30d5\x30c8\x30a6\x30a7\x30a2\x3092\x642d\x8f09\x3057\x3066\x3044\x307e\x3059\x3002RSA\x304a\x3088\x3073BSAFE\x306f\x7c73\x56fdEMC\x30b3\x30fc\x30dd\x30ec\x30fc\x30b7\x30e7\x30f3\x306e\x7c73\x56fd\x304a\x3088\x3073\x305d\x306e\x4ed6\x306e\x56fd\x306b\x304a\x3051\x308b\x5546\x6a19\x307e\x305f\x306f\x767b\x9332\x5546\x6a19\x3067\x3059\x3002\n");
	item->m_body.append(L"    </p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addQualcomm()
{
	if (m_isDolce)
		return;
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"  <img src=\"tex_qualcomm\">\n"
		L"  <p>\n"
		L"    <center>3G/Wi-Fi model is powered by Qualcomm.</center>\n"
		L"  </p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addRakuhira()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	if (sceRegMgrSrvGetRegion() == 1)
		item->m_body.append(L"<p>\x672c\x88fd\x54c1\x306f\x3001PUX\x682a\x5f0f\x4f1a\x793e\x306e\x624b\x66f8\x304d\x6587\x5b57\x8a8d\x8b58\x30a8\x30f3\x30b8\x30f3\"\x697d\x3072\x3089\x00ae\"\x3092\x4f7f\x7528\x3057\x3066\x3044\x307e\x3059\x3002\x697d\x3072\x3089\x306f\x30d1\x30ca\x30bd\x30cb\x30c3\x30af\x682a\x5f0f\x4f1a\x793e\x306e\x767b\x9332\x5546\x6a19\x3067\x3059\x3002</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addIwnn()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"  <img src=\"tex_iWnn\">\n"
		L"    <p>\n");
	if (m_plugin->m_locale != 0)
		item->m_body.append(L"      iWnn of OMRON SOFTWARE Co., Ltd. is used for conversion methods for Japanese language, and for phrase prediction methods for English and Other language.<br>\n");
	else
		item->m_body.append(L"      \x6587\x5b57\x5165\x529b\xff08\x4e88\x6e2c\x5909\x63db\xff09\x6a5f\x80fd\x306f\x3001\x30aa\x30e0\x30ed\x30f3\x30bd\x30d5\x30c8\x30a6\x30a7\x30a2(\x682a)\x306eiWnn\x3092\x4f7f\x7528\x3057\x3066\x3044\x307e\x3059\x3002<br>\n");
	item->m_body.append(L"      iWnn  \x00a9 OMRON SOFTWARE Co., Ltd. 2008-2011 All Rights Reserved.\n"
		L"    </p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addMpeg4Patent()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>THE FOREGOING PATENT LICENSE NOTICE OF MPEG LA, LLC SHALL APPLY EQUALLY WITH RESPECT TO THIS PRODUCT UNDER THE MPEG-4 VISUAL AND AVC PATENTS OWNED OR CONTROLLED BY AT&T CORP, AND ITS AFFILIATES.</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addAvcPatent()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"<p>THIS PRODUCT IS LICENSED UNDER THE AVC PATENT PORTFOLIO LICENSE FOR THE PERSONAL USE OF A CONSUMER OR OTHER USES IN WHICH IT DOES NOT RECEIVE REMUNERATION TO (i) ENCODE VIDEO IN COMPLIANCE WITH THE AVC STANDARD (\"AVC VIDEO\") AND/OR (ii) DECODE AVC VIDEO THAT WAS ENCODED BY A CONSUMER ENGAGED IN A PERSONAL ACTIVITY AND/OR WAS OBTAINED FROM A VIDEO PROVIDER LICENSED TO PROVIDE AVC VIDEO.  NO LICENSE IS GRANTED OR SHALL BE IMPLIED FOR ANY OTHER USE.  ADDITIONAL INFORMATION MAY BE OBTAINED FROM MPEG LA, L.L.C.  SEE HTTP://WWW.MPEGLA.COM</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addHdmi()
{
	if (!m_isDolce)
		return;
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"  <center><img src=\"tex_HDMI\"></center>\n"
		L"  <p>\n");
	if (m_plugin->m_locale != 0)
		item->m_body.append(L"    The terms HDMI and HDMI High-Definition Multimedia Interface, and the HDMI Logo are trademarks or registered trademarks of HDMI Licensing Administrator, Inc. in the United States and other countries.\n");
	else
		item->m_body.append(L"    HDMI\x3001High-Definition Multimedia Interface\x3001\x304a\x3088\x3073HDMI\x30ed\x30b4\x306f\x3001\x7c73\x56fd\x304a\x3088\x3073\x305d\x306e\x4ed6\x306e\x56fd\x306b\x304a\x3051\x308bHDMI Licensing Administrator, Inc. \x306e\x5546\x6a19\x307e\x305f\x306f\x3001\x767b\x9332\x5546\x6a19\x3067\x3059\x3002\n");
	item->m_body.append(L"  </p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addFontworks()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"  <center><img src=\"tex_Fontworks\"></center>\n"
		L"  <p>\n");
	if (m_plugin->m_locale != 0)
		item->m_body.append(L"    All of the Japanese fonts and some part of the Latin fonts in this machine use characters provided by Fontworks Inc.\n");
	else
		item->m_body.append(L"    \x65e5\x672c\x8a9e\x30d5\x30a9\x30f3\x30c8\x304a\x3088\x3073\x6b27\x6587\x30d5\x30a9\x30f3\x30c8\x306e\x4e00\x90e8\x306f\x3001\x30d5\x30a9\x30f3\x30c8\x30ef\x30fc\x30af\x30b9\x682a\x5f0f\x4f1a\x793e\x306e\x6587\x5b57\x3092\x4f7f\x7528\x3057\x3066\x3044\x307e\x3059\x3002\n");
	item->m_body.append(L"  </p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addAsiaFont()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"  <p>\n"
		L"    <img src=\"tex_Asiasoft\">\n"
		L"  </p>\n");
	item->m_body.append(L"  <p>\n");
	if (m_plugin->m_locale == 9)
		item->m_body.append(L"    \xc774 \xc18c\xd504\xd2b8\xc6e8\xc5b4\xc5d0 \xc0ac\xc6a9\xb41c AsiaFont\xc758 \xc800\xc791\xad8c \xbc0f \xc9c0\xc801 \xc7ac\xc0b0\xad8c\xc740  (\xc8fc)\xc544\xc2dc\xc544\xc18c\xd504\xd2b8\xc5d0 \xc788\xc2b5\xb2c8\xb2e4.\n");
	else
		item->m_body.append(L"    AsiaFont from Asiasoft Co., Ltd. have been installed, AsiaFont\x00ae is a registered trademark of Asiasoft Co., Ltd.\n");
	item->m_body.append(L"  </p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addNetFront()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_body.append(L"  <img src=\"tex_access_netfront_r\">\n"
		L"  <p>\n");
	if (m_plugin->m_locale != 0)
		item->m_body.append(L"    This product contains NetFront Browser of ACCESS CO., LTD.<br>\n"
		L"    ACCESS, ACCESS logo and NetFront are registered trademarks or trademarks of ACCESS CO., LTD. in the United States, Japan and/or other countries.<br>\n");
	else
		item->m_body.append(L"    \x672c\x88fd\x54c1\x306f\x3001\x682a\x5f0f\x4f1a\x793eACCESS\x306eNetFront Browser\x3092\x642d\x8f09\x3057\x3066\x3044\x307e\x3059\x3002<br>\n"
		L"    ACCESS\x3001ACCESS\x30ed\x30b4\x3001NetFront\x306f\x3001\x65e5\x672c\x56fd\x3001\x7c73\x56fd\x3001\x304a\x3088\x3073\x305d\x306e\x4ed6\x306e\x56fd\x306b\x304a\x3051\x308b\x682a\x5f0f\x4f1a\x793eACCESS\x306e\x767b\x9332\x5546\x6a19\x307e\x305f\x306f\x5546\x6a19\x3067\x3059\x3002<br>\n");
	item->m_body.append(L"    \x00a9 2010 ACCESS CO., LTD. All rights reserved.  </p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::addPlayStationTrademarks()
{
	LegalNoticeItem *item = new LegalNoticeItem(false, kNoticeSpacer);
	item->m_header = L"<br><br><br><br>\n";

	wstring msg = m_plugin->GetString(IDParam("", 0xC7F4B209u));
	item->m_body.append(L"<p>\n");
	item->m_body.append(vshFormatMessage(msg.c_str(), L"<img src=\"tex_PSF_tm\">\n"));
	item->m_body.append(L"</p>\n");

	if (sceRegMgrSrvGetRegion() == 1)
		msg = m_plugin->GetString(IDParam("", 0xA885DCA2u));
	else
		msg = m_plugin->GetString(IDParam("", 0x824507B5u));
	item->m_body.append(L"<p>\n");
	item->m_body.append(vshFormatMessage(msg.c_str(),
					    L"<img src=\"tex_PS4_tm\">\n",
					    L"<img src=\"tex_PS3_tm\">\n",
					    L"<img src=\"tex_PS_Vita_tm\">\n",
					    L"<img src=\"tex_PSP_tm\">\n",
					    L"<img src=\"tex_PSN_tm\">\n"));
	item->m_body.append(L"</p>\n");

	msg = m_plugin->GetString(IDParam("", 0xB394452Au));
	item->m_body.append(L"<p>\n");
	item->m_body.append(msg);
	item->m_body.append(L"</p>\n");
	m_items.push_back(item);
}

void LegalNoticeBuilder::buildAll()
{
	m_isDolce = (system::Model::GetType() == 1);
	addPlayStationTrademarks();
	addNetFront();
	addAsiaFont();
	addFontworks();
	addHdmi();
	addAvcPatent();
	addAvcPatent();
	addMpeg4Patent();
	addIwnn();
	addRakuhira();
	addQualcomm();
	addRsaBsafe();
	addLocationTechnology();
	addSkype();
	addSonyMusicPublishing();
	addMp3License();
	addSystemSoftwareBlist();
	addCjson();
	addFreeBsd();
	addFreeTypeSystem();
	addGiflib();
	addIcuSystem();
	addMpscQueue();
	addJerasure();
	addLibjpeg();
	addLibtiff();
	addLibusrsctp();
	addMd5();
	addNetBsd();
	addOpus();
	addProtobuf();
	addSquish();
	addStrlcpy();
	addCalendarLibical();
	addInternetBrowserCairo();
	addCurl();
	addDtoa();
	addExpat();
	addFreeTypeBrowser();
	addIcuBrowser();
	addLibjpeg();
	addLibjpegTurbo();
	addLibxml2();
	addOpenSsl();
	addPcre();
	addPixman();
	addWebKit();
	addPanoramicCameraOpenCv();
	addWelcomeParkFlann();
	addOpenCv();
}

void LegalNoticeBuilder::clear()
{
	m_plugin = NULL;
	for (vector<LegalNoticeItem *>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		if (*it != NULL) {
			delete *it;
			*it = NULL;
		}
	}
	m_items.clear();
	if (m_extraReader != NULL) {
		delete m_extraReader;
		m_extraReader = NULL;
	}
}

void LegalNoticeBuilder::syncExtraLicenses()
{
	vector<LegalNoticeItem *>::iterator it = m_items.begin();
	while (it != m_items.end()) {
		if ((*it)->m_isExtra)
			break;
		++it;
	}

	if (m_extraReader->checkAvailable()) {
		if (it == m_items.end())
			m_extraReader->loadInto(this);
	} else {
		while (it != m_items.end()) {
			if (*it != NULL && (*it)->m_isExtra)
				it = m_items.erase(it);
			else
				++it;
		}
	}
}

void LegalNoticeBuilder::renderHtml()
{
	syncExtraLicenses();
	m_html.clear();
	if (m_items.empty())
		return;

	m_html.append(L"<html>\n  <body>\n");
	for (vector<LegalNoticeItem *>::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		if (*it != NULL) {
			m_html.append((*it)->m_header);
			m_html.append((*it)->m_body);
		}
	}
	m_html.append(L"    <br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br><br>\n  </body>\n</html>\n");
}
