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

#include "stforwards.h"
#include <smsdk_ext.h>
#include <steam_gameserver.h> 

SteamToolsForwards::SteamToolsForwards() :
		m_CallbackGSClientApprove(this, &SteamToolsForwards::OnGSClientApprove),
		m_CallbackValidateTicket(this, &SteamToolsForwards::OnValidateTicket),
		m_CallbackSteamConnected(this, &SteamToolsForwards::OnSteamServersConnected),
		m_CallbackSteamConnectFailure(this, &SteamToolsForwards::OnSteamServersConnectFailure),
		m_CallbackSteamDisconnected(this, &SteamToolsForwards::OnSteamServersDisconnected),
		m_CallbackGroupStatus(this, &SteamToolsForwards::OnGroupStatusResult),
		m_CallbackUserStatsReceived(this, &SteamToolsForwards::OnUserStatsReceived),
		m_CallbackUserStatsUnloaded(this, &SteamToolsForwards::OnUserStatsUnloaded),
		m_CallbackUserStatsStored(this, &SteamToolsForwards::OnUserStatsStored)
{
	this->pFOVC = forwards->CreateForward("SteamTools_OnValidateClient", ET_Ignore, 2, NULL, Param_Cell, Param_Cell);
	this->pFOSSC = forwards->CreateForward("SteamTools_SteamServersConnected", ET_Ignore, 0, NULL);
	this->pFOSSCF = forwards->CreateForward("SteamTools_SteamServersConnectFailure", ET_Ignore, 1, NULL, Param_Cell);
	this->pFOSSD = forwards->CreateForward("SteamTools_SteamServersDisconnected", ET_Ignore, 1, NULL, Param_Cell);
	this->pFOCGS = forwards->CreateForward("SteamTools_OnClientGroupStatus", ET_Ignore, 4, NULL, Param_Cell, Param_Cell, Param_Cell, Param_Cell);

	this->pFUserStatsReceived = forwards->CreateForward("SteamTools_OnUserStatsReceived", ET_Ignore, 2, NULL, Param_Cell, Param_Cell);
	this->pFUserStatsUnloaded = forwards->CreateForward("SteamTools_OnUserStatsUnloaded", ET_Ignore, 1, NULL, Param_Cell);
	this->pFUserStatsStored = forwards->CreateForward("SteamTools_OnUserStatsStored", ET_Ignore, 2, NULL, Param_Cell, Param_Cell);
}

SteamToolsForwards::~SteamToolsForwards()
{
	forwards->ReleaseForward(this->pFOVC);
	forwards->ReleaseForward(this->pFOSSC);
	forwards->ReleaseForward(this->pFOSSCF);
	forwards->ReleaseForward(this->pFOSSD);
	forwards->ReleaseForward(this->pFOCGS);

	forwards->ReleaseForward(this->pFUserStatsReceived);
	forwards->ReleaseForward(this->pFUserStatsUnloaded);
	forwards->ReleaseForward(this->pFUserStatsStored);
}

void SteamToolsForwards::NotifyPawnValidateClient(Account_t parent, Account_t child)
{
	if (this->pFOVC->GetFunctionCount() != 0)
	{
		this->pFOVC->PushCell(parent);
		this->pFOVC->PushCell(child);
		this->pFOVC->Execute(NULL);
	}
}

void SteamToolsForwards::OnGSClientApprove(GSClientApprove_t *pApprove)
{
	this->NotifyPawnValidateClient(pApprove->m_OwnerSteamID.GetAccountID(), pApprove->m_SteamID.GetAccountID());
}

void SteamToolsForwards::OnValidateTicket(ValidateAuthTicketResponse_t *pTicket)
{
	this->NotifyPawnValidateClient(pTicket->m_OwnerSteamID.GetAccountID(), pTicket->m_SteamID.GetAccountID());
}

void SteamToolsForwards::OnSteamServersConnected(SteamServersConnected_t *pResponse)
{
	if (this->pFOSSC->GetFunctionCount() == 0)
	{
		return;
	}
	
	this->pFOSSC->Execute(NULL);
}

void SteamToolsForwards::OnSteamServersConnectFailure(SteamServerConnectFailure_t *pResponse)
{
	if (this->pFOSSCF->GetFunctionCount() == 0)
	{
		return;
	}
	
	this->pFOSSCF->PushCell(pResponse->m_eResult);
	this->pFOSSCF->Execute(NULL);
}

void SteamToolsForwards::OnSteamServersDisconnected(SteamServersDisconnected_t *pResponse)
{
	if (this->pFOSSD->GetFunctionCount() == 0)
	{
		return;
	}
	
	this->pFOSSD->PushCell(pResponse->m_eResult);
	this->pFOSSD->Execute(NULL);
}

void SteamToolsForwards::OnGroupStatusResult(GSClientGroupStatus_t *pResponse)
{
	if (this->pFOCGS->GetFunctionCount() == 0)
	{
		return;
	}

	this->pFOCGS->PushCell(pResponse->m_SteamIDUser.GetAccountID());
	this->pFOCGS->PushCell(pResponse->m_SteamIDGroup.GetAccountID());
	this->pFOCGS->PushCell(pResponse->m_bMember);
	this->pFOCGS->PushCell(pResponse->m_bOfficer);
	this->pFOCGS->Execute(NULL);
}

void SteamToolsForwards::OnUserStatsReceived(GSStatsReceived_t* pCallback)
{
	if (this->pFUserStatsReceived->GetFunctionCount() == 0)
	{
		return;
	}

	this->pFUserStatsReceived->PushCell(pCallback->m_steamIDUser.GetAccountID());
	this->pFUserStatsReceived->PushCell(pCallback->m_eResult);
	this->pFUserStatsReceived->Execute(NULL);
}

void SteamToolsForwards::OnUserStatsUnloaded(GSStatsUnloaded_t* pCallback)
{
	if (this->pFUserStatsUnloaded->GetFunctionCount() == 0)
	{
		return;
	}

	this->pFUserStatsUnloaded->PushCell(pCallback->m_steamIDUser.GetAccountID());
	this->pFUserStatsUnloaded->Execute(NULL);
}

void SteamToolsForwards::OnUserStatsStored(GSStatsStored_t* pCallback)
{
	if (this->pFUserStatsStored->GetFunctionCount() == 0)
		return;

	this->pFUserStatsStored->PushCell(pCallback->m_steamIDUser.GetAccountID());
	this->pFUserStatsStored->PushCell(pCallback->m_eResult);
	this->pFUserStatsStored->Execute(NULL);
}
