// SPDX-License-Identifier: GPL-3.0-or-later
// CnP's menu in the game: what it changes takes effect in the game, and what its pages read from it.
#include "CnP.h"
#include "CrimeHelpers.h"

#include "bridge/Menu.h"
#include "ui/Menu.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

#include <deque>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;

	// The theft of a necklace worth 300 in Whiterun, reported through the API; its incident once CnP has recorded it.
	std::uint32_t ReportNecklace()
	{
		auto* cnp = &Api();
		const auto id = OnMain([cnp] {
			const std::array fields{ CnP::API::Field{ .name = "count", .number = 1 }, CnP::API::Field{ .name = "unitValue", .number = 300 } };
			return cnp->Report({ .crime = "skyrim:theft", .jurisdiction = kWhiterun, .fields = fields.data(), .fieldCount = static_cast<std::uint32_t>(fields.size()) });
		});
		REQUIRE(id != 0);
		const bool charged = WaitOnMain(
			[id] {
				const auto charges = Charges(kWhiterun, "skyrim:theft");
				return std::ranges::find(charges, id) != charges.end();
			},
			10s);
		REQUIRE(charged);
		return id;
	}

	// CnP's menu as the DLL builds it, whose tasks the test runs on the main thread when it chooses.
	struct MenuOnMain
	{
		MenuOnMain() :
			menu(
				Api(),
				[this](std::function<void()> a_task) {
					const std::lock_guard guard(lock);
					tasks.push_back(std::move(a_task));
				},
				{}, cnp::bridge::MenuForms())
		{}

		// Runs the menu's tasks on the main thread, then a_check in the same step, before the game updates again.
		template <class F>
		auto RunThen(F a_check)
		{
			return OnMain([this, a_check] {
				std::deque<std::function<void()>> queued;
				{
					const std::lock_guard guard(lock);
					queued.swap(tasks);
				}
				for (auto& task : queued) {
					task();
				}
				return a_check();
			});
		}

		std::mutex lock;
		std::deque<std::function<void()>> tasks;
		cnp::ui::Menu menu;
	};

	std::vector<std::uint32_t> TheftCharges()
	{
		return Charges(kWhiterun, "skyrim:theft");
	}

	// On the main thread: crime gold as the game reads it, which CnP answers.
	std::int64_t CrimeGold() { return Player()->GetCrimeGoldValue(Faction(kWhiterun)); }

	// A crime's entry on the Installed page, whose checkbox turns it off and on.
	cnp::ui::Definition InstalledCrime(const cnp::ui::Menu& a_menu, std::string_view a_crime)
	{
		const auto crimes = a_menu.View().Installed("crimes");
		const auto crime = std::ranges::find(crimes, a_crime, &cnp::ui::Definition::id);
		REQUIRE(crime != crimes.end());
		REQUIRE(crime->on);
		return *crime;
	}
}

TEST_CASE("a change of the law in the menu takes effect in the game at once: what CnP charges, and the crime gold the game reads; a change that fails "
		  "its checks changes nothing",
	"[menu]")
{
	GodMode();
	ImportLaw("Vanilla");
	const auto necklace = ReportNecklace();
	MenuOnMain m;
	m.menu.Refresh();
	m.RunThen([] { return true; });
	const auto field = [&] {
		const auto node = m.menu.View().Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft");
		const auto when = std::ranges::find(node.fields, "when", &cnp::ui::Field::key);
		REQUIRE(when != node.fields.end());
		return *when;
	}();
	CHECK(field.kind == cnp::ui::Kind::kExpression);

	SECTION("a statute that no longer applies charges nothing, and the player isn't wanted, right after the change")
	{
		CHECK(OnMain([] { return CrimeGold(); }) > 0);
		const auto mark = EventMark();
		m.menu.Edit(field, "=0");
		const auto [charges, gold] = m.RunThen([] { return std::pair{ TheftCharges(), CrimeGold() }; });
		REQUIRE(m.menu.LastOutcome());
		INFO(m.menu.LastOutcome()->error);
		CHECK(m.menu.LastOutcome()->error.empty());
		CHECK(charges.empty());
		CHECK(gold == 0);
		CHECK(WaitFor([mark] { return !EventsSince(mark, CnP::API::EventType::kLawChanged).empty(); }, 5s));

		m.menu.Edit(field, "");
		const auto [restored, goldAgain] = m.RunThen([] { return std::pair{ TheftCharges(), CrimeGold() }; });
		CHECK(std::ranges::find(restored, necklace) != restored.end());
		CHECK(goldAgain > 0);
	}

	SECTION("a change that fails its checks changes nothing")
	{
		const auto before = OnMain([] { return cnp::ui::Client(Api()).GetLaw(""); });
		const auto fine = m.menu.View().Describe("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/punishments/fine");
		const auto punishment = std::ranges::find(fine.fields, "punishment", &cnp::ui::Field::key);
		REQUIRE(punishment != fine.fields.end());
		m.menu.Edit(*punishment, "no:such");
		const auto [law, charges] = m.RunThen([] { return std::pair(cnp::ui::Client(Api()).GetLaw(""), TheftCharges()); });
		REQUIRE(m.menu.LastOutcome());
		CHECK_FALSE(m.menu.LastOutcome()->error.empty());
		CHECK(law == before);
		CHECK(std::ranges::find(charges, necklace) != charges.end());
	}

	OnMain([necklace] {
		Api().PardonIncident(necklace);
		return true;
	});
}

TEST_CASE("a crime turned off with its checkbox on the Installed page isn't recorded when the player commits it, and is once it is turned on again",
	"[menu]")
{
	const auto holds = WithTheVanillaLaw();
	const auto& hold = holds[5];
	const auto faction = hold.hold.crimeFaction;
	Pardon(faction);
	MenuOnMain m;
	m.menu.Refresh();
	m.RunThen([] { return true; });
	auto* gold = RE::TESForm::LookupByID(kGold);
	const auto pickpocket = [&](RE::ObjectRefHandle a_witness) {
		PickpocketAlarm(Player(), ActorOf(a_witness), gold, 1);
	};

	const auto off = InstalledCrime(m.menu, "skyrim:pickpocket");
	m.menu.Set(off.on->path, off.on->turnOff);
	m.RunThen([] { return true; });
	REQUIRE(m.menu.LastOutcome());
	CHECK(m.menu.LastOutcome()->error.empty());
	CHECK_FALSE(InstalledCrime(m.menu, "skyrim:pickpocket").on->on);
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto witness = a_npcs[0];
		WaitOnMain([witness] { return Detection(ActorOf(witness)) > 0; }, 15s);
		const auto mark = EventMark();
		OnMain([&] {
			pickpocket(witness);
			return true;
		});
		std::this_thread::sleep_for(5s);
		CHECK(EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty());
	});

	const auto on = InstalledCrime(m.menu, "skyrim:pickpocket");
	m.menu.Set(on.on->path, on.on->turnOn);
	m.RunThen([] { return true; });
	CHECK(InstalledCrime(m.menu, "skyrim:pickpocket").on->on);
	Committed crime;
	Scene(hold, 1, [&](const auto& a_npcs) {
		const auto witness = a_npcs[0];
		crime = Commit("skyrim:pickpocket", CrimeType::kPickpocket, hold, witness, [&] { pickpocket(witness); });
	});
	CHECK(crime.incident != 0);
	Pardon(faction);
}

TEST_CASE("the Status and Debug pages read the game: the Debug page reports a crime against the console's selected reference, and the Status page "
		  "shows it in that NPC's jurisdiction, by its crime faction's name in the game",
	"[menu]")
{
	GodMode();
	ImportLaw("Vanilla");
	const auto holds = OnMain([] { return FindNpcs(); });
	const auto npc = PlaceNpc(holds[0], 0.0f);  // of Whiterun's crime faction
	const auto [id, name] = OnMain([npc] {
		auto* actor = ActorOf(npc);
		return std::pair(actor->GetFormID(), std::string(actor->GetDisplayFullName()));
	});
	RunInConsole(std::format("prid {:x}", id));
	const auto forms = cnp::bridge::MenuForms();
	const bool selected = WaitOnMain([&forms, id] { return forms.decode(forms.selected()) == id; }, 10s);
	REQUIRE(selected);
	CHECK(OnMain([&forms] { return forms.name(forms.decode(forms.selected())); }) == name);

	MenuOnMain m;
	const auto& commands = cnp::ui::ConsoleCommands();
	const auto report = std::ranges::find(commands, "report", &cnp::ui::Command::name);
	REQUIRE(report != commands.end());
	m.menu.Run(*report, { "skyrim:trespass" });  // to the victim's crime faction
	const auto result = m.RunThen([&m] { return m.menu.LastRun() ? m.menu.LastRun()->result : std::string(); });
	INFO(result);
	REQUIRE(result.starts_with("incident "));
	const auto incident = static_cast<std::uint32_t>(std::stoul(result.substr(9)));
	const bool recorded = WaitOnMain(
		[incident] {
			const auto charges = Charges(kWhiterun, "skyrim:trespass");
			return std::ranges::find(charges, incident) != charges.end();
		},
		10s);
	REQUIRE(recorded);

	m.menu.Refresh();
	const auto status = m.RunThen([&m] { return m.menu.Current()->status.jurisdictions; });
	const auto whiterun = std::ranges::find(status, "skyrim:whiterun", &cnp::ui::JurisdictionStatus::id);
	REQUIRE(whiterun != status.end());
	CHECK(whiterun->name == OnMain([] { return std::string(RE::TESForm::LookupByID(kWhiterun)->GetName()); }));
	const auto shown = std::ranges::find(whiterun->incidents, incident, &cnp::ui::KnownIncident::id);
	REQUIRE(shown != whiterun->incidents.end());
	CHECK(shown->crime == "skyrim:trespass");
	CHECK_FALSE(shown->statutes.empty());

	OnMain([incident] {
		Api().PardonIncident(incident);
		return true;
	});
	Remove(npc);
}
