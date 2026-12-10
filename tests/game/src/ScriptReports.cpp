// SPDX-License-Identifier: GPL-3.0-or-later
// Crimes that scripts report: Vanilla Reports' versions of the original game's scripts that add a bounty, and a mod's report
// built in steps with CnP's Papyrus API.
#include "CnP.h"
#include "CrimeHelpers.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

using namespace SkyrimTestFramework;
using namespace cnp_game_tests;

namespace
{
	constexpr RE::FormID kWhiterun = 0x267EA;

	// The theft of one item worth 300 in Whiterun, begun but not sent: its ID.
	std::int32_t BeginTheft()
	{
		auto* whiterun = OnMain([] { return RE::TESForm::LookupByID<RE::TESFaction>(kWhiterun); });
		const auto begun = CallPapyrusGlobalAndWait("CnP", "BeginReport", RE::BSFixedString("skyrim:theft"), static_cast<RE::TESForm*>(nullptr), whiterun);
		const auto id = begun.IsInt() ? begun.GetSInt() : 0;
		REQUIRE(id > 0);
		CallPapyrusGlobalAndWait("CnP", "SetFieldInt", id, RE::BSFixedString("count"), 1);
		CallPapyrusGlobalAndWait("CnP", "SetFieldInt", id, RE::BSFixedString("unitValue"), 300);
		return id;
	}

	bool Charged(std::int32_t a_incident)
	{
		return std::ranges::contains(OnMain([] { return Charges(kWhiterun, "skyrim:theft"); }), static_cast<std::uint32_t>(a_incident));
	}

	constexpr RE::FormID kReach = 0x2816C;
	constexpr RE::FormID kHaafingar = 0x29DB0;

	// A version and the record of Skyrim.esm it is attached to: a dialogue line, in its topic, or a scene.
	struct Version
	{
		const char* script;
		RE::FormID form;
		const char* fragment;
		const char* crime;
		RE::FormID topic = 0;
	};

	// The record. The game's forms don't include every dialogue line: its topic holds it.
	RE::TESForm* FindRecord(const Version& a_version)
	{
		if (auto* form = RE::TESForm::LookupByID(a_version.form)) {
			return form;
		}
		auto* topic = a_version.topic ? RE::TESForm::LookupByID<RE::TESTopic>(a_version.topic) : nullptr;
		if (!topic || !topic->topicInfos) {
			return nullptr;
		}
		const std::span infos(topic->topicInfos, topic->numTopicInfos);
		const auto found = std::ranges::find_if(infos, [&](const RE::TESTopicInfo* a_info) { return a_info && a_info->GetFormID() == a_version.form; });
		return found == infos.end() ? nullptr : *found;
	}

	// On the main thread: calls the fragment on the script object of the record, binding one if the game hasn't. The game loads a topic's lines
	// while its quest runs, and a quest of the Story Manager, such as WIRemoveItem01, runs only from its event: for a line that isn't loaded, the
	// fragment is called on an object of its script bound to nothing.
	template <class... Args>
	bool CallFragment(const Version& a_version, Args... a_args)
	{
		auto* vm = RE::BSScript::Internal::VirtualMachine::GetSingleton();
		if (!vm) {
			return false;
		}
		RE::BSTSmartPointer<RE::BSScript::Object> object;
		if (auto* form = FindRecord(a_version)) {
			const auto handle = vm->GetObjectHandlePolicy()->GetHandleForObject(static_cast<RE::VMTypeID>(form->GetFormType()), form);
			if (!vm->FindBoundObject(handle, a_version.script, object)) {
				logger::info("{} isn't bound to {:08X}; binding it", a_version.script, a_version.form);
				if (!vm->CreateObject(a_version.script, object) || !object) {
					return false;
				}
				vm->GetObjectBindPolicy()->BindObject(object, handle);
			}
		} else {
			logger::info("{:08X} isn't loaded; calling {} on an object bound to nothing", a_version.form, a_version.script);
			if (!vm->CreateObject(a_version.script, object) || !object) {
				return false;
			}
		}
		RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> result;
		if (!vm->DispatchMethodCall(object, a_version.fragment, RE::MakeFunctionArguments(std::move(a_args)...), result)) {
			logger::info("{}.{} couldn't be called", a_version.script, a_version.fragment);
			return false;
		}
		return true;
	}

	// Calls the fragment, and checks that one incident of its crime is recorded in a_jurisdiction; then pardons it.
	template <class... Args>
	void CheckReports(const Version& a_version, RE::FormID a_jurisdiction, Args... a_args)
	{
		INFO(std::format("{}.{} reports {} to {:X}", a_version.script, a_version.fragment, a_version.crime, a_jurisdiction));
		const auto mark = EventMark();
		const bool called = OnMain([=] { return CallFragment(a_version, a_args...); });
		REQUIRE(called);
		WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded, a_version.crime).empty(); }, 30s);
		std::this_thread::sleep_for(3s);  // a second report would come within this
		const auto incidents = EventsSince(mark, CnP::API::EventType::kIncidentRecorded, a_version.crime);
		CHECK(incidents.size() == 1);
		if (!incidents.empty()) {
			UNSCOPED_INFO(std::format("reported to {:X}", incidents.front().sender));
			CHECK(incidents.front().sender == a_jurisdiction);
		}
		auto* cnp = &Api();
		OnMain([cnp, a_jurisdiction] {
			cnp->Pardon(a_jurisdiction, "");
			return true;
		});
	}
}

TEST_CASE("Vanilla Reports' versions of the original game's scripts each report their crime to its crime faction, once", "[reports]")
{
	const auto holds = WithTheVanillaLaw();
	SECTION("The Heart of Dibella: the priestesses find the player in the Inner Sanctum")
	{
		auto* player = OnMain([] { return Player()->AsReference(); });
		CheckReports({ "TIF__0006C9EA", 0x6C9EA, "Fragment_0", "skyrim:trespass", 0x6C9D9 }, kReach, player);
		CheckReports({ "TIF__0006C9EB", 0x6C9EB, "Fragment_0", "skyrim:trespass", 0x6C9D9 }, kReach, player);
		CheckReports({ "TIF__000B785F", 0xB785F, "Fragment_0", "skyrim:trespass", 0xB785A }, kReach, player);
	}
	SECTION("To Kill an Empire: Commander Maro's ambush")
	{
		CheckReports({ "SF_DB09MaroAmbushScene_00064269", 0x64269, "Fragment_1", "skyrim:murder" }, kHaafingar);
		OnMain([] {
			CallPapyrusGlobal(kScriptCalls, "EnablePlayerControls");
			return true;
		});
	}
	SECTION("WIRemoveItem01: refusing a guard who wants gold for a dropped weapon")
	{
		const auto& hold = holds[0];
		const auto speaker = PlaceNpc(hold, 0.0f);
		auto* speakerRef = OnMain([speaker] { return speaker.get()->AsReference(); });
		REQUIRE(speakerRef);
		CheckReports({ "TIF__0002C6AA", 0x2C6AA, "Fragment_2", "skyrim:disturbing_the_peace", 0x2C6A1 }, hold.hold.crimeFaction, speakerRef);
		Remove(speaker);
	}
}

TEST_CASE("a mod's report built in steps with the Papyrus API is recorded once it is sent, and once only, with the fields it had then; one never sent "
		  "records nothing",
	"[reports]")
{
	GodMode();
	ImportLaw("Vanilla");
	Pardon(kWhiterun);
	// The theft is charged only while it is of one item: a field set after the report was sent would end the charge.
	SetLaw("/jurisdictions/skyrim:whiterun/statutes/vanilla:theft/when", R"("=incident.count == 1")");
	const auto mark = EventMark();

	const auto unsent = BeginTheft();
	std::this_thread::sleep_for(5s);
	CHECK(EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty());
	CHECK_FALSE(Charged(unsent));

	const auto sent = BeginTheft();
	CallPapyrusGlobalAndWait("CnP", "SendReport", sent);
	const bool recorded = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded).empty(); }, 10s);
	REQUIRE(recorded);
	CHECK(static_cast<std::int32_t>(EventsSince(mark, CnP::API::EventType::kIncidentRecorded).front().number) == sent);
	CHECK(Charged(sent));

	CallPapyrusGlobalAndWait("CnP", "SetFieldInt", sent, RE::BSFixedString("count"), 5);
	CallPapyrusGlobalAndWait("CnP", "SendReport", sent);
	std::this_thread::sleep_for(5s);
	CHECK(EventsSince(mark, CnP::API::EventType::kIncidentRecorded).size() == 1);
	CHECK(Charged(sent));
	CHECK_FALSE(Charged(unsent));

	Pardon(kWhiterun);
	ImportLaw("Vanilla");
}
