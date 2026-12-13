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

namespace SourceMod
{
	class IGameConfig;
}

class SteamToolsGameData
{
	public:
		SteamToolsGameData();
		~SteamToolsGameData();

	public:
		bool HasGameData(void) const;
		SourceMod::IGameConfig *GetGameData(void) const;

	private:
		SourceMod::IGameConfig *pGameConf;
};
