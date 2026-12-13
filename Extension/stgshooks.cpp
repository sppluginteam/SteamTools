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

#include "stgshooks.h"
#include "extension.h"
//#include <steamtools/ticket.h> // ????
#include <isteamgameserver.h>
#include <smsdk_ext.h>
#include "stgameserver.h"

enum
{
	eUnhooked = 0,
	eHooking,
	eHooked
};

typedef bool (STEAMTOOLS_THISCALL *GSWasRestartRequestedFn)(ISteamGameServer *);
typedef void (STEAMTOOLS_THISCALL *GSLogOnAnonymousFn)(ISteamGameServer *);
typedef EBeginAuthSessionResult (STEAMTOOLS_THISCALL *GSBeginAuthSessionFn)(ISteamGameServer *, const void *, int, CSteamID);

/* The original implementations, grabbed right before the vtable was patched. */
static GSWasRestartRequestedFn g_pOrigWasRestartRequested = NULL;
static GSLogOnAnonymousFn g_pOrigLogOnAnonymous = NULL;
static GSBeginAuthSessionFn g_pOrigBeginAuthSession = NULL;

/* The single live instance of the hook manager; the trampolines need it. */
static SteamToolsGSHooks *g_pGSHooks = NULL;

static ISteamGameServer *GetGameServerPointer()
{
	return g_SteamTools.pSTGameServer->GetGameServer();
}

SteamToolsGSHooks::SteamToolsGSHooks()
{
	this->uHooked = eHooking;
	this->pFORR = forwards->CreateForward("SteamTools_RestartRequested", ET_Hook, 0, NULL);
	this->pFOTR = forwards->CreateForward("SteamTools_TokenRequested", ET_Ignore, 2, NULL, Param_String, Param_Cell);
	this->pOBAS = forwards->CreateForward("SteamTools_BeginAuthSession", ET_Ignore, 3, NULL, Param_Array, Param_Cell, Param_Cell);
	
	g_pGSHooks = this;

	ISteamGameServer *pGameServer = GetGameServerPointer();
	if (pGameServer)
	{
		this->AddHooks(pGameServer);
	}
	else
	{
		smutils->AddGameFrameHook(OurGameFrameHook);
	}
}

SteamToolsGSHooks::~SteamToolsGSHooks()
{
	this->RemoveHooks(GetGameServerPointer(), true);
	smutils->RemoveGameFrameHook(OurGameFrameHook);
	forwards->ReleaseForward(this->pFORR);
	forwards->ReleaseForward(this->pFOTR);
	forwards->ReleaseForward(this->pOBAS);

	if (g_pGSHooks == this)
		g_pGSHooks = NULL;
}

void SteamToolsGSHooks::LogOnAnonymous(ISteamGameServer *pGameServer)
{
	if (pGameServer == NULL)
	{
		/* Go away, this wrecks us if we want to use it later. Also; impossible. */
		return;
	}

	if (this->pFOTR->GetFunctionCount() == 0)
	{
		/* No plugin was loaded to handle this. Anon away; we can't break them. */
		g_pOrigLogOnAnonymous(pGameServer);
		return;
	}

	char pToken[256];
	pToken[0] = '\0';
	this->pFOTR->PushStringEx(pToken, sizeof(pToken), SM_PARAM_STRING_UTF8 | SM_PARAM_STRING_COPY, SM_PARAM_COPYBACK);
	this->pFOTR->PushCell(sizeof(pToken));
	this->pFOTR->Execute(NULL);

	pGameServer->LogOn(pToken);
}

EBeginAuthSessionResult SteamToolsGSHooks::BeginAuthSession(ISteamGameServer *pGameServer, const void *pAuthTicket, int cbAuthTicket, CSteamID steamID)
{
	if (this->pOBAS->GetFunctionCount() != 0)
	{
		char *pszAuthTicket = reinterpret_cast<char *>(const_cast<void *>(pAuthTicket));

		this->pOBAS->PushStringEx(pszAuthTicket, cbAuthTicket, SM_PARAM_STRING_BINARY | SM_PARAM_STRING_COPY, 0);
		this->pOBAS->PushCell(cbAuthTicket);
		this->pOBAS->PushCell(steamID.GetAccountID());
		this->pOBAS->Execute(NULL);
	}

	/* Let Steam authenticate the client as usual. */
	return g_pOrigBeginAuthSession(pGameServer, pAuthTicket, cbAuthTicket, steamID);
}

bool SteamToolsGSHooks::WasRestartRequested(ISteamGameServer *pGameServer) /* Mimic SteamTools. */
{
	bool bWasRestartRequested = g_pOrigWasRestartRequested(pGameServer);
	if (bWasRestartRequested && this->pFORR->GetFunctionCount() != 0)
	{
		cell_t Result = Pl_Continue;
		this->pFORR->Execute(&Result);
		bWasRestartRequested = (Result >= Pl_Handled);
	}

	return bWasRestartRequested;
}

bool STEAMTOOLS_THISCALL SteamToolsGSHooks::WasRestartRequestedTrampoline(ISteamGameServer *pGameServer)
{
	SteamToolsGSHooks *pThis = g_pGSHooks;
	if (pThis == NULL)
	{
		return g_pOrigWasRestartRequested(pGameServer);
	}

	return pThis->WasRestartRequested(pGameServer);
}

void STEAMTOOLS_THISCALL SteamToolsGSHooks::LogOnAnonymousTrampoline(ISteamGameServer *pGameServer)
{
	SteamToolsGSHooks *pThis = g_pGSHooks;
	if (pThis == NULL)
	{
		g_pOrigLogOnAnonymous(pGameServer);
		return;
	}

	pThis->LogOnAnonymous(pGameServer);
}

EBeginAuthSessionResult STEAMTOOLS_THISCALL SteamToolsGSHooks::BeginAuthSessionTrampoline(ISteamGameServer *pGameServer, const void *pAuthTicket, int cbAuthTicket, CSteamID steamID)
{
	SteamToolsGSHooks *pThis = g_pGSHooks;
	if (pThis == NULL)
	{
		return g_pOrigBeginAuthSession(pGameServer, pAuthTicket, cbAuthTicket, steamID);
	}

	return pThis->BeginAuthSession(pGameServer, pAuthTicket, cbAuthTicket, steamID);
}

void SteamToolsGSHooks::AddHooks(ISteamGameServer *pGameServer)
{
	if (this->uHooked == eHooked || pGameServer == NULL)
	{
		return;
	}

	int idxWasRestartRequested = SteamToolsHooks::GetVTableIndex(&ISteamGameServer::WasRestartRequested);
	int idxLogOnAnonymous = SteamToolsHooks::GetVTableIndex(&ISteamGameServer::LogOnAnonymous);
	int idxBeginAuthSession = SteamToolsHooks::GetVTableIndex(&ISteamGameServer::BeginAuthSession);

	if (!this->m_hWasRestartRequested.Hook(pGameServer, idxWasRestartRequested, (void *)&SteamToolsGSHooks::WasRestartRequestedTrampoline))
	{
		smutils->LogError(myself, "[SteamTools] Failed to hook ISteamGameServer::WasRestartRequested.");
		return;
	}
	g_pOrigWasRestartRequested = (GSWasRestartRequestedFn)this->m_hWasRestartRequested.GetOriginalFunction();

	if (!this->m_hLogOnAnonymous.Hook(pGameServer, idxLogOnAnonymous, (void *)&SteamToolsGSHooks::LogOnAnonymousTrampoline))
	{
		smutils->LogError(myself, "[SteamTools] Failed to hook ISteamGameServer::LogOnAnonymous.");
		this->m_hWasRestartRequested.Unhook();
		g_pOrigWasRestartRequested = NULL;
		return;
	}
	g_pOrigLogOnAnonymous = (GSLogOnAnonymousFn)this->m_hLogOnAnonymous.GetOriginalFunction();

	if (!this->m_hBeginAuthSession.Hook(pGameServer, idxBeginAuthSession, (void *)&SteamToolsGSHooks::BeginAuthSessionTrampoline))
	{
		smutils->LogError(myself, "[SteamTools] Failed to hook ISteamGameServer::BeginAuthSession.");
		this->m_hLogOnAnonymous.Unhook();
		this->m_hWasRestartRequested.Unhook();
		g_pOrigLogOnAnonymous = NULL;
		g_pOrigWasRestartRequested = NULL;
		return;
	}
	g_pOrigBeginAuthSession = (GSBeginAuthSessionFn)this->m_hBeginAuthSession.GetOriginalFunction();

	this->uHooked = eHooked;
}

void SteamToolsGSHooks::RemoveHooks(ISteamGameServer *pGameServer, bool destroyed)
{
	if (this->uHooked != eHooked)
	{
		return;
	}

	this->m_hBeginAuthSession.Unhook();
	this->m_hLogOnAnonymous.Unhook();
	this->m_hWasRestartRequested.Unhook();

	g_pOrigBeginAuthSession = NULL;
	g_pOrigLogOnAnonymous = NULL;
	g_pOrigWasRestartRequested = NULL;

	if (destroyed)
	{
		this->uHooked = eUnhooked;
		return;
	}

	this->uHooked = eHooking;
	smutils->AddGameFrameHook(OurGameFrameHook);
}

void OurGameFrameHook(bool simulating) /* What we do for SDK independence. */
{
	ISteamGameServer *pGameServer = GetGameServerPointer();
	if (pGameServer == NULL)
	{
		return;
	}

	g_SteamTools.pGSHooks->AddHooks(pGameServer);
	smutils->RemoveGameFrameHook(OurGameFrameHook);
}
