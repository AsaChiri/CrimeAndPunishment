// SPDX-License-Identifier: GPL-3.0-or-later
#include "MenuWorld.h"

#include <catch2/catch_test_macros.hpp>

using namespace cnp;
using namespace cnp::test;
using ui::Kind;

namespace
{
	ui::Field FieldOf(const ui::Node& a_node, std::string_view a_key)
	{
		const auto field = std::ranges::find(a_node.fields, a_key, &ui::Field::key);
		INFO(a_node.path << " has " << a_key);
		REQUIRE(field != a_node.fields.end());
		return *field;
	}

	ui::Definition DefinitionOf(const std::vector<ui::Definition>& a_definitions, std::string_view a_id)
	{
		const auto definition = std::ranges::find(a_definitions, a_id, &ui::Definition::id);
		INFO(a_id);
		REQUIRE(definition != a_definitions.end());
		return *definition;
	}

	ui::Definition InstalledOf(const MenuWorld& a_world, std::string_view a_kind, std::string_view a_id) { return DefinitionOf(a_world.View().Installed(a_kind), a_id); }

	std::vector<std::string> UsedBy(const ui::Definition& a_definition)
	{
		std::vector<std::string> paths;
		paths.reserve(a_definition.usedBy.size());
		for (const auto& user : a_definition.usedBy) {
			paths.push_back(user.id);
		}
		return paths;
	}

	double TheftFine(const MenuWorld& a_world) { return a_world.world.Fine(kWhiterun); }

	// CnP's texts in English; a key they lack, such as a mod's, shows as <key>.
	ui::Translate EnglishOrMarked()
	{
		return [english = EnglishTexts()](std::string_view a_key) {
			auto text = english(a_key);
			return a_key.starts_with('$') && text == a_key ? "<" + text + ">" : text;
		};
	}
}

TEST_CASE("every part of the law is a tab of the Law page, or the Installed page's checkboxes; the Law page shows each entry, and each part of it as the law's schema has it", "[menu]")
{
	MenuWorld w;
	for (const auto& section : w.Describe("").fields) {
		INFO(section.key);
		CHECK(section.kind == Kind::kMap);
		if (!std::ranges::contains(ui::kLaw, section.key)) {
			REQUIRE(std::ranges::contains(ui::kInstalled, section.key));
			for (const auto& definition : w.View().Installed(section.key)) {
				INFO(definition.id);
				REQUIRE(definition.on);
				CHECK(definition.on->path == ui::Append(section.path, definition.id));
			}
		}
	}
	const auto theft = FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes"), "vanilla:theft");
	CHECK(theft.path == "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft");
	CHECK(theft.label == "$Vanilla_Theft");

	const auto statute = w.Describe(theft.path);
	CHECK(statute.kind == Kind::kObject);
	CHECK(FieldOf(statute, "title").kind == Kind::kText);
	CHECK(FieldOf(statute, "title").value == "$Vanilla_Theft");
	CHECK(FieldOf(statute, "match").kind == Kind::kObject);
	CHECK(FieldOf(statute, "when").kind == Kind::kExpression);
	CHECK(FieldOf(statute, "when").value.is_null());
	CHECK(FieldOf(statute, "conditions").kind == Kind::kConditions);
	CHECK(FieldOf(statute, "punishments").kind == Kind::kMap);

	const auto jurisdiction = w.Describe("/jurisdictions/skyrim:whiterun");
	CHECK(FieldOf(jurisdiction, "faction").kind == Kind::kForm);
	CHECK(FieldOf(jurisdiction, "presenter").required);
	CHECK(FieldOf(jurisdiction, "statutes").kind == Kind::kMap);
	CHECK(FieldOf(jurisdiction, "enforcement").kind == Kind::kMap);
	CHECK(FieldOf(jurisdiction, "territory").kind == Kind::kForms);
	CHECK(FieldOf(jurisdiction, "forget").kind == Kind::kMap);
	CHECK(FieldOf(w.Describe("/punishments/skyrim:fine/merge"), "gold").kind == Kind::kMerge);
	CHECK(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine/params"), "gold").kind == Kind::kTerm);
	CHECK(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/enforcement"), "on_sight").kind == Kind::kObject);

	SECTION("the parts of the law for installed definitions, an encounter's responses and a punishment's order, merging and conversions, add one by choosing it")
	{
		const auto punishments = w.Describe("/punishments");
		CHECK(punishments.closed);
		CHECK(FieldOf(punishments, "skyrim:fine").label == "$CnP_Fine");
		REQUIRE(Has(Ids(punishments.addable), "labor:service"));
		const auto service = ui::Append(punishments.path, "labor:service");
		w.menu.Set(service, w.View().Template(service));
		w.menu.Set(FieldOf(w.Describe(service), "order").path, 40);
		INFO(w.menu.LastOutcome()->error);
		CHECK(w.world.core.GetLaw(service) == R"({"order":40})");

		const auto encounters = w.Describe("/encounters");
		CHECK(encounters.closed);
		CHECK(Has(Ids(encounters.addable), "ambush:roadside"));
		const auto responses = w.Describe("/encounters/guards:arrest/responses");
		CHECK(responses.closed);
		CHECK(FieldOf(responses, "guards:never_mind").kind == Kind::kObject);
		CHECK(FieldOf(w.Describe("/encounters/guards:arrest/responses/guards:never_mind"), "when").kind == Kind::kExpression);
	}
}

TEST_CASE("choices come from the installed definitions and the law; a definition's ID must be one of them, a tag needn't", "[menu]")
{
	MenuWorld w;
	const auto fine = w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine");
	const auto punishment = FieldOf(fine, "punishment");
	CHECK(punishment.kind == Kind::kId);
	CHECK(punishment.closed);
	CHECK(Has(Ids(punishment.choices), "skyrim:jail"));
	CHECK(Has(Ids(punishment.choices), "labor:service"));

	const auto jurisdiction = w.Describe("/jurisdictions/skyrim:whiterun");
	CHECK(Has(Ids(FieldOf(jurisdiction, "presenter").choices), "guards:conversation"));

	// A rule's statutes are its jurisdiction's; a modifier's are every jurisdiction's, each once, sorted by ID.
	const auto ruleStatutes = FieldOf(w.Describe("/jurisdictions/skyrim:reach/enforcement/on_sight/match"), "statutes");
	CHECK(ruleStatutes.kind == Kind::kIds);
	CHECK(ruleStatutes.closed);
	CHECK(Has(Ids(ruleStatutes.choices), "vanilla:murder"));
	CHECK_FALSE(Has(Ids(ruleStatutes.choices), "vanilla:jail_escape"));
	const auto modifierStatutes = FieldOf(w.Describe("/modifiers/vanilla:guild_influence/match"), "statutes");
	CHECK(modifierStatutes.closed);
	CHECK(Ids(modifierStatutes.choices) == std::vector<std::string>{ "vanilla:assault", "vanilla:disturbing_the_peace", "vanilla:horse_theft", "vanilla:jail_escape",
											   "vanilla:murder", "vanilla:obstruction", "vanilla:pickpocket", "vanilla:theft", "vanilla:trespass", "vanilla:werewolf" });
	CHECK(modifierStatutes.choices.front().label == "$Vanilla_Assault");

	const auto match = w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/match");
	CHECK(FieldOf(match, "crimes").kind == Kind::kIds);
	CHECK(Has(Ids(FieldOf(match, "crimes").choices), "skyrim:murder"));
	const auto tags = FieldOf(match, "tags");
	CHECK(tags.kind == Kind::kNames);
	CHECK_FALSE(tags.closed);
	CHECK(Has(Ids(tags.choices), "violent"));

	SECTION("a parameter's name is one its definition declares")
	{
		const auto params = w.Describe("/jurisdictions/skyrim:whiterun/presenterParams");
		CHECK(params.closed);
		CHECK(params.addable.empty());
		CHECK(Ids(w.Describe("/punishments/skyrim:jail/merge").addable) == std::vector<std::string>{ "keepBelongings" });
		CHECK(Has(Ids(FieldOf(w.Describe("/punishments/skyrim:jail/conversions/buy_off"), "partial").choices), "days"));
	}
}

TEST_CASE("an encounter shows each jurisdiction's enforcement rules that start it, and its responses with their labels, each with a checkbox for whether it can be used", "[menu]")
{
	MenuWorld w(LawFile::kVanilla, EnglishOrMarked());

	const auto attack = InstalledOf(w, "encounters", "guards:attack");
	CHECK(attack.responses.empty());
	CHECK(attack.usedBy.size() == 14);
	CHECK(attack.usedBy.front().id == "/jurisdictions/skyrim:whiterun/enforcement");
	CHECK(attack.usedBy.front().label == "skyrim:whiterun: attack, collector_attack");
	CHECK(InstalledOf(w, "encounters", "guards:arrest").usedBy.front().label == "skyrim:whiterun: on_sight, alarm, talked_to");
	const auto demand = InstalledOf(w, "encounters", "collector:demand");
	CHECK(demand.usedBy.size() == 9);
	CHECK(demand.usedBy.front().label == "skyrim:whiterun: collector");

	const auto neverMind = DefinitionOf(InstalledOf(w, "encounters", "guards:arrest").responses, "guards:never_mind");
	CHECK(neverMind.label == "<$Guards_NeverMind>");
	CHECK(neverMind.description == "<$Guards_NeverMind_Desc>");
	REQUIRE(neverMind.on);
	CHECK(neverMind.on->path == "/encounters/guards:arrest/responses/guards:never_mind");
	CHECK(neverMind.on->on);
	w.menu.Set(neverMind.on->path, neverMind.on->turnOff);
	REQUIRE(w.menu.LastOutcome()->error.empty());
	CHECK_FALSE(DefinitionOf(InstalledOf(w, "encounters", "guards:arrest").responses, "guards:never_mind").on->on);
	w.menu.Set(neverMind.on->path, neverMind.on->turnOn);
	CHECK(w.world.core.GetLaw(neverMind.on->path) == "{}");

	SECTION("an encounter no rule starts, whose responses the law doesn't list yet")
	{
		const auto roadside = InstalledOf(w, "encounters", "ambush:roadside");
		CHECK(roadside.usedBy.empty());
		const auto fight = DefinitionOf(roadside.responses, "ambush:fight");
		CHECK_FALSE(fight.on->on);
		w.menu.Set(fight.on->path, fight.on->turnOn);
		INFO(w.menu.LastOutcome()->error);
		CHECK(w.world.core.GetLaw("/encounters/ambush:roadside") == R"({"responses":{"ambush:fight":{}}})");
	}
}

TEST_CASE("each installed definition shows what it takes and the entries of the law that name it", "[menu]")
{
	MenuWorld w(LawFile::kVanilla, EnglishOrMarked());

	SECTION("a crime, and each jurisdiction's statutes that charge it")
	{
		const auto theft = InstalledOf(w, "crimes", "skyrim:theft");
		CHECK(theft.usedBy.size() == 14);
		CHECK(UsedBy(theft).front() == "/jurisdictions/skyrim:whiterun/statutes");
		CHECK(theft.usedBy.front().label == "skyrim:whiterun: <$Vanilla_Theft>");
		const auto talos = InstalledOf(w, "crimes", "talos:worship");
		CHECK(talos.usedBy.empty());
		CHECK(talos.tags == std::vector<std::string>{ "heresy" });
		CHECK(Ids(talos.params) == std::vector<std::string>{ "shrine" });
		CHECK(talos.params.front().description == "form");

		CHECK(InstalledOf(w, "crimes", "burglary:lockpick").usedBy.empty());
		w.menu.Set("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/match/tags", Json::array({ "property" }));
		CHECK(UsedBy(InstalledOf(w, "crimes", "burglary:lockpick")) == std::vector<std::string>{ "/jurisdictions/skyrim:whiterun/statutes" });
		CHECK(InstalledOf(w, "crimes", "skyrim:pickpocket").usedBy.front().label == "skyrim:whiterun: <$Vanilla_Theft>, <$Vanilla_Pickpocket>");

		w.menu.Add(w.Describe("/jurisdictions/skyrim:whiterun/statutes"), "talos:heresy", {}, Json{ { "match", { { "crimes", { "talos:worship" } } } } });
		INFO(w.menu.LastOutcome()->error);
		CHECK(w.world.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/talos:heresy") == R"({"match":{"crimes":["talos:worship"]}})");
		const auto worship = InstalledOf(w, "crimes", "talos:worship");
		CHECK(UsedBy(worship) == std::vector<std::string>{ "/jurisdictions/skyrim:whiterun/statutes" });
		CHECK(worship.usedBy.front().label == "skyrim:whiterun: talos:heresy");
	}

	SECTION("a punishment, and each jurisdiction's statutes, and the conversions and modifiers, that give it")
	{
		const auto fine = InstalledOf(w, "punishments", "skyrim:fine");
		CHECK(fine.usedBy.size() == 14);
		CHECK(UsedBy(fine).front() == "/jurisdictions/skyrim:whiterun/statutes");
		CHECK(UsedBy(InstalledOf(w, "punishments", "skyrim:jail")) == std::vector<std::string>{ "/punishments/skyrim:fine/conversions/serve" });
		CHECK(InstalledOf(w, "punishments", "skyrim:jail").usedBy.front().label == "skyrim:fine, converted by serve");
		w.menu.Set("/modifiers/vanilla:guild_influence/effects/jail", Json{ { "add", { { "punishment", "skyrim:jail" }, { "params", { { "days", 1 } } } } } });
		INFO(w.menu.LastOutcome()->error);
		CHECK(UsedBy(InstalledOf(w, "punishments", "skyrim:jail")).back() == "/modifiers/vanilla:guild_influence/effects/jail");
		CHECK(InstalledOf(w, "punishments", "skyrim:jail").usedBy.back().label == "vanilla:guild_influence, added by jail");
		CHECK(InstalledOf(w, "punishments", "labor:service").usedBy.empty());
	}

	SECTION("a presenter, and the jurisdictions that use it, which set its params")
	{
		const auto conversation = InstalledOf(w, "presenters", "guards:conversation");
		CHECK(conversation.usedBy.size() == 13);
		CHECK(conversation.usedBy.front().label == "skyrim:whiterun");
		CHECK(InstalledOf(w, "presenters", "magistrate:court").usedBy.empty());
	}
}

TEST_CASE("an edit sends the value its text stands for, and takes effect at once", "[menu]")
{
	MenuWorld w;
	w.world.Necklace();
	REQUIRE(TheftFine(w) == 150);

	SECTION("an expression: the charges of an open incident change")
	{
		const auto gold = FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine/params"), "gold");
		w.menu.Edit(gold, "=incident.unitValue * 2");
		INFO(w.menu.LastOutcome()->error);
		CHECK(w.menu.LastOutcome()->error.empty());
		CHECK(TheftFine(w) == 600);
		CHECK(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine/params"), "gold").value == "=incident.unitValue * 2");
	}

	SECTION("a term: a number, true or false, or text")
	{
		const auto gold = FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine/params"), "gold");
		w.menu.Edit(gold, " 40 ");
		CHECK(w.world.core.GetLaw(gold.path) == "40.0");
		CHECK(TheftFine(w) == 40);
		ui::Words error;
		CHECK(ui::ValueOf(gold, "true", error) == Json(true));
		CHECK(ui::ValueOf(gold, "0xDD050~Skyrim.esm", error) == Json("0xDD050~Skyrim.esm"));
	}

	SECTION("a number")
	{
		const auto order = FieldOf(w.Describe("/punishments/skyrim:fine"), "order");
		w.menu.Edit(order, "25");
		CHECK(w.world.core.GetLaw(order.path) == "25.0");
	}

	SECTION("a list, one item a line")
	{
		const auto crimes = FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/match"), "crimes");
		CHECK(ui::TextOf(crimes) == "skyrim:theft");
		w.menu.Edit(crimes, "skyrim:theft\n\n skyrim:pickpocket \n");
		CHECK(w.world.core.GetLaw(crimes.path) == R"(["skyrim:theft","skyrim:pickpocket"])");
	}

	SECTION("a whole part, as JSON")
	{
		w.menu.SetJson("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine", R"({ "punishment": "skyrim:fine", "params": { "gold": 7 } } // a comment)");
		INFO(w.menu.LastOutcome()->error);
		CHECK(TheftFine(w) == 7);
	}
}

TEST_CASE("a change that fails its checks shows the error and changes nothing", "[menu]")
{
	MenuWorld w(LawFile::kVanilla, EnglishTexts());
	w.world.Necklace();
	const auto before = w.world.core.LawSource();

	SECTION("a name that doesn't resolve")
	{
		const auto punishment = FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine"), "punishment");
		w.menu.Edit(punishment, "no:such");
		REQUIRE(w.menu.LastOutcome());
		CHECK(w.menu.LastOutcome()->change == ui::Change::kSet);
		CHECK(w.menu.LastOutcome()->subject == "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine/punishment");
		CHECK(w.menu.LastOutcome()->error.find("no:such") != std::string::npos);
	}

	SECTION("text that isn't a number, or isn't JSON, is refused before it is sent")
	{
		w.menu.Edit(FieldOf(w.Describe("/punishments/skyrim:fine"), "order"), "twenty");
		CHECK(w.menu.LastOutcome()->error == "'twenty' isn't a number");
		w.menu.Edit(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft"), "match"), "{ crimes: ");
		CHECK(w.menu.LastOutcome()->error == "that isn't JSON");
	}

	SECTION("a required part can't be emptied")
	{
		w.menu.Edit(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun"), "presenter"), "");
		CHECK_FALSE(w.menu.LastOutcome()->error.empty());
	}

	CHECK(w.world.core.LawSource() == before);
	CHECK(TheftFine(w) == 150);
	CHECK(w.menu.Current()->law == before);
}

TEST_CASE("emptying an optional part removes it", "[menu]")
{
	MenuWorld w;
	const auto title = FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft"), "title");
	w.menu.Edit(title, "  ");
	CHECK(w.menu.LastOutcome()->change == ui::Change::kRemove);
	CHECK(w.menu.LastOutcome()->subject == "/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/title");
	CHECK(w.world.core.GetLaw(title.path).empty());
	CHECK(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft"), "title").value.is_null());
}

TEST_CASE("import replaces the law with a law file or merges one into it; export writes one; the files are listed", "[menu]")
{
	MenuWorld w(LawFile::kNone);
	w.laws.Write("Dearer.json",
		R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "vanilla:theft": { "punishments": { "fine": { "params": { "gold": 1000 } } } } } } } })");
	w.menu.Refresh();
	CHECK(w.menu.Current()->files == std::vector<std::string>{ "Dearer", "Vanilla" });

	w.menu.Import("Vanilla", false);
	CHECK(w.menu.LastOutcome()->error.empty());
	CHECK(w.world.core.LawSource().contains("jurisdictions"));
	w.world.Necklace();
	CHECK(TheftFine(w) == 150);

	w.menu.Import("Dearer", true);
	CHECK(w.menu.LastOutcome()->error.empty());
	CHECK(TheftFine(w) == 1000);
	CHECK(w.menu.Current()->law.at("jurisdictions").contains("skyrim:whiterun"));

	w.menu.Export("Mine");
	CHECK(w.menu.LastOutcome()->error.empty());
	CHECK(std::filesystem::exists(w.laws.path / "Mine.json"));
	CHECK(w.menu.Current()->files == std::vector<std::string>{ "Dearer", "Mine", "Vanilla" });

	SECTION("a file that doesn't import changes nothing")
	{
		w.laws.Write("Broken.json", R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "x:y": { "match": { "crimes": ["no:such"] } } } } } })");
		const auto before = w.world.core.LawSource();
		w.menu.Import("Broken", true);
		CHECK_FALSE(w.menu.LastOutcome()->error.empty());
		CHECK(w.world.core.LawSource() == before);
	}

	SECTION("an export needs a plain name")
	{
		w.menu.Export("../Elsewhere");
		CHECK_FALSE(w.menu.LastOutcome()->error.empty());
		CHECK_FALSE(std::filesystem::exists(w.laws.path.parent_path() / "Elsewhere.json"));
	}
}

TEST_CASE("while the law is empty, the menu opens on import and export", "[menu]")
{
	MenuWorld w(LawFile::kNone);
	CHECK(w.menu.Shown(ui::Page::kLaw) == ui::Page::kFiles);
	CHECK(w.menu.Shown(ui::Page::kStatus) == ui::Page::kStatus);
	w.menu.Import("Vanilla", false);
	CHECK(w.menu.Shown(ui::Page::kLaw) == ui::Page::kLaw);
}

TEST_CASE("when CnP stopped at load, the menu shows the errors, and the law can't be changed", "[menu]")
{
	MenuWorld w(LawFile::kNone);
	w.world.game.missingHandlers.insert("0x800~labor.esp");
	Problems problems;
	w.world.core.Load(Json::object(), problems);
	REQUIRE(w.world.core.Stopped());
	w.menu.Refresh();

	CHECK_FALSE(w.menu.CanChange());
	REQUIRE_FALSE(w.menu.Current()->errors.empty());
	CHECK(w.menu.Current()->errors.front().find("0x800~Labor.esp") != std::string::npos);
	CHECK(w.menu.Shown(ui::Page::kLaw) == ui::Page::kLaw);
	w.menu.Import("Vanilla", false);
	CHECK(w.menu.LastOutcome()->error.starts_with("CnP is stopped"));
	CHECK(w.world.core.LawSource().empty());
}

TEST_CASE("the menu reads the law again when a mod changes it", "[menu]")
{
	MenuWorld w;
	w.menu.Listen();
	CHECK(w.api.SetLaw("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/title", R"("$ByAMod")", nullptr));
	CHECK(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft"), "title").value == "$ByAMod");
}

TEST_CASE("a new entry starts from what its schema requires, with the first choice, or from the choice that names it", "[menu]")
{
	MenuWorld w(LawFile::kVanilla, EnglishTexts());
	const auto view = w.View();
	const auto firstPunishment = Ids(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine"), "punishment").choices).front();
	CHECK(view.Template("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/extra") == Json{ { "punishment", firstPunishment } });
	CHECK(view.Template("/jurisdictions/skyrim:whiterun/statutes/new:one") == Json::object());
	CHECK(view.Template("/jurisdictions/new:one") == Json{ { "presenter", Ids(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun"), "presenter").choices).front() } });
	CHECK(view.Template("/punishments/skyrim:fine/merge/gold") == "sum");
	CHECK(view.Template("/jurisdictions/skyrim:whiterun/share/allies") == Json{ { "with", { "skyrim:whiterun" } } });
	CHECK(view.Template("/modifiers/my:lenient") == Json{ { "label", "my:lenient" } });
	const auto effect = view.Template("/modifiers/vanilla:guild_influence/effects/more");
	CHECK(effect.size() == 1);

	SECTION("an entry inside an entry starts from choosing what it names, which also names it")
	{
		const auto punishments = w.Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments");
		REQUIRE(punishments.chosenBy);
		CHECK(punishments.chosenBy->key == "punishment");
		CHECK(Has(Ids(punishments.chosenBy->choices), "skyrim:jail"));
		CHECK(ui::NameFor(punishments, "skyrim:jail") == "jail");
		CHECK(ui::NameFor(punishments, "skyrim:fine") == "fine_2");
		w.menu.Add(punishments, "jail", "skyrim:jail");
		INFO(w.menu.LastOutcome()->error);
		CHECK(w.world.core.GetLaw("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/jail") == R"({"punishment":"skyrim:jail"})");

		CHECK(w.Describe("/punishments/skyrim:fine/conversions").chosenBy->key == "to");
		CHECK(FieldOf(w.Describe("/jurisdictions/skyrim:whiterun/enforcement"), "alarm").label == "guards:arrest");
		CHECK(FieldOf(punishments, "goods").label == "skyrim:confiscation");
		const auto share = w.Describe("/jurisdictions/skyrim:whiterun/share");
		CHECK(share.chosenBy->kind == Kind::kIds);
		w.menu.Add(share, "allies", "skyrim:rift");
		CHECK(w.world.core.GetLaw("/jurisdictions/skyrim:whiterun/share/allies") == R"({"with":["skyrim:rift"]})");
		CHECK_FALSE(w.Describe("/jurisdictions/skyrim:whiterun/forget").chosenBy);
	}

	SECTION("a new entry that fails its checks stays as a draft, which each edit tries again until it passes")
	{
		const auto before = w.world.core.LawSource();
		const auto set = w.Describe("/jurisdictions/skyrim:whiterun/enforcement");
		REQUIRE(set.chosenBy);
		CHECK(set.chosenBy->key == "encounter");
		w.menu.Add(set, "ambush", "ambush:roadside");
		CHECK(w.menu.LastOutcome()->error.find("names nobody") != std::string::npos);
		CHECK(w.world.core.LawSource() == before);
		const auto ambush = FieldOf(w.Describe(set.path), "ambush");
		CHECK(ambush.draft.find("names nobody") != std::string::npos);
		CHECK(FieldOf(w.Describe(ambush.path), "encounter").value == "ambush:roadside");

		w.menu.Set(ambush.path + "/who/conditions", Json::array({ "Self IsGuard NONE == 1" }));
		INFO(w.menu.LastOutcome()->error);
		CHECK(w.menu.LastOutcome()->error.empty());
		CHECK(w.world.core.GetLaw(ambush.path + "/encounter") == R"("ambush:roadside")");
		CHECK(FieldOf(w.Describe(set.path), "ambush").draft.empty());

		w.menu.Add(w.Describe(set.path), "again", "ambush:roadside");
		REQUIRE_FALSE(FieldOf(w.Describe(set.path), "again").draft.empty());
		w.menu.Set(set.path + "/again", nullptr);
		CHECK_FALSE(std::ranges::contains(w.Describe(set.path).fields, std::string("again"), &ui::Field::key));
	}

	SECTION("the player names an entry of a part of the law, with an ID that isn't taken")
	{
		const auto statutes = w.Describe("/jurisdictions/skyrim:whiterun/statutes");
		CHECK(statutes.names == Kind::kId);
		CHECK_FALSE(statutes.chosenBy);
		CHECK(EnglishOf(ui::NameError(statutes, "theft")).starts_with("a name here is namespace:name"));
		CHECK(EnglishOf(ui::NameError(statutes, "vanilla:theft")) == "vanilla:theft is taken");
		CHECK(ui::NameError(statutes, "my:theft").Empty());
		const auto before = w.world.core.LawSource();
		w.menu.Add(statutes, "vanilla:theft");
		CHECK(w.menu.LastOutcome()->error == "vanilla:theft is taken");
		CHECK(w.world.core.LawSource() == before);
	}
}

TEST_CASE("a draft goes with the entry holding it, and with the law an import replaces; a change that is refused keeps it", "[menu]")
{
	MenuWorld w;
	const auto holds = [&](std::string_view a_map, std::string_view a_key) {
		return std::ranges::contains(w.Describe(a_map).fields, std::string(a_key), &ui::Field::key);
	};
	const auto draftIn = [&](std::string_view a_set) {
		w.menu.Add(w.Describe(a_set), "ambush", "ambush:roadside");
		REQUIRE_FALSE(FieldOf(w.Describe(a_set), "ambush").draft.empty());
	};

	SECTION("the entry holding it is removed")
	{
		w.menu.Add(w.Describe("/jurisdictions"), "my:thalmor", {}, Json{ { "faction", "0x39F26~Skyrim.esm" }, { "presenter", "guards:conversation" } });
		REQUIRE(w.menu.LastOutcome()->error.empty());
		draftIn("/jurisdictions/my:thalmor/enforcement");
		w.menu.Set("/jurisdictions/my:thalmor", nullptr);
		CHECK(w.menu.LastOutcome()->error.empty());
		CHECK_FALSE(holds("/jurisdictions", "my:thalmor"));
	}
	SECTION("removing the entry holding it is refused")
	{
		draftIn("/jurisdictions/skyrim:whiterun/enforcement");
		w.menu.Set("/jurisdictions/skyrim:whiterun", nullptr);
		REQUIRE_FALSE(w.menu.LastOutcome()->error.empty());
		CHECK(holds("/jurisdictions/skyrim:whiterun/enforcement", "ambush"));
	}
	SECTION("an import replaces the law")
	{
		draftIn("/jurisdictions/skyrim:whiterun/enforcement");
		w.menu.Import("Vanilla", false);
		CHECK(w.menu.LastOutcome()->error.empty());
		CHECK_FALSE(holds("/jurisdictions/skyrim:whiterun/enforcement", "ambush"));
	}
	SECTION("an import merges a file into the law")
	{
		draftIn("/jurisdictions/skyrim:whiterun/enforcement");
		w.laws.Write("Title.json", R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "vanilla:theft": { "title": "$Theft" } } } } })");
		w.menu.Import("Title", true);
		CHECK(w.menu.LastOutcome()->error.empty());
		CHECK(holds("/jurisdictions/skyrim:whiterun/enforcement", "ambush"));
	}
	SECTION("an import is refused")
	{
		draftIn("/jurisdictions/skyrim:whiterun/enforcement");
		w.laws.Write("Broken.json", R"({ "jurisdictions": { "skyrim:whiterun": { "statutes": { "x:y": { "match": { "crimes": ["no:such"] } } } } } })");
		w.menu.Import("Broken", false);
		REQUIRE_FALSE(w.menu.LastOutcome()->error.empty());
		CHECK(holds("/jurisdictions/skyrim:whiterun/enforcement", "ambush"));
	}
}

TEST_CASE("a crime's checkbox turns it off, and on again", "[menu]")
{
	MenuWorld w;
	const auto theft = InstalledOf(w, "crimes", "skyrim:theft");
	CHECK(theft.label == "$VanillaReports_Theft");
	REQUIRE(theft.on);
	const auto path = theft.on->path;
	CHECK(path == "/crimes/skyrim:theft");
	CHECK(theft.on->on);

	w.menu.Set(path, theft.on->turnOff);
	INFO(w.menu.LastOutcome()->error);
	CHECK(w.world.core.GetLaw(path) == R"({"off":true})");
	CHECK_FALSE(InstalledOf(w, "crimes", "skyrim:theft").on->on);
	CHECK_FALSE(w.world.Knows(kWhiterun, w.world.Necklace()));

	w.menu.Set(path, theft.on->turnOn);
	CHECK(w.world.core.GetLaw(path).empty());
	CHECK(InstalledOf(w, "crimes", "skyrim:theft").on->on);
}

TEST_CASE("the jurisdictions tab lists the game's crime factions that no jurisdiction names, by name, until a jurisdiction or a draft names one", "[menu]")
{
	MenuWorld w;
	w.names[kThalmor] = "Thalmor";
	w.menu.Refresh();
	const auto factions = w.View().FactionsWithoutJurisdiction();
	REQUIRE(Ids(factions) == std::vector<std::string>{ "0x39F26~Skyrim.esm" });
	CHECK(factions.front().label == "Thalmor");

	SECTION("a jurisdiction names it")
	{
		REQUIRE(w.world.core.SetLaw("/jurisdictions/my:thalmor", R"({ "faction": "0x39F26~Skyrim.esm", "presenter": "guards:conversation" })").empty());
		w.menu.Refresh();
		CHECK(w.View().FactionsWithoutJurisdiction().empty());
	}
	SECTION("a draft names it")
	{
		w.menu.Add(w.Describe("/jurisdictions"), "my:thalmor", {}, ui::Json{ { "faction", "0x39F26~Skyrim.esm" }, { "presenter", "my:unwritten" } });
		REQUIRE_FALSE(FieldOf(w.Describe("/jurisdictions"), "my:thalmor").draft.empty());
		CHECK(w.View().FactionsWithoutJurisdiction().empty());
	}
	SECTION("the law loses the Companions' jurisdiction")
	{
		constexpr FormID kCompanions = 0x48362;
		w.crimeFactions.push_back(kCompanions);
		REQUIRE(w.world.core.SetLaw("/jurisdictions/skyrim:companions", "null").empty());
		w.menu.Refresh();
		CHECK(Ids(w.View().FactionsWithoutJurisdiction()) == std::vector<std::string>{ "0x48362~Skyrim.esm", "0x39F26~Skyrim.esm" });
	}
}
