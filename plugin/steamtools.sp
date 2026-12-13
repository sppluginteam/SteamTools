/*
 * SteamTools tester
 *
 * A comprehensive test plugin for the SteamTools extension. Every native and
 * every forward of the extension is exercised by at least one command, so the
 * plugin can be used to verify that a server is set up correctly.
 *
 * Compile it with spcomp from SourceMod 1.12 or newer:
 *
 *   spcomp plugin/steamtools.sp -i Pawn/includes -i <sourcemod>/plugins/include
 */

#pragma semicolon 1

#include <sourcemod>
#include <steamtools>

#define PLUGIN_VERSION "1.0.0"

/* The name of the file that is used to test the "post body from file"
 * natives. It is created in the game directory when the plugin starts. */
#define TEST_POST_FILE "steamtools_test_post.txt"

/* The name of the file that the response body is written to by the
 * "write response body to file" natives. */
#define TEST_RESPONSE_FILE "steamtools_test_response.txt"

public Plugin myinfo =
{
	name        = "SteamTools Tester",
	author      = "SteamTools contributors",
	description = "Tests every native and forward of the SteamTools extension.",
	version     = PLUGIN_VERSION,
	url        = "https://github.com/sppluginteam/SteamTools"
};

/* Clients whose stats have been received. */
bool g_bHaveStats[MAXPLAYERS + 1];

/* The Steam ID of every client, indexed by client slot. */
char g_szSteamID[MAXPLAYERS + 1][64];

/* The pending group status request, if any. */
int g_iGroupStatusClient;
int g_iGroupStatusGroup;

/* The pending stats request, if any. */
int g_iStatsClient;
int g_iStatsAppID;

/* The AppID of the game that is running on the server. Steam needs it to
 * request the stats of a player. */
ConVar g_cvAppID;

/**
 * Returns the AppID of the game that is running on the server, as configured
 * with the sm_steamtools_appid convar.
 */
int GetConfiguredAppID()
{
	return g_cvAppID.IntValue;
}

/**
 * Creates the file that is used to test the "raw post body from file"
 * natives. The file is created in the game directory, which is the same
 * directory that the extension resolves relative paths against.
 */
void CreateTestPostFile()
{
	File file = OpenFile(TEST_POST_FILE, "w");
	if (file == null)
	{
		PrintToServer("[SteamTools] Could not create %s.", TEST_POST_FILE);
		return;
	}

	file.WriteString("SteamTools test body", false);
	file.Close();
}

public void OnPluginStart()
{
	g_cvAppID = CreateConVar("sm_steamtools_appid", "0",
		"AppID of the game that is running on the server. It is used to request the Steam stats of the players.");

	CreateTestPostFile();

	RegAdminCmd("sm_steamtools_status", Command_Status, ADMFLAG_ROOT, "Shows the status of the SteamTools extension.");
	RegAdminCmd("sm_steamtools_ip", Command_IP, ADMFLAG_ROOT, "Shows the public and the fake IP address of the server.");
	RegAdminCmd("sm_steamtools_setrule", Command_SetRule, ADMFLAG_ROOT, "Sets a master server rule.");
	RegAdminCmd("sm_steamtools_clearrules", Command_ClearRules, ADMFLAG_ROOT, "Removes all master server rules.");
	RegAdminCmd("sm_steamtools_setdesc", Command_SetDescription, ADMFLAG_ROOT, "Sets the game description of the server.");
	RegAdminCmd("sm_steamtools_setmap", Command_SetMapName, ADMFLAG_ROOT, "Sets the map name of the server.");
	RegAdminCmd("sm_steamtools_setgamedata", Command_SetGameData, ADMFLAG_ROOT, "Sets the game data of the server.");
	RegAdminCmd("sm_steamtools_heartbeat", Command_Heartbeat, ADMFLAG_ROOT, "Sends a heartbeat to the Steam master servers.");
	RegAdminCmd("sm_steamtools_advertise", Command_Advertise, ADMFLAG_ROOT, "Enables or disables advertising the server.");
	RegAdminCmd("sm_steamtools_groupstatus", Command_GroupStatus, ADMFLAG_ROOT, "Requests the group status of a client.");
	RegAdminCmd("sm_steamtools_groupstatusauthid", Command_GroupStatusAuthID, ADMFLAG_ROOT, "Requests the group status of an account.");
	RegAdminCmd("sm_steamtools_license", Command_License, ADMFLAG_ROOT, "Checks whether a client owns an application.");
	RegAdminCmd("sm_steamtools_licenseauthid", Command_LicenseAuthID, ADMFLAG_ROOT, "Checks whether an account owns an application.");
	RegAdminCmd("sm_steamtools_steamid", Command_SteamID, ADMFLAG_ROOT, "Shows the Steam ID of a client.");
	RegAdminCmd("sm_steamtools_requeststats", Command_RequestStats, ADMFLAG_ROOT, "Requests the Steam stats of a client.");
	RegAdminCmd("sm_steamtools_requeststatsauthid", Command_RequestStatsAuthID, ADMFLAG_ROOT, "Requests the Steam stats of an account.");
	RegAdminCmd("sm_steamtools_stat", Command_Stat, ADMFLAG_ROOT, "Shows an integer Steam stat of a client.");
	RegAdminCmd("sm_steamtools_statauthid", Command_StatAuthID, ADMFLAG_ROOT, "Shows an integer Steam stat of an account.");
	RegAdminCmd("sm_steamtools_statfloat", Command_StatFloat, ADMFLAG_ROOT, "Shows a float Steam stat of a client.");
	RegAdminCmd("sm_steamtools_statauthidfloat", Command_StatAuthIDFloat, ADMFLAG_ROOT, "Shows a float Steam stat of an account.");
	RegAdminCmd("sm_steamtools_achievement", Command_Achievement, ADMFLAG_ROOT, "Shows whether a client has unlocked an achievement.");
	RegAdminCmd("sm_steamtools_http", Command_HTTP, ADMFLAG_ROOT, "Performs an HTTP request through Steam.");
	RegAdminCmd("sm_steamtools_httpstream", Command_HTTPStream, ADMFLAG_ROOT, "Performs a streaming HTTP request through Steam.");
	RegAdminCmd("sm_steamtools_httppost", Command_HTTPPost, ADMFLAG_ROOT, "Performs an HTTP POST request through Steam.");
	RegAdminCmd("sm_steamtools_gcmsg", Command_GCSendMessage, ADMFLAG_ROOT, "Sends a message to the Steam game coordinator.");
	RegAdminCmd("sm_steamtools_httpraw", Command_HTTPRaw, ADMFLAG_ROOT, "Performs an HTTP request through Steam using the flat natives.");
	RegAdminCmd("sm_steamtools_httprawstream", Command_HTTPRawStream, ADMFLAG_ROOT, "Performs a streaming HTTP request through Steam using the flat natives.");
	RegAdminCmd("sm_steamtools_httprawpost", Command_HTTPRawPost, ADMFLAG_ROOT, "Performs an HTTP POST request through Steam using the flat natives.");

	PrintToServer("[SteamTools] Tester loaded (extension loaded: %s).",
		SteamTools_IsLoaded() ? "yes" : "no");
}

public void OnClientAuthorized(int client, const char[] auth)
{
	if (IsFakeClient(client))
	{
		return;
	}

	g_szSteamID[client][0] = '\0';

	if (SteamTools_GetClientSteamID(client, g_szSteamID[client], sizeof(g_szSteamID[client])))
	{
		PrintToServer("[SteamTools] Client %d has the Steam ID %s.", client, g_szSteamID[client]);
	}

	/* Ask Steam for the stats of this player; the answer arrives in
	 * SteamTools_OnUserStatsReceived(). */
	int appid = GetConfiguredAppID();
	if (appid > 0)
	{
		SteamTools_RequestStats(client, appid);
	}
}

public void OnClientDisconnect(int client)
{
	g_bHaveStats[client] = false;
	g_szSteamID[client][0] = '\0';
}

/* ------------------------------------------------------------------------- */
/* Commands                                                                   */
/* ------------------------------------------------------------------------- */

public Action Command_Status(int client, int args)
{
	ReplyToCommand(client, "[SteamTools] Extension loaded: %s", SteamTools_IsLoaded() ? "yes" : "no");
	ReplyToCommand(client, "[SteamTools] Connected to Steam: %s", SteamTools_IsConnected() ? "yes" : "no");
	ReplyToCommand(client, "[SteamTools] VAC enabled: %s", SteamTools_IsVACEnabled() ? "yes" : "no");
	return Plugin_Handled;
}

public Action Command_IP(int client, int args)
{
	int ip[4];
	if (SteamTools_GetPublicIP(ip))
	{
		ReplyToCommand(client, "[SteamTools] Public IP address: %d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] The public IP address is not known yet.");
	}

	int cell = SteamTools_GetPublicIPCell();
	ReplyToCommand(client, "[SteamTools] Public IP address (cell): %d", cell);

	int fakeip, fakeport;
	if (SteamTools_GetFakeIP(fakeip, fakeport))
	{
		ReplyToCommand(client, "[SteamTools] Fake IP address: %d (port %d)", fakeip, fakeport);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] The fake IP address is not known yet.");
	}
	return Plugin_Handled;
}

public Action Command_SetRule(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_setrule <key> <value>");
		return Plugin_Handled;
	}

	char key[128], value[256];
	GetCmdArg(1, key, sizeof(key));
	GetCmdArg(2, value, sizeof(value));

	if (SteamTools_SetRule(key, value))
	{
		ReplyToCommand(client, "[SteamTools] Rule '%s' set to '%s'.", key, value);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not set the rule (not connected to Steam?).");
	}
	return Plugin_Handled;
}

public Action Command_ClearRules(int client, int args)
{
	if (SteamTools_ClearRules())
	{
		ReplyToCommand(client, "[SteamTools] All rules cleared.");
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not clear the rules (not connected to Steam?).");
	}
	return Plugin_Handled;
}

public Action Command_SetDescription(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_setdesc <description>");
		return Plugin_Handled;
	}

	char description[128];
	GetCmdArg(1, description, sizeof(description));

	if (SteamTools_SetGameDescription(description))
	{
		ReplyToCommand(client, "[SteamTools] Game description set to '%s'.", description);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not set the game description.");
	}
	return Plugin_Handled;
}

public Action Command_SetMapName(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_setmap <map>");
		return Plugin_Handled;
	}

	char map[128];
	GetCmdArg(1, map, sizeof(map));

	if (SteamTools_SetMapName(map))
	{
		ReplyToCommand(client, "[SteamTools] Map name set to '%s'.", map);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not set the map name.");
	}
	return Plugin_Handled;
}

public Action Command_SetGameData(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_setgamedata <data>");
		return Plugin_Handled;
	}

	char data[256];
	GetCmdArg(1, data, sizeof(data));

	if (SteamTools_SetGameData(data))
	{
		ReplyToCommand(client, "[SteamTools] Game data set to '%s'.", data);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not set the game data.");
	}
	return Plugin_Handled;
}

public Action Command_Heartbeat(int client, int args)
{
	/* ForceHeartbeat is deprecated in the Steamworks SDK, but it is still part
	 * of the public API of the extension. */
	if (SteamTools_ForceHeartbeat())
	{
		ReplyToCommand(client, "[SteamTools] Heartbeat sent.");
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not send the heartbeat.");
	}
	return Plugin_Handled;
}

public Action Command_Advertise(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_advertise <0|1>");
		return Plugin_Handled;
	}

	char argument[16];
	GetCmdArg(1, argument, sizeof(argument));

	bool active = StringToInt(argument) != 0;

	if (SteamTools_SetAdvertiseServerActive(active))
	{
		ReplyToCommand(client, "[SteamTools] Advertising is now %s.", active ? "enabled" : "disabled");
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not change the advertising state.");
	}
	return Plugin_Handled;
}

public Action Command_GroupStatus(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_groupstatus <client> <group id>");
		return Plugin_Handled;
	}

	int target = GetCmdArgInt(1);
	int group = GetCmdArgInt(2);

	if (target <= 0 || target > MaxClients || !IsClientConnected(target))
	{
		ReplyToCommand(client, "[SteamTools] Invalid client.");
		return Plugin_Handled;
	}

	if (!SteamTools_GetUserGroupStatus(target, group))
	{
		ReplyToCommand(client, "[SteamTools] Could not request the group status (not connected to Steam?).");
		return Plugin_Handled;
	}

	g_iGroupStatusClient = target;
	g_iGroupStatusGroup = group;

	ReplyToCommand(client, "[SteamTools] Group status requested for client %d.", target);
	return Plugin_Handled;
}

public Action Command_GroupStatusAuthID(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_groupstatusauthid <authid> <group id>");
		return Plugin_Handled;
	}

	int authid = GetCmdArgInt(1);
	int group = GetCmdArgInt(2);

	if (!SteamTools_GetUserGroupStatusAuthID(authid, group))
	{
		ReplyToCommand(client, "[SteamTools] Could not request the group status (not connected to Steam?).");
		return Plugin_Handled;
	}

	g_iGroupStatusClient = 0;
	g_iGroupStatusGroup = group;

	ReplyToCommand(client, "[SteamTools] Group status requested for the account %d.", authid);
	return Plugin_Handled;
}

public Action Command_License(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_license <client> <app id>");
		return Plugin_Handled;
	}

	int target = GetCmdArgInt(1);
	int appid = GetCmdArgInt(2);

	if (target <= 0 || target > MaxClients || !IsClientConnected(target))
	{
		ReplyToCommand(client, "[SteamTools] Invalid client.");
		return Plugin_Handled;
	}

	EUserHasLicenseForAppResult result = SteamTools_HasLicenseForApp(target, appid);

	switch (result)
	{
		case k_EUserHasLicenseResultHasLicense:
		{
			ReplyToCommand(client, "[SteamTools] Client %d owns application %d.", target, appid);
		}
		case k_EUserHasLicenseResultDoesNotHaveLicense:
		{
			ReplyToCommand(client, "[SteamTools] Client %d does not own application %d.", target, appid);
		}
		default:
		{
			ReplyToCommand(client, "[SteamTools] Client %d is not authenticated by Steam.", target);
		}
	}
	return Plugin_Handled;
}

public Action Command_LicenseAuthID(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_licenseauthid <authid> <app id>");
		return Plugin_Handled;
	}

	int authid = GetCmdArgInt(1);
	int appid = GetCmdArgInt(2);

	EUserHasLicenseForAppResult result = SteamTools_HasLicenseForAppId(authid, appid);

	switch (result)
	{
		case k_EUserHasLicenseResultHasLicense:
		{
			ReplyToCommand(client, "[SteamTools] The account %d owns application %d.", authid, appid);
		}
		case k_EUserHasLicenseResultDoesNotHaveLicense:
		{
			ReplyToCommand(client, "[SteamTools] The account %d does not own application %d.", authid, appid);
		}
		default:
		{
			ReplyToCommand(client, "[SteamTools] The account %d is not authenticated by Steam.", authid);
		}
	}
	return Plugin_Handled;
}

public Action Command_SteamID(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_steamid <client>");
		return Plugin_Handled;
	}

	int target = GetCmdArgInt(1);
	if (target <= 0 || target > MaxClients || !IsClientConnected(target))
	{
		ReplyToCommand(client, "[SteamTools] Invalid client.");
		return Plugin_Handled;
	}

	char steamid[64];
	if (SteamTools_GetClientSteamID(target, steamid, sizeof(steamid)))
	{
		ReplyToCommand(client, "[SteamTools] Client %d has the Steam ID %s.", target, steamid);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not retrieve the Steam ID of client %d.", target);
	}
	return Plugin_Handled;
}

public Action Command_RequestStats(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_requeststats <client>");
		return Plugin_Handled;
	}

	int target = GetCmdArgInt(1);
	if (target <= 0 || target > MaxClients || !IsClientConnected(target))
	{
		ReplyToCommand(client, "[SteamTools] Invalid client.");
		return Plugin_Handled;
	}

	int appid = GetConfiguredAppID();
	if (appid <= 0)
	{
		ReplyToCommand(client, "[SteamTools] The AppID of the game is unknown. Set sm_steamtools_appid first.");
		return Plugin_Handled;
	}

	if (SteamTools_RequestStats(target, appid))
	{
		g_iStatsClient = target;
		g_iStatsAppID = appid;

		ReplyToCommand(client, "[SteamTools] Stats requested for client %d.", target);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not request the stats of client %d.", target);
	}
	return Plugin_Handled;
}

public Action Command_RequestStatsAuthID(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_requeststatsauthid <authid> <app id>");
		return Plugin_Handled;
	}

	int authid = GetCmdArgInt(1);
	int appid = GetCmdArgInt(2);

	if (SteamTools_RequestStatsAuthID(authid, appid))
	{
		g_iStatsClient = 0;
		g_iStatsAppID = appid;

		ReplyToCommand(client, "[SteamTools] Stats requested for the account %d.", authid);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Could not request the stats of the account %d.", authid);
	}
	return Plugin_Handled;
}

public Action Command_Stat(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_stat <client> <stat>");
		return Plugin_Handled;
	}

	int target = GetCmdArgInt(1);
	if (target <= 0 || target > MaxClients || !IsClientConnected(target))
	{
		ReplyToCommand(client, "[SteamTools] Invalid client.");
		return Plugin_Handled;
	}

	char key[128];
	GetCmdArg(2, key, sizeof(key));

	if (!g_bHaveStats[target])
	{
		ReplyToCommand(client, "[SteamTools] The stats of client %d have not been received yet.", target);
		return Plugin_Handled;
	}

	int value;
	if (SteamTools_GetStatCell(target, key, value))
	{
		ReplyToCommand(client, "[SteamTools] The stat '%s' of client %d is %d.", key, target, value);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] The stat '%s' of client %d is not available.", key, target);
	}
	return Plugin_Handled;
}

public Action Command_StatAuthID(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_statauthid <authid> <stat>");
		return Plugin_Handled;
	}

	int authid = GetCmdArgInt(1);

	char key[128];
	GetCmdArg(2, key, sizeof(key));

	int value;
	if (SteamTools_GetStatAuthIDCell(authid, key, value))
	{
		ReplyToCommand(client, "[SteamTools] The stat '%s' of the account %d is %d.", key, authid, value);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] The stat '%s' of the account %d is not available.", key, authid);
	}
	return Plugin_Handled;
}

public Action Command_StatFloat(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_statfloat <client> <stat>");
		return Plugin_Handled;
	}

	int target = GetCmdArgInt(1);
	if (target <= 0 || target > MaxClients || !IsClientConnected(target))
	{
		ReplyToCommand(client, "[SteamTools] Invalid client.");
		return Plugin_Handled;
	}

	char key[128];
	GetCmdArg(2, key, sizeof(key));

	float value;
	if (SteamTools_GetStatFloat(target, key, value))
	{
		ReplyToCommand(client, "[SteamTools] The stat '%s' of client %d is %f.", key, target, value);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] The stat '%s' of client %d is not available.", key, target);
	}
	return Plugin_Handled;
}

public Action Command_StatAuthIDFloat(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_statauthidfloat <authid> <stat>");
		return Plugin_Handled;
	}

	int authid = GetCmdArgInt(1);

	char key[128];
	GetCmdArg(2, key, sizeof(key));

	float value;
	if (SteamTools_GetStatAuthIDFloat(authid, key, value))
	{
		ReplyToCommand(client, "[SteamTools] The stat '%s' of the account %d is %f.", key, authid, value);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] The stat '%s' of the account %d is not available.", key, authid);
	}
	return Plugin_Handled;
}

public Action Command_Achievement(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_achievement <client> <achievement>");
		return Plugin_Handled;
	}

	int target = GetCmdArgInt(1);
	if (target <= 0 || target > MaxClients || !IsClientConnected(target))
	{
		ReplyToCommand(client, "[SteamTools] Invalid client.");
		return Plugin_Handled;
	}

	char name[128];
	GetCmdArg(2, name, sizeof(name));

	if (SteamTools_IsAchieved(target, name))
	{
		ReplyToCommand(client, "[SteamTools] Client %d has unlocked the achievement '%s'.", target, name);
	}
	else
	{
		ReplyToCommand(client, "[SteamTools] Client %d has not unlocked the achievement '%s'.", target, name);
	}
	return Plugin_Handled;
}

public Action Command_GCSendMessage(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_gcmsg <message type> <data>");
		return Plugin_Handled;
	}

	int type = GetCmdArgInt(1);

	char data[512];
	GetCmdArg(2, data, sizeof(data));

	EGCResults result = SteamTools_SendMessageToGC(type, data, strlen(data));

	switch (result)
	{
		case k_EGCResultOK:
		{
			ReplyToCommand(client, "[SteamTools] The message was sent to the game coordinator.");
		}
		case k_EGCResultNotLoggedOn:
		{
			ReplyToCommand(client, "[SteamTools] The client is not logged on to Steam.");
		}
		default:
		{
			ReplyToCommand(client, "[SteamTools] The message could not be sent (result %d).", result);
		}
	}
	return Plugin_Handled;
}

/* ------------------------------------------------------------------------- */
/* HTTP requests through the methodmap                                        */
/* ------------------------------------------------------------------------- */

public Action Command_HTTP(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_http <url>");
		return Plugin_Handled;
	}

	char url[512];
	GetCmdArg(1, url, sizeof(url));

	SteamToolsHTTPRequest request = new SteamToolsHTTPRequest(k_EHTTPMethodGET, url);
	if (request == null)
	{
		ReplyToCommand(client, "[SteamTools] Could not create the HTTP request.");
		return Plugin_Handled;
	}

	request.SetContextValue(client);
	request.SetUserAgentInfo("SteamTools Tester");
	request.SetNetworkActivityTimeout(30);
	request.SetAbsoluteTimeoutMS(10000);
	request.SetRequiresVerifiedCertificate(true);
	request.SetHeaderValue("X-SteamTools-Test", "1");
	request.SetGetOrPostParameter("source", "steamtools");
	request.SetCallbacks(OnHTTPCompleted, OnHTTPHeadersReceived, OnHTTPDataReceived);

	if (!request.Send())
	{
		ReplyToCommand(client, "[SteamTools] Could not send the HTTP request.");
		CloseHandle(request);
		return Plugin_Handled;
	}

	/* The request can be moved to the front or to the back of the queue. */
	request.Prioritize();
	request.Defer();

	ReplyToCommand(client, "[SteamTools] HTTP request for %s sent.", url);
	return Plugin_Handled;
}

public Action Command_HTTPStream(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_httpstream <url>");
		return Plugin_Handled;
	}

	char url[512];
	GetCmdArg(1, url, sizeof(url));

	SteamToolsHTTPRequest request = new SteamToolsHTTPRequest(k_EHTTPMethodGET, url);
	if (request == null)
	{
		ReplyToCommand(client, "[SteamTools] Could not create the HTTP request.");
		return Plugin_Handled;
	}

	request.SetContextValue(client);
	request.SetCallbacks(OnHTTPCompleted, OnHTTPHeadersReceived, OnHTTPDataReceived);

	if (!request.SendAndStreamResponse())
	{
		ReplyToCommand(client, "[SteamTools] Could not send the streaming HTTP request.");
		CloseHandle(request);
		return Plugin_Handled;
	}

	ReplyToCommand(client, "[SteamTools] Streaming HTTP request for %s sent.", url);
	return Plugin_Handled;
}

public Action Command_HTTPPost(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_httppost <url> <body>");
		return Plugin_Handled;
	}

	char url[512], body[512];
	GetCmdArg(1, url, sizeof(url));
	GetCmdArg(2, body, sizeof(body));

	SteamToolsHTTPRequest request = new SteamToolsHTTPRequest(k_EHTTPMethodPOST, url);
	if (request == null)
	{
		ReplyToCommand(client, "[SteamTools] Could not create the HTTP request.");
		return Plugin_Handled;
	}

	request.SetContextValue(client);
	request.SetRawPostBody("text/plain", body, strlen(body));

	/* The body can also be loaded from a file. The file is created when the
	 * plugin starts. */
	if (FileExists(TEST_POST_FILE))
	{
		request.SetRawPostBodyFromFile("text/plain", TEST_POST_FILE);
	}

	request.SetCallbacks(OnHTTPCompleted, OnHTTPHeadersReceived, OnHTTPDataReceived);

	if (!request.Send())
	{
		ReplyToCommand(client, "[SteamTools] Could not send the HTTP POST request.");
		CloseHandle(request);
		return Plugin_Handled;
	}

	ReplyToCommand(client, "[SteamTools] HTTP POST request for %s sent.", url);
	return Plugin_Handled;
}

/* ------------------------------------------------------------------------- */
/* HTTP requests through the flat natives                                     */
/* ------------------------------------------------------------------------- */

public Action Command_HTTPRaw(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_httpraw <url>");
		return Plugin_Handled;
	}

	char url[512];
	GetCmdArg(1, url, sizeof(url));

	Handle request = SteamTools_CreateHTTPRequest(k_EHTTPMethodGET, url);
	if (request == INVALID_HANDLE)
	{
		ReplyToCommand(client, "[SteamTools] Could not create the HTTP request.");
		return Plugin_Handled;
	}

	SteamTools_SetHTTPRequestContextValue(request, client);
	SteamTools_SetHTTPRequestNetworkActivityTimeout(request, 30);
	SteamTools_SetHTTPRequestAbsoluteTimeoutMS(request, 10000);
	SteamTools_SetHTTPRequestUserAgentInfo(request, "SteamTools Tester");
	SteamTools_SetHTTPRequestRequiresVerifiedCertificate(request, true);
	SteamTools_SetHTTPRequestHeaderValue(request, "X-SteamTools-Test", "raw");
	SteamTools_SetHTTPRequestGetOrPostParameter(request, "source", "steamtools");
	SteamTools_SetHTTPCallbacks(request, OnRawHTTPCompleted, OnRawHTTPHeadersReceived, OnRawHTTPDataReceived);

	if (!SteamTools_SendHTTPRequest(request))
	{
		ReplyToCommand(client, "[SteamTools] Could not send the HTTP request.");
		CloseHandle(request);
		return Plugin_Handled;
	}

	SteamTools_PrioritizeHTTPRequest(request);
	SteamTools_DeferHTTPRequest(request);

	ReplyToCommand(client, "[SteamTools] Raw HTTP request for %s sent.", url);
	return Plugin_Handled;
}

public Action Command_HTTPRawStream(int client, int args)
{
	if (args != 1)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_httprawstream <url>");
		return Plugin_Handled;
	}

	char url[512];
	GetCmdArg(1, url, sizeof(url));

	Handle request = SteamTools_CreateHTTPRequest(k_EHTTPMethodGET, url);
	if (request == INVALID_HANDLE)
	{
		ReplyToCommand(client, "[SteamTools] Could not create the HTTP request.");
		return Plugin_Handled;
	}

	SteamTools_SetHTTPRequestContextValue(request, client);
	SteamTools_SetHTTPCallbacks(request, OnRawHTTPCompleted, OnRawHTTPHeadersReceived, OnRawHTTPDataReceived);

	if (!SteamTools_SendHTTPRequestAndStreamResponse(request))
	{
		ReplyToCommand(client, "[SteamTools] Could not send the streaming HTTP request.");
		CloseHandle(request);
		return Plugin_Handled;
	}

	ReplyToCommand(client, "[SteamTools] Raw streaming HTTP request for %s sent.", url);
	return Plugin_Handled;
}

public Action Command_HTTPRawPost(int client, int args)
{
	if (args != 2)
	{
		ReplyToCommand(client, "[SteamTools] Usage: sm_steamtools_httprawpost <url> <body>");
		return Plugin_Handled;
	}

	char url[512], body[512];
	GetCmdArg(1, url, sizeof(url));
	GetCmdArg(2, body, sizeof(body));

	Handle request = SteamTools_CreateHTTPRequest(k_EHTTPMethodPOST, url);
	if (request == INVALID_HANDLE)
	{
		ReplyToCommand(client, "[SteamTools] Could not create the HTTP request.");
		return Plugin_Handled;
	}

	SteamTools_SetHTTPRequestContextValue(request, client);
	SteamTools_SetHTTPRequestRawPostBody(request, "text/plain", body, strlen(body));

	if (FileExists(TEST_POST_FILE))
	{
		SteamTools_SetHTTPRequestRawPostBodyFromFile(request, "text/plain", TEST_POST_FILE);
	}

	SteamTools_SetHTTPCallbacks(request, OnRawHTTPCompleted, OnRawHTTPHeadersReceived, OnRawHTTPDataReceived);

	if (!SteamTools_SendHTTPRequest(request))
	{
		ReplyToCommand(client, "[SteamTools] Could not send the HTTP POST request.");
		CloseHandle(request);
		return Plugin_Handled;
	}

	ReplyToCommand(client, "[SteamTools] Raw HTTP POST request for %s sent.", url);
	return Plugin_Handled;
}

/* ------------------------------------------------------------------------- */
/* HTTP callbacks (methodmap requests)                                        */
/* ------------------------------------------------------------------------- */

public void OnHTTPCompleted(Handle hRequest, bool bFailure, bool bRequestSuccessful,
	EHTTPStatusCode eStatusCode, any data1, any data2)
{
	if (bFailure)
	{
		PrintToServer("[SteamTools] The HTTP request failed (no response from the server).");
		CloseHandle(hRequest);
		return;
	}

	PrintToServer("[SteamTools] The HTTP request returned the status code %d (successful: %s).",
		eStatusCode, bRequestSuccessful ? "yes" : "no");

	SteamToolsHTTPRequest request = view_as<SteamToolsHTTPRequest>(hRequest);

	float flPercent;
	if (request.GetDownloadProgressPct(flPercent))
	{
		PrintToServer("[SteamTools] The download progress is %d%%.", RoundToNearest(flPercent * 100.0));
	}

	bool bTimedOut;
	if (request.GetWasTimedOut(bTimedOut) && bTimedOut)
	{
		PrintToServer("[SteamTools] The HTTP request timed out.");
	}

	int headerSize;
	if (request.GetResponseHeaderSize("Content-Type", headerSize) && headerSize > 0)
	{
		char header[256];
		if (request.GetResponseHeaderValue("Content-Type", header, sizeof(header)))
		{
			PrintToServer("[SteamTools] The Content-Type of the response is %s.", header);
		}
	}

	int size;
	if (request.GetResponseBodySize(size) && size > 0 && size <= 1024)
	{
		char body[1025];
		if (request.GetResponseBodyData(body, size))
		{
			PrintToServer("[SteamTools] Response body: %s", body);
		}
	}

	/* The body can also be fetched through a callback, which avoids the need
	 * for a fixed-size buffer. */
	request.GetResponseBodyCallback(OnHTTPBody, data1);

	/* And it can be written straight to a file. */
	request.WriteResponseBodyToFile(TEST_RESPONSE_FILE);

	CloseHandle(hRequest);
}

public void OnHTTPHeadersReceived(Handle hRequest, bool bFailure, any data1, any data2)
{
	PrintToServer("[SteamTools] The headers of the HTTP request have been received.");
}

public void OnHTTPDataReceived(Handle hRequest, bool bFailure, int offset, int bytesreceived,
	any data1, any data2)
{
	char chunk[1025];
	SteamToolsHTTPRequest request = view_as<SteamToolsHTTPRequest>(hRequest);
	if (request.GetStreamingResponseBodyData(offset, chunk, bytesreceived))
	{
		PrintToServer("[SteamTools] Received %d bytes of the HTTP response at offset %d.",
			bytesreceived, offset);
	}
	else
	{
		PrintToServer("[SteamTools] Could not read the chunk of the HTTP response at offset %d.",
			offset);
	}
}

public void OnHTTPBody(const char[] sData, any value)
{
	PrintToServer("[SteamTools] The HTTP response body has %d characters.", strlen(sData));
}

/* ------------------------------------------------------------------------- */
/* HTTP callbacks (flat native requests)                                      */
/* ------------------------------------------------------------------------- */

public void OnRawHTTPCompleted(Handle hRequest, bool bFailure, bool bRequestSuccessful,
	EHTTPStatusCode eStatusCode, any data1, any data2)
{
	if (bFailure)
	{
		PrintToServer("[SteamTools] The raw HTTP request failed (no response from the server).");
		CloseHandle(hRequest);
		return;
	}

	PrintToServer("[SteamTools] The raw HTTP request returned the status code %d (successful: %s).",
		eStatusCode, bRequestSuccessful ? "yes" : "no");

	float flPercent;
	if (SteamTools_GetHTTPDownloadProgressPct(hRequest, flPercent))
	{
		PrintToServer("[SteamTools] The raw download progress is %d%%.", RoundToNearest(flPercent * 100.0));
	}

	bool bTimedOut;
	if (SteamTools_GetHTTPRequestWasTimedOut(hRequest, bTimedOut) && bTimedOut)
	{
		PrintToServer("[SteamTools] The raw HTTP request timed out.");
	}

	int headerSize;
	if (SteamTools_GetHTTPResponseHeaderSize(hRequest, "Content-Type", headerSize) && headerSize > 0)
	{
		char header[256];
		if (SteamTools_GetHTTPResponseHeaderValue(hRequest, "Content-Type", header, sizeof(header)))
		{
			PrintToServer("[SteamTools] The raw Content-Type of the response is %s.", header);
		}
	}

	int size;
	if (SteamTools_GetHTTPResponseBodySize(hRequest, size) && size > 0 && size <= 1024)
	{
		char body[1025];
		if (SteamTools_GetHTTPResponseBodyData(hRequest, body, size))
		{
			PrintToServer("[SteamTools] Raw response body: %s", body);
		}
	}

	SteamTools_GetHTTPResponseBodyCallback(hRequest, OnRawHTTPBody, data1);
	SteamTools_WriteHTTPResponseBodyToFile(hRequest, TEST_RESPONSE_FILE);

	CloseHandle(hRequest);
}

public void OnRawHTTPHeadersReceived(Handle hRequest, bool bFailure, any data1, any data2)
{
	PrintToServer("[SteamTools] The headers of the raw HTTP request have been received.");
}

public void OnRawHTTPDataReceived(Handle hRequest, bool bFailure, int offset, int bytesreceived,
	any data1, any data2)
{
	char chunk[1025];
	if (SteamTools_GetHTTPStreamingResponseBodyData(hRequest, offset, chunk, bytesreceived))
	{
		PrintToServer("[SteamTools] Received %d bytes of the raw HTTP response at offset %d.",
			bytesreceived, offset);
	}
	else
	{
		PrintToServer("[SteamTools] Could not read the chunk of the raw HTTP response at offset %d.",
			offset);
	}
}

public void OnRawHTTPBody(const char[] sData, any value)
{
	PrintToServer("[SteamTools] The raw HTTP response body has %d characters.", strlen(sData));
}

/* ------------------------------------------------------------------------- */
/* Forwards                                                                   */
/* ------------------------------------------------------------------------- */

public void SteamTools_SteamServersConnected()
{
	PrintToServer("[SteamTools] Connected to the Steam servers.");
}

public void SteamTools_SteamServersConnectFailure(EResult result)
{
	PrintToServer("[SteamTools] Could not connect to the Steam servers (result %d).", result);
}

public void SteamTools_SteamServersDisconnected(EResult result)
{
	PrintToServer("[SteamTools] Disconnected from the Steam servers (result %d).", result);
}

public Action SteamTools_RestartRequested()
{
	PrintToServer("[SteamTools] The server has to be restarted because of a Steam update.");
	return Plugin_Continue;
}

public void SteamTools_TokenRequested(char[] sToken, int maxlen)
{
	/* Write a Game Server Login Token (GSLT) into sToken to authenticate the
	 * server instead of logging on anonymously. */
	PrintToServer("[SteamTools] A login token was requested (maximum length %d).", maxlen);
}

public void SteamTools_OnValidateClient(int ownerauthid, int authid)
{
	/* For family sharing users ownerauthid differs from authid. */
	PrintToServer("[SteamTools] The client %d was validated by the account %d.", authid, ownerauthid);
}

public void SteamTools_BeginAuthSession(const char[] authTicket, int length, int steamID)
{
	PrintToServer("[SteamTools] Beginning the authentication session of the account %d.", steamID);
}

public void SteamTools_OnClientGroupStatus(int authid, int groupid, bool isMember, bool isOfficer)
{
	PrintToServer("[SteamTools] The account %d is %s in the group %d.",
		authid, isMember ? (isOfficer ? "an officer" : "a member") : "not a member", groupid);

	if (g_iGroupStatusGroup == groupid)
	{
		PrintToServer("[SteamTools] The status was requested for the client %d.", g_iGroupStatusClient);
	}
}

public void SteamTools_OnUserStatsReceived(int authid, EResult result)
{
	if (result != k_EResultOK)
	{
		PrintToServer("[SteamTools] Could not receive the stats of the account %d (result %d).",
			authid, result);
		return;
	}

	PrintToServer("[SteamTools] Received the stats of the account %d.", authid);

	if (g_iStatsClient > 0)
	{
		PrintToServer("[SteamTools] The stats were requested for the client %d (app %d).",
			g_iStatsClient, g_iStatsAppID);
	}
	else
	{
		PrintToServer("[SteamTools] The stats were requested for the account %d (app %d).",
			authid, g_iStatsAppID);
	}

	for (int client = 1; client <= MaxClients; client++)
	{
		if (!IsClientConnected(client))
		{
			continue;
		}

		/* The account ID is the lower 32 bits of the Steam ID. */
		if (GetSteamAccountID(client) == authid)
		{
			g_bHaveStats[client] = true;
		}
	}
}

public void SteamTools_OnUserStatsUnloaded(int authid)
{
	PrintToServer("[SteamTools] The stats of the account %d have been unloaded.", authid);

	for (int client = 1; client <= MaxClients; client++)
	{
		g_bHaveStats[client] = false;
	}
}

public void SteamTools_OnUserStatsStored(int authid, EResult result)
{
	PrintToServer("[SteamTools] The stats of the account %d have been stored (result %d).",
		authid, result);
}

public EGCResults SteamTools_GCSendMessage(int unMsgType, const char[] pubData, int cubData)
{
	PrintToServer("[SteamTools] A message of type %d (%d bytes) is being sent to the game coordinator.",
		unMsgType, cubData);

	/* Returning k_EGCResultOK lets the extension send the message. */
	return k_EGCResultOK;
}

public void SteamTools_GCMsgAvailable(int cubData)
{
	PrintToServer("[SteamTools] A game coordinator message of %d bytes is available.", cubData);
}

public EGCResults SteamTools_GCRetrieveMessage(int punMsgType, const char[] pubDest, int cubDest,
	int pcubMsgSize)
{
	PrintToServer("[SteamTools] A game coordinator message of type %d has been received.", punMsgType);

	/* Returning k_EGCResultOK keeps the result of the original call. */
	return k_EGCResultOK;
}
