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

#pragma once

#include <isteamgameserver.h>

#include "sdk/vtablehook.h"

namespace SourceMod 
{ 
	class IForward; 
}

class SteamToolsGSHooks
{
	public:
		SteamToolsGSHooks();
		~SteamToolsGSHooks();
	
	public:
		void AddHooks(ISteamGameServer *pGameServer);
		void RemoveHooks(ISteamGameServer *pGameServer, bool destroyed = false);
	
	public:
		bool WasRestartRequested(ISteamGameServer *pGameServer);
		void LogOnAnonymous(ISteamGameServer *pGameServer);
		EBeginAuthSessionResult BeginAuthSession(ISteamGameServer *pGameServer, const void*, int, CSteamID);
		
	private:
		static bool STEAMTOOLS_THISCALL WasRestartRequestedTrampoline(ISteamGameServer *pGameServer);
		static void STEAMTOOLS_THISCALL LogOnAnonymousTrampoline(ISteamGameServer *pGameServer);
		static EBeginAuthSessionResult STEAMTOOLS_THISCALL BeginAuthSessionTrampoline(ISteamGameServer *pGameServer, const void *, int, CSteamID);
		
	private:
		SourceMod::IForward *pFORR; /* On Restart Requested. */
		SourceMod::IForward *pFOTR; /* On Token Requested. */
		SourceMod::IForward *pOBAS; /* On Begin Auth Session. */
		unsigned char uHooked;

		SteamToolsHooks::CVTableHook m_hWasRestartRequested;
		SteamToolsHooks::CVTableHook m_hLogOnAnonymous;
		SteamToolsHooks::CVTableHook m_hBeginAuthSession;
};

void OurGameFrameHook(bool simulating);
