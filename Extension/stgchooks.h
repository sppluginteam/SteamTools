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

#include <isteamclient.h>
#include <isteamgamecoordinator.h>
#include <cstdint>

#include "sdk/vtablehook.h"

/* windows.h defines SendMessage as a macro that maps to SendMessageA or
 * SendMessageW.  The hook below uses the plain name, so drop the macro. */
#ifdef _WIN32
#undef SendMessage
#endif

namespace SourceMod
{
	class IForward;
}

class SteamToolsGCHooks
{
	public:
		SteamToolsGCHooks();
		~SteamToolsGCHooks();

	public:
		void AddHooks(ISteamGameCoordinator *pGC);
		void RemoveHooks(ISteamGameCoordinator *pGC, bool destroyed = false);

	public:
		EGCResults SendMessage(ISteamGameCoordinator *pGC, uint32 unMsgType, const void *pubData, uint32 cubData);
		bool IsMessageAvailable(ISteamGameCoordinator *pGC, uint32 *pcubMsgSize);
		EGCResults RetrieveMessage(ISteamGameCoordinator *pGC, uint32 *punMsgType, void *pubDest, uint32 cubDest, uint32 *pcubMsgSize);

	private:
		static EGCResults STEAMTOOLS_THISCALL SendMessageTrampoline(ISteamGameCoordinator *pGC, uint32 unMsgType, const void *pubData, uint32 cubData);
		static bool STEAMTOOLS_THISCALL IsMessageAvailableTrampoline(ISteamGameCoordinator *pGC, uint32 *pcubMsgSize);
		static EGCResults STEAMTOOLS_THISCALL RetrieveMessageTrampoline(ISteamGameCoordinator *pGC, uint32 *punMsgType, void *pubDest, uint32 cubDest, uint32 *pcubMsgSize);

	private:
		SourceMod::IForward *pGCSendMsg;
		SourceMod::IForward *pGCMsgAvail;
		SourceMod::IForward *pGCRetMsg;
		unsigned char uHooked;

		SteamToolsHooks::CVTableHook m_hSendMessage;
		SteamToolsHooks::CVTableHook m_hIsMessageAvailable;
		SteamToolsHooks::CVTableHook m_hRetrieveMessage;
};

void OurGCGameFrameHook(bool simulating);
