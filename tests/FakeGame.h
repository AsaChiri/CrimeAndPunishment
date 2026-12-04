// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Core.h"
#include "core/JsonUtil.h"

#include <format>
#include <optional>
#include <ranges>

namespace cnp::test
{
	inline constexpr FormID kPlayer = 0x14;
	inline constexpr FormID kWhiterun = 0x267EA;
	inline constexpr FormID kRift = 0x2816B;
	inline constexpr FormID kHaafingar = 0x29DB0;
	inline constexpr FormID kEastmarch = 0x267E3;
	inline constexpr FormID kFalkreath = 0x28170;
	inline constexpr FormID kPale = 0x2816E;
	inline constexpr FormID kHjaalmarch = 0x2816D;
	inline constexpr FormID kReach = 0x2816C;
	inline constexpr FormID kWinterhold = 0x2816F;
	inline constexpr FormID kRavenRock = 0x04018279;
	inline constexpr FormID kOrcs = 0x28713;  // CrimeFactionOrcs: the Orc strongholds
	inline constexpr FormID kThievesGuild = 0x29DA9;
	inline constexpr FormID kBribery = 0x58F72;
	inline constexpr FormID kAmuletList = 0xF759C;  // TGAmuletofArticulationList
	inline constexpr FormID kSolstheim = 0x04016E2A;
	inline constexpr FormID kHunters = 0x05000805;
	inline constexpr FormID kVigilants = 0x0009F7A5;
	inline constexpr FormID kThalmor = 0x00039F26;
	// GlobalVariables: the Thieves Guild's payoff per hold, and two of a war mod's.
	inline constexpr FormID kTGWhiterun = 0x000B7DB1;
	inline constexpr FormID kTGMarkarth = 0x000B7DB2;
	inline constexpr FormID kTGRiften = 0x000B7DB3;
	inline constexpr FormID kTGSolitude = 0x000B7DB4;
	inline constexpr FormID kTGWindhelm = 0x000B7DB5;
	inline constexpr FormID kCivilWarOver = 0x06000801;
	inline constexpr FormID kCivilWarSiege = 0x06000802;
	inline constexpr FormID kFavorDone = 0x07000801;
	inline constexpr FormID kCourtroom = 0x08000812;  // a presenter's place: a Cell
	inline constexpr FormID kSpawned = 0xFF000801;  // a form created in play

	struct FakeCondition final : ICondition
	{
		std::vector<std::string> texts;
	};

	struct Npc
	{
		FormID id = 0;
		FormID crimeFaction = 0;
		bool guard = false;
		std::set<FormID> factions;
		double distance = 1000.0;
		bool available = true;  // not in combat or a scene
		bool alive = true;
		bool follower = false;  // the player's
		bool talking = false;   // in dialogue with the player
		bool seesPlayer = true;  // detects the player
	};

	struct Call
	{
		std::string what;     // "encounter", "sentencing", "punishment", "fill", "clear", "move"
		std::string handler;  // handler and alias
		std::uint32_t id = 0;  // sentencing and release: the jurisdiction
		FormID npc = 0;
		std::string text;     // encounter and punishment: its ID
	};

	// The game, as the core sees it, with the original game's values.
	class FakeGame final : public IGame
	{
	public:
		FakeGame()
		{
			for (const auto& [name, form] : std::initializer_list<std::pair<std::string, FormID>>{
					 { "Skyrim.esm|0x267EA", kWhiterun }, { "Skyrim.esm|0x2816B", kRift }, { "Skyrim.esm|0x29DB0", kHaafingar },
					 { "Skyrim.esm|0x267E3", kEastmarch }, { "Skyrim.esm|0x28170", kFalkreath }, { "Skyrim.esm|0x2816E", kPale },
					 { "Skyrim.esm|0x2816D", kHjaalmarch }, { "Skyrim.esm|0x2816C", kReach }, { "Skyrim.esm|0x2816F", kWinterhold },
					 { "Dragonborn.esm|0x18279", kRavenRock }, { "Skyrim.esm|0x28713", kOrcs }, { "Skyrim.esm|0x29DA9", kThievesGuild }, { "Skyrim.esm|0x58F72", kBribery },
					 { "Skyrim.esm|0xF759C", kAmuletList }, { "Skyrim.esm|0x14", kPlayer }, { "Bribery", kBribery },
					 { "Skyrim.esm|0xD3E8F", kTGWhiterun }, { "Skyrim.esm|0xD3E8E", kTGMarkarth }, { "Skyrim.esm|0xD3E8D", kTGRiften },
					 { "Skyrim.esm|0xD3E91", kTGSolitude }, { "Skyrim.esm|0xD3E90", kTGWindhelm }, { "Dragonborn.esm|0x16E2A", kSolstheim },
					 { "TGAmuletofArticulationList", kAmuletList },
					 // Editor IDs, as powerofthree's Tweaks provides them
					 { "CrimeFactionWhiterun", kWhiterun }, { "CrimeFactionHaafingar", kHaafingar }, { "CrimeFactionReach", kReach },
					 { "DLC2CrimeRavenRockFaction", kRavenRock }, { "DLC2SolstheimLocation", kSolstheim }, { "ThievesGuildFaction", kThievesGuild },
					 { "VigilantOfStendarrFaction", kVigilants }, { "Hunters.esp|0x805", kHunters }, { "ThalmorFaction", kThalmor }, { "Skyrim.esm|0x39F26", kThalmor },
					 { "CrimeFactionRift", kRift }, { "CrimeFactionEastmarch", kEastmarch }, { "CrimeFactionFalkreath", kFalkreath },
					 { "CrimeFactionPale", kPale }, { "CrimeFactionHjaalmarch", kHjaalmarch }, { "CrimeFactionWinterhold", kWinterhold },
					 { "TGCrimeWhiterunTaken", kTGWhiterun }, { "TGCrimeMarkarthTaken", kTGMarkarth }, { "TGCrimeRiftenTaken", kTGRiften },
					 { "TGCrimeSolitudeTaken", kTGSolitude }, { "TGCrimeWindhelmTaken", kTGWindhelm },
					 { "CivilWar.esp|0x801", kCivilWarOver }, { "CivilWar.esp|0x802", kCivilWarSiege }, { "Favor.esp|0x801", kFavorDone }, { "Magistrate.esp|0x812", kCourtroom },
					 { "SpawnedThing", kSpawned } }) {
				forms[Lower(name)] = form;
			}
			actorValues[{ kPlayer, "gold" }] = 10000;
		}

		// ---- Questions ----
		double Now() const override { return now; }

		FormID ResolveForm(std::string_view a_text) const override
		{
			const auto it = forms.find(Lower(a_text));
			return it == forms.end() ? 0 : it->second;
		}

		std::string EncodeForm(FormID a_form) const override
		{
			if (!a_form) {
				return {};
			}
			for (const auto& [name, form] : forms) {
				if (form == a_form && name.find('|') != std::string::npos) {  // Plugin.esp|0x123, not an editor ID
					return name;
				}
			}
			return std::format("raw|0x{:X}", a_form);
		}

		FormID DecodeForm(std::string_view a_text) const override
		{
			if (Lower(a_text).starts_with("raw|0x")) {
				return static_cast<FormID>(std::stoul(std::string(a_text.substr(6)), nullptr, 16));
			}
			return ResolveForm(a_text);
		}

		double GlobalValue(FormID a_global) const override
		{
			const auto it = globals.find(a_global);
			return it == globals.end() ? 0 : it->second;
		}

		double ActorValue(FormID a_actor, std::string_view a_name) const override
		{
			const auto it = actorValues.find({ a_actor, Lower(a_name) });
			return it == actorValues.end() ? 0 : it->second;
		}

		double ActorHas(FormID a_actor, std::string_view a_what, FormID a_form) const override
		{
			if (a_what == "item") {
				const auto it = items.find({ a_actor, a_form });
				return it == items.end() ? 0 : it->second;
			}
			return has.contains({ a_actor, std::string(a_what), a_form }) ? 1 : 0;
		}

		FormID CrimeFactionOf(FormID a_actor) const override
		{
			for (const auto& npc : npcs) {
				if (npc.id == a_actor) {
					return npc.crimeFaction;
				}
			}
			const auto it = victimFactions.find(a_actor);
			return it == victimFactions.end() ? 0 : it->second;
		}

		bool IsAway(FormID a_faction, std::span<const FormID> a_territory) const override
		{
			territories[a_faction].assign(a_territory.begin(), a_territory.end());
			return !present.contains(a_faction);
		}

		std::shared_ptr<const ICondition> CompileConditions(const std::vector<std::string>& a_conditions, std::string& a_error) const override
		{
			for (const auto& text : a_conditions) {
				if (text.find("Broken") != std::string::npos) {
					a_error = "can't parse '" + text + "'";
					return nullptr;
				}
			}
			auto condition = std::make_shared<FakeCondition>();
			condition->texts = a_conditions;
			return condition;
		}

		// Every condition of the list must hold. A test makes one fail with `failing`, for a subject or for everyone (0). Otherwise a
		// condition "Function [Param] Op Value" is answered from the fake's state for the functions FunctionValue knows, and any other holds.
		bool Check(const ICondition& a_condition, FormID a_subject, FormID a_target) const override
		{
			checked.push_back({ static_cast<const FakeCondition&>(a_condition).texts, a_subject, a_target });
			for (const auto& text : static_cast<const FakeCondition&>(a_condition).texts) {
				if (failing.contains({ text, a_subject }) || failing.contains({ text, 0 }) || !Holds(text, a_subject)) {
					return false;
				}
			}
			return true;
		}

		const Npc* FindNpc(FormID a_id) const
		{
			const auto it = std::ranges::find(npcs, a_id, &Npc::id);
			return it == npcs.end() ? nullptr : &*it;
		}

		// The value of a Creation Kit condition function on the subject, for the functions the tests use; none for others.
		std::optional<double> FunctionValue(std::string_view a_function, std::string_view a_param, FormID a_subject) const
		{
			const auto function = Lower(a_function);
			const auto* npc = FindNpc(a_subject);
			const auto form = a_param.empty() ? 0 : ResolveForm(a_param);
			if (function == "isguard") {
				return npc && npc->guard ? 1.0 : 0.0;
			}
			if (function == "isindialoguewithplayer") {
				return npc && npc->talking ? 1.0 : 0.0;
			}
			if (function == "getdetected") {  // whether the subject detects the player
				return !npc || npc->seesPlayer ? 1.0 : 0.0;
			}
			if (function == "getdistance") {  // from the player
				return npc ? npc->distance : 0.0;
			}
			if (function == "istrespassing") {
				return a_subject == kPlayer && trespassing ? 1.0 : 0.0;
			}
			if (function == "getinfaction") {
				return (npc && npc->factions.contains(form)) || has.contains({ a_subject, "faction", form }) ? 1.0 : 0.0;
			}
			if (function == "hasperk") {
				return has.contains({ a_subject, "perk", form }) ? 1.0 : 0.0;
			}
			if (function == "getactorvalue" || function == "getav") {
				return ActorValue(a_subject, a_param);
			}
			if (function == "getglobalvalue") {
				return GlobalValue(form);
			}
			return std::nullopt;
		}

		bool Holds(std::string_view a_text, FormID a_subject) const
		{
			std::vector<std::string> words;
			for (const auto word : std::views::split(a_text, ' ')) {
				if (!word.empty()) {
					words.emplace_back(word.begin(), word.end());
				}
			}
			if (words.size() != 3 && words.size() != 4) {
				return true;
			}
			const auto& op = words[words.size() - 2];
			const auto value = FunctionValue(words[0], words.size() == 4 ? words[1] : std::string{}, a_subject);
			if (!value) {
				return true;
			}
			const auto number = std::stod(words.back());
			return op == "==" ? *value == number : op == "!=" ? *value != number : op == "<" ? *value < number : op == "<=" ? *value <= number :
				op == ">" ? *value > number : op == ">=" ? *value >= number : true;
		}

		bool HasHandler(const Handler& a_handler) const override { return !missingHandlers.contains(Lower(a_handler.handler)); }

		// ---- Enforcement ----
		bool Matches(const Npc& a_npc, const Who& a_who, bool a_withConditions) const
		{
			if (a_who.faction && !a_npc.factions.contains(a_who.faction)) {
				return false;
			}
			if (a_who.keyword && !a_npc.factions.contains(a_who.keyword)) {
				return false;
			}
			return !a_withConditions || !a_who.conditions || Check(*a_who.conditions, a_npc.id, kPlayer);
		}

		FormID FindEnforcer(const Who& a_who) const override
		{
			const Npc* nearest = nullptr;
			for (const auto& npc : npcs) {
				if (npc.available && npc.alive && !npc.follower && Matches(npc, a_who, true) && (!nearest || npc.distance < nearest->distance)) {
					nearest = &npc;
				}
			}
			return nearest ? nearest->id : 0;
		}

		bool MatchesWho(const Who& a_who, FormID a_npc, bool a_withConditions) const override
		{
			for (const auto& npc : npcs) {
				if (npc.id == a_npc) {
					return Matches(npc, a_who, a_withConditions);
				}
			}
			return false;
		}

		// ---- Handlers ----
		static std::string Key(const Handler& a_handler) { return Lower(a_handler.handler) + "/" + Lower(a_handler.alias); }

		bool IsAliasFree(const Handler& a_handler) const override { return !aliases.contains(Key(a_handler)) && !blockedAliases.contains(Key(a_handler)); }

		bool FillAlias(const Handler& a_handler, FormID a_npc) override
		{
			aliases[Key(a_handler)] = a_npc;
			calls.push_back({ "fill", Key(a_handler), 0, a_npc });
			return true;
		}

		FormID AliasRef(const Handler& a_handler) const override
		{
			const auto it = aliases.find(Key(a_handler));
			return it == aliases.end() ? 0 : it->second;
		}

		void ClearAlias(const Handler& a_handler) override
		{
			aliases.erase(Key(a_handler));
			calls.push_back({ "clear", Key(a_handler) });
		}

		bool MoveEnforcer(const Handler& a_from, const Handler& a_to, FormID a_npc) override
		{
			if (!a_from.handler.empty()) {
				aliases.erase(Key(a_from));
			}
			if (!a_to.alias.empty()) {
				aliases[Key(a_to)] = a_npc;
			}
			calls.push_back({ "move", Key(a_from) + " -> " + Key(a_to), 0, a_npc });
			return true;
		}

		void BeginEncounter(const Handler& a_handler, std::string_view a_encounter, FormID a_enforcer) override
		{
			calls.push_back({ "encounter", Key(a_handler), 0, a_enforcer, std::string(a_encounter) });
		}

		void BeginSentencing(const Handler& a_handler, FormID a_jurisdiction, FormID a_enforcer) override
		{
			calls.push_back({ "sentencing", Key(a_handler), a_jurisdiction, a_enforcer });
		}

		void BeginPunishment(const Handler& a_handler, std::string_view a_punishment) override
		{
			calls.push_back({ "punishment", Key(a_handler), 0, 0, std::string(a_punishment) });
		}

		void EncounterEnded(const Handler& a_handler, std::string_view a_encounter) override
		{
			calls.push_back({ "encounter ended", Key(a_handler), 0, 0, std::string(a_encounter) });
		}

		void CustodyEnded(const Handler& a_handler, FormID a_jurisdiction) override
		{
			calls.push_back({ "custody ended", Key(a_handler), a_jurisdiction });
		}

		void PunishmentEnded(const Handler& a_handler, std::string_view a_punishment) override
		{
			calls.push_back({ "punishment ended", Key(a_handler), 0, 0, std::string(a_punishment) });
		}

		void Send(const Event& a_event) override { events.push_back(a_event); }

		// ---- CnP's log: validation reports, and the engine's crime functions that scripts called ----
		void Log(std::string_view a_text) override { logs.emplace_back(a_text); }

		bool Logged(std::string_view a_part) const
		{
			return std::ranges::any_of(logs, [&](const std::string& a_line) { return a_line.find(a_part) != std::string::npos; });
		}

		// ---- Helpers for tests ----
		// A guard of a hold: in its crime faction, and a guard.
		Npc& AddGuard(FormID a_id, FormID a_faction, double a_distance = 1000.0)
		{
			return npcs.emplace_back(Npc{ .id = a_id, .crimeFaction = a_faction, .guard = true, .factions = { a_faction }, .distance = a_distance });
		}

		std::vector<Call> CallsOf(std::string_view a_what) const
		{
			std::vector<Call> result;
			for (const auto& call : calls) {
				if (call.what == a_what) {
					result.push_back(call);
				}
			}
			return result;
		}

		std::size_t CountEvents(EventType a_type) const
		{
			return static_cast<std::size_t>(std::ranges::count_if(events, [&](const Event& a_event) { return a_event.type == a_type; }));
		}

		const Event* LastEvent(EventType a_type) const
		{
			for (auto it = events.rbegin(); it != events.rend(); ++it) {
				if (it->type == a_type) {
					return &*it;
				}
			}
			return nullptr;
		}

		double now = 10.0;
		std::map<std::string, FormID> forms;
		std::map<FormID, double> globals;
		std::map<std::pair<FormID, std::string>, double> actorValues;
		std::set<std::tuple<FormID, std::string, FormID>> has;
		std::map<std::pair<FormID, FormID>, double> items;  // actor and item: how many it carries
		bool trespassing = false;  // the player, now
		std::map<FormID, FormID> victimFactions;
		std::set<FormID> present;
		std::set<std::pair<std::string, FormID>> failing;
		std::set<std::string> missingHandlers;
		std::vector<Npc> npcs;
		std::map<std::string, FormID> aliases;
		std::set<std::string> blockedAliases;
		std::vector<Call> calls;
		std::vector<Event> events;
		std::vector<std::string> logs;
		// What the core asked: the territory passed for each faction, and each condition checked with its subject and target.
		mutable std::map<FormID, std::vector<FormID>> territories;
		mutable std::vector<std::tuple<std::vector<std::string>, FormID, FormID>> checked;
	};

	inline Params Theft(double a_count, double a_value)
	{
		Params fields;
		fields.Set("count", a_count);
		fields.Set("unitValue", a_value);
		return fields;
	}

	inline std::string Data(std::string_view a_relative)
	{
		return std::string(CNP_SOURCE_DIR) + "/" + std::string(a_relative);
	}

	// The CnP Starter Pack's folders (docs/design/06 §2), each a mod of its own.
	inline constexpr std::string_view kVanillaReports = "mods/VanillaReports/SKSE/Plugins/CrimeAndPunishment";
	inline constexpr std::string_view kVanillaGuardScenes = "mods/VanillaGuardScenes/SKSE/Plugins/CrimeAndPunishment";
	inline constexpr std::string_view kVanillaLaw = "mods/VanillaLaw/SKSE/Plugins/CrimeAndPunishment";

	enum class LawFile
	{
		kNone,
		kVanilla,  // Vanilla Law's Laws/Vanilla.json
		kRealism   // tests/data/realism.json: the examples of docs/design/04 §4
	};

	// Which definition files are installed besides CnP's built-ins.
	struct Installed
	{
		bool vanillaReports = true;      // the six crimes the engine reports
		bool vanillaGuardScenes = true;  // guards:arrest, guards:attack and guards:conversation
		bool examples = true;            // tests/data/Definitions: the 04 §3 examples and the tests' own
		std::vector<std::string> folders;  // more Definitions folders, relative to the repository
	};

	// A core with definitions installed and a law imported: by default the Starter Pack's and the example definitions of docs/design/04 §3.
	struct World
	{
		explicit World(LawFile a_law = LawFile::kVanilla, Installed a_installed = {}) :
			core(game)
		{
			Problems problems;
			if (a_installed.vanillaReports) {
				core.GetDefinitions().LoadDirectory(Data(std::string(kVanillaReports) + "/Definitions"), problems);
			}
			if (a_installed.vanillaGuardScenes) {
				core.GetDefinitions().LoadDirectory(Data(std::string(kVanillaGuardScenes) + "/Definitions"), problems);
			}
			if (a_installed.examples) {
				core.GetDefinitions().LoadDirectory(Data("tests/data/Definitions"), problems);
			}
			for (const auto& folder : a_installed.folders) {
				core.GetDefinitions().LoadDirectory(Data(folder), problems);
			}
			if (!problems.empty()) {
				throw std::runtime_error(Describe(problems));
			}
			core.NewGame();  // checks the definitions
			if (core.Stopped()) {
				throw std::runtime_error(Describe(core.Errors()));
			}
			if (a_law != LawFile::kNone) {
				const auto path = a_law == LawFile::kVanilla ? Data(std::string(kVanillaLaw) + "/Laws/Vanilla.json") : Data("tests/data/realism.json");
				const auto error = core.ImportLawFile(path, false);
				if (!error.empty()) {
					throw std::runtime_error(error);
				}
			}
		}

		// Imports a law given as text (a JSON Merge Patch when a_merge); fails the test if it is refused.
		void Law(std::string_view a_text, bool a_merge = false)
		{
			std::string error;
			const auto law = json::Parse(a_text, error);
			if (!law) {
				throw std::runtime_error(error);
			}
			error = core.ImportLaw(*law, a_merge);
			if (!error.empty()) {
				throw std::runtime_error(error);
			}
		}

		std::uint32_t ReportCrime(std::string_view a_crime, FormID a_jurisdiction, Params a_fields = {}, FormID a_victim = 0)
		{
			return core.ReportNow({ .crime = Id(a_crime), .victim = a_victim, .jurisdiction = a_jurisdiction, .fields = std::move(a_fields) });
		}

		// The Necklace: a theft of count 1 and unitValue 300 in Whiterun.
		std::uint32_t Necklace() { return ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300)); }

		// The gold of skyrim:fine that the jurisdiction's charges and punishments due add up to, as fines merge, by sum.
		double Fine(FormID a_jurisdiction) const { return Total(a_jurisdiction, "skyrim:fine", "gold"); }

		// A param summed over the jurisdiction's charges and punishments due of a punishment.
		double Total(FormID a_jurisdiction, std::string_view a_punishment, std::string_view a_param) const
		{
			double total = 0.0;
			for (const auto& charge : core.Charges(a_jurisdiction)) {
				for (const auto& item : charge.items) {
					if (item.punishment == Lower(a_punishment)) {
						total += item.params.Number(a_param);
					}
				}
			}
			if (const auto* state = core.StateOf(a_jurisdiction)) {
				for (const auto& due : state->due) {
					if (due.part.punishment == Lower(a_punishment)) {
						total += (due.part.original ? due.part.original->Number(a_param) : 0.0) + (due.part.converted ? due.part.converted->Number(a_param) : 0.0);
					}
				}
			}
			return total;
		}

		// The open incidents the jurisdiction knows, and those it charges, as GetIncidents and GetCharges give them.
		std::size_t Known(FormID a_jurisdiction, std::string_view a_name = {}) const { return core.GetIncidents(a_jurisdiction, a_name).size(); }
		std::size_t Charged(FormID a_jurisdiction, std::string_view a_name = {}) const { return core.GetCharges(a_jurisdiction, a_name).size(); }
		bool Knows(FormID a_jurisdiction, std::uint32_t a_incident) const
		{
			const auto ids = core.GetIncidents(a_jurisdiction);
			return std::ranges::find(ids, a_incident) != ids.end();
		}

		// Lets game time pass, and updates.
		void Advance(double a_days)
		{
			game.now += a_days;
			core.Update();
		}

		// The enforcement rules that apply, in the order CnP takes them.
		std::vector<Id> Rules() const
		{
			std::vector<Id> ids;
			for (const auto& [faction, rule] : core.ApplyingRules()) {
				ids.push_back(rule->id);
			}
			return ids;
		}

		bool Applies(std::string_view a_rule) const
		{
			const auto rules = Rules();
			return std::ranges::find(rules, Lower(a_rule)) != rules.end();
		}

		const Encounter* Running() const { return core.FindEncounter(core.GetRunningEncounter()); }
		FormID Enforcer() const { return core.GetEnforcer(core.GetRunningEncounter()); }
		// Whether the player is in custody of this jurisdiction, through the API: the custody's presenter, and its jurisdiction.
		bool InCustody(FormID a_jurisdiction) const
		{
			const auto presenter = core.GetCustody();
			return !presenter.empty() && core.GetJurisdiction(presenter) == a_jurisdiction;
		}
		// Puts the player in custody of the jurisdiction, if not already: the player submits to a new guard of it, ending any other custody.
		// False if it has nothing to sentence.
		bool Custody(FormID a_jurisdiction)
		{
			if (InCustody(a_jurisdiction)) {
				return true;
			}
			if (!core.GetCustody().empty()) {
				core.EndCustody(core.GetCustody());
			}
			auto& guard = game.AddGuard(0xE00 + static_cast<FormID>(game.npcs.size()), a_jurisdiction, 1e9);
			guard.available = false;
			return core.SubmitTo(guard.id) && InCustody(a_jurisdiction);
		}
		// The modifiers available to the jurisdiction's sentencing, in its custody (see Custody). Empty if it has nothing to sentence.
		std::vector<Id> Modifiers(FormID a_jurisdiction) { return Custody(a_jurisdiction) ? core.GetModifiers() : std::vector<Id>{}; }
		// The jurisdiction's sentence with these modifiers, in its custody (see Custody); 0 if it has nothing to sentence.
		std::uint32_t Sentence(FormID a_jurisdiction, const std::vector<Id>& a_modifiers = {})
		{
			return Custody(a_jurisdiction) ? core.GetSentence(a_modifiers) : 0;
		}
		// The punishment being carried out says it is done.
		void Done(bool a_success = true) { core.PunishmentDone(core.CurrentPunishment(), a_success); }

		// Submits to the NPC, accepts the sentence with these modifiers, and carries out every punishment.
		void Serve(FormID a_npc, const std::vector<Id>& a_modifiers = {})
		{
			if (!core.SubmitTo(a_npc)) {
				throw std::runtime_error("SubmitTo refused");
			}
			if (!core.AcceptSentence(core.GetSentence(a_modifiers))) {
				throw std::runtime_error("AcceptSentence refused");
			}
			while (!core.CurrentPunishment().empty()) {
				Done();
			}
		}

		// Sentences the jurisdiction's charges in its custody (see Custody), and carries out every punishment.
		void Settle(FormID a_jurisdiction, const std::vector<Id>& a_modifiers = {})
		{
			if (!core.AcceptSentence(Sentence(a_jurisdiction, a_modifiers))) {
				throw std::runtime_error("AcceptSentence refused");
			}
			while (!core.CurrentPunishment().empty()) {
				Done();
			}
		}

		FakeGame game;
		Core core;
	};

	// Whether a response can be used now: among the encounter's GetResponses.
	inline bool CanRespond(const Core& a_core, std::string_view a_encounter, std::string_view a_response)
	{
		const auto responses = a_core.GetResponses(a_encounter);
		return std::ranges::find(responses, Lower(a_response)) != responses.end();
	}

}
