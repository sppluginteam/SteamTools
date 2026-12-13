/*
    This file is part of SourcePawn SteamTools.

    SourcePawn SteamTools is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, as per version 3 of the License.

    SourcePawn SteamTools is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with SourcePawn SteamTools.  If not, see <http://www.gnu.org/licenses/>.
	
	Author: Kyle Sanderson (KyleS).
*/

#include "stgchooks.h"
#include "extension.h"
#include "stgameserver.h"
#include <isteamgamecoordinator.h>

#ifdef _WIN32
#undef SendMessage
#endif

enum
{
	eUnhooked = 0,
	eHooking,
	eHooked
};

typedef EGCResults (STEAMTOOLS_THISCALL *GCSendMessageFn)(ISteamGameCoordinator *, uint32, const void *, uint32);
typedef bool (STEAMTOOLS_THISCALL *GCIsMessageAvailableFn)(ISteamGameCoordinator *, uint32 *);
typedef EGCResults (STEAMTOOLS_THISCALL *GCRetrieveMessageFn)(ISteamGameCoordinator *, uint32 *, void *, uint32, uint32 *);

/* The original implementations, grabbed right before the vtable was patched. */
static GCSendMessageFn g_pOrigSendMessage = NULL;
static GCIsMessageAvailableFn g_pOrigIsMessageAvailable = NULL;
static GCRetrieveMessageFn g_pOrigRetrieveMessage = NULL;

/* The single live instance of the hook manager; the trampolines need it. */
static SteamToolsGCHooks *g_pGCHooks = NULL;

static ISteamGameCoordinator *GetSteamGCPointer()
{
	return g_SteamTools.pSTGameServer->GetGameCoordinator();
}

SteamToolsGCHooks::SteamToolsGCHooks()
{
	this->uHooked = eHooking;
	this->pGCSendMsg = forwards->CreateForward("SteamTools_GCSendMessage", ET_Event, 3, NULL, Param_Cell, Param_String, Param_Cell);
	this->pGCMsgAvail = forwards->CreateForward("SteamTools_GCMsgAvailable", ET_Ignore, 1, NULL, Param_Cell);
	this->pGCRetMsg = forwards->CreateForward("SteamTools_GCRetrieveMessage", ET_Event, 4, NULL, Param_Cell, Param_String, Param_Cell, Param_Cell);

	g_pGCHooks = this;

	ISteamGameCoordinator *pGC = GetSteamGCPointer();
	if (pGC)
	{
		this->AddHooks(pGC);
	}
	else
	{
		smutils->AddGameFrameHook(OurGCGameFrameHook);
	}
}

SteamToolsGCHooks::~SteamToolsGCHooks()
{
	this->RemoveHooks(GetSteamGCPointer(), true);
	smutils->RemoveGameFrameHook(OurGCGameFrameHook);
	forwards->ReleaseForward(this->pGCSendMsg);
	forwards->ReleaseForward(this->pGCMsgAvail);
	forwards->ReleaseForward(this->pGCRetMsg);

	if (g_pGCHooks == this)
		g_pGCHooks = NULL;
}

EGCResults SteamToolsGCHooks::SendMessage(ISteamGameCoordinator *pGC, uint32 unMsgType, const void *pubData, uint32 cubData)
{
	cell_t Result = k_EGCResultOK;
	this->pGCSendMsg->PushCell(unMsgType);
	this->pGCSendMsg->PushStringEx(reinterpret_cast<char *>(const_cast<void *>(pubData)), cubData, SM_PARAM_STRING_BINARY | SM_PARAM_STRING_COPY, 0);
	this->pGCSendMsg->PushCell(cubData);
	this->pGCSendMsg->Execute(&Result);

	if (Result != k_EGCResultOK)
	{
		if (Result == -1)
		{
			Result = k_EGCResultOK;
		}

		return static_cast<EGCResults>(Result);
	}

	/* Nobody handled it: let Steam have the message. */
	return g_pOrigSendMessage(pGC, unMsgType, pubData, cubData);
}

bool SteamToolsGCHooks::IsMessageAvailable(ISteamGameCoordinator *pGC, uint32 *pcubMsgSize)
{
	if (this->pGCMsgAvail->GetFunctionCount() == 0)
	{
		return false;
	}

	uint32_t shill;
	if (!pcubMsgSize)
	{
		shill = 0;
		g_pOrigIsMessageAvailable(pGC, &shill);
		pcubMsgSize = &shill;
	}

	this->pGCMsgAvail->PushCell(*pcubMsgSize);
	this->pGCMsgAvail->Execute(NULL);
	return true;
}

EGCResults SteamToolsGCHooks::RetrieveMessage(ISteamGameCoordinator *pGC, uint32 *punMsgType, void *pubDest, uint32 cubDest, uint32 *pcubMsgSize)
{
	/* Don't trust a bitch, except for 2GD. https://www.youtube.com/watch?v=MgePh_YJgrc */
	cell_t Result = k_EGCResultOK;
	EGCResults res = g_pOrigRetrieveMessage(pGC, punMsgType, pubDest, cubDest, pcubMsgSize);
	if (punMsgType)
		this->pGCRetMsg->PushCell(*punMsgType);
	else
		this->pGCRetMsg->PushCell(0);

	if (pubDest)
		this->pGCRetMsg->PushStringEx(reinterpret_cast<char *>(pubDest), cubDest, SM_PARAM_STRING_BINARY | SM_PARAM_STRING_COPY, 0);
	else
		this->pGCRetMsg->PushStringEx(const_cast<char *>(""), 1, SM_PARAM_STRING_BINARY | SM_PARAM_STRING_COPY, 0);

	this->pGCRetMsg->PushCell(cubDest);

	if (pcubMsgSize)
		this->pGCRetMsg->PushCell(*pcubMsgSize);
	else
		this->pGCRetMsg->PushCell(0);

	this->pGCRetMsg->Execute(&Result);

	if (Result != k_EGCResultOK)
	{
		if (Result == -1)
		{
			Result = k_EGCResultOK;
		}

		return static_cast<EGCResults>(Result);
	}

	return res;
}

EGCResults STEAMTOOLS_THISCALL SteamToolsGCHooks::SendMessageTrampoline(ISteamGameCoordinator *pGC, uint32 unMsgType, const void *pubData, uint32 cubData)
{
	SteamToolsGCHooks *pThis = g_pGCHooks;
	if (pThis == NULL || pThis->pGCSendMsg->GetFunctionCount() == 0)
	{
		/* No plugin is interested, so behave exactly like Steam would. */
		return g_pOrigSendMessage(pGC, unMsgType, pubData, cubData);
	}

	return pThis->SendMessage(pGC, unMsgType, pubData, cubData);
}

bool STEAMTOOLS_THISCALL SteamToolsGCHooks::IsMessageAvailableTrampoline(ISteamGameCoordinator *pGC, uint32 *pcubMsgSize)
{
	/* This used to be a "post" hook: the original is called first and its
	 * result is what gets handed back to Steam. */
	bool res = g_pOrigIsMessageAvailable(pGC, pcubMsgSize);

	SteamToolsGCHooks *pThis = g_pGCHooks;
	if (pThis == NULL || !res || pThis->pGCMsgAvail->GetFunctionCount() == 0)
	{
		return res;
	}

	pThis->IsMessageAvailable(pGC, pcubMsgSize);
	return res;
}

EGCResults STEAMTOOLS_THISCALL SteamToolsGCHooks::RetrieveMessageTrampoline(ISteamGameCoordinator *pGC, uint32 *punMsgType, void *pubDest, uint32 cubDest, uint32 *pcubMsgSize)
{
	SteamToolsGCHooks *pThis = g_pGCHooks;
	if (pThis == NULL || pThis->pGCRetMsg->GetFunctionCount() == 0)
	{
		return g_pOrigRetrieveMessage(pGC, punMsgType, pubDest, cubDest, pcubMsgSize);
	}

	return pThis->RetrieveMessage(pGC, punMsgType, pubDest, cubDest, pcubMsgSize);
}

void SteamToolsGCHooks::AddHooks(ISteamGameCoordinator *pGC)
{
	if (this->uHooked == eHooked || pGC == NULL)
	{
		return;
	}

	int idxSendMessage = SteamToolsHooks::GetVTableIndex(&ISteamGameCoordinator::SendMessage);
	int idxIsMessageAvailable = SteamToolsHooks::GetVTableIndex(&ISteamGameCoordinator::IsMessageAvailable);
	int idxRetrieveMessage = SteamToolsHooks::GetVTableIndex(&ISteamGameCoordinator::RetrieveMessage);

	if (!this->m_hSendMessage.Hook(pGC, idxSendMessage, (void *)&SteamToolsGCHooks::SendMessageTrampoline))
	{
		smutils->LogError(myself, "[SteamTools] Failed to hook ISteamGameCoordinator::SendMessage.");
		return;
	}
	g_pOrigSendMessage = (GCSendMessageFn)this->m_hSendMessage.GetOriginalFunction();

	if (!this->m_hIsMessageAvailable.Hook(pGC, idxIsMessageAvailable, (void *)&SteamToolsGCHooks::IsMessageAvailableTrampoline))
	{
		smutils->LogError(myself, "[SteamTools] Failed to hook ISteamGameCoordinator::IsMessageAvailable.");
		this->m_hSendMessage.Unhook();
		g_pOrigSendMessage = NULL;
		return;
	}
	g_pOrigIsMessageAvailable = (GCIsMessageAvailableFn)this->m_hIsMessageAvailable.GetOriginalFunction();

	if (!this->m_hRetrieveMessage.Hook(pGC, idxRetrieveMessage, (void *)&SteamToolsGCHooks::RetrieveMessageTrampoline))
	{
		smutils->LogError(myself, "[SteamTools] Failed to hook ISteamGameCoordinator::RetrieveMessage.");
		this->m_hIsMessageAvailable.Unhook();
		this->m_hSendMessage.Unhook();
		g_pOrigIsMessageAvailable = NULL;
		g_pOrigSendMessage = NULL;
		return;
	}
	g_pOrigRetrieveMessage = (GCRetrieveMessageFn)this->m_hRetrieveMessage.GetOriginalFunction();

	this->uHooked = eHooked;
}

void SteamToolsGCHooks::RemoveHooks(ISteamGameCoordinator *pGC, bool destroyed)
{
	if (this->uHooked != eHooked)
	{
		return;
	}

	this->m_hRetrieveMessage.Unhook();
	this->m_hIsMessageAvailable.Unhook();
	this->m_hSendMessage.Unhook();

	g_pOrigRetrieveMessage = NULL;
	g_pOrigIsMessageAvailable = NULL;
	g_pOrigSendMessage = NULL;

	if (destroyed)
	{
		this->uHooked = eUnhooked;
		return;
	}

	this->uHooked = eHooking;
	smutils->AddGameFrameHook(OurGCGameFrameHook);
}

void OurGCGameFrameHook(bool simulating) /* What we do for SDK independence. */
{
	ISteamGameCoordinator *pGC = GetSteamGCPointer();
	if (pGC == NULL)
	{
		return;
	}

	g_SteamTools.pGCHooks->AddHooks(pGC);
	smutils->RemoveGameFrameHook(OurGCGameFrameHook);
}
