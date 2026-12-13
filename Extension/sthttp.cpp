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

#include "sthttp.h"
#include "extension.h"
#include "stgameserver.h"
#include "sthttprequest.h"

static ISteamHTTP *GetHTTPPointer()
{
	return g_SteamTools.pSTGameServer->GetHTTP();
}

SteamToolsHTTP::SteamToolsHTTP() :
	m_CallbackHeadersReceived(this, &SteamToolsHTTP::OnHTTPHeadersReceived),
	m_CallbackDataReceived(this, &SteamToolsHTTP::OnHTTPDataReceived)
{
	this->typeHTTP = handlesys->CreateType("HTTPHandle", this, 0, NULL, NULL, myself->GetIdentity(), NULL);
}

SteamToolsHTTP::~SteamToolsHTTP()
{
	handlesys->RemoveType(this->typeHTTP, myself->GetIdentity());
}

HandleType_t SteamToolsHTTP::GetHTTPHandle(void)
{
	return this->typeHTTP;
}

void SteamToolsHTTP::RegisterRequest(SteamToolsHTTPRequest *pRequest)
{
	if (pRequest->request != INVALID_HTTPREQUEST_HANDLE)
	{
		this->m_Requests[pRequest->request] = pRequest;
	}
}

void SteamToolsHTTP::UnregisterRequest(SteamToolsHTTPRequest *pRequest)
{
	if (pRequest->request != INVALID_HTTPREQUEST_HANDLE)
	{
		this->m_Requests.erase(pRequest->request);
	}
}

SteamToolsHTTPRequest *SteamToolsHTTP::FindRequest(HTTPRequestHandle request)
{
	auto it = this->m_Requests.find(request);
	return (it == this->m_Requests.end()) ? NULL : it->second;
}

void SteamToolsHTTP::OnHTTPHeadersReceived(HTTPRequestHeadersReceived_t *pParam)
{
	SteamToolsHTTPRequest *pRequest = this->FindRequest(pParam->m_hRequest);
	if (pRequest != NULL)
	{
		pRequest->OnHTTPHeadersReceived(pParam);
	}
}

void SteamToolsHTTP::OnHTTPDataReceived(HTTPRequestDataReceived_t *pParam)
{
	SteamToolsHTTPRequest *pRequest = this->FindRequest(pParam->m_hRequest);
	if (pRequest != NULL)
	{
		pRequest->OnHTTPDataReceived(pParam);
	}
}

static void DelayedDeleteSteamToolsHTTPRequest(void *object)
{
	SteamToolsHTTPRequest *pRequest = reinterpret_cast<SteamToolsHTTPRequest *>(object);
	delete pRequest;
}

void SteamToolsHTTP::OnHandleDestroy(HandleType_t type, void *object)
{
	if (type == this->typeHTTP) /* Heaven forbid we ever offer another handle. */
	{
		smutils->AddFrameAction(DelayedDeleteSteamToolsHTTPRequest, object);
	}
}

bool SteamToolsHTTP::GetHandleApproxSize(HandleType_t type, void *object, unsigned int *pSize)
{
	if (type == this->typeHTTP && pSize) /* Heaven forbid we ever offer another handle. */
	{
		*pSize = sizeof(SteamToolsHTTPRequest);
		return true;
	}

	return false;
}
