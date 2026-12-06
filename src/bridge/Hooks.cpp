// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Hooks.h"

#include <Windows.h>

#include <detours/detours.h>

namespace cnp::bridge
{
	namespace
	{
		thread_local std::uint32_t crimeCodeDepth = 0;

		struct CrimeCodeMark
		{
			CrimeCodeMark() { ++crimeCodeDepth; }
			~CrimeCodeMark() { --crimeCodeDepth; }
			CrimeCodeMark(const CrimeCodeMark&) = delete;
			CrimeCodeMark& operator=(const CrimeCodeMark&) = delete;
		};

		// Its first call is logged, to show that the hook sees calls.
		template <std::uint64_t ID, class R, class... Args>
		struct CrimeCodeHook
		{
			static inline R (*original)(Args...) = nullptr;
			static inline std::atomic_bool seen = false;
			static inline const char* name = "";

			static R Thunk(Args... a_args)
			{
				if (!seen.exchange(true)) {
					logger::info("hook {} ({}) sees its first call", name, ID);
				}
				const CrimeCodeMark mark;
				return original(a_args...);
			}

			static bool Attach(const char* a_name)
			{
				name = a_name;
				original = reinterpret_cast<R (*)(Args...)>(REL::Relocation<std::uintptr_t>(REL::ID(ID)).address());
				return DetourAttach(&reinterpret_cast<PVOID&>(original), reinterpret_cast<PVOID>(&Thunk)) == NO_ERROR;
			}
		};

		// H1: the alarm functions (docs/research/vanilla-crime-system.md §9). The assault alarm 37425 also covers 37424, which jumps into it.
		using StealAlarm = CrimeCodeHook<37422, void, RE::Actor*, RE::TESObjectREFR*, RE::TESForm*, std::int32_t, std::int32_t, RE::TESForm*, bool>;
		using PickpocketAlarm = CrimeCodeHook<37423, void, RE::Actor*, RE::TESObjectREFR*, RE::TESForm*, std::int32_t>;
		using AssaultAlarm = CrimeCodeHook<37425, void, RE::Actor*, RE::Actor*, bool, std::int32_t>;
		using MurderAlarm = CrimeCodeHook<37426, void, RE::Actor*, RE::TESObjectREFR*>;
		using TrespassAlarm = CrimeCodeHook<37427, void, RE::Actor*, RE::TESObjectREFR*, RE::TESForm*, std::int32_t>;
		using WerewolfAlarm = CrimeCodeHook<37428, void, RE::Actor*, RE::Actor*>;

		// H2: ReportCrimeAddBounty, which gets the Crime record an alarm made.
		using ReportCrime = CrimeCodeHook<37679, void, RE::Actor*, RE::Crime*>;
	}

	bool InCrimeCode()
	{
		return crimeCodeDepth > 0;
	}

	bool InstallHooks()
	{
		DetourTransactionBegin();
		DetourUpdateThread(GetCurrentThread());
		const bool attached = StealAlarm::Attach("H1 steal alarm") && PickpocketAlarm::Attach("H1 pickpocket alarm") &&
							  AssaultAlarm::Attach("H1 assault alarm") && MurderAlarm::Attach("H1 murder alarm") &&
							  TrespassAlarm::Attach("H1 trespass alarm") && WerewolfAlarm::Attach("H1 werewolf alarm") &&
							  ReportCrime::Attach("H2 ReportCrimeAddBounty");
		if (!attached) {
			DetourTransactionAbort();
			return false;
		}
		return DetourTransactionCommit() == NO_ERROR;
	}
}
