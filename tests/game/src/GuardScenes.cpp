// SPDX-License-Identifier: GPL-3.0-or-later
// Vanilla Guard Scenes (docs/design/03 §5.2): the arrest, whose enforcer walks up to the player and greets, whose lines show the responses, and whose
// conversation goes on in custody with the sentence; the attack, and yielding; talking to a guard while wanted; the arrest in WIDeadBody01. The player
// is charged with an assault in Whiterun: confiscation, and a fine of 40 gold, or a day in jail.
#include "CnP.h"
#include "CrimeHelpers.h"
#include "Scenes.h"
#include "ui/Client.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;
	constexpr std::int32_t kFine = 40;

	// Vanilla Guard Scenes' topics.
	constexpr RE::FormID kGreetTopic = 0x821;
	constexpr RE::FormID kSubmitTopic = 0x822;
	constexpr RE::FormID kResistTopic = 0x823;
	constexpr RE::FormID kNeverMindTopic = 0x827;
	constexpr RE::FormID kPayTopic = 0x828;
	constexpr RE::FormID kServeTopic = 0x829;

	// WIDeadBody01, a guard's questions over a body.
	constexpr RE::FormID kDeadBodyQuest = 0x3833C;

	std::string Custody()
	{
		return cnp::ui::Client(Api()).GetCustody();
	}

	std::string Now()
	{
		return Text(OnMain([] { return ReadConversation(); }));
	}

	// The guard sees the player charged with an assault: the law's rule for the hold's guards begins guards:arrest with it, and it walks up and
	// greets.
	class Arrest
	{
	public:
		Arrest(const HoldNpcs& a_hold, float a_distance, float a_side) :
			_guard(a_hold, a_distance, a_side)
		{
			const auto mark = EventMark();
			Report("skyrim:assault", _guard.faction);
			began = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:arrest").empty(); }, 30s);
			greeted = began && WaitOnMain(
								   [this] {
									   const auto conversation = ReadConversation();
									   return conversation.open && conversation.speaker == _guard.id;
								   },
								   60s);
			greeting = OnMain([] { return ReadConversation(); });
			guard = OnMain([this] { return Sight(_guard.handle); });
		}

		Arrest(const Arrest&) = delete;
		Arrest& operator=(const Arrest&) = delete;

		std::string Text() const { return std::format("at the greeting, {}; the guard: {}", SkyrimTestFramework::Text(greeting), guard); }
		RE::ObjectRefHandle Handle() const { return _guard.handle; }

		bool began = false;
		bool greeted = false;
		Conversation greeting;
		std::string guard;  // what the guard does once it should have greeted

	private:
		Guard _guard;
	};

	// WIDeadBody01: when someone finds a body, the Story Manager starts it one time in ten, and its guard (Guard1) asks the player about it. The
	// test starts it with all its aliases optional, as no event fills those of its event, and puts a guard in Guard1. The guard's lines only set
	// the quest's stages, as the test does.
	class DeadBody
	{
	public:
		explicit DeadBody(RE::ObjectRefHandle a_guard)
		{
			OnMain([this] {
				auto* quest = Quest();
				for (auto* alias : quest->aliases) {
					_flags.push_back(alias->flags);
					alias->flags.set(RE::BGSBaseAlias::FLAGS::kOptional);
				}
				bool started = false;
				quest->EnsureQuestStarted(started, true);
				return true;
			});
			if (!WaitOnMain([] { return Quest()->IsRunning(); }, 10s)) {
				throw Failure("WIDeadBody01 didn't start");
			}
			OnMain([a_guard] {
				for (auto* alias : Quest()->aliases) {
					if (alias->aliasID == kGuardAlias) {
						static_cast<RE::BGSRefAlias*>(alias)->ForceRefTo(ActorOf(a_guard));
					}
				}
				return true;
			});
		}

		DeadBody(const DeadBody&) = delete;
		DeadBody& operator=(const DeadBody&) = delete;

		~DeadBody()
		{
			try {
				OnMain([this] {
					auto* quest = Quest();
					CallPapyrus(quest, "Quest", "Stop");
					for (std::uint32_t i = 0; i < _flags.size() && i < quest->aliases.size(); ++i) {
						quest->aliases[i]->flags = _flags[i];
					}
					return true;
				});
			} catch (const std::exception& e) {
				logger::error("WIDeadBody01 wasn't put back: {}", e.what());
			}
		}

		void SetStage(std::int32_t a_stage) const
		{
			OnMain([a_stage] {
				CallPapyrus(Quest(), "Quest", "SetStage", a_stage);
				return true;
			});
		}

	private:
		static constexpr std::uint32_t kGuardAlias = 7;

		static RE::TESQuest* Quest() { return RE::TESForm::LookupByID<RE::TESQuest>(kDeadBodyQuest); }

		std::vector<REX::EnumSet<RE::BGSBaseAlias::FLAGS, std::uint32_t>> _flags;
	};

	// The guard stands within the distance at which it greets, and the player comes quietly: the encounter ends, and the conversation goes on in
	// Vanilla Guard Scenes' presenter.
	void ComeQuietly(const Arrest& a_arrest, std::size_t a_mark)
	{
		INFO(a_arrest.Text());
		REQUIRE(a_arrest.began);
		REQUIRE(a_arrest.greeted);
		CHECK(a_arrest.greeting.chosen == Vgs(kGreetTopic));
		const bool submitted = Choose(Vgs(kSubmitTopic));
		INFO(std::format("after coming quietly, {}", Now()));
		REQUIRE(submitted);
		CHECK(WaitFor([] { return Custody() == "guards:conversation"; }, 10s));
		CHECK(EventsSince(a_mark, CnP::API::EventType::kEncounterEnded, "guards:arrest").size() == 1);
	}
}

TEST_CASE("a guard the law's enforcement rules choose walks up to the player and greets with Vanilla Guard Scenes' lines", "[scenes]")
{
	const auto holds = WithTheVanillaLaw();
	Pardon(kWhiterun);
	StandOnTheNavmesh();
	Arrest arrest(holds[0], 450.0f, 0.0f);
	INFO(arrest.Text());
	REQUIRE(arrest.began);
	REQUIRE(arrest.greeted);
	CHECK(arrest.greeting.chosen == Vgs(kGreetTopic));
	CHECK(std::ranges::contains(arrest.greeting.topics, Vgs(kSubmitTopic)));
}

TEST_CASE("coming quietly to a guard and paying, the player pays the fine and is moved to the jail's release marker", "[scenes]")
{
	const Comeback comeback;
	const auto holds = WithTheVanillaLaw();
	Pardon(kWhiterun);
	OnMain([] {
		SetPlayerGold(100);
		return true;
	});
	const auto mark = EventMark();
	Arrest arrest(holds[0], 150.0f, 0.0f);
	ComeQuietly(arrest, mark);

	const bool paid = Choose(Vgs(kPayTopic));
	INFO(std::format("after paying, {}", Now()));
	REQUIRE(paid);
	CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kSentenceAccepted).empty(); }, 30s));
	CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kSentenceDone).empty(); }, 60s));
	CHECK(Custody().empty());
	CHECK(OnMain([] { return PlayerGold(); }) == 100 - kFine);
	// The script moves the player once the sentence it accepted is done.
	float distance = -1.0f;
	const bool moved = WaitOnMain(
		[&] {
			const auto* marker = RE::TESForm::LookupByID<RE::TESObjectREFR>(kReleaseMarker);
			auto* player = Player();
			distance = marker ? player->GetPosition().GetDistance(marker->GetPosition()) : -1.0f;
			return marker && player->GetWorldspace() == marker->GetWorldspace() && Moved() && distance < 500.0f;
		},
		30s);
	INFO(std::format("{:.0f} units from Whiterun's release marker", distance));
	CHECK(moved);
}

TEST_CASE("coming quietly to a guard and going to jail, the player is taken to the hold's jail", "[scenes]")
{
	const Comeback comeback;
	const auto holds = WithTheVanillaLaw();
	Pardon(kWhiterun);
	const auto mark = EventMark();
	Arrest arrest(holds[0], 150.0f, 0.0f);
	ComeQuietly(arrest, mark);

	const bool chose = Choose(Vgs(kServeTopic));
	INFO(std::format("after choosing jail, {}", Now()));
	REQUIRE(chose);
	CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kSentenceAccepted).empty(); }, 30s));
	CHECK(WaitFor([] { return Custody().empty(); }, 30s));
	const bool jailed = WaitOnMain([] { return PrisonFaction() == kWhiterun && Moved(); }, 60s);
	CHECK(jailed);
}

TEST_CASE("resisting a guard, the guards of its hold in sight attack; when the player yields, putting their weapon away, the fight ends in custody",
	"[scenes]")
{
	const auto holds = WithTheVanillaLaw();
	Pardon(kWhiterun);
	Pardon(holds[1].hold.crimeFaction);
	const Armed armed;
	// Another of Whiterun's guards, whom the attack brings into the fight, and one of the Rift's, whom the engine can have help them.
	const Guard other(holds[0], 450.0f, -250.0f);
	const Guard stranger(holds[1], 450.0f, 250.0f);
	const auto mark = EventMark();
	Arrest arrest(holds[0], 150.0f, 0.0f);
	INFO(arrest.Text());
	REQUIRE(arrest.greeted);
	const bool resisted = Choose(Vgs(kResistTopic));
	INFO(std::format("after resisting, {}", Now()));
	REQUIRE(resisted);

	// The Vanilla law has the guards who see the player attack for two hours after they resist.
	const bool attacked = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:attack").empty(); }, 30s);
	const bool joined = WaitFor([&] { return Fighting(arrest.Handle()) && Fighting(other.handle); }, 15s);
	INFO(std::format("in the fight, the guards: {}; {}; the Rift's: {}", OnMain([&] { return Sight(arrest.Handle()); }),
		OnMain([&] { return Sight(other.handle); }), OnMain([&] { return Sight(stranger.handle); })));
	REQUIRE(attacked);
	CHECK(joined);

	REQUIRE(Armed::Draw(true));
	REQUIRE(Armed::Draw(false));
	CHECK(WaitFor([] { return Custody() == "guards:conversation"; }, 15s));
	CHECK(EventsSince(mark, CnP::API::EventType::kEncounterEnded, "guards:attack").size() == 1);
	// Yielding ends the fight with everyone in it.
	CHECK(WaitFor([&] { return !Fighting(arrest.Handle()) && !Fighting(other.handle) && !Fighting(stranger.handle); }, 10s));
}

TEST_CASE("when the attack's enforcer dies, another attacker takes its place; when no attacker is left, the encounter ends", "[scenes]")
{
	const auto holds = WithTheVanillaLaw();
	Pardon(kWhiterun);
	const Guard other(holds[0], 450.0f, -250.0f);
	const auto mark = EventMark();
	Arrest arrest(holds[0], 150.0f, 0.0f);
	INFO(arrest.Text());
	REQUIRE(arrest.greeted);
	REQUIRE(Choose(Vgs(kResistTopic)));
	REQUIRE(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:attack").empty(); }, 30s));
	const bool joined = WaitFor([&] { return Fighting(arrest.Handle()) && Fighting(other.handle); }, 15s);
	const auto guards = OnMain([&] { return std::pair{ ActorOf(arrest.Handle())->GetFormID(), ActorOf(other.handle)->GetFormID() }; });
	const auto enforcer = [] { return OnMain([] { return Api().GetEnforcer("guards:attack"); }); };
	const auto kill = [](RE::FormID a_guard) {
		OnMain([a_guard] {
			CallPapyrus(RE::TESForm::LookupByID<RE::Actor>(a_guard), "Actor", "Kill", static_cast<RE::Actor*>(nullptr));
			return true;
		});
	};
	const auto first = enforcer();
	INFO(std::format("the guards {:X} and {:X}; the attack's enforcer {:X}", guards.first, guards.second, first));
	REQUIRE(joined);
	REQUIRE((first == guards.first || first == guards.second));
	const auto second = first == guards.first ? guards.second : guards.first;

	kill(first);
	CHECK(WaitFor([&] { return enforcer() == second; }, 10s));
	CHECK(EventsSince(mark, CnP::API::EventType::kEncounterEnded, "guards:attack").empty());
	kill(second);
	CHECK(WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kEncounterEnded, "guards:attack").empty(); }, 10s));
	CHECK(Custody().empty());
}

TEST_CASE("outside an encounter, the player yields to a guard who fights them, putting their weapon away: the fight ends in custody",
	"[scenes]")
{
	const auto holds = WithTheVanillaLaw();
	Pardon(kWhiterun);
	SetLaw("/enforcement/vanilla:whiterun", "{}");  // no encounter begins with Whiterun's guards
	const Armed armed;
	const Guard guard(holds[0], 300.0f, 0.0f);
	const auto mark = EventMark();
	Report("skyrim:assault", kWhiterun);
	OnMain([&] {
		CallPapyrus(ActorOf(guard.handle), "Actor", "StartCombat", static_cast<RE::Actor*>(Player()));
		return true;
	});
	const bool fights = WaitFor([&] { return Fighting(guard.handle); }, 10s);
	INFO(std::format("the guard: {}", OnMain([&] { return Sight(guard.handle); })));
	REQUIRE(fights);

	REQUIRE(Armed::Draw(true));
	REQUIRE(Armed::Draw(false));
	CHECK(WaitFor([] { return Custody() == "guards:conversation"; }, 15s));
	CHECK(EventsSince(mark, CnP::API::EventType::kEncounterBegan).empty());
	CHECK(WaitFor([&] { return !Fighting(guard.handle); }, 10s));
}

TEST_CASE("refusing the guard's questions over a body in WIDeadBody01, the player is charged with obstruction, and at the arrest submits to the guard",
	"[scenes]")
{
	const auto holds = WithTheVanillaLaw();
	Pardon(kWhiterun);
	const Guard guard(holds[0], 300.0f, 0.0f);
	const DeadBody quest(guard.handle);
	quest.SetStage(10);  // the guard's line when the player refuses to answer
	CHECK(WaitFor([] { return !OnMain([] { return Charges(kWhiterun, "skyrim:obstruction"); }).empty(); }, 15s));
	quest.SetStage(20);  // the guard's line when the player comes quietly
	CHECK(WaitFor([] { return Custody() == "guards:conversation"; }, 15s));
}

TEST_CASE("talking to a guard while wanted, the guard asks CnP for an encounter; never mind cancels it, and the law lets it go for a day",
	"[scenes]")
{
	const auto holds = WithTheVanillaLaw();
	Pardon(kWhiterun);
	// Whiterun's guards don't come for the player: only the Vanilla law's rule for a guard the player talks to is left.
	SetLaw("/enforcement/vanilla:whiterun", R"({ "talk": { "order": 40, "when": "=days_since('guards:never_mind') >= 1",
		"who": { "faction": "0x267EA~Skyrim.esm", "conditions": ["Self IsGuard NONE == 1", "Self IsInDialogueWithPlayer NONE == 1"] },
		"encounter": "guards:arrest" } })");
	const Guard guard(holds[0], 150.0f, 0.0f);
	const auto mark = EventMark();
	Report("skyrim:trespass", kWhiterun);  // the Vanilla law offers never mind for thefts and trespassing
	std::this_thread::sleep_for(3s);
	REQUIRE(EventsSince(mark, CnP::API::EventType::kEncounterBegan).empty());

	const bool talking = TalkTo(guard.handle);
	INFO(std::format("talking, {}; the guard: {}", Now(), OnMain([&] { return Sight(guard.handle); })));
	REQUIRE(talking);
	CHECK(WaitFor([&] { return EventsSince(mark, CnP::API::EventType::kEncounterBegan, "guards:arrest").size() == 1; }, 10s));
	// Once the guard has said its line, the player chooses among the encounter's responses.
	const bool offered = WaitOnMain(
		[] {
			const auto topics = ReadConversation().topics;
			return std::ranges::contains(topics, Vgs(kSubmitTopic)) && std::ranges::contains(topics, Vgs(kNeverMindTopic));
		},
		30s);
	INFO(std::format("after the guard's line, {}", Now()));
	CHECK(offered);
	const bool letGo = Choose(Vgs(kNeverMindTopic));
	INFO(std::format("after never mind, {}", Now()));
	REQUIRE(letGo);
	CHECK(WaitFor([&] { return EventsSince(mark, CnP::API::EventType::kEncounterEnded, "guards:arrest").size() == 1; }, 30s));
	CHECK(Custody().empty());
	CHECK_FALSE(Charges(kWhiterun).empty());

	// Within the day, the law begins no encounter: the player can only end the conversation.
	EndConversation();
	const bool talkingAgain = TalkTo(guard.handle);
	INFO(std::format("talking again, {}", Now()));
	REQUIRE(talkingAgain);
	const bool onlyNeverMind = WaitOnMain([] { return ReadConversation().topics == std::vector{ Vgs(kNeverMindTopic) }; }, 30s);
	INFO(std::format("after the guard's line, {}", Now()));
	CHECK(onlyNeverMind);
	CHECK(EventsSince(mark, CnP::API::EventType::kEncounterBegan).size() == 1);
}
