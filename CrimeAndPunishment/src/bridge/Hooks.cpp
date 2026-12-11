// SPDX-License-Identifier: GPL-3.0-or-later
#include "bridge/Hooks.h"

#include "bridge/Addresses.h"
#include "core/Core.h"

#include <Windows.h>
#include <intrin.h>

#include <detours/detours.h>

namespace cnp::bridge
{
	namespace
	{
		Core* core = nullptr;

		// ---- What the calls on a thread come from ----

		enum class Marker : std::size_t
		{
			kCrimeCode,    // the engine's crime code: the crime gold writes it makes are ignored without a log line
			kConfronting,  // an alarmed actor reaching the player: crime gold reads 0
			kBountyLine,   // the report, the withdrawal and the escape: their HUD line isn't shown
			kOwn,          // CnP's own calls to the engine's jail
			kCount
		};

		thread_local std::array<std::uint32_t, std::to_underlying(Marker::kCount)> marked{};

		bool Marked(Marker a_marker) { return marked[std::to_underlying(a_marker)] > 0; }

		template <Marker... Markers>
		struct Marking
		{
			Marking() { (++marked[std::to_underlying(Markers)], ...); }
			~Marking() { (--marked[std::to_underlying(Markers)], ...); }
			Marking(const Marking&) = delete;
			Marking& operator=(const Marking&) = delete;
		};

		// Out of shadow mode, CnP takes the functions over.
		bool TakenOver() { return !core->Shadow(); }

		// The jail punishment the player serves, which the hooks read on any thread.
		std::mutex servedLock;
		std::optional<ServedJail> served;

		std::optional<ServedJail> Served()
		{
			const std::lock_guard lock(servedLock);
			return served;
		}

		RE::TESFaction* PrisonFaction(RE::PlayerCharacter* a_player) { return a_player ? a_player->GetPlayerRuntimeData().currentPrisonFaction : nullptr; }

		// The core runs on the main thread.
		template <class F>
		void OnMain(F&& a_task)
		{
			SKSE::GetTaskInterface()->AddTask(std::forward<F>(a_task));
		}

		// The native function that the Papyrus virtual machine is calling on this thread.
		struct NativeCallOnThread
		{
			const RE::BSScript::NF_util::NativeFunctionBase* function = nullptr;
			const RE::BSScript::Stack* stack = nullptr;
		};
		thread_local NativeCallOnThread nativeCall;

		// ---- CnP's log of the calls it ignores ----

		std::string FactionText(const RE::TESFaction* a_faction)
		{
			if (!a_faction) {
				return "no faction";
			}
			const char* name = a_faction->GetName();
			return name && *name ? std::format("{} ({:08X})", name, a_faction->GetFormID()) : std::format("{:08X}", a_faction->GetFormID());
		}

		const char* Violence(bool a_violent) { return a_violent ? "violent" : "non-violent"; }

		std::string ScriptCaller()
		{
			const auto* function = nativeCall.function;
			auto text = std::format("the script function {}.{}", function->GetObjectTypeName().c_str(), function->GetName().c_str());
			// The stack's top frame is the native function's own.
			const auto* top = nativeCall.stack ? nativeCall.stack->top : nullptr;
			const auto* caller = top ? top->previousFrame : nullptr;
			if (caller && caller->owningFunction) {
				text += std::format(", called by {}.{}", caller->owningFunction->GetObjectTypeName().c_str(), caller->owningFunction->GetName().c_str());
			}
			return text;
		}

		// A module and the offset in it; for the game, the Address Library ID at or before the address.
		std::string CodeCaller(const void* a_returnAddress)
		{
			HMODULE module = nullptr;
			if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
					static_cast<LPCWSTR>(a_returnAddress), &module)) {
				return std::format("code at {}", a_returnAddress);
			}
			const auto offset = reinterpret_cast<std::uintptr_t>(a_returnAddress) - reinterpret_cast<std::uintptr_t>(module);
			if (module == GetModuleHandleW(nullptr)) {
				static const REL::Offset2ID ids;
				const auto after = std::ranges::upper_bound(ids, offset, {}, &REL::Offset2ID::value_type::offset);
				if (after != ids.begin()) {
					const auto& at = *std::prev(after);
					return std::format("the game, in or after ID {} (+0x{:X})", at.id, offset - at.offset);
				}
			}
			std::array<wchar_t, MAX_PATH> path{};
			GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
			return std::format("{}+0x{:X}", std::filesystem::path(path.data()).filename().string(), offset);
		}

		// The engine's crime code is ignored without a line: the takeover expects it.
		template <class... Args>
		void LogIgnored(const void* a_returnAddress, std::format_string<const Args&...> a_call, const Args&... a_args)
		{
			if (Marked(Marker::kCrimeCode)) {
				return;
			}
			const auto caller = nativeCall.function ? ScriptCaller() : CodeCaller(a_returnAddress);
			logger::info("ignored {} from {}", std::vformat(a_call.get(), std::make_format_args(a_args...)), caller);
		}

		// ---- Hooks ----

		// The function at an address, its original as Detours keeps it, and the hook's name. Its first call is logged, to show that the hook sees
		// calls.
		template <const engine::Address& A, class F>
		struct Original;

		template <const engine::Address& A, class R, class... Args>
		struct Original<A, R(Args...)>
		{
			static constexpr const engine::Address& kAddress = A;
			static inline R (*original)(Args...) = nullptr;
			static inline std::atomic_bool seen = false;
			static inline const char* name = "";

			static void Seen()
			{
				if (!seen.load(std::memory_order_relaxed) && !seen.exchange(true)) {
					logger::info("hook {} ({}) sees its first call", name, A.Name());
				}
			}
		};

		template <class Hook>
		bool Attach(const char* a_name)
		{
			Hook::name = a_name;
			Hook::original = reinterpret_cast<decltype(Hook::original)>(Hook::kAddress.Get());
			return DetourAttach(&reinterpret_cast<PVOID&>(Hook::original), reinterpret_cast<PVOID>(&Hook::Thunk)) == NO_ERROR;
		}

		// Runs the function with its thread marked.
		template <const engine::Address& A, class F, class Scope>
		struct MarkingHook;

		template <const engine::Address& A, class R, class... Args, class Scope>
		struct MarkingHook<A, R(Args...), Scope> : Original<A, R(Args...)>
		{
			using Base = Original<A, R(Args...)>;

			static R Thunk(Args... a_args)
			{
				Base::Seen();
				const Scope scope;
				return Base::original(a_args...);
			}
		};

		using CrimeCode = Marking<Marker::kCrimeCode>;

		// H1: the alarm functions.
		using StealAlarm = MarkingHook<addresses::kStealAlarm, void(RE::Actor*, RE::TESObjectREFR*, RE::TESForm*, std::int32_t, std::int32_t, RE::TESForm*, bool), CrimeCode>;
		using PickpocketAlarm = MarkingHook<addresses::kPickpocketAlarm, void(RE::Actor*, RE::TESObjectREFR*, RE::TESForm*, std::int32_t), CrimeCode>;
		using AssaultAlarm = MarkingHook<addresses::kAssaultAlarm, void(RE::Actor*, RE::Actor*, bool, std::int32_t), CrimeCode>;
		using MurderAlarm = MarkingHook<addresses::kMurderAlarm, void(RE::Actor*, RE::TESObjectREFR*), CrimeCode>;
		using TrespassAlarm = MarkingHook<addresses::kTrespassAlarm, void(RE::Actor*, RE::TESObjectREFR*, RE::TESForm*, std::int32_t), CrimeCode>;
		using WerewolfAlarm = MarkingHook<addresses::kWerewolfAlarm, void(RE::Actor*, RE::Actor*), CrimeCode>;
		using StartAlarm = MarkingHook<addresses::kStartAlarm, void(RE::Actor*, RE::Crime*, std::int32_t, bool, RE::TESObjectREFR*), CrimeCode>;

		// H2: ReportCrimeAddBounty, which gets the Crime record an alarm made, and H6: the withdrawal. Both show a bounty line (H12).
		using ReportCrime = MarkingHook<addresses::kReportCrime, void(RE::Actor*, RE::Crime*), Marking<Marker::kCrimeCode, Marker::kBountyLine>>;
		using Withdrawal = MarkingHook<addresses::kWithdrawal, void(RE::ProcessLists*), Marking<Marker::kCrimeCode, Marker::kBountyLine>>;

		// A script's Faction.SetCrimeGold(0) or SetCrimeGoldViolent(0), which clears crime gold.
		bool ScriptClears(std::uint32_t a_amount)
		{
			const auto* function = nativeCall.function;
			if (a_amount != 0 || !function || Marked(Marker::kCrimeCode) || _stricmp(function->GetObjectTypeName().c_str(), "Faction") != 0) {
				return false;
			}
			const char* name = function->GetName().c_str();
			return _stricmp(name, "SetCrimeGold") == 0 || _stricmp(name, "SetCrimeGoldViolent") == 0;
		}

		// H3: the player's crime gold writes. Clearing it pardons the jurisdiction.
		struct SetCrimeGold : Original<addresses::kSetCrimeGold, void(RE::PlayerCharacter*, RE::TESFaction*, bool, std::uint32_t)>
		{
			static void Thunk(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction, bool a_violent, std::uint32_t a_amount)
			{
				Seen();
				if (!TakenOver()) {
					original(a_player, a_faction, a_violent, a_amount);
					return;
				}
				if (a_faction && ScriptClears(a_amount)) {
					OnMain([faction = a_faction->GetFormID(), text = FactionText(a_faction), caller = ScriptCaller()] {
						core->ClearedByScript(faction);
						logger::info("pardoned {} and cleared its punishments due: its crime gold was cleared from {}", text, caller);
					});
					return;
				}
				LogIgnored(_ReturnAddress(), "SetCrimeGoldValue({}, {}, {})", FactionText(a_faction), Violence(a_violent), a_amount);
			}
		};

		struct RemoveCrimeGold : Original<addresses::kRemoveCrimeGold, void(RE::PlayerCharacter*, RE::TESFaction*, bool, std::int32_t)>
		{
			static void Thunk(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction, bool a_violent, std::int32_t a_amount)
			{
				Seen();
				if (!TakenOver()) {
					original(a_player, a_faction, a_violent, a_amount);
					return;
				}
				LogIgnored(_ReturnAddress(), "RemoveCrimeGoldValue({}, {}, {})", FactionText(a_faction), Violence(a_violent), a_amount);
			}
		};

		struct ClearAllCrimeGold : Original<addresses::kClearAllCrimeGold, void(RE::PlayerCharacter*, RE::TESFaction*)>
		{
			static void Thunk(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction)
			{
				Seen();
				if (!TakenOver()) {
					original(a_player, a_faction);
					return;
				}
				LogIgnored(_ReturnAddress(), "ClearAllCrimeGold({})", FactionText(a_faction));
			}
		};

		// H4: crime gold is CnP's answer, and 0 for an alarmed actor reaching the player, so that the alarm ends.
		CrimeGoldAnswer Answer(const RE::TESFaction* a_faction)
		{
			return !a_faction || Marked(Marker::kConfronting) ? CrimeGoldAnswer{} : core->GetCrimeGold(a_faction->GetFormID());
		}

		template <const engine::Address& A, double CrimeGoldAnswer::*Part>
		struct ReadCrimeGold : Original<A, std::uint32_t(const RE::PlayerCharacter*, const RE::TESFaction*)>
		{
			using Base = Original<A, std::uint32_t(const RE::PlayerCharacter*, const RE::TESFaction*)>;

			static std::uint32_t Thunk(const RE::PlayerCharacter* a_player, const RE::TESFaction* a_faction)
			{
				Base::Seen();
				if (!TakenOver()) {
					return Base::original(a_player, a_faction);
				}
				const auto answer = Answer(a_faction);
				if constexpr (Part == nullptr) {
					return static_cast<std::uint32_t>(answer.Total());
				} else {
					return static_cast<std::uint32_t>(answer.*Part);
				}
			}
		};

		using GetCrimeGold = ReadCrimeGold<addresses::kGetCrimeGold, nullptr>;
		using GetViolentCrimeGold = ReadCrimeGold<addresses::kGetViolentCrimeGold, &CrimeGoldAnswer::violent>;
		using GetNonViolentCrimeGold = ReadCrimeGold<addresses::kGetNonViolentCrimeGold, &CrimeGoldAnswer::nonviolent>;

		// It returns the new value.
		struct ModCrimeGold : Original<addresses::kModCrimeGold, std::int32_t(RE::PlayerCharacter*, RE::TESFaction*, bool, std::int32_t)>
		{
			static std::int32_t Thunk(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction, bool a_violent, std::int32_t a_amount)
			{
				Seen();
				if (!TakenOver()) {
					return original(a_player, a_faction, a_violent, a_amount);
				}
				LogIgnored(_ReturnAddress(), "ModCrimeGoldValue({}, {}, {})", FactionText(a_faction), Violence(a_violent), a_amount);
				const auto answer = Answer(a_faction);
				return static_cast<std::int32_t>(a_violent ? answer.violent : answer.nonviolent);
			}
		};

		// ---- Where the engine would arrest the player, CnP begins the law's encounter ----

		// The engine asks again while the answer stays the same: one request a second is enough.
		bool MayRequest()
		{
			using Clock = std::chrono::steady_clock;
			static std::atomic<Clock::rep> last{ 0 };
			const auto now = Clock::now().time_since_epoch().count();
			auto before = last.load();
			return now - before >= std::chrono::duration_cast<Clock::duration>(1s).count() && last.compare_exchange_strong(before, now);
		}

		// On the main thread, where the core runs.
		void RequestEncounter(const RE::Actor* a_npc, const char* a_way)
		{
			if (!a_npc || !MayRequest()) {
				return;
			}
			SKSE::GetTaskInterface()->AddTask([npc = a_npc->GetFormID(), name = std::string(a_npc->GetName()), a_way] {
				const auto encounter = core->RequestEncounter(npc);
				logger::info("{} {:08X} would arrest the player {}: {}", name, npc, a_way,
					encounter.empty() ? "no encounter began" : std::format("CnP begins {}", encounter));
			});
		}

		bool Wanted(const RE::Actor* a_npc)
		{
			const auto* faction = a_npc ? a_npc->GetCrimeFaction() : nullptr;
			return faction && core->GetCrimeGold(faction->GetFormID()).Total() > 0;
		}

		// H5: arrest on sight, which reads crime gold.
		struct ArrestOnSight : Original<addresses::kArrestOnSight, bool(RE::Actor*, RE::Actor*)>
		{
			static bool Thunk(RE::Actor* a_guard, RE::Actor* a_target)
			{
				Seen();
				const bool arrests = original(a_guard, a_target);
				if (!arrests || !TakenOver()) {
					return arrests;
				}
				RequestEncounter(a_guard, "on sight");
				return false;
			}
		};

		// H7: an alarmed actor follows the target of its alarm while further than this, and then greets the player, when they are its target, are
		// wanted and aren't hostile, to arrest them.
		constexpr float kReachDistance = 500.0f;

		struct ConfrontAlarmTarget : Original<addresses::kConfrontAlarmTarget, void(RE::AIProcess*, RE::Actor*)>
		{
			static void Thunk(RE::AIProcess* a_process, RE::Actor* a_actor)
			{
				Seen();
				auto* player = RE::PlayerCharacter::GetSingleton();
				const bool greets = TakenOver() && a_actor && a_process && a_process->target == player->GetHandle().native_handle() &&
									a_actor->GetPosition().GetDistance(player->GetPosition()) <= kReachDistance && Wanted(a_actor) && !a_actor->IsInCombat() &&
									!a_actor->IsHostileToActor(player);
				if (!greets) {
					const CrimeCode mark;
					original(a_process, a_actor);
					return;
				}
				RequestEncounter(a_actor, "on reaching them");
				const Marking<Marker::kCrimeCode, Marker::kConfronting> mark;
				original(a_process, a_actor);
			}
		};

		// ---- The engine's fine and jail ----

		const char* YesNo(bool a_value) { return a_value ? "true" : "false"; }

		// H8: the payment does nothing: CnP's fine is cnp:fine, which takes its gold itself.
		struct PayFine : Original<addresses::kPayFine, void(RE::PlayerCharacter*, RE::TESFaction*, bool, bool)>
		{
			static void Thunk(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction, bool a_goToJail, bool a_removeStolenItems)
			{
				Seen();
				if (!TakenOver()) {
					original(a_player, a_faction, a_goToJail, a_removeStolenItems);
					return;
				}
				LogIgnored(_ReturnAddress(), "PayFine({}, goToJail {}, removeStolenItems {})", FactionText(a_faction), YesNo(a_goToJail),
					YesNo(a_removeStolenItems));
			}
		};

		// H8: a script's jail runs as in the original game, except during a jail punishment that the player serves, when it does nothing.
		// Without a real jail, its ClearPrison pardons (H11). The engine defers a call made during a paired animation, and calls this again
		// from the player's update.
		struct GoToPrison : Original<addresses::kGoToPrison, void(RE::PlayerCharacter*, RE::TESFaction*, bool, bool)>
		{
			static void Thunk(RE::PlayerCharacter* a_player, RE::TESFaction* a_faction, bool a_removeInventory, bool a_realJail)
			{
				Seen();
				if (TakenOver() && !Marked(Marker::kOwn) && Served()) {
					LogIgnored(_ReturnAddress(), "GoToPrison({}, removeInventory {}, realJail {}) during a jail punishment", FactionText(a_faction),
						YesNo(a_removeInventory), YesNo(a_realJail));
					return;
				}
				original(a_player, a_faction, a_removeInventory, a_realJail);
			}
		};

		// The jail punishment the player serves, while they are in its jail.
		std::optional<ServedJail> ServedHere(RE::PlayerCharacter* a_player)
		{
			const auto jail = TakenOver() ? Served() : std::nullopt;
			const auto* prison = PrisonFaction(a_player);
			return jail && prison && prison->GetFormID() == jail->faction ? jail : std::nullopt;
		}

		// H9: serving time. When the engine releases the player from the jail punishment they serve, the punishment is done.
		struct ServePrisonTime : Original<addresses::kServePrisonTime, void(RE::PlayerCharacter*)>
		{
			static void Thunk(RE::PlayerCharacter* a_player)
			{
				Seen();
				const auto jail = ServedHere(a_player);
				original(a_player);
				if (jail && !PrisonFaction(a_player)) {
					OnMain([punishment = jail->punishment] {
						logger::info("the engine released the player: {} is done", punishment);
						core->PunishmentDone(punishment, true);
					});
				}
			}
		};

		// H9: serving time's skill loss, which takes the progress of floor(crime gold × fCrimeGoldSkillPenaltyMult) skills. For the jail punishment
		// the player serves, it takes the punishment's skillLoss: each time, the skill with the least progress above 0 loses it, as the engine
		// chooses (AE 41583).
		using PlayerSkills = RE::PlayerCharacter::PlayerSkills;

		struct TakeSkillProgress : Original<addresses::kTakeSkillProgress, void(PlayerSkills*, std::uint32_t)>
		{
			static void Thunk(PlayerSkills* a_skills, std::uint32_t a_crimeGold)
			{
				Seen();
				const auto jail = ServedHere(RE::PlayerCharacter::GetSingleton());
				if (!jail || !a_skills || !a_skills->data) {
					original(a_skills, a_crimeGold);
					return;
				}
				auto& skills = a_skills->data->skills;
				for (std::uint32_t taken = 0; taken < jail->skillLoss; ++taken) {
					const auto least = std::ranges::min_element(skills, {}, [](const auto& a_skill) { return a_skill.xp > 0.0f ? a_skill.xp : FLT_MAX; });
					if (least->xp <= 0.0f) {
						break;
					}
					least->xp = 0.0f;
				}
				logger::info("serving {} took the progress of up to {} skills", jail->punishment, jail->skillLoss);
			}
		};

		// H10: the engine finds an escape from its jail, whoever started the jail, and adds a bounty, which is ignored, with a HUD line, which
		// isn't shown. The escape is reported to the prison faction's jurisdiction, also in shadow mode.
		struct SetEscaping : Original<addresses::kSetEscaping, void(RE::PlayerCharacter*, bool, bool)>
		{
			static void Thunk(RE::PlayerCharacter* a_player, bool a_flag, bool a_escaped)
			{
				Seen();
				auto* prison = PrisonFaction(a_player);
				if (TakenOver()) {
					const Marking<Marker::kCrimeCode, Marker::kBountyLine> mark;
					original(a_player, a_flag, a_escaped);
				} else {
					original(a_player, a_flag, a_escaped);
				}
				if (a_escaped && prison && !PrisonFaction(a_player)) {
					OnMain([faction = prison->GetFormID(), text = FactionText(prison)] {
						logger::info("the player escaped from the jail of {}", text);
						core->Escaped(faction);
					});
				}
			}
		};

		// H11: ClearPrison, which only Game.ClearPrison, PayFine and GoToPrison without a real jail call. One that isn't CnP's own pardons the
		// prison faction's jurisdiction and clears its punishments due.
		struct ClearPrison : Original<addresses::kClearPrison, void(RE::PlayerCharacter*)>
		{
			static void Thunk(RE::PlayerCharacter* a_player)
			{
				Seen();
				auto* prison = PrisonFaction(a_player);
				if (prison && TakenOver() && !Marked(Marker::kOwn)) {
					OnMain([faction = prison->GetFormID(), text = FactionText(prison),
							   caller = nativeCall.function ? ScriptCaller() : CodeCaller(_ReturnAddress())] {
						core->ClearedByScript(faction);
						logger::info("pardoned {} and cleared its punishments due: its prison was cleared from {}", text, caller);
					});
				}
				original(a_player);
			}
		};

		// H12: DebugNotification. The bounty lines of the report, the withdrawal and the escape aren't shown.
		struct ShowNotification : Original<addresses::kShowNotification, void(const char*, const char*, bool)>
		{
			static void Thunk(const char* a_text, const char* a_sound, bool a_cancelIfQueued)
			{
				Seen();
				if (TakenOver() && Marked(Marker::kBountyLine)) {
					logger::info("hid the engine's bounty line \"{}\"", a_text ? a_text : "");
					return;
				}
				original(a_text, a_sound, a_cancelIfQueued);
			}
		};

		// The Papyrus virtual machine calls each native function through this: it names the script behind a call that is ignored.
		using CallResult = RE::BSScript::IFunction::CallResult;
		struct NativeCall : Original<addresses::kNativeCall, CallResult(RE::BSScript::NF_util::NativeFunctionBase*, const RE::BSTSmartPointer<RE::BSScript::Stack>&, RE::BSScript::ErrorLogger*, RE::BSScript::Internal::VirtualMachine*, bool)>
		{
			struct Scope
			{
				explicit Scope(NativeCallOnThread a_call) :
					previous(std::exchange(nativeCall, a_call))
				{}
				~Scope() { nativeCall = previous; }
				Scope(const Scope&) = delete;
				Scope& operator=(const Scope&) = delete;

				NativeCallOnThread previous;
			};

			static CallResult Thunk(RE::BSScript::NF_util::NativeFunctionBase* a_function, const RE::BSTSmartPointer<RE::BSScript::Stack>& a_stack,
				RE::BSScript::ErrorLogger* a_logger, RE::BSScript::Internal::VirtualMachine* a_vm, bool a_fromTasklets)
			{
				Seen();
				const Scope scope({ a_function, a_stack.get() });
				return original(a_function, a_stack, a_logger, a_vm, a_fromTasklets);
			}
		};
	}

	OwnCalls::OwnCalls() { ++marked[std::to_underlying(Marker::kOwn)]; }

	OwnCalls::~OwnCalls() { --marked[std::to_underlying(Marker::kOwn)]; }

	void SetServedJail(std::optional<ServedJail> a_jail)
	{
		const std::lock_guard lock(servedLock);
		served = std::move(a_jail);
	}

	bool InstallHooks(Core& a_core)
	{
		core = &a_core;
		logger::info("shadow mode is {}", core->Shadow() ? "on: the engine's crime functions run as in the original game" : "off");
		DetourTransactionBegin();
		DetourUpdateThread(GetCurrentThread());
		const bool attached =
			Attach<StealAlarm>("H1 steal alarm") && Attach<PickpocketAlarm>("H1 pickpocket alarm") && Attach<AssaultAlarm>("H1 assault alarm") &&
			Attach<MurderAlarm>("H1 murder alarm") && Attach<TrespassAlarm>("H1 trespass alarm") && Attach<WerewolfAlarm>("H1 werewolf alarm") &&
			Attach<ReportCrime>("H2 ReportCrimeAddBounty") && Attach<SetCrimeGold>("H3 SetCrimeGoldValue") &&
			Attach<ModCrimeGold>("H3 ModCrimeGoldValue") && Attach<RemoveCrimeGold>("H3 RemoveCrimeGoldValue") &&
			Attach<ClearAllCrimeGold>("H3 ClearAllCrimeGold") && Attach<GetCrimeGold>("H4 GetCrimeGoldValue") &&
			Attach<GetViolentCrimeGold>("H4 violent crime gold") && Attach<GetNonViolentCrimeGold>("H4 non-violent crime gold") &&
			Attach<StartAlarm>("H1 StartAlarm") && Attach<ArrestOnSight>("H5 arrest on sight") && Attach<Withdrawal>("H6 withdrawal") &&
			Attach<ConfrontAlarmTarget>("H7 ConfrontAlarmTarget") && Attach<PayFine>("H8 PayFine") && Attach<GoToPrison>("H8 GoToPrison") &&
			Attach<ServePrisonTime>("H9 ServePrisonTime") && Attach<TakeSkillProgress>("H9 skill loss") && Attach<SetEscaping>("H10 SetEscaping") && Attach<ClearPrison>("H11 ClearPrison") &&
			Attach<ShowNotification>("H12 DebugNotification") && Attach<NativeCall>("Papyrus native call");
		if (!attached) {
			DetourTransactionAbort();
			return false;
		}
		return DetourTransactionCommit() == NO_ERROR;
	}
}
