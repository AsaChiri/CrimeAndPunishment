// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "core/Core.h"
#include "core/JsonUtil.h"
#include "ui/Text.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <ranges>

namespace cnp::test
{
	// A message in English, from CnP's English translation file, as a game in English says it.
	inline std::string English(const Message& a_message)
	{
		static const auto texts = [] {
			ui::Text text;
			std::ifstream file(std::string(CNP_SOURCE_DIR) + "/CrimeAndPunishment/Interface/Translations/CrimeAndPunishment_ENGLISH.txt", std::ios::binary);
			text.Add(std::string(std::istreambuf_iterator<char>(file), {}));
			return text;
		}();
		return ui::Fill(texts(a_message.key), a_message.args);
	}

	inline std::string Describe(const Problems& a_problems)
	{
		return cnp::Describe(a_problems, English);
	}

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
	inline constexpr FormID kOrcs = 0x28713;
	inline constexpr FormID kThievesGuild = 0x29DA9;
	inline constexpr FormID kBribery = 0x58F72;
	inline constexpr FormID kAmuletList = 0xF759C;
	inline constexpr FormID kSolstheim = 0x04016E2A;
	inline constexpr FormID kHunters = 0x05000805;
	inline constexpr FormID kVigilants = 0x0009F7A5;
	inline constexpr FormID kThalmor = 0x00039F26;
	inline constexpr FormID kTGWhiterun = 0x000B7DB1;
	inline constexpr FormID kTGMarkarth = 0x000B7DB2;
	inline constexpr FormID kTGRiften = 0x000B7DB3;
	inline constexpr FormID kTGSolitude = 0x000B7DB4;
	inline constexpr FormID kTGWindhelm = 0x000B7DB5;
	inline constexpr FormID kCivilWarOver = 0x06000801;
	inline constexpr FormID kCivilWarSiege = 0x06000802;
	inline constexpr FormID kFavorDone = 0x07000801;
	inline constexpr FormID kCourtroom = 0x08000812;
	inline constexpr FormID kCreatedInPlay = 0xFF000801;
	inline constexpr FormID kEnforcersKeyword = 0x09000801;
	// Vanilla Scenes' bounty collector's faction
	inline constexpr FormID kCollectorFaction = 0x0A000881;

	// NPCs the tests add.
	inline constexpr FormID kGuard = 0xA1;
	inline constexpr FormID kFarWhiterunGuard = 0xA2;
	inline constexpr FormID kRiftGuard = 0xB2;
	inline constexpr FormID kHunter = 0xD1;
	inline constexpr FormID kVictim = 0x500;

	inline constexpr double kHour = 1.0 / 24.0;
	inline constexpr double kSecond = kHour / 3600.0;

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
		bool inDialogueWithPlayer = false;
		bool seesPlayer = true;
	};

	struct Call
	{
		std::string what;
		std::string handler;
		std::uint32_t id = 0;
		FormID npc = 0;
		std::string text;
	};

	class FakeGame final : public IGame
	{
	public:
		FakeGame()
		{
			for (const auto& [name, form] : std::initializer_list<std::pair<std::string, FormID>>{
					 { "0x267EA~Skyrim.esm", kWhiterun }, { "0x2816B~Skyrim.esm", kRift }, { "0x29DB0~Skyrim.esm", kHaafingar },
					 { "0x267E3~Skyrim.esm", kEastmarch }, { "0x28170~Skyrim.esm", kFalkreath }, { "0x2816E~Skyrim.esm", kPale },
					 { "0x2816D~Skyrim.esm", kHjaalmarch }, { "0x2816C~Skyrim.esm", kReach }, { "0x2816F~Skyrim.esm", kWinterhold },
					 { "0x18279~Dragonborn.esm", kRavenRock }, { "0x28713~Skyrim.esm", kOrcs }, { "0x29DA9~Skyrim.esm", kThievesGuild }, { "0x58F72~Skyrim.esm", kBribery },
					 { "0xF759C~Skyrim.esm", kAmuletList }, { "0x14~Skyrim.esm", kPlayer }, { "Bribery", kBribery },
					 { "0xD3E8F~Skyrim.esm", kTGWhiterun }, { "0xD3E8E~Skyrim.esm", kTGMarkarth }, { "0xD3E8D~Skyrim.esm", kTGRiften },
					 { "0xD3E91~Skyrim.esm", kTGSolitude }, { "0xD3E90~Skyrim.esm", kTGWindhelm }, { "0x16E2A~Dragonborn.esm", kSolstheim },
					 { "TGAmuletofArticulationList", kAmuletList },
					 // Editor IDs, as powerofthree's Tweaks provides them
					 { "CrimeFactionWhiterun", kWhiterun }, { "CrimeFactionHaafingar", kHaafingar }, { "CrimeFactionReach", kReach },
					 { "DLC2CrimeRavenRockFaction", kRavenRock }, { "DLC2SolstheimLocation", kSolstheim }, { "ThievesGuildFaction", kThievesGuild },
					 { "VigilantOfStendarrFaction", kVigilants }, { "0xB3292~Skyrim.esm", kVigilants }, { "0x805~CnPExampleHunters.esp", kHunters }, { "ThalmorFaction", kThalmor }, { "0x39F26~Skyrim.esm", kThalmor },
					 { "CrimeFactionRift", kRift }, { "CrimeFactionEastmarch", kEastmarch }, { "CrimeFactionFalkreath", kFalkreath },
					 { "CrimeFactionPale", kPale }, { "CrimeFactionHjaalmarch", kHjaalmarch }, { "CrimeFactionWinterhold", kWinterhold },
					 { "TGCrimeWhiterunTaken", kTGWhiterun }, { "TGCrimeMarkarthTaken", kTGMarkarth }, { "TGCrimeRiftenTaken", kTGRiften },
					 { "TGCrimeSolitudeTaken", kTGSolitude }, { "TGCrimeWindhelmTaken", kTGWindhelm },
					 { "0x801~CivilWar.esp", kCivilWarOver }, { "0x802~CivilWar.esp", kCivilWarSiege }, { "0x801~Favor.esp", kFavorDone }, { "0xDD050~Skyrim.esm", kCourtroom },
					 // The crime factions of the Imperial Legion, the Stormcloaks and the Companions, and the Companions' Circle
					 { "0x28848~Skyrim.esm", 0x00028848 }, { "0x28849~Skyrim.esm", 0x00028849 }, { "0x48362~Skyrim.esm", 0x00048362 },
					 { "0x109C71~Skyrim.esm", 0x00109C71 },
					 { "0x881~VanillaScenes.esp", kCollectorFaction },
					 { "SpawnedThing", kCreatedInPlay } }) {
				forms[name] = form;
			}
			actorValues[{ kPlayer, "gold" }] = 10000;
		}

		double Now() const override { return now; }

		FormID ResolveForm(std::string_view a_text) const override
		{
			const auto it = std::ranges::find_if(forms, [&](const auto& a_form) { return SameIgnoringCase(a_form.first, a_text); });
			return it == forms.end() ? 0 : it->second;
		}

		static bool SameIgnoringCase(std::string_view a_left, std::string_view a_right)
		{
			const auto lower = [](char a_char) { return static_cast<char>(std::tolower(static_cast<unsigned char>(a_char))); };
			return std::ranges::equal(a_left, a_right, {}, lower, lower);
		}

		static bool NamesPluginAndId(std::string_view a_text) { return a_text.find('~') != std::string_view::npos; }

		std::string EncodeForm(FormID a_form) const override
		{
			if (!a_form) {
				return {};
			}
			for (const auto& [name, form] : forms) {
				if (form == a_form && NamesPluginAndId(name)) {
					return name;
				}
			}
			return std::format("0x{:X}", a_form);  // as a form created in play
		}

		FormID DecodeForm(std::string_view a_text) const override
		{
			if (a_text.starts_with("0x") && !NamesPluginAndId(a_text)) {
				return static_cast<FormID>(std::stoul(std::string(a_text.substr(2)), nullptr, 16));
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
			territoriesAsked[a_faction].assign(a_territory.begin(), a_territory.end());
			return !present.contains(a_faction);
		}

		bool InJail() const override { return inJail; }

		std::shared_ptr<const ICondition> CompileConditions(const std::vector<std::string>& a_conditions, Message& a_error) const override
		{
			for (std::size_t i = 0; i < a_conditions.size(); ++i) {
				const auto& text = a_conditions[i];
				if (text.find("Broken") != std::string::npos) {
					a_error = { "$CnP_Error_ConditionDoesntParse", { std::to_string(i + 1), text } };
					return nullptr;
				}
			}
			auto condition = std::make_shared<FakeCondition>();
			condition->texts = a_conditions;
			return condition;
		}

		bool Check(const ICondition& a_condition, FormID a_subject, FormID a_target) const override
		{
			const auto& texts = static_cast<const FakeCondition&>(a_condition).texts;
			checked.emplace_back(texts, a_subject, a_target);
			return std::ranges::all_of(texts, [&](const std::string& a_text) {
				return !failing.contains({ a_text, a_subject }) && !failing.contains({ a_text, 0 }) && Holds(a_text, a_subject);
			});
		}

		const Npc* FindNpc(FormID a_id) const
		{
			const auto it = std::ranges::find(npcs, a_id, &Npc::id);
			return it == npcs.end() ? nullptr : &*it;
		}

		std::optional<double> ConditionFunctionValue(std::string_view a_function, std::string_view a_param, FormID a_subject) const
		{
			const auto function = Lower(a_function);
			const auto* npc = FindNpc(a_subject);
			const auto form = a_param.empty() ? 0 : ResolveForm(a_param);
			if (function == "isguard") {
				return npc && npc->guard ? 1.0 : 0.0;
			}
			if (function == "isindialoguewithplayer") {
				return npc && npc->inDialogueWithPlayer ? 1.0 : 0.0;
			}
			if (function == "getdetected") {
				return !npc || npc->seesPlayer ? 1.0 : 0.0;
			}
			if (function == "getdistance") {
				return npc ? npc->distance : 0.0;
			}
			if (function == "istrespassing") {
				return a_subject == kPlayer && playerTrespassing ? 1.0 : 0.0;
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
			if (!words.empty() && (words.back() == "AND" || words.back() == "OR")) {
				words.pop_back();
			}
			if (words.size() != 5 || words[0] != "Self") {
				return true;
			}
			const auto& op = words[3];
			const auto value = ConditionFunctionValue(words[1], words[2] == "NONE" ? std::string{} : words[2], a_subject);
			if (!value) {
				return true;
			}
			const auto number = std::stod(words.back());
			static const std::map<std::string, std::function<bool(double, double)>, std::less<>> kCompare{ { "==", std::equal_to<>() },
				{ "!=", std::not_equal_to<>() }, { "<", std::less<>() }, { "<=", std::less_equal<>() }, { ">", std::greater<>() },
				{ ">=", std::greater_equal<>() } };
			const auto compare = kCompare.find(op);
			return compare == kCompare.end() || compare->second(*value, number);
		}

		bool HasHandler(const Handler& a_handler) const override
		{
			return !missingHandlers.contains(Lower(a_handler.handler)) && !missingAliases.contains(Lower(a_handler.alias));
		}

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

		void Log(std::string_view a_text) override { logs.emplace_back(a_text); }
		std::string Say(const Message& a_message) const override { return English(a_message); }
		std::string SayInEnglish(const Message& a_message) const override { return English(a_message); }

		bool Logged(std::string_view a_part) const
		{
			return std::ranges::any_of(logs, [&](const std::string& a_line) { return a_line.find(a_part) != std::string::npos; });
		}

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
			for (const auto& event : std::views::reverse(events)) {
				if (event.type == a_type) {
					return &event;
				}
			}
			return nullptr;
		}

		double now = 10.0;
		// Forms by name, as the game writes it; a name is read ignoring case.
		std::map<std::string, FormID> forms;
		std::map<FormID, double> globals;
		std::map<std::pair<FormID, std::string>, double> actorValues;
		std::set<std::tuple<FormID, std::string, FormID>> has;
		std::map<std::pair<FormID, FormID>, double> items;  // actor and item: how many it carries
		bool playerTrespassing = false;
		std::map<FormID, FormID> victimFactions;
		std::set<FormID> present;
		bool inJail = false;  // the engine's
		std::set<std::pair<std::string, FormID>> failing;
		std::set<std::string> missingHandlers;
		std::set<std::string> missingAliases;  // by name: no quest has them
		std::vector<Npc> npcs;
		std::map<std::string, FormID> aliases;
		std::set<std::string> blockedAliases;
		std::vector<Call> calls;
		std::vector<Event> events;
		std::vector<std::string> logs;
		mutable std::map<FormID, std::vector<FormID>> territoriesAsked;
		mutable std::vector<std::tuple<std::vector<std::string>, FormID, FormID>> checked;  // conditions, subject, target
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

	// The tests' own law files, and their own folders of definitions to install.
	inline std::string LawPath(std::string_view a_name)
	{
		return Data("tests/unit/data/Laws/" + std::string(a_name));
	}

	inline std::string DefinitionsPath(std::string_view a_folder)
	{
		return Data("tests/unit/data/Installing/" + std::string(a_folder));
	}

	inline constexpr std::string_view kVanillaReportsFolder = "mods/VanillaReports/SKSE/Plugins/CrimeAndPunishment";
	inline constexpr std::string_view kVanillaScenesFolder = "mods/VanillaScenes/SKSE/Plugins/CrimeAndPunishment";
	inline constexpr std::string_view kVanillaLawFolder = "mods/VanillaLaw/SKSE/Plugins/CrimeAndPunishment";

	// The definitions of the example mods, in mods/Example*.
	inline void LoadExampleMods(Definitions& a_definitions, Problems& a_problems)
	{
		for (const auto& mod : std::filesystem::directory_iterator(Data("mods"))) {
			const auto folder = mod.path() / "SKSE/Plugins/CrimeAndPunishment/Definitions";
			if (mod.path().filename().string().starts_with("Example") && std::filesystem::exists(folder)) {
				a_definitions.LoadDirectory(folder, a_problems);
			}
		}
	}

	enum class LawFile
	{
		kNone,
		kVanilla,
		kRealism  // realism.json
	};

	struct Installed
	{
		bool vanillaReports = true;
		bool vanillaScenes = true;
		bool examples = true;  // the example mods' definitions, and the tests' own
		std::vector<std::string> folders;
	};

	struct World
	{
		explicit World(LawFile a_law = LawFile::kVanilla, const Installed& a_installed = {}) :
			core(game)
		{
			Problems problems;
			if (a_installed.vanillaReports) {
				core.GetDefinitions().LoadDirectory(Data(std::string(kVanillaReportsFolder) + "/Definitions"), problems);
			}
			if (a_installed.vanillaScenes) {
				core.GetDefinitions().LoadDirectory(Data(std::string(kVanillaScenesFolder) + "/Definitions"), problems);
			}
			if (a_installed.examples) {
				LoadExampleMods(core.GetDefinitions(), problems);
				core.GetDefinitions().LoadDirectory(Data("tests/unit/data/Definitions"), problems);
			}
			for (const auto& folder : a_installed.folders) {
				core.GetDefinitions().LoadDirectory(Data(folder), problems);
			}
			if (!problems.empty()) {
				throw std::runtime_error(Describe(problems));
			}
			core.NewGame();
			if (core.Stopped()) {
				throw std::runtime_error(Describe(core.Errors()));
			}
			if (a_law != LawFile::kNone) {
				const auto path = a_law == LawFile::kVanilla ? Data(std::string(kVanillaLawFolder) + "/Laws/Vanilla.json") : Data("tests/unit/data/realism.json");
				const auto error = core.ImportLawFile(path, false);
				if (!error.empty()) {
					throw std::runtime_error(error);
				}
			}
		}

		void Law(std::string_view a_text, bool a_merge = false)
		{
			Message parseError;
			const auto law = json::Parse(a_text, parseError);
			if (!law) {
				throw std::runtime_error(English(parseError) + " " + parseError.detail);
			}
			const auto error = core.ImportLaw(*law, a_merge);
			if (!error.empty()) {
				throw std::runtime_error(error);
			}
		}

		std::uint32_t ReportCrime(std::string_view a_crime, FormID a_jurisdiction, Params a_fields = {}, FormID a_victim = 0)
		{
			return core.ReportNow({ .crime = Id(a_crime), .victim = a_victim, .jurisdiction = a_jurisdiction, .fields = std::move(a_fields) });
		}

		std::uint32_t Necklace() { return ReportCrime("skyrim:theft", kWhiterun, Theft(1, 300)); }

		double Fine(FormID a_jurisdiction) const { return Total(a_jurisdiction, "skyrim:fine", "gold"); }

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

		std::size_t Known(FormID a_jurisdiction, std::string_view a_name = {}) const { return core.GetIncidents(a_jurisdiction, a_name).size(); }
		std::size_t Charged(FormID a_jurisdiction, std::string_view a_name = {}) const { return core.GetCharges(a_jurisdiction, a_name).size(); }
		bool Knows(FormID a_jurisdiction, std::uint32_t a_incident) const
		{
			const auto ids = core.GetIncidents(a_jurisdiction);
			return std::ranges::find(ids, a_incident) != ids.end();
		}

		void Advance(double a_days)
		{
			game.now += a_days;
			core.Update();
		}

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
		bool InCustody(FormID a_jurisdiction) const
		{
			const auto presenter = core.GetCustody();
			return !presenter.empty() && core.GetJurisdiction(presenter) == a_jurisdiction;
		}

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

		std::vector<Id> Modifiers(FormID a_jurisdiction) { return Custody(a_jurisdiction) ? core.GetModifiers() : std::vector<Id>{}; }

		// The sentence with each of the modifiers that is available, as a presenter applies them.
		std::uint32_t SentenceWith(const std::vector<Id>& a_modifiers)
		{
			auto sentence = core.GetSentence();
			for (const auto& modifier : a_modifiers) {
				if (const auto modified = core.ApplyModifier(sentence, modifier)) {
					sentence = modified;
				}
			}
			return sentence;
		}

		std::uint32_t Sentence(FormID a_jurisdiction, const std::vector<Id>& a_modifiers = {})
		{
			return Custody(a_jurisdiction) ? SentenceWith(a_modifiers) : 0;
		}

		void Done(bool a_success = true) { core.PunishmentDone(core.CurrentPunishment(), a_success); }

		void Serve(FormID a_npc, const std::vector<Id>& a_modifiers = {})
		{
			if (!core.SubmitTo(a_npc)) {
				throw std::runtime_error("SubmitTo refused");
			}
			if (!core.AcceptSentence(SentenceWith(a_modifiers))) {
				throw std::runtime_error("AcceptSentence refused");
			}
			while (!core.CurrentPunishment().empty()) {
				Done();
			}
		}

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

	inline bool CanRespond(const Core& a_core, std::string_view a_encounter, std::string_view a_response)
	{
		const auto responses = a_core.GetResponses(a_encounter);
		return std::ranges::find(responses, Lower(a_response)) != responses.end();
	}

	// Changes to the realism law, in Whiterun.
	inline constexpr std::string_view kSiegeFine = "/jurisdictions/skyrim:whiterun/statutes/realism:theft/punishments/fine/params/gold";
	inline constexpr std::string_view kTripled = R"x("=floor(incident.count * incident.unitValue * 1.5)")x";
	inline constexpr std::string_view kAssaultJail5 = R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "realism:assault": { "punishments": {
	    "fine": null, "cell": { "punishment": "skyrim:jail", "params": { "days": 5 } } } } } } } })";

	// The realism law, with the tests' own punishments installed.
	struct PunishmentWorld : World
	{
		PunishmentWorld() :
			World(LawFile::kRealism, Installed{ .folders = { "tests/unit/data/Installing/Punishments" } })
		{}
	};

	// Installs a folder of definitions, and starts a new game.
	inline void Install(World& a_world, std::string_view a_folder)
	{
		Problems problems;
		a_world.core.GetDefinitions().LoadDirectory(DefinitionsPath(a_folder), problems);
		a_world.core.NewGame();
	}

	struct Installing : World
	{
		explicit Installing(std::string_view a_folder, const Installed& a_installed = {}) :
			World(LawFile::kNone, a_installed)
		{
			Install(*this, a_folder);
		}
	};

	inline bool StoppedWithErrors(const World& a_world)
	{
		return a_world.core.Stopped() && !a_world.core.Errors().empty();
	}

	using Cases = std::vector<std::pair<std::string, std::string>>;

	inline std::vector<std::string> Sorted(std::vector<std::string> a_names)
	{
		std::ranges::sort(a_names);
		return a_names;
	}

	inline std::vector<std::uint32_t> Sorted(std::vector<std::uint32_t> a_ids)
	{
		std::ranges::sort(a_ids);
		return a_ids;
	}

	inline bool Has(const std::vector<std::string>& a_names, std::string_view a_name)
	{
		return std::ranges::find(a_names, a_name) != a_names.end();
	}

	inline std::string ReplaceAtSigns(std::string a_text, std::string_view a_value)
	{
		for (auto at = a_text.find('@'); at != std::string::npos; at = a_text.find('@', at + a_value.size())) {
			a_text.replace(at, 1, a_value);
		}
		return a_text;
	}

	inline bool SameIgnoringKeyOrder(const Json& a_left, const Json& a_right)
	{
		return nlohmann::json::parse(a_left.dump()) == nlohmann::json::parse(a_right.dump());
	}

	// A folder of its own, removed at the end.
	struct TempFolder
	{
		explicit TempFolder(std::string_view a_name) :
			path(std::filesystem::temp_directory_path() / ("cnp-unit-tests-" + std::string(a_name)))
		{
			std::error_code error;
			std::filesystem::remove_all(path, error);
			std::filesystem::create_directories(path);
		}
		~TempFolder()
		{
			std::error_code error;
			std::filesystem::remove_all(path, error);
		}
		TempFolder(const TempFolder&) = delete;
		TempFolder& operator=(const TempFolder&) = delete;

		std::filesystem::path path;
	};

	inline std::uint32_t Vandalism(World& a_world, FormID a_jurisdiction, double a_damage = 0, FormID a_victim = 0)
	{
		Params fields;
		fields.Set("damage", a_damage);
		return a_world.ReportCrime("test:vandalism", a_jurisdiction, fields, a_victim);
	}

	inline double FirstChargeParam(const World& a_world, FormID a_jurisdiction, std::string_view a_crime, std::string_view a_punishment, std::string_view a_param)
	{
		for (const auto& charge : a_world.core.Charges(a_jurisdiction)) {
			if (charge.crime != a_crime) {
				continue;
			}
			for (const auto& item : charge.items) {
				if (item.punishment == a_punishment) {
					return item.params.Number(a_param);
				}
			}
		}
		return -1.0;
	}

	inline double ValueOf(const World& a_world, std::uint32_t a_sentence, std::string_view a_punishment, std::string_view a_param)
	{
		return a_world.core.GetSentenceValue(a_sentence, a_punishment, a_param);
	}

	inline std::vector<Id> PunishmentsDue(const World& a_world, FormID a_jurisdiction)
	{
		std::vector<Id> ids;
		if (const auto* state = a_world.core.StateOf(a_jurisdiction)) {
			for (const auto& due : state->due) {
				ids.push_back(due.part.punishment);
			}
		}
		std::ranges::sort(ids);
		return ids;
	}

	inline Event Last(const FakeGame& a_game, EventType a_type)
	{
		const auto* event = a_game.LastEvent(a_type);
		return event ? *event : Event{ .type = a_type, .text = "(none)" };
	}

	inline Call LastCall(const FakeGame& a_game, std::string_view a_what)
	{
		const auto calls = a_game.CallsOf(a_what);
		return calls.empty() ? Call{} : calls.back();
	}
}
