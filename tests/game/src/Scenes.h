// SPDX-License-Identifier: GPL-3.0-or-later
// Vanilla Guard Scenes in the tests (GuardScenes.cpp, Story.cpp): its forms, the test cell's navmesh, and guards at their posts.
#pragma once

#include "CrimeHelpers.h"

namespace cnp_game_tests
{
	constexpr RE::FormID kReleaseMarker = 0x267E5;  // Whiterun's exterior jail marker, the jail's door: the player is moved clear of it

	// A form of VanillaGuardScenes.esp, by its local ID.
	RE::FormID Vgs(RE::FormID a_local);

	// On the test thread: NPCs walk only on the test cell's navmesh, which the player's start isn't on, so the player stands on it.
	void StandOnTheNavmesh();

	// On the test thread: a guard of the hold at its post, a_distance in front of the player and a_side to the right, who sees the player. The
	// conversation is ended, the hold pardoned and the guard taken out, however the test ends.
	class Guard
	{
	public:
		Guard(const HoldNpcs& a_hold, float a_distance, float a_side);
		Guard(const Guard&) = delete;
		Guard& operator=(const Guard&) = delete;
		~Guard();

		RE::FormID faction;
		RE::ObjectRefHandle handle;
		RE::FormID id = 0;
	};
}
