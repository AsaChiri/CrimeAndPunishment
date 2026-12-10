// SPDX-License-Identifier: GPL-3.0-or-later
#include "CnP.h"

#include "ui/Client.h"

#include <SkyrimTestFramework/SkyrimTestFramework.h>

#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>

#include <algorithm>
#include <cctype>
#include <map>

using namespace SkyrimTestFramework;

namespace cnp_game_tests
{
	namespace
	{
		class Listener : public CnP::API::IListener
		{
		public:
			void OnEvent(const CnP::API::Event& a_event) noexcept override
			{
				const std::lock_guard lock(_lock);
				_events.push_back({ a_event.type, a_event.sender, a_event.text ? a_event.text : "", a_event.number });
			}

			std::size_t Size() const
			{
				const std::lock_guard lock(_lock);
				return _events.size();
			}

			std::vector<Recorded> Since(std::size_t a_from, CnP::API::EventType a_type, std::string_view a_text) const
			{
				const std::lock_guard lock(_lock);
				std::vector<Recorded> found;
				for (std::size_t i = a_from; i < _events.size(); ++i) {
					if (_events[i].type == a_type && (a_text.empty() || _events[i].text == a_text)) {
						found.push_back(_events[i]);
					}
				}
				return found;
			}

		private:
			mutable std::mutex _lock;
			std::vector<Recorded> _events;
		};

		class ModEventCounter : public RE::BSTEventSink<SKSE::ModCallbackEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* a_event, RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
			{
				if (a_event) {
					const char* name = a_event->eventName.c_str();
					const std::lock_guard lock(_lock);
					++_counts[name ? name : ""];
				}
				return RE::BSEventNotifyControl::kContinue;
			}

			std::size_t Count(std::string_view a_name) const
			{
				const std::lock_guard lock(_lock);
				const auto it = _counts.find(a_name);
				return it == _counts.end() ? 0 : it->second;
			}

		private:
			mutable std::mutex _lock;
			std::map<std::string, std::size_t, std::less<>> _counts;
		};

		CnP::API::IAPI1* api = nullptr;
		Listener listener;
		ModEventCounter modEvents;

		class StartListening : public Catch::EventListenerBase
		{
		public:
			using EventListenerBase::EventListenerBase;

			void testRunStarting(const Catch::TestRunInfo&) override
			{
				try {
					OnMain([] {
						api = CnP::API::Request();
						if (api) {
							api->Listen(&listener, CnP::API::kAllEvents);
						}
						if (auto* source = SKSE::GetModCallbackEventSource()) {
							source->AddEventSink(&modEvents);
						}
						return true;
					});
				} catch (const std::exception& e) {
					logger::error("not listening to CnP's events: {}", e.what());
				}
			}
		};
	}

	CnP::API::IAPI1& Api()
	{
		if (!api) {
			throw Failure("CnP's API isn't there");
		}
		return *api;
	}

	std::size_t EventMark() { return listener.Size(); }

	std::vector<Recorded> EventsSince(std::size_t a_mark, CnP::API::EventType a_type, std::string_view a_text)
	{
		return listener.Since(a_mark, a_type, a_text);
	}

	std::size_t ModEventCount(std::string_view a_name) { return modEvents.Count(a_name); }

	std::vector<std::uint32_t> Charges(RE::FormID a_jurisdiction, const char* a_name)
	{
		struct Ids final : CnP::API::IIdSink
		{
			void Add(CnP::API::ID a_id) noexcept override { ids.push_back(a_id); }
			std::vector<std::uint32_t> ids;
		};
		Ids sink;
		Api().GetCharges(a_jurisdiction, a_name, sink);
		return sink.ids;
	}

	void ImportLaw(const std::string& a_file, bool a_merge)
	{
		INFO("the law " << a_file << (a_merge ? ", merged" : ""));
		auto* cnp = &Api();
		const auto errors = std::make_shared<ErrorText>();
		const auto mark = EventMark();
		const bool lawImported = OnMain([cnp, a_file, a_merge, errors] { return cnp->ImportLaw(a_file.c_str(), a_merge, errors.get()); });
		UNSCOPED_INFO(errors->text);
		CHECK(lawImported);
		const bool lawChangedEventFollows = WaitFor([mark] { return !EventsSince(mark, CnP::API::EventType::kLawChanged).empty(); }, 5s);
		CHECK(lawChangedEventFollows);
	}

	std::string GetLaw(const char* a_path)
	{
		return OnMain([a_path] { return cnp::ui::Client(Api()).GetLaw(a_path); });
	}

	void SetLaw(const char* a_path, const char* a_json)
	{
		auto* cnp = &Api();
		const auto errors = std::make_shared<ErrorText>();
		const bool set = OnMain([cnp, errors, a_path, a_json] { return cnp->SetLaw(a_path, a_json, errors.get()); });
		INFO(std::format("{} = {}: {}", a_path, a_json, errors->text));
		REQUIRE(set);
	}

	std::uint32_t Report(const char* a_crime, RE::FormID a_jurisdiction, RE::FormID a_victim)
	{
		INFO(std::format("{} reported to {:X}", a_crime, a_jurisdiction));
		auto* cnp = &Api();
		const auto mark = EventMark();
		const auto incident = OnMain([=] { return cnp->Report({ .crime = a_crime, .victim = a_victim, .jurisdiction = a_jurisdiction }); });
		REQUIRE(incident != 0);
		const bool recorded = WaitFor([&] { return !EventsSince(mark, CnP::API::EventType::kIncidentRecorded, a_crime).empty(); }, 10s);
		CHECK(recorded);
		return incident;
	}

	void Pardon(RE::FormID a_jurisdiction)
	{
		auto* cnp = &Api();
		OnMain([cnp, a_jurisdiction] {
			cnp->Pardon(a_jurisdiction, "");
			cnp->ClearPunishmentsDue(a_jurisdiction, "");
			return true;
		});
	}

	std::size_t CountInLog(std::string_view a_text)
	{
		const auto lower = [](std::string a_from) {
			std::ranges::transform(a_from, a_from.begin(), [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); });
			return a_from;
		};
		const auto log = lower(ReadLog(kCnPLog));
		const auto text = lower(std::string(a_text));
		std::size_t count = 0;
		for (auto at = log.find(text); at != std::string::npos; at = log.find(text, at + text.size())) {
			++count;
		}
		return count;
	}

	void CheckHooksSee(std::initializer_list<const char*> a_hooks)
	{
		const auto log = ReadLog(kCnPLog);
		for (const auto* hook : a_hooks) {
			INFO(hook);
			CHECK(log.contains(std::format("hook {} (", hook)));
		}
	}
}

CATCH_REGISTER_LISTENER(cnp_game_tests::StartListening)
