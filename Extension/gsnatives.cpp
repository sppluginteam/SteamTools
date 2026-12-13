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

#include "gsnatives.h"
#include "extension.h"
#include "stgameserver.h"
#include "sdk/isteamgameserver014.h"
#include "sdk/isteamnetworkingsockets012.h"

static bool IsSteamToolsLoaded(void)
{
	return (g_SteamTools.pSTGameServer->GetSteamClient() != NULL);
}

static ISteamGameServer *GetGSPointer(void)
{
	return g_SteamTools.pSTGameServer->GetGameServer();
}

static CSteamID CreateCommonCSteamID(IGamePlayer *pPlayer, const cell_t *params, unsigned char universeplace = 2, unsigned char typeplace = 3)
{
	return g_SteamTools.CreateCommonCSteamID(pPlayer, params, universeplace, typeplace);
}

static CSteamID CreateCommonCSteamID(uint32_t authid, const cell_t *params, unsigned char universeplace = 2, unsigned char typeplace = 3)
{
	return g_SteamTools.CreateCommonCSteamID(authid, params, universeplace, typeplace);
}

static cell_t sm_IsVACEnabled(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();
	
	if (pServer == NULL)
	{
		return 0;
	}
	
	return pServer->BSecure() ? 1 : 0;
}

static cell_t sm_GetPublicIP(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();
	
	if (pServer == NULL)
	{
		return 0;
	}

	uint32_t ipaddr = pServer->GetPublicIP();
	if (ipaddr == 0)
	{
		return 0;
	}
	
	cell_t *addr;
	pContext->LocalToPhysAddr(params[1], &addr);
	for (char iter = 3; iter > -1; --iter)
	{
		addr[(~iter) & 0x03] = (static_cast<unsigned char>(ipaddr >> (iter * 8)) & 0xFF); /* I hate you; SteamTools. */
	}
	
	return 1;
}

static cell_t sm_GetPublicIPCell(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return 0;
	}

	uint32_t ipaddr = pServer->GetPublicIP();
	if (ipaddr == 0)
	{
		return 0;
	}

	return ipaddr;
}

static cell_t sm_IsLoaded(IPluginContext *pContext, const cell_t *params)
{
	return IsSteamToolsLoaded() ? 1 : 0;
}

static cell_t sm_SetGameData(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return 0;
	}
	
	char *pData;
	pContext->LocalToString(params[1], &pData);
	
	pServer->SetGameData(pData);
	return 1;
}

static cell_t sm_SetGameDescription(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return 0;
	}
	
	char *pDesc;
	pContext->LocalToString(params[1], &pDesc);
	
	pServer->SetGameDescription(pDesc);
	return 1;
}

static cell_t sm_SetMapName(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return 0;
	}
	
	char *pMapName;
	pContext->LocalToString(params[1], &pMapName);
	
	pServer->SetMapName(pMapName);
	return 1;
}

static cell_t sm_IsConnected(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return 0;
	}

	return pServer->BLoggedOn() ? 1 : 0;
}

static cell_t sm_SetRule(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return 0;
	}

	char *pKey, *pValue;
	pContext->LocalToString(params[1], &pKey);
	pContext->LocalToString(params[2], &pValue);

	pServer->SetKeyValue(pKey, pValue);
	return 1;
}

static cell_t sm_ClearRules(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return 0;
	}

	pServer->ClearAllKeyValues();
	return 1;
}

static cell_t sm_SetAdvertiseServerActive(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer014 *pServer014 = g_SteamTools.pSTGameServer->GetGameServer014();
	if (pServer014 != NULL)
	{
		pServer014->SetAdvertiseServerActive(!!params[1]);
		return 1;
	}

	ISteamGameServer *pServer = GetGSPointer();
	if (pServer == NULL)
	{
		return 0;
	}

	pServer->EnableHeartbeats(!!params[1]);
	return 1;
}

static cell_t sm_ForceHeartbeat(IPluginContext *pContext, const cell_t *params)
{
	/* Deprecated no-op: newer Steamworks SDKs removed ISteamGameServer::ForceHeartbeat();
	   server list heartbeats are now sent implicitly by Steam. */
	return 0;
}

static cell_t sm_UserHasLicenseForApp(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return k_EUserHasLicenseResultNoAuth;
	}

	int client = params[1];
	if (client < 1 || client > playerhelpers->GetMaxClients())
	{
		return pContext->ThrowNativeError("Client index %d is invalid", client);
	}

	IGamePlayer *pPlayer = playerhelpers->GetGamePlayer(client);
	if (pPlayer == NULL || !pPlayer->IsConnected())
	{
		return pContext->ThrowNativeError("Client index %d is not connected", client);
	}
	
	CSteamID checkid = CreateCommonCSteamID(pPlayer, params, 3, 4);
	return pServer->UserHasLicenseForApp(checkid, params[2]);
}

static cell_t sm_UserHasLicenseForAppId(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return k_EUserHasLicenseResultNoAuth;
	}

	CSteamID checkid = CreateCommonCSteamID(params[1], params, 3, 4);
	return pServer->UserHasLicenseForApp(checkid, params[2]);
}

static cell_t sm_GetClientSteamID(IPluginContext *pContext, const cell_t *params)
{
	int client = params[1];
	if (client < 1 || client > playerhelpers->GetMaxClients())
	{
		return pContext->ThrowNativeError("Client index %d is invalid", client);
	}

	IGamePlayer *pPlayer = playerhelpers->GetGamePlayer(client);
	if (pPlayer == NULL || !pPlayer->IsConnected())
	{
		return pContext->ThrowNativeError("Client index %d is not connected", client);
	}

	CSteamID steamId = CreateCommonCSteamID(pPlayer, params, 4, 5);

	char *steamIdBuffer;
	pContext->LocalToString(params[2], &steamIdBuffer);

	int numBytes = g_pSM->Format(steamIdBuffer, params[3], "%llu", steamId.ConvertToUint64());
	numBytes++; // account for null terminator
	
	return numBytes;
}

static cell_t sm_GetUserGroupStatus(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return 0;
	}

	int client = params[1];
	if (client < 1 || client > playerhelpers->GetMaxClients())
	{
		return pContext->ThrowNativeError("Client index %d is invalid", client);
	}

	IGamePlayer *pPlayer = playerhelpers->GetGamePlayer(client);
	if (pPlayer == NULL || !pPlayer->IsConnected())
	{
		return pContext->ThrowNativeError("Client index %d is not connected", client);
	}

	CSteamID checkid = CreateCommonCSteamID(pPlayer, params, 3, 4);
	return pServer->RequestUserGroupStatus(checkid, CSteamID(params[2], k_EUniversePublic, k_EAccountTypeClan));
}

static cell_t sm_GetUserGroupStatusAuthID(IPluginContext *pContext, const cell_t *params)
{
	ISteamGameServer *pServer = GetGSPointer();

	if (pServer == NULL)
	{
		return false;
	}

	CSteamID checkid = CreateCommonCSteamID(params[1], params, 3, 4);
	return pServer->RequestUserGroupStatus(checkid, CSteamID(params[2], k_EUniversePublic, k_EAccountTypeClan));
}

static cell_t sm_GetFakeIP(IPluginContext *pContext, const cell_t *params)
{
	ISteamNetworkingSockets012 *pSockets = g_SteamTools.pSTGameServer->GetNetworkingSockets012();
	if (pSockets == NULL)
	{
		return 0;
	}

	SWFakeIPResult_t info;
	memset(&info, 0, sizeof(info));
	pSockets->GetFakeIP(0, &info);

	cell_t *pIP, *pPort;
	pContext->LocalToPhysAddr(params[1], &pIP);
	pContext->LocalToPhysAddr(params[2], &pPort);

	if (info.m_eResult != k_EResultOK)
	{
		return 0;
	}

	*pIP = info.m_unIP;
	*pPort = info.m_unPorts[0];

	return 1;
}

static sp_nativeinfo_t gsnatives[] = {
	{"SteamTools_IsVACEnabled",				sm_IsVACEnabled},
	{"SteamTools_GetPublicIP",				sm_GetPublicIP},
	{"SteamTools_GetPublicIPCell",				sm_GetPublicIPCell},
	{"SteamTools_IsLoaded",				sm_IsLoaded},
	{"SteamTools_SetGameData",				sm_SetGameData},
	{"SteamTools_SetGameDescription",	sm_SetGameDescription},
	{"SteamTools_SetMapName",	sm_SetMapName},
	{"SteamTools_IsConnected",				sm_IsConnected},
	{"SteamTools_SetRule",						sm_SetRule},
	{"SteamTools_ClearRules",						sm_ClearRules},
	{"SteamTools_SetAdvertiseServerActive",	sm_SetAdvertiseServerActive},
	{"SteamTools_GetFakeIP",				sm_GetFakeIP},
	{"SteamTools_ForceHeartbeat",				sm_ForceHeartbeat},
	{"SteamTools_HasLicenseForApp",			sm_UserHasLicenseForApp},
	{"SteamTools_HasLicenseForAppId",			sm_UserHasLicenseForAppId},
	{"SteamTools_GetClientSteamID",			sm_GetClientSteamID},
	{"SteamTools_GetUserGroupStatus",			sm_GetUserGroupStatus},
	{"SteamTools_GetUserGroupStatusAuthID",			sm_GetUserGroupStatusAuthID},
	{NULL,											NULL}
};

SteamToolsGSNatives::SteamToolsGSNatives()
{
	sharesys->AddNatives(myself, gsnatives);
}

SteamToolsGSNatives::~SteamToolsGSNatives()
{
	/* We tragically can't remove ourselves... hopefully no one uses this class, you know, like a class. */
}
